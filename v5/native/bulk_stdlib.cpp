#include "bulk_qualification.hpp"
#include "bundle.hpp"
#include "sqlite_projection.hpp"
#include "upstream_documentation.hpp"
#include <QByteArray>
#include <QTemporaryDir>
#include <algorithm>
#include <regex>
#include <sstream>

namespace v5 {
namespace {
constexpr auto compiler="/usr/bin/g++-15";
constexpr auto adapter="native/bulk_stdlib_file.hpp";
constexpr auto sequence_adapter="native/bulk_sequence_file.hpp";
constexpr auto common_adapter="native/bulk_native_file.hpp";
constexpr auto transport="fixtures/bulk-api-adapter.hpp";

const std::map<std::string,std::string> guards{
    {"accumulate","fold"},{"reduce","fold"},{"adjacent_difference","difference"},
    {"all_of","read"},{"any_of","read"},{"none_of","read"},{"find_end","two_ranges"},
    {"inner_product","pair_fold"},{"transform_reduce","pair_fold"},{"iota","iota"},
    {"is_heap_until","read"},{"is_sorted_until","read"},{"is_permutation","two_range_or_prefix"},
    {"mismatch","two_range_or_prefix"},{"nth_element","partition_pivot"},{"partial_sort","sort_prefix"},
    {"partial_sort_copy","copy_sort_prefix"},{"partial_sum","scan"},{"pop_heap","heap_pop"},
    {"remove","remove"},{"remove_copy","remove_copy"},{"replace","replace"},{"replace_copy","replace_copy"},
    {"sort_heap","heap_sort"},{"find_last_of","last_search"},{"find_last_not_of","last_search"},{"substr","substring"}};
const std::map<std::string,char> argument_kinds{
    {"iterator",'p'},{"int",'i'},{"char",'b'},{"string",'s'},{"c_string",'c'},{"callable",'f'}};
const std::map<std::string,std::string> callbacks{
    {"std::greater<int>{}","greater"},{"std::equal_to<int>{}","equal"},
    {"std::plus<int>{}","add"},{"std::minus<int>{}","subtract"},{"std::multiplies<int>{}","multiply"},
    {"[](int i){return i % 2 == 0;}","even"}};

J file_ref(const Path &path,const std::string &sha256) {
  return object({{"path",path.string()},{"sha256",sha256}});
}
J file_pin(const Path &path) { return file_ref(path,digest(path)); }

Path pinned_cache(const J &ref) {
  const auto path=fs::canonical(ref["path"].asString());
  check(path.parent_path()=="/var/cache/pacman/pkg" && fs::is_regular_file(path) &&
        fs::file_size(path)<=512*1024*1024 && ref==file_pin(path),"Signed C++ toolchain cache changed");
  return path;
}

void signature(const Path &archive,const Path &sig,const Path &ring,const Path &work,const J &signer) {
  const auto status=run({"/usr/bin/gpgv","--homedir",work,"--keyring",ring,"--status-fd","1",sig,archive},
                        {.seconds=30,.max_output_bytes=65536});
  check(status.find("[GNUPG:] VALIDSIG "+signer.asString()+" ")!=status.npos,"C++ cohort detached signer differs");
}

std::string leaf(std::string symbol) {
  return symbol.substr(symbol.find_last_of(':')+1);
}

std::string wire_result(const J &decl) {
  const auto canonical=decl["canonical_signature"].asString();
  const auto type=canonical.substr(0,canonical.find('('));
  if (type=="void ") return "void";
  if (type=="bool ") return "bool";
  if (type=="int ") return "int";
  if (type=="unsigned long ") return "index";
  if (type=="std::basic_string<char> ") return "string";
  if (type=="int *" || type=="const int *" || type=="char *" || type=="const char *") return "offset";
  if (type=="std::pair<int *, int *> " || type=="std::pair<const int *, const int *> " ||
      type=="std::pair<char *, char *> " || type=="std::pair<const char *, const char *> ") return "pair";
  return {};
}

J wire_layout(const J &original) {
  auto args=array();
  for (const auto &arg : original["args"]) {
    const auto kind=argument_kinds.find(arg["kind"].asString());
    if (kind==argument_kinds.end()) return {};
    auto item=object({{"kind",std::string(1,kind->second)}});
    if (kind->second=='p') {
      const auto slot=arg["buffer"].asUInt();
      if (slot>=original["buffers"].size() || original["buffers"][slot]["slot"].asUInt()!=slot) return {};
      item["element"]=original["buffers"][slot]["element_type"];
      item["const"]=original["buffers"][slot]["source_const"];
    }
    if (kind->second=='f') {
      const auto callback=arg["expression"].asString();
      if (!callbacks.contains(callback)) return {};
      item["callback"]=callback;
    }
    args.append(item);
  }
  return args;
}

J sequence_request(const J &row) {
  const auto &slot=row["buffers"][0u], &footprint=row["footprint"];
  const auto &initial=slot["initial"];
  const auto name=leaf(row["symbol"].asString());
  const auto size=initial.size();
  const auto generation=slot["source_generation"].asUInt();
  const auto &args=row["args"];
  check(row["buffers"].size()==1 && slot["slot"]==0 && slot["source_generation"].isUInt() &&
        generation<=static_cast<unsigned>(std::numeric_limits<int>::max()-16) &&
        slot["source_const"]==false && slot["element_type"]=="int" &&
        initial.isArray() && size<=256 && args.size()==3 && args[0u]["buffer"]==0,
        "Signed sequence receiver differs from the owned projection");
  const auto &setup=slot["setup"];
  check(setup["initialized_indices"].size()==size && setup["unaccessed_uninitialized_indices"].empty() &&
        setup["write_only_uninitialized_indices"].empty(),"Signed sequence initialization is incomplete");
  for (unsigned i=0;i<size;++i)
    check(initial[i].isInt() && setup["initialized_indices"][i].isUInt() &&
          setup["initialized_indices"][i].asUInt()==i,"Signed sequence cell is not initialized");
  const auto cursor=[&](const J &arg) {
    check(arg["kind"]=="iterator" && arg["buffer"]==0 && arg["source_generation"]==slot["source_generation"] &&
          arg["offset"].isUInt() && arg["offset"].asUInt()<=size,"Crossed signed sequence iterator");
    return arg["offset"].asUInt();
  };
  const auto number=[](const J &arg) {
    check(arg["kind"]=="int" && arg["value"].isInt(),"Unsupported signed sequence scalar");
    return arg["value"].asInt();
  };
  const auto token=[&](unsigned pos) { return array({0,generation,pos}); };
  unsigned end_size=size, write_start=0;
  auto arguments=array();
  if (name=="erase") {
    const auto first=cursor(args[1u]), last=cursor(args[2u]);
    check(first<=last,"Crossed signed erase interval");
    write_start=first;
    end_size-=last-first;
    arguments=array({token(first),token(last)});
  } else if (name=="insert") {
    write_start=cursor(args[1u]);
    ++end_size;
    arguments=array({token(write_start),number(args[2u])});
  } else {
    const auto target=number(args[1u]);
    check(name=="resize" && target>=0 && target<=256,"Unsupported signed sequence operation or extent");
    end_size=static_cast<unsigned>(target);
    write_start=std::min(size,end_size);
    arguments=array({end_size,number(args[2u])});
  }
  const auto range=[](const char *access,unsigned first,unsigned last) {
    return object({{"access",access},{"begin",first},{"end",last},{"buffer",0}});
  };
  check(end_size<=256 && footprint["range_index_space"]=="initial_logical_slots" &&
        footprint["rule"]=="cxx17.owning_integral_sequence."+name && footprint["refusal"]=="" &&
        footprint["result_extent"].isUInt() && footprint["result_extent"].asUInt()==end_size &&
        dump(footprint["ranges"])==dump(array({range("read",0,size),range("write",write_start,size)})) &&
        dump(footprint["new_elements"])==dump(end_size>size ? array({range("construct",size,end_size)}) : array()),
        "Signed sequence footprint crossed call geometry");
  auto projection=array(), expected=array();
  for (auto assertion : row["expected"]) {
    const auto value=assertion["expected"];
    assertion.removeMember("expected");
    assertion.removeMember("assertion_line");
    assertion.removeMember("expected_line");
    expected.append(assertion["kind"]=="container_empty" ? J(value.asInt()!=0) : value);
    projection.append(assertion);
  }
  const auto step=object({{"receiver",0},{"generation",generation},{"args",arguments},{"observe",projection}});
  return object({{"wire",object({{"receiver",0},{"generation",generation},{"initial",initial},{"steps",array({step})}})},
                 {"expected",array({object({{"receiver",0},{"generation",generation+1},{"values",expected}})})}});
}

J request_for(const J &original) {
  if (!original["args"].empty() && original["args"][0u]["kind"]=="receiver")
    return sequence_request(original);
  auto args=array(), storage=array(), projection=array(), expected=array();
  for (const auto &arg : original["args"]) {
    const auto kind=arg["kind"].asString();
    if (kind=="iterator")
      args.append(array({arg["buffer"],arg["offset"]}));
    else if (kind=="string" || kind=="c_string")
      args.append(arg["bytes_hex"]);
    else if (kind=="callable")
      args.append(J());
    else
      args.append(arg["value"]);
  }
  for (const auto &slot : original["buffers"])
    storage.append(slot["initial"]);
  for (auto assertion : original["expected"]) {
    const auto value=assertion["expected"];
    assertion.removeMember("expected");
    assertion.removeMember("assertion_line");
    assertion.removeMember("expected_line");
    expected.append(assertion["kind"]=="bool" ? J(value.asInt()!=0) : value);
    projection.append(assertion);
  }
  return object({{"wire",object({{"args",args},{"storage",storage},{"observe",projection}})},{"expected",expected}});
}

J wire_profile(const J &original,const J &decl) {
  const auto symbol=decl["symbol"].asString(), name=leaf(symbol);
  const bool member=symbol.starts_with("std::string::");
  const auto &cases=original["cases"];
  if (!guards.contains(name) || cases.empty() || symbol!=(member ? "std::string::" : "std::")+name)
    return {};
  const auto args=wire_layout(cases[0u]);
  const auto result=wire_result(decl);
  if (args.isNull() || result.empty())
    return {};
  std::string cell="int", shape;
  for (const auto &arg : args) {
    shape+=arg["kind"].asString();
    if (arg["element"]=="char") cell="char";
  }
  for (const auto &arg : args)
    if (arg["kind"]=="p" && arg["element"]!=cell)
      return {};
  for (const auto &test : cases)
    if (dump(wire_layout(test),false)!=dump(args,false))
      return {};
  auto arithmetic=std::vector<std::string>{};
  bool greater=false;
  for (const auto &arg : args)
    if (arg.isMember("callback")) {
      const auto &kind=callbacks.at(arg["callback"].asString());
      if (kind=="add" || kind=="subtract" || kind=="multiply")
        arithmetic.push_back(kind);
      greater|=kind=="greater";
    }
  const auto combine=arithmetic.empty() ? (name=="adjacent_difference" ? "subtract" : "add") : arithmetic.front();
  const auto pair=arithmetic.size()==2 ? arithmetic[1] : "multiply";
  return object({{"shape",shape},{"cell",cell},{"result",result},{"args",args},{"guard",guards.at(name)},
                 {"combine",combine},{"pair",pair},{"greater",greater}});
}

std::string argument_code(const J &arg,const std::string &cell,unsigned index,bool member) {
  const auto kind=arg["kind"].asString();
  const auto n=std::to_string(index);
  if (kind=="p")
    return "in.template ptr<"+std::string(arg["const"]==true ? "const " : "")+cell+">("+n+")";
  if (kind=="i")
    return member ? "static_cast<std::size_t>(in.number("+n+"))" : "in.number("+n+")";
  if (kind=="b")
    return "in.octet("+n+")";
  if (kind=="c")
    return "in.byte_string("+n+").c_str()";
  if (kind=="s")
    return "in.byte_string("+n+")";
  const auto expression=arg["callback"].asString();
  check(kind=="f" && callbacks.contains(expression),"Unreviewed C++ callable expression");
  return expression;
}

std::string checks(const J &layout) {
  const auto combine=layout["combine"].asString(), pair=layout["pair"].asString();
  const std::set<std::string> arithmetic{"add","subtract","multiply"};
  check(arithmetic.contains(combine) && arithmetic.contains(pair),"Unreviewed C++ arithmetic rule");
  return "bulk_stdlib::Guard::"+layout["guard"].asString()+",bulk_stdlib::Arithmetic::"+combine+
        ",bulk_stdlib::Arithmetic::"+pair+","+(layout["greater"]==true ? "true" : "false");
}

J packed_cases(const J &selected) {
  auto result=array(), args=array(), expected=array(), comparisons=array();
  const auto flush=[&] {
    if (args.empty()) return;
    result.append(object({{"bytes",dump(args,false)},{"expected",expected},{"native_comparators",comparisons}}));
    args=array();
    expected=array();
    comparisons=array();
  };
  for (const auto &row : selected) {
    const auto sample=request_for(row);
    args.append(sample["wire"]);
    expected.append(sample["expected"]);
    comparisons.append(J());
    if (args.size()==64) flush();
  }
  flush();
  return result;
}

J sequence_layout(const J &profile,const J &decl) {
  const auto symbol=decl["symbol"].asString(), name=leaf(symbol);
  const auto sig=decl["canonical_signature"].asString();
  if (symbol=="std::includes") {
    const auto args=wire_layout(profile["cases"][0u]);
    const bool greater=sig=="bool (int *, int *, int *, int *, std::greater<int>)";
    if (!greater && sig!="bool (int *, int *, int *, int *)")
      return {};
    if (args.size()!=(greater ? 5u : 4u)) return {};
    for (unsigned i=0;i<4;++i)
      if (args[i]["kind"]!="p" || args[i]["element"]!="int" || args[i]["const"]!=false)
        return {};
    if (greater && args[4u]["callback"]!="std::greater<int>{}") return {};
    for (const auto &row : profile["cases"])
      if (dump(wire_layout(row))!=dump(args)) return {};
    return object({{"name",name},{"greater",greater}});
  }
  const auto container=symbol.starts_with("std::vector::") ? "vector" : "deque";
  if (symbol!="std::"+std::string(container)+"::"+name) return {};
  const bool vector=std::string_view(container)=="vector";
  const std::string iter=vector ? "__gnu_cxx::__normal_iterator<int *, std::vector<int>>" :
                                  "std::_Deque_iterator<int, int &, int *>";
  const std::string position=vector ? "__gnu_cxx::__normal_iterator<const int *, std::vector<int>>" :
                                      "std::_Deque_iterator<int, const int &, const int *>";
  if ((name=="erase" && sig==iter+" ("+position+", "+position+")") ||
      (name=="insert" && sig==iter+" ("+position+", const int &)") ||
      (name=="resize" && sig=="void (unsigned long, const int &)")) {
    for (const auto &row : profile["cases"])
      check(row["buffers"][0u]["container"]==container,"Signed receiver type crossed callable");
    return object({{"name",name},{"container",container}});
  }
  return {};
}

std::string stdlib_header_base() {
  return bytes(v5_root()/transport)+
      "\n#ifndef BRICK_MINER_NATIVE_FILE_ADAPTER\n#define BRICK_MINER_NATIVE_FILE_ADAPTER\n"+
      bytes(v5_root()/common_adapter)+"\n#endif\n"+
      "\n#ifndef BRICK_MINER_STDLIB_FILE_ADAPTER\n#define BRICK_MINER_STDLIB_FILE_ADAPTER\n"+
      bytes(v5_root()/adapter)+"\n#endif\n";
}

std::string sequence_header(const J &candidate,bool validation) {
  const auto &layout=candidate["profile"]["layout"];
  const auto wrapper=candidate["wrapper"].asString(), name=layout["name"].asString();
  check(wrapper.starts_with("invoke_native_std_") && std::regex_match(wrapper,std::regex("[a-z0-9_]+")) &&
        name==leaf(candidate["declaration"]["symbol"].asString()),"Unreviewed sequence wrapper");
  auto header=stdlib_header_base()+
       "\n#ifndef BRICK_MINER_SEQUENCE_FILE_ADAPTER\n#define BRICK_MINER_SEQUENCE_FILE_ADAPTER\n"+
       bytes(v5_root()/sequence_adapter)+"\n#endif\nnamespace brick_miner {\n";
  std::string request, check_call, execute;
  if (name=="includes") {
    const bool greater=layout["greater"]==true;
    const std::string compare=greater ? "std::greater<int>{}" : "std::less<int>{}";
    request="bulk_stdlib::Request<int> in(wire, \""+std::string(greater ? "ppppf" : "pppp")+"\", \"bool\");";
    check_call="bulk_sequence::check_includes(in, "+compare+");";
    execute="return in.project(std::includes(in.ptr<int>(0), in.ptr<int>(1), in.ptr<int>(2), in.ptr<int>(3)"+
            (greater ? ", "+compare : "")+"));";
  } else {
    const auto container=layout["container"].asString();
    check((container=="vector" || container=="deque") &&
          (name=="erase" || name=="insert" || name=="resize"),"Unreviewed owned sequence call");
    request="bulk_sequence::Request<bulk_sequence::Operation::"+name+"> in(wire);";
    execute="return in.execute<std::"+container+"<int>>();";
  }
  const auto validate="[](const QJsonValue &wire) { "+request+" "+check_call+" }";
  header+="inline void "+wrapper+"(const char *input,const char *output) {\n"
          "  bulk_sequence::file(input,output,"+validate+",\n"
          "     [](const QJsonValue &wire) { "+request+" "+execute+" });\n}\n";
  if (validation)
    header+="inline void check_"+wrapper+"(const QJsonValue &wire) { "+validate+"(wire); }\n";
  return header+"}\n";
}
} // namespace

std::string stdlib_candidate_header(const J &candidate,bool validation) {
  if (candidate["profile"]["method"]=="stdlib_sequence")
    return sequence_header(candidate,validation);
  const auto &declaration=candidate["declaration"], &layout=candidate["profile"]["layout"];
  const auto symbol=declaration["symbol"].asString(), name=leaf(symbol), wrapper=candidate["wrapper"].asString();
  const bool member=symbol.starts_with("std::string::");
  const auto cell=layout["cell"].asString();
  check(guards.contains(name) && layout["guard"]==guards.at(name) && (cell=="int" || cell=="char") &&
        symbol==(member ? "std::string::" : "std::")+name && wrapper.starts_with("invoke_native_std_") &&
        std::regex_match(wrapper,std::regex("[a-z0-9_]+")) && wire_result(declaration)==layout["result"].asString(),
        "Unreviewed signed C++ profile wrapper");
  Strings parameters;
  for (unsigned i=member ? 1 : 0;i<layout["args"].size();++i)
    parameters.push_back(argument_code(layout["args"][i],cell,i,member));
  const auto call=(member ? "in.byte_string(0)."+name : symbol)+"("+join(parameters,", ")+")";
  const auto shape=dump(layout["shape"],false), result=dump(layout["result"],false);
  std::string header=stdlib_header_base()+"namespace brick_miner {\n";
  header+="inline void "+wrapper+"(const char *input,const char *output) {\n"
          "  bulk_stdlib::file<"+cell+">(input,output,"+shape+","+result+","+checks(layout)+",\n"
          "    [](auto &in) { return "+call+"; });\n}\n";
  if (validation)
    header+="inline void check_"+wrapper+"(const QJsonValue &wire) {\n"
            "  bulk_stdlib::Request<"+cell+"> input(wire,"+shape+","+result+");\n"
            "  input.check_call("+checks(layout)+");\n}\n";
  return header+"}\n";
}

namespace {
std::string signed_member_digest(const Path &archive,const std::string &member) {
  const auto output=run({"/usr/bin/bash","-c","set -o pipefail; bsdtar -xOf \"$1\" \"$2\" | sha256sum",
                         "stdlib",archive,member},{.seconds=25,.max_output_bytes=256});
  return output.substr(0,64);
}

J verified_toolchain(const J &grant,const Path &work,const J &declarations,bool sequence=false) {
  const auto keyring=pinned_projection_input(grant["source_keyring"],8*1024*1024);
  std::map<std::string,Path> archives;
  for (const auto &source : grant["sources"]) {
    const auto package=source["package"].asString();
    const auto path=pinned_cache(source["archive"]), detached=pinned_cache(source["signature"]);
    check(archives.emplace(package,path).second,"Repeated C++ source package");
    signature(path,detached,keyring,work,source["signer"]);
  }
  const auto target=archives.at("gcc15");
  auto runtime=object();
  for (const auto &entry : grant["runtimes"]) {
    const Path path=entry["path"].asString();
    const auto file=path.filename().string();
    const auto name=file.starts_with("libstdc++.so.6.") ? "libstdc++.so.6" : file;
    const auto package=name=="libstdc++.so.6" ? "libstdc++" : name=="libgcc_s.so.1" ? "libgcc" : "glibc";
    check(path.parent_path()=="/usr/lib" && entry["signed_member"]=="usr/lib/"+file && !runtime.isMember(name) &&
          file_pin(path)["sha256"]==entry["sha256"] &&
          signed_member_digest(archives.at(package),entry["signed_member"].asString())==entry["sha256"].asString(),
          "C++ linked runtime differs from signed installed bytes");
    runtime[name]=file_ref(path,entry["sha256"].asString());
  }
  for (const auto *name : {"libstdc++.so.6","libgcc_s.so.1","libc.so.6","libm.so.6"})
    check(runtime.isMember(name),"C++ runtime closure is missing");
  const auto backend=fs::canonical(command_args(object({{"command",run({compiler,"-print-prog-name=cc1plus"})}})).at(0));
  const auto driver=fs::canonical(compiler);
  for (const auto &path : {driver,backend}) {
    const auto member=path.lexically_relative("/").generic_string();
    const auto pin=file_pin(path);
    const auto signed_name=path==driver && fs::equivalent(compiler,"/usr/bin/c++-15") ? "usr/bin/c++-15" : member;
    check(signed_member_digest(target,signed_name)==pin["sha256"].asString(),"C++ compiler differs from signed package bytes");
    runtime[member]=pin;
  }

  const auto probe=work/"include-closure.cpp";
  save(probe,bytes(v5_root()/transport)+"\n"+bytes(v5_root()/common_adapter)+"\n"+bytes(v5_root()/adapter)+"\n"+
       (sequence ? bytes(v5_root()/sequence_adapter)+"\n" : ""));
  Strings dependency_command{compiler,"-std=c++17","-fPIC","-M",probe};
  append(dependency_command,flags({"Qt6Core"}));
  std::istringstream dependencies(run(dependency_command,{.seconds=25,.max_output_bytes=131072}));
  std::set<std::string> members;
  for (std::string dependency;dependencies>>dependency;)
    if (dependency.starts_with("/usr/lib/gcc/") && dependency.find("/include/")!=dependency.npos)
      members.insert(dependency.substr(1));
  check(members.size()>20,"Expected the resolved GNU header closure");
  for (const auto &declaration : declarations)
    members.insert(declaration["member"].asString());
  const auto signed_headers=packaged_evidence_members(target,members);
  for (const auto &[member,content] : signed_headers) {
    check(member.starts_with("usr/lib/gcc/") && member.find("/include/")!=member.npos,
          "Unexpected C++ declaration path");
    const auto path=Path("/")/member;
    auto pin=file_pin(path);
    check(pin["sha256"]==sha(content),"Installed GNU header crossed signed bytes");
    runtime[member]=pin;
  }
  runtime["stdlib_transport_base"]=file_pin(v5_root()/common_adapter);
  if (sequence)
    runtime["stdlib_array_adapter"]=file_pin(v5_root()/adapter);
  return runtime;
}

J donor_notice(const J &donor,const Path &work) {
  const auto archive=pinned_projection_input(donor["archive"],32*1024*1024);
  const auto sig=pinned_projection_input(donor["signature"]);
  const auto keys=pinned_projection_input(donor["keyring"]);
  const auto keyring=work/"llvm.gpg";
  run({"/usr/bin/gpg","--batch","--no-autostart","--homedir",work,"--output",keyring,"--dearmor",keys},
      {.seconds=15,.max_output_bytes=65536});
  signature(archive,sig,keyring,work,donor["signer"]);
  const auto &notice=donor["license_member"];
  const auto text=run({"/usr/bin/bsdtar","-xOf",archive,notice["member"].asString()},
                      {.seconds=10,.max_output_bytes=1024*1024});
  check(sha(text)==notice["sha256"].asString(),"Signed LLVM license changed");
  return object({{"member",notice["member"]},{"sha256",notice["sha256"]},{"text",text}});
}

J runtime_notices(const J &grant) {
  auto notices=object();
  for (const auto &source : grant["sources"])
    if (source["package"]=="libstdc++" || source["package"]=="libgcc")
      for (const auto &name : source["notice_members"]) {
        const auto member=name.asString();
        const auto content=packaged_evidence_members(source["archive"]["path"].asString(),{member}).at(member);
        check(!content.empty(),"Empty C++ runtime exception text");
        notices[source["package"].asString()]=object({{"member",name},{"sha256",sha(content)},{"text",content}});
      }
  return notices;
}

J validate_profiles(const Path &work,const J &candidates,const J &all_profiles,const std::set<std::string> &excluded) {
  std::string source,table;
  auto wire=object(), inputs=object();
  for (const auto &id : candidates.getMemberNames()) {
    const auto &candidate=candidates[id];
    const auto wrapper=candidate["wrapper"].asString();
    save(work/(wrapper+".hpp"),stdlib_candidate_header(candidate,true));
    source+="#include \""+wrapper+".hpp\"\n";
    table+="{\""+id+"\",brick_miner::check_"+wrapper+"},\n";
    wire[id]=array();
    inputs[id]=array();
    for (const auto &row : all_profiles[id]["cases"]) {
      if (excluded.contains(row["case_id"].asString()))
        continue;
      inputs[id].append(row);
      wire[id].append(request_for(row)["wire"]);
    }
  }
  source+=
    "#include <iostream>\nusing Probe=void(*)(const QJsonValue &);\n"
    "static const std::pair<const char *,Probe> probes[]={\n"+table+"};\n"
    "int main() {\n"
    "  QFile file(\"/case/profile-wires.json\");\n"
    "  if (!file.open(QIODevice::ReadOnly)) return 2;\n"
    "  const auto raw=file.read(8*1024*1024+1);\n"
    "  if (raw.size()>8*1024*1024 || !file.atEnd()) return 2;\n"
    "  const auto document=QJsonDocument::fromJson(raw);\n"
    "  if (!document.isObject()) return 2;\n"
    "  const auto all=document.object();\n"
    "  for (const auto &[id,probe]:probes) {\n"
    "    const auto cases=all.value(id).toArray();\n"
    "    for (int i=0;i<cases.size();++i) {\n"
    "      std::cout << id << '\t' << i << '\t';\n"
    "      try { probe(cases[i]); std::cout << \"ok\\n\"; }\n"
    "      catch (const std::invalid_argument &e) { std::cout << e.what() << '\\n'; }\n"
    "    }\n"
    "  }\n"
    "}\n";
  write(work/"input/profile-wires.json",wire);
  save(work/"validate.cpp",source);
  const auto executable=work/"validate";
  Strings command{compiler,"-std=c++17","-pedantic-errors","-O0","-fPIC",work/"validate.cpp","-o",executable};
  append(command,flags({"Qt6Core"}));
  run(command,{.seconds=90,.max_output_bytes=262144});
  std::istringstream results(run(sandbox(executable,work/"input"),{.seconds=20,.max_output_bytes=512*1024}));
  auto accepted=object(), refusals=object(), seen=object();
  for (const auto &id : candidates.getMemberNames()) {
    accepted[id]=array();
    refusals[id]=object();
  }
  for (std::string line;std::getline(results,line);) {
    std::istringstream row(line);
    std::string id,state;
    unsigned index=0;
    check(bool(row>>id>>index>>state) && candidates.isMember(id) && index==seen[id].asUInt() &&
          index<inputs[id].size(),"C++ validation returned a crossed input");
    seen[id]=index+1;
    if (state=="ok")
      accepted[id].append(inputs[id][index]);
    else
      refusals[id][state]=refusals[id][state].asUInt()+1;
  }
  for (const auto &id : candidates.getMemberNames())
    check(seen[id].asUInt()==inputs[id].size(),"C++ validation lost frozen input rows");
  return object({{"accepted",accepted},{"refusals",refusals}});
}

std::vector<int> sequence(const J &row,unsigned first,unsigned last) {
  const auto &begin=row["args"][first], &end=row["args"][last];
  const auto &buffer=row["buffers"][begin["buffer"].asUInt()]["initial"];
  std::vector<int> values;
  for (auto i=begin["offset"].asUInt();i<end["offset"].asUInt();++i)
    values.push_back(buffer[i].asInt());
  return values;
}

bool changed_cells(const J &row) {
  for (const auto &expected : row["expected"]) {
    if (expected["kind"]!="buffer_element") continue;
    const auto &before=row["buffers"][expected["buffer"].asUInt()]["initial"][expected["index"].asUInt()];
    if (before.isNumeric() && before.asInt()!=expected["expected"].asInt())
      return true;
  }
  return false;
}

std::string independent_witness(const J &candidate,const J &cases) {
  const auto &layout=candidate["profile"]["layout"];
  const auto guard=layout["guard"].asString(), result=layout["result"].asString();
  const auto symbol=leaf(candidate["declaration"]["symbol"].asString());
  if (guard=="heap_pop" || guard=="partition_pivot")
    return {};
  bool observed_true=false, observed_false=false, mixed=false, permuted=false;
  for (const auto &row : cases) {
    const auto &args=row["args"], &expected=row["expected"];
    if (guard=="substring") {
      const auto length=args[0u]["bytes_hex"].asString().size();
      for (const auto &item : expected)
        if (item["kind"]=="bytes") {
          const auto returned=item["expected"].asString();
          if (!returned.empty() && returned.size()<length && args[1u]["value"].asInt()>0)
            return "nonempty_interior_byte_slice";
        }
      continue;
    }
    if (guard=="last_search") {
      const auto bytes=QByteArray::fromHex(QByteArray::fromStdString(args[0u]["bytes_hex"].asString()));
      auto set=QByteArray::fromHex(QByteArray::fromStdString(args[1u]["bytes_hex"].asString()));
      if (args[1u]["kind"]=="char" || set.size()<2 || expected[0u]["expected"].asInt()<0)
        continue;
      if (args[1u]["kind"]=="c_string") {
        if (args.size()==4) {
          set.append('\0');
          set.truncate(args[3u]["value"].asInt());
        } else if (const auto zero=set.indexOf('\0'); zero>=0) {
          set.truncate(zero);
        }
      }
      if (set.size()<2) continue;
      const auto position=expected[0u]["expected"].asInt();
      if (position>=bytes.size()) continue;
      const bool accepted= symbol=="find_last_of" ? set.contains(bytes[position]) : !set.contains(bytes[position]);
      const auto first=std::find_if(bytes.begin(),bytes.end(),[&](char byte){
        return symbol=="find_last_of" ? set.contains(byte) : !set.contains(byte);
      });
      if (accepted && first<bytes.begin()+position && bytes[position]!=set.front())
        return "reverse_multi_octet_membership_discriminator";
      continue;
    }
    const auto values=sequence(row,0,guard=="sort_prefix" ? 2 : 1);
    if (result=="bool") {
      const auto truth=expected[0u]["expected"].asInt()!=0;
      observed_true|=truth;
      observed_false|=!truth;
      mixed|=std::any_of(values.begin(),values.end(),[](int n){return n%2==0;}) &&
             std::any_of(values.begin(),values.end(),[](int n){return n%2!=0;});
      if (symbol=="is_permutation" && truth && args[3u]["kind"]=="iterator")
        permuted|=values!=sequence(row,2,3);
      continue;
    }
    if (symbol=="find_end" && !values.empty()) {
      const auto needle=sequence(row,2,3);
      if (needle.empty() || needle.size()>values.size()) continue;
      const auto first=std::search(values.begin(),values.end(),needle.begin(),needle.end());
      const auto offset=expected[0u]["expected"].asInt()-args[0u]["offset"].asInt();
      if (first!=values.end() && offset>first-values.begin() && offset<int(values.size()))
        return "last_repeated_subsequence_differs_from_first";
      continue;
    }
    if (result=="offset" && guard=="read" && values.size()>2) {
      const auto offset=expected[0u]["expected"].asInt()-args[0u]["offset"].asInt();
      if (offset>0 && offset<int(values.size()))
        return "proper_nontrivial_prefix";
    }
    if (result=="pair" && values.size()>2 && expected.size()==2) {
      const auto offset=expected[0u]["expected"].asInt()-args[0u]["offset"].asInt();
      if (offset>0 && offset<int(values.size()))
        return "paired_mismatch_after_shared_prefix";
    }
    if ((guard=="fold" || guard=="pair_fold") && values.size()>2) {
      const auto seed=args.size()>(guard=="fold" ? 2 : 3) ? args[guard=="fold" ? 2u : 3u]["value"].asInt() : 0;
      const auto output=expected[0u]["expected"].asInt();
      if (output!=seed && output!=values.front())
        return "nonempty_arithmetic_result_differs_from_seed_and_first_element";
    }
    if (guard=="remove_copy" || guard=="replace_copy" || guard=="copy_sort_prefix") {
      const auto begin=args[2u]["offset"].asInt();
      for (const auto &item : expected) {
        if (item["kind"]!="buffer_element") continue;
        const auto i=item["index"].asInt()-begin;
        if (i>=0 && i<int(values.size()) && item["expected"].asInt()!=values[i])
          return "owned_destination_differs_from_a_plain_copy";
      }
    }
    if (values.size()>2 && changed_cells(row))
      return "observed_mutation_differs_from_initial_storage";
  }
  if (observed_true && observed_false && (symbol=="is_permutation" ? permuted : mixed))
    return symbol=="is_permutation" ? "both_truth_values_and_a_reordered_match" : "both_truth_values_and_a_mixed_predicate_range";
  return {};
}

J comparison_catalogs(const J &grant,std::set<std::string> &covered) {
  auto comparisons=grant["comparison_catalogs"], report=array();
  comparisons.append(grant["qualification_baseline"]);
  for (const auto &ref : comparisons) {
    const Path catalog=ref["path"].asString();
    check_corpus(catalog);
    const auto file=catalog/"bundle/providers/contracts.json";
    const auto manifest=load(catalog/"manifest.json");
    check(ref["sha256"]==digest(catalog/"manifest.json") &&
          manifest["files"]["bundle/providers/contracts.json"]==digest(file),"STL comparison catalog crossed its pin");
    const auto rows=load(file)["providers"];
    for (const auto &row : rows) {
      covered.insert(row["id"].asString());
      covered.insert(row["call"].asString());
    }
    report.append(object({{"catalog",ref},{"bindings",rows.size()}}));
  }
  return report;
}
} // namespace

J stdlib_dispatch_preflight(const J &authority,const Path &inventory,const std::string &inventory_pin) {
  const auto &grant=authority["spec"], &ref=grant["reference_manifest"], &limits=grant["limits"];
  check(ref==file_ref(inventory,inventory_pin) && ref==grant["source_inventory"] &&
        grant["compiler"]==file_pin(compiler),"STL input or compiler differs from grant");
  const auto document=load(pinned_projection_input(ref,16*1024*1024));
  const auto &counts=document["counts"], &declarations=document["candidate_ids"], &profiles=document["profiles"],
             &operations=document["operations"], &files=document["files"];
  const auto selection=load(pinned_projection_input(grant["allowed_groups"]));
  const auto handoff=load(pinned_projection_input(grant["reference_handoff"]));
  const auto recipe=pinned_projection_input(grant["reference_generator"],16*1024*1024);
  const auto source_inputs=pinned_projection_input(grant["reference_inputs"]);
  const auto partition=pinned_projection_input(grant["reference_partition"]);
  const auto &target=grant["sources"][0u], &donor=grant["test_evidence_only"];
  (void)pinned_projection_input(grant["reference_seal"]);
  check(document["schema"]=="unllm.stdlib-conformance-reference/1" && document["mode"]=="full" &&
        selection["reference"]==ref && handoff["manifest"]==ref && handoff["generator"]==grant["reference_generator"] &&
        grant["reference_generator"]==grant["independent_oracle"] && dump(load(partition))==dump(document["partition"]) &&
        counts["qualification_credit"]==0 && counts["target_executions"]==0 &&
        counts["distinct_groups"].asUInt()==operations.size() && counts["profiles"].asUInt()==profiles.size() &&
        counts["candidate_ids"].asUInt()==declarations.size() && counts["test_files"].asUInt()==files.size() &&
        handoff["independent_mismatches"]==0 && target["package"]=="gcc15","STL conformance reference crossed its scope");
  const auto inputs=load(source_inputs);
  check(dump(inputs)==dump(document["origins"]["input"]) && inputs["target_archive"]==target["archive"] &&
        inputs["target_signer"]==target["signer"] && inputs["target_signature"]==target["signature"] &&
        inputs["target_keyring"]==grant["source_keyring"] && inputs["compiler"]==grant["compiler"] &&
        inputs["reference_signer"]==donor["signer"] && inputs["reference_public_keys"]==donor["keyring"],
        "STL source declarations or independent assertions crossed signed identities");
  const auto pattern=runs/"v5-stdlib-preflight-XXXXXX";
  check_corpus(pattern);
  QTemporaryDir temporary(QString::fromStdString(pattern.string()));
  check(temporary.isValid(),"Cannot allocate STL preflight scratch");
  const Path work=temporary.path().toStdString();
  // A short mount name leaves room for the importer's GnuPG agent socket.
  const auto corpus=runs.parent_path().parent_path();
  const auto compiled_location=root.parent_path()/"brick-miner-v5-stdlib-conformance-reference/src/host/common.cpp";
  const Strings replay{"bwrap","--unshare-all","--die-with-parent","--new-session","--clearenv",
        "--setenv","PATH","/usr/bin","--setenv","HOME","/tmp","--setenv","LC_ALL","C",
        "--ro-bind","/usr","/usr","--ro-bind","/etc","/etc","--symlink","usr/lib","/lib",
        "--symlink","usr/lib","/lib64","--dev","/dev","--proc","/proc","--tmpfs","/tmp",
        "--ro-bind",corpus,corpus,"--ro-bind","/var/cache/pacman/pkg","/var/cache/pacman/pkg",
        "--ro-bind",compiled_location,compiled_location,
        "--bind",work,"/work","--chdir","/work",recipe,"verify",
        source_inputs,grant["reference_inputs"]["sha256"].asString(),partition,
        grant["reference_partition"]["sha256"].asString(),inventory,inventory_pin,"/work"};
  const auto regenerated=parse(run(replay,{.seconds=100,.max_output_bytes=131072}));
  check(regenerated["status"]=="verified" && regenerated["manifest_sha256"]==inventory_pin &&
        dump(regenerated["counts"])==dump(document["counts"]),"The signed STL importer did not reproduce its reference");
  const auto runtime=verified_toolchain(grant,work,declarations);
  const auto closure=sha(dump(runtime));
  const auto notices=runtime_notices(grant);
  auto LLVM_notice=donor_notice(donor,work);
  std::set<std::string> covered;
  const auto compared=comparison_catalogs(grant,covered);
  const auto groups=strings(selection["groups"]), disabled=strings(selection["excluded_case_ids"]);
  const std::set<std::string> allowed(groups.begin(),groups.end()), excluded(disabled.begin(),disabled.end());
  check(allowed.size()==groups.size() && excluded.size()==disabled.size() &&
        allowed.size()==limits["max_attempted_candidates"].asUInt() && allowed.size()==grant["acceptance"]["cohort_size"].asUInt(),
        "STL selection differs from approved cap");

  auto crosswalk=object(), policy=object(), shortlisted=object(), group_decisions=object();
  std::set<std::string> excluded_seen;
  unsigned case_rows=0;
  for (const auto &id : declarations.getMemberNames()) {
    const auto &decl=declarations[id];
    const auto header=decl["member"].asString();
    const auto identity=array({"unllm.stdlib-reference-candidate/1",target["archive"]["sha256"],decl["member"],
          decl["header_sha256"],decl["line"],decl["column"],decl["symbol"],decl["canonical_signature"]});
    check(decl["candidate_id"]==id && decl["archive_sha256"]==target["archive"]["sha256"] &&
          decl["compiler_sha256"]==grant["compiler"]["sha256"] && decl["compiler_dialect"]=="c++17" &&
          runtime[header]["sha256"]==decl["header_sha256"] && sha(dump(identity,false))==id,
          "STL signed declaration identity changed");
    crosswalk[id]=object({{"declaration_sha256",id},{"status","outside_approved_groups"},{"profile_states",object()}});
  }
  for (const auto &profile_id : profiles.getMemberNames()) {
    const auto &ref_profile=profiles[profile_id];
    const auto id=ref_profile["candidate_id"].asString(), group=ref_profile["operation"].asString();
    const auto &decl=declarations[id];
    const auto possible=strings(operations[group]["profiles"]);
    check(decl.isObject() && decl["symbol"]==ref_profile["symbol"] && ref_profile["dialect"]=="c++17" &&
          std::ranges::find(possible,profile_id)!=possible.end() &&
          std::regex_match(group,std::regex("std\\.(algorithm|byte_sequence)\\.[a-z][a-z0-9_]*")),
          "STL projection crossed its declaration");
    for (const auto &row : ref_profile["cases"]) {
      ++case_rows;
      const auto &proof=row["proof"], &original=files[proof["test_id"].asString()];
      check(proof["expected_origin"]=="signed_source_assertion" && original["member"]==proof["member"] &&
            original["sha256"]==proof["member_sha256"] && row["symbol"]==decl["symbol"] &&
            proof["split"]==original["split"],"STL assertion crossed its source member");
      const auto case_id=row["case_id"].asString();
      if (excluded.contains(case_id))
        excluded_seen.insert(case_id);
    }
    auto &state=policy[profile_id];
    state=object({{"group",group},{"passive_id",id},{"reference_rows",ref_profile["cases"].size()}});
    if (!allowed.contains(group)) {
      state["status"]=selection["excluded_groups"].isMember(group) ? "operator_excluded_group" : "outside_approved_groups";
      continue;
    }
    auto operation=group;
    std::replace(operation.begin(),operation.end(),'.','_');
    operation="native_"+operation;
    if (covered.contains(operation) || covered.contains(decl["symbol"].asString())) {
      state["status"]="current_catalog_overlap";
      continue;
    }
    const auto layout=wire_profile(ref_profile,decl);
    if (layout.isNull()) {
      state["status"]="unsupported_calling_shape";
      continue;
    }
    const auto measured=sha(dump(array({"unllm.stdlib-bulk-candidate/1",id,decl["canonical_signature"],closure,profile_id}),false));
    auto selected_decl=decl;
    selected_decl["passive_candidate_id"]=id;
    selected_decl["candidate_id"]=measured;
    auto candidate=object({{"family","gcc15"},{"runtime_id","libstdc++.so.6"},{"profile",object({{"id",stdlib_bulk_profile},{"from","application/json"},
                        {"method","stdlib"},{"meaning",group},{"layout",layout},{"scope",ref_profile["scope"]}})},
                {"source",target},{"operation",operation},{"wrapper","invoke_"+operation+"_"+profile_id.substr(0,12)},
                {"description","GNU C++17 "+leaf(decl["symbol"].asString())+" on bounded ordered arguments with checked "+layout["result"].asString()+" projection"},
                {"declaration",selected_decl},{"profile_id",profile_id},{"implementation_sha256",closure}});
    candidate["adapter_sha256"]=sha(stdlib_candidate_header(candidate));
    state["status"]="prepared_for_symbolic_validation";
    shortlisted[profile_id]=candidate;
  }
  check(case_rows==handoff["registered_cases"].asUInt() && excluded_seen==excluded && !shortlisted.empty(),
        "STL reference row census or approved case exclusions changed");
  const auto verified_inputs=validate_profiles(work,shortlisted,profiles,excluded);
  std::map<std::string,Strings> eligible;
  for (const auto &id : shortlisted.getMemberNames()) {
    const auto &safe=verified_inputs["accepted"][id];
    const auto &candidate=shortlisted[id];
    auto &state=policy[id];
    state["safe_rows"]=safe.size();
    state["refusal_reasons"]=verified_inputs["refusals"][id];
    const auto witness=independent_witness(candidate,safe);
    if (witness.empty()) {
      state["status"]=safe.empty() ? "no_fully_defined_representative" : "insufficient_discrimination";
      continue;
    }
    state["status"]="verified_profile_variant";
    state["discriminator"]=witness;
    eligible[state["group"].asString()].push_back(id);
  }
  for (const auto &group : operations.getMemberNames()) {
    const auto &policy_note=selection["excluded_groups"][group];
    group_decisions[group]=object({{"status",policy_note.isString() ? "operator_excluded_group" :
                allowed.contains(group) ? "no_safe_discriminating_profile" : "outside_approved_groups"}});
    if (policy_note.isString())
      group_decisions[group]["reason"]=policy_note;
  }
  auto jobs=object(), cohort=object();
  unsigned enrolled_cases=0;
  for (const auto &[group,variants] : eligible) {
    if (group=="std.algorithm.transform_reduce" && eligible.contains("std.algorithm.inner_product")) {
      group_decisions[group]=object({{"status","cohort_overlap"},{"duplicate_of","std.algorithm.inner_product"},
           {"reason","The defined bounded integral fold and paired reduction admit the same result projection."}});
      for (const auto &variant : variants) policy[variant]["status"]="cohort_overlap";
      continue;
    }
    const auto rank=[&](const auto &id) {
      const auto &scope=shortlisted[id]["profile"]["layout"];
      return std::make_tuple(scope["cell"]=="int",verified_inputs["accepted"][id].size(),
          -int(std::ranges::count(scope["shape"].asString(),'f')));
    };
    const auto &picked=*std::ranges::max_element(variants,{},rank);
    auto chosen=shortlisted[picked];
    const auto &safe=verified_inputs["accepted"][picked];
    const auto &decl=chosen["declaration"];
    const auto passive_id=decl["passive_candidate_id"].asString(), measured=decl["candidate_id"].asString();
    const auto job="family-bulk-"+measured.substr(0,24);
    auto &link=crosswalk[passive_id];
    check(!jobs.isMember(job) && link["status"]!="enrolled","Reusable C++ selection crossed a measured declaration");
    chosen["native_cases"]=safe;
    chosen["cases"]=packed_cases(safe);
    enrolled_cases+=safe.size();
    jobs[job]=chosen;
    link["family"]="stdlib";
    link["behavior"]=group;
    link["implementation_sha256"]=closure;
    link["measured_candidate_id"]=measured;
    link["status"]="enrolled";
    link["job"]=job;
    policy[picked]["status"]="enrolled";
    group_decisions[group]=object({{"status","enrolled"},{"profile",picked},{"job",job},{"rows",safe.size()}});
    cohort[group]=passive_id;
  }
  auto dispositions=object();
  for (const auto &profile_id : policy.getMemberNames()) {
    const auto &result=policy[profile_id];
    const auto state=result["status"].asString();
    auto &link=crosswalk[result["passive_id"].asString()];
    link["profile_states"][profile_id]=state;
    if (link["status"]=="outside_approved_groups" && state!="outside_approved_groups")
      link["status"]=state;
    dispositions[state]=dispositions[state].asUInt()+1;
  }
  check(!jobs.empty() && jobs.size()<=allowed.size(),"No safe or excess approved C++ cohort enrollments");
  const auto scope=object({{"native_type","stdlib"},{"reference_manifest",ref},{"reference_handoff",grant["reference_handoff"]},
      {"reference_partition",grant["reference_partition"]},{"selection",grant["allowed_groups"]},
      {"catalog_comparison",compared},{"crosswalk_sha256",sha(dump(crosswalk))},{"implementation_sha256",closure},
      {"verified_reference",regenerated},{"runtime_exception_notices",notices},{"donor_license",LLVM_notice},
      {"group_dispositions",group_decisions},{"profile_dispositions",policy},
      {"stable_preselection","Prefer signed integer width, then more safe independent rows, fewer callbacks, and lowest profile ID"}});
  return object({{"schema","unllm.bulk-qualification-preflight/1"},{"approval",authority["proposal"]},{"decision",authority["decision"]},
      {"discovery",ref},{"parent",grant["qualification_baseline"]},{"compiler",grant["compiler"]},{"limits",limits},
      {"adapter",file_pin(v5_root()/adapter)},{"probe",file_pin(v5_root()/transport)},{"runtime",runtime},
      {"native_scope",scope},{"discovery_counts",counts},{"candidates",jobs},{"passive_crosswalk",crosswalk},{"selected_groups",cohort},
      {"counts",object({{"passive_ids",declarations.size()},{"profiles",profiles.size()},{"behavior_groups",operations.size()},
                       {"source_cases",case_rows},{"approved_ceiling",allowed.size()},{"eligible",jobs.size()},
                       {"enrolled_cases",enrolled_cases},{"dispositions",dispositions}})},{"production_activation",false}});
}

namespace {
J verify_sequence_reference(const J &grant,const J &manifest,const std::string &origin,const Path &work) {
  const bool transfer=origin=="transfer";
  const auto &pin=grant[transfer ? "reference_manifest" : "legacy_manifest"];
  const auto &partition_pin=grant[transfer ? "reference_partition" : "legacy_partition"];
  const auto partition=pinned_projection_input(partition_pin);
  const auto inputs=pinned_projection_input(grant["reference_inputs"]);
  const auto &target=grant["sources"][0u], &donor=grant["test_evidence_only"];
  const auto source=load(inputs);
  check(manifest["schema"]=="unllm.stdlib-stateful-reference/1" && manifest["mode"]=="full" &&
        manifest["counts"]["target_executions"]==0 && manifest["counts"]["qualification_credit"]==0 &&
        dump(load(partition))==dump(manifest["partition"]) && dump(source)==dump(manifest["origins"]["input"]) &&
        target["package"]=="gcc15" && source["target_archive"]==target["archive"] &&
        source["target_keyring"]==grant["source_keyring"] && source["target_signer"]==target["signer"] &&
        source["target_signature"]==target["signature"] && source["compiler"]==grant["compiler"] &&
        source["reference_signer"]==donor["signer"] && source["reference_public_keys"]==donor["keyring"],
        "Sequence reference source or partition crossed the grant");
  const auto oracle=pinned_projection_input(grant["reference_generator"],16*1024*1024);
  check(grant["reference_generator"]==grant["independent_oracle"],"Sequence oracle differs from the grant");
  const auto corpus=runs.parent_path().parent_path();
  const auto compiled_location=root.parent_path()/"brick-miner-v5-stdlib-stateful-reference/src/host/common.cpp";
  const auto scratch=work/origin;
  fs::create_directory(scratch);
  const Strings replay{"bwrap","--unshare-all","--die-with-parent","--new-session","--clearenv",
      "--setenv","PATH","/usr/bin","--setenv","HOME","/tmp","--setenv","LC_ALL","C",
      "--ro-bind","/usr","/usr","--ro-bind","/etc","/etc","--symlink","usr/lib","/lib",
      "--symlink","usr/lib","/lib64","--dev","/dev","--proc","/proc","--tmpfs","/tmp",
      "--ro-bind",corpus,corpus,"--ro-bind","/var/cache/pacman/pkg","/var/cache/pacman/pkg",
      "--ro-bind",compiled_location,compiled_location,
      "--bind",scratch,"/work","--chdir","/work",oracle,transfer ? "verify-transfer" : "verify",
      inputs,grant["reference_inputs"]["sha256"].asString(),partition,partition_pin["sha256"].asString(),
      pin["path"].asString(),pin["sha256"].asString(),"/work"};
  const auto result=parse(run(replay,{.seconds=130,.max_output_bytes=131072}));
  check(result["status"]=="verified" && result["manifest_sha256"]==pin["sha256"] &&
        dump(result["counts"])==dump(manifest["counts"]),"Sequence importer did not reproduce the signed reference");
  return result;
}

bool full_sequence_observation(const J &row,bool returns_position) {
  std::set<unsigned> cells;
  bool length=false, offset=!returns_position;
  const auto size=row["footprint"]["result_extent"].asUInt();
  for (const auto &out : row["expected"]) {
    if (out["kind"]=="buffer_element") cells.insert(out["index"].asUInt());
    if (out["kind"]=="container_size" && out["expected"].asUInt()==size) length=true;
    if (out["kind"]=="iterator_offset" && out["expected"]==row["args"][1u]["offset"]) offset=true;
  }
  return cells.size()==size && length && offset;
}

void check_includes_reference(const J &row) {
  const auto &footprint=row["footprint"], &args=row["args"];
  auto expected=array();
  for (unsigned i : {0u,2u}) {
    check(args[i]["buffer"]==args[i+1]["buffer"],"Signed includes crosses iterator owners");
    expected.append(object({{"access","read"},{"buffer",args[i]["buffer"]},
        {"begin",args[i]["offset"]},{"end",args[i+1]["offset"]}}));
  }
  check(footprint["rule"]=="cxx17.algorithm.sorted_two_ranges" &&
        footprint["range_index_space"]=="initial_logical_slots" && footprint["new_elements"].empty() &&
        footprint["result_extent"].isNull() && footprint["refusal"]=="" &&
        dump(footprint["ranges"])==dump(expected) && row["expected"].size()==1 &&
        row["expected"][0u]["kind"]=="bool","Signed includes footprint crossed its two ranges");
}

std::string sequence_witness(const J &layout,const J &cases) {
  const auto name=layout["name"].asString();
  if (name=="includes") {
    std::map<std::pair<int,int>,std::set<int>> truth;
    for (const auto &row : cases) {
      const auto &args=row["args"];
      const auto n=args[1u]["offset"].asInt()-args[0u]["offset"].asInt();
      const auto m=args[3u]["offset"].asInt()-args[2u]["offset"].asInt();
      if (n>0 && m>0)
        truth[{n,m}].insert(row["expected"][0u]["expected"].asInt());
    }
    for (const auto &[lengths,values] : truth)
      if (values==std::set<int>{0,1}) return "Nonempty true and false results with matched input extents";
    return {};
  }
  std::set<unsigned> erase_sizes;
  bool interior=false, left=false, right=false, growth_with_fill=false, shrink_with_survivor=false;
  for (const auto &row : cases) {
    if (!full_sequence_observation(row,name!="resize")) continue;
    const auto &args=row["args"], &initial=row["buffers"][0u]["initial"];
    const auto size=initial.size();
    if (name=="erase") {
      const auto first=args[1u]["offset"].asUInt(), last=args[2u]["offset"].asUInt();
      if (last>first && last-first<size) {
        erase_sizes.insert(last-first);
        interior|=first>0;
        left|=first==0;
      }
    } else if (name=="insert" && size>=2) {
      const auto offset=args[1u]["offset"].asUInt();
      const auto value=args[2u]["value"].asInt();
      if (!std::ranges::any_of(initial,[&](const auto &cell) { return cell.asInt()==value; })) {
        interior|=offset>0 && offset<size;
        left|=offset==0;
        right|=offset==size;
      }
    } else if (name=="resize") {
      const auto target=args[1u]["value"].asUInt();
      growth_with_fill|=size>0 && target>size && args[2u]["value"].asInt()!=0;
      shrink_with_survivor|=target>0 && target<size;
    }
  }
  if (name=="erase" && left && interior && erase_sizes.size()>1)
    return "More than one range length and offset leaves fully observed survivors and return offset";
  if (name=="insert" && left && right && interior)
    return "Distinct inserted cell at both ends and an interior offset with full content and returned position";
  if (name=="resize" && growth_with_fill && shrink_with_survivor)
    return "Observed shrink with survivors and growth from nonempty state using a nonzero explicit fill";
  return {};
}
} // namespace

J stdlib_sequence_preflight(const J &authority,const Path &inventory,const std::string &inventory_pin) {
  const auto &grant=authority["spec"], &limits=grant["limits"], &target=grant["sources"][0u];
  const auto &transfer_pin=grant["reference_manifest"], &legacy_pin=grant["legacy_manifest"];
  const auto input=file_ref(inventory,inventory_pin);
  check(input==grant["source_inventory"] && input==grant["allowed_groups"] && grant["compiler"]==file_pin(compiler),
        "Sequence inventory or compiler differs from grant");
  const auto selection=load(pinned_projection_input(input));
  const auto &groups=selection["groups"];
  const auto handoff=load(pinned_projection_input(grant["reference_handoff"]));
  (void)pinned_projection_input(grant["reference_seal"]);
  check(selection["schema"]=="unllm.evaluator.stdlib-stateful-inventory/1" && groups.isObject() &&
        groups.size()==limits["max_attempted_candidates"].asUInt() &&
        groups.size()==grant["acceptance"]["cohort_size"].asUInt() &&
        selection["source_manifests"]==object({{"transfer",transfer_pin},{"legacy",legacy_pin}}) &&
        handoff["generator"]==grant["reference_generator"] && handoff["independent_mismatches"]==0 &&
        handoff["transfer"]==transfer_pin && handoff["legacy"]==legacy_pin,"Crossed sequence cohort evidence");
  const std::map<std::string,J> documents{
      {"transfer",load(pinned_projection_input(transfer_pin,16*1024*1024))},
      {"legacy",load(pinned_projection_input(legacy_pin,16*1024*1024))}};
  const auto pattern=runs/"v5-sequence-preflight-XXXXXX";
  check_corpus(pattern);
  QTemporaryDir temporary(QString::fromStdString(pattern.string()));
  check(temporary.isValid(),"Cannot allocate sequence preflight scratch");
  const Path work=temporary.path().toStdString();
  auto verified=object();
  for (const auto &[origin,document] : documents)
    verified[origin]=verify_sequence_reference(grant,document,origin,work);

  auto declarations=object(), profiles=object(), group_decisions=object(), crosswalk=object(), policy=object();
  unsigned rows=0;
  for (const auto &group : groups.getMemberNames()) {
    const auto &entry=groups[group];
    const auto &document=documents.at(entry["origin"].asString());
    const auto &profiles_in=document["profiles"], &decls=document["candidate_ids"];
    auto authorized=strings(entry["profiles"]);
    auto asserted=strings(document["operations"][group]["profiles"]);
    std::ranges::sort(authorized);
    std::ranges::sort(asserted);
    check(authorized==asserted,
          "Approved sequence group missed reference variants");
    std::set<std::string> seen;
    unsigned found=0;
    for (const auto &key : entry["profiles"]) {
      const auto id=key.asString();
      check(profiles_in.isMember(id) && !profiles.isMember(id),"Duplicate or missing approved sequence profile");
      const auto &profile=profiles_in[id];
      const auto passive=profile["candidate_id"].asString();
      const auto &decl=decls[passive];
      check(decl["symbol"]==profile["symbol"] && profile["operation"]==group && profile["dialect"]=="c++17" &&
            !profile["cases"].empty(),"Crossed sequence profile");
      for (const auto &row : profile["cases"]) {
        const auto &proof=row["proof"], &source=document["files"][proof["test_id"].asString()];
        check(source["member"]==proof["member"] && source["sha256"]==proof["member_sha256"] &&
              source["split"]==proof["split"] && row["symbol"]==decl["symbol"] &&
              proof["expected_origin"]=="signed_source_assertion","Crossed sequence assertion");
        ++found;
      }
      check(!declarations.isMember(passive) || dump(declarations[passive])==dump(decl),
            "An approved sequence declaration has conflicting evidence");
      declarations[passive]=decl;
      profiles[id]=profile;
      seen.insert(passive);
    }
    const auto ids=strings(entry["candidate_ids"]);
    check(std::set<std::string>(ids.begin(),ids.end())==seen && found==entry["available_rows"].asUInt(),
          "Sequence candidate or row census changed");
    group_decisions[group]=object({{"status","no_safe_discriminating_profile"},{"reference_rows",found}});
    rows+=found;
  }
  check(declarations.size()==selection["distinct_declaration_ids"].asUInt(),"Sequence declaration count changed");

  const auto runtime=verified_toolchain(grant,work,declarations,true);
  const auto closure=sha(dump(runtime));
  for (const auto &passive : declarations.getMemberNames()) {
    const auto &decl=declarations[passive];
    const auto identity=array({"unllm.stdlib-reference-candidate/1",target["archive"]["sha256"],decl["member"],
        decl["header_sha256"],decl["line"],decl["column"],decl["symbol"],decl["canonical_signature"]});
    check(decl["candidate_id"]==passive && decl["archive_sha256"]==target["archive"]["sha256"] &&
          decl["compiler_sha256"]==grant["compiler"]["sha256"] && decl["compiler_dialect"]=="c++17" &&
          runtime[decl["member"].asString()]["sha256"]==decl["header_sha256"] &&
          sha(dump(identity,false))==passive,"Sequence target declaration crossed verified GNU headers");
    crosswalk[passive]=object({{"declaration_sha256",passive},{"status","no_supported_profile"},{"profile_states",object()}});
  }
  const auto notices=runtime_notices(grant);
  const auto donor=donor_notice(grant["test_evidence_only"],work);
  std::set<std::string> covered;
  const auto compared=comparison_catalogs(grant,covered);
  auto shortlisted=object();
  for (const auto &id : profiles.getMemberNames()) {
    const auto &profile=profiles[id];
    const auto passive=profile["candidate_id"].asString(), group=profile["operation"].asString();
    const auto &decl=declarations[passive];
    auto &state=policy[id];
    state=object({{"group",group},{"passive_id",passive},{"reference_rows",profile["cases"].size()}});
    auto operation=group;
    std::replace(operation.begin(),operation.end(),'.','_');
    operation="native_"+operation;
    if (covered.contains(operation) || covered.contains(decl["symbol"].asString())) {
      state["status"]="current_catalog_overlap";
      group_decisions[group]["status"]="current_catalog_overlap";
      continue;
    }
    const auto layout=sequence_layout(profile,decl);
    if (layout.isNull()) {
      state["status"]="outside_supported_owned_call_shape";
      continue;
    }
    const bool includes=layout["name"]=="includes";
    if (includes)
      for (const auto &row : profile["cases"]) check_includes_reference(row);
    const auto measured=sha(dump(array({"unllm.stdlib-bulk-candidate/1",passive,decl["canonical_signature"],closure,id}),false));
    auto selected_decl=decl;
    selected_decl["candidate_id"]=measured;
    selected_decl["passive_candidate_id"]=passive;
    const auto scope=includes ?
        "Two fully initialized sorted integer ranges with the exact selected C++ comparator and multiset containment." :
        "One fresh owned default-allocator integer receiver per request, at most 256 fully initialized cells. "
        "Up to 16 ordered calls advance a request-local generation. Iterator tokens bind the receiver, current generation and logical offset. "
        "Output projects actual size, specified cells and any returned iterator offset.";
    auto candidate=object({{"family","gcc15"},{"runtime_id","libstdc++.so.6"},
        {"profile",object({{"id",stdlib_bulk_profile},{"from","application/json"},{"method","stdlib_sequence"},
            {"meaning",group},{"layout",layout},{"scope",scope}})},
        {"source",target},{"operation",operation},{"wrapper","invoke_"+operation+"_"+id.substr(0,12)},
        {"description","GNU C++17 "+decl["symbol"].asString()+" under an exact bounded "+(includes ? "sorted range" : "owned receiver")+" contract"},
        {"declaration",selected_decl},{"profile_id",id},{"implementation_sha256",closure}});
    candidate["adapter_sha256"]=sha(stdlib_candidate_header(candidate));
    state["status"]="prepared_for_symbolic_validation";
    shortlisted[id]=candidate;
  }
  check(!shortlisted.empty(),"No approved supported sequence or includes profile");
  const auto validation=validate_profiles(work,shortlisted,profiles,{});
  auto selected=object();
  for (const auto &id : shortlisted.getMemberNames()) {
    const auto &safe=validation["accepted"][id], &layout=shortlisted[id]["profile"]["layout"];
    auto &state=policy[id];
    state["safe_rows"]=safe.size();
    state["refusal_reasons"]=validation["refusals"][id];
    const auto witness=sequence_witness(layout,safe);
    if (witness.empty()) {
      state["status"]="insufficient_discrimination";
      continue;
    }
    state["discriminator"]=witness;
    state["status"]="verified_profile_variant";
    const auto group=state["group"].asString();
    const auto prefer=[&](const std::string &key) {
      return std::make_pair(validation["accepted"][key].size(),
                            shortlisted[key]["profile"]["layout"]["greater"]!=true);
    };
    if (!selected.isMember(group) || prefer(id)>prefer(selected[group].asString())) selected[group]=id;
  }

  // Presets differ in surface spelling, but the approved plain integer observations
  // expose the same ordered logical state as these more general call domains.
  const std::map<std::string,std::pair<std::string,std::string>> presets{
      {"clear",{"resize","Resize to zero."}},
      {"pop_back",{"erase","Erase the last one-element interval of a nonempty receiver."}},
      {"pop_front",{"erase","Erase the first one-element interval of a nonempty receiver."}},
      {"push_back",{"insert","Insert at the current end offset."}},
      {"push_front",{"insert","Insert at offset zero."}}};
  for (const auto &[name,preset] : presets) {
    const auto group="std.sequence."+name, generic="std.sequence."+preset.first;
    if (!groups.isMember(group) || !selected.isMember(generic)) continue;
    group_decisions[group]["status"]="bounded_logical_preset";
    group_decisions[group]["duplicate_of"]=generic;
    group_decisions[group]["reason"]=preset.second+" Equivalence applies to logical integer contents and size.";
    for (const auto &key : groups[group]["profiles"]) policy[key.asString()]["status"]="bounded_logical_preset";
  }

  auto jobs=object(), cohort=object(), dispositions=object();
  unsigned enrolled=0;
  for (const auto &group : selected.getMemberNames()) {
    const auto id=selected[group].asString();
    auto candidate=shortlisted[id];
    const auto &decl=candidate["declaration"];
    const auto passive=decl["passive_candidate_id"].asString(), measured=decl["candidate_id"].asString();
    const auto job="family-bulk-"+measured.substr(0,24);
    check(!jobs.isMember(job) && crosswalk[passive]["status"]!="enrolled","Duplicate sequence selection");
    const auto &safe=validation["accepted"][id];
    candidate["native_cases"]=safe;
    candidate["cases"]=packed_cases(safe);
    jobs[job]=candidate;
    crosswalk[passive]=object({{"declaration_sha256",passive},{"status","enrolled"},{"profile_states",object()},
        {"family","stdlib_sequence"},{"behavior",group},{"implementation_sha256",closure},{"measured_candidate_id",measured},{"job",job}});
    policy[id]["status"]="enrolled";
    cohort[group]=passive;
    group_decisions[group]["status"]="enrolled";
    group_decisions[group]["profile"]=id;
    group_decisions[group]["job"]=job;
    group_decisions[group]["rows"]=safe.size();
    enrolled+=safe.size();
  }
  for (const auto &id : policy.getMemberNames()) {
    const auto &row=policy[id];
    const auto status=row["status"].asString();
    auto &link=crosswalk[row["passive_id"].asString()];
    link["profile_states"][id]=status;
    if (link["status"]=="no_supported_profile") link["status"]=status;
    dispositions[status]=dispositions[status].asUInt()+1;
  }
  check(!jobs.empty() && jobs.size()<=groups.size(),"No safe or excess sequence cohort enrollments");
  const auto scope=object({{"native_type","stdlib_sequence"},{"reference_manifest",transfer_pin},
      {"legacy_reference",legacy_pin},{"reference_handoff",grant["reference_handoff"]},{"inventory",input},
      {"catalog_comparison",compared},{"crosswalk_sha256",sha(dump(crosswalk))},{"implementation_sha256",closure},
      {"verified_reference",verified},{"runtime_exception_notices",notices},{"donor_license",donor},
      {"group_dispositions",group_decisions},{"profile_dispositions",policy},
      {"stable_preselection","Require complete discriminating logical state; prefer more safe rows, default comparator, then lowest profile ID."}});
  const auto counts=object({{"passive_ids",declarations.size()},{"profiles",profiles.size()},
      {"behavior_groups",groups.size()},{"source_cases",rows},{"approved_ceiling",groups.size()},
      {"eligible",jobs.size()},{"enrolled_cases",enrolled},{"dispositions",dispositions}});
  return object({{"schema","unllm.bulk-qualification-preflight/1"},{"approval",authority["proposal"]},
      {"decision",authority["decision"]},{"discovery",input},{"parent",grant["qualification_baseline"]},
      {"compiler",grant["compiler"]},{"limits",limits},{"adapter",file_pin(v5_root()/sequence_adapter)},
      {"probe",file_pin(v5_root()/transport)},{"runtime",runtime},{"native_scope",scope},
      {"discovery_counts",counts},{"candidates",jobs},{"passive_crosswalk",crosswalk},{"selected_groups",cohort},
      {"counts",counts},{"production_activation",false}});
}
} // namespace v5
