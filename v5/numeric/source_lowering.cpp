#include "common.hpp"
#include <algorithm>
#include <iostream>
#include <regex>
#include <sstream>

namespace {
using namespace miner;

// The only emitted tokens originate from this allowlist and numeric slot
// allocations. Source identifiers, locations, prose and expected results
// are never copied into executable expressions.
class Lower {
  const J &proof;
  std::map<std::string,unsigned> functions,locals;
  unsigned serial=0,nodes=0;
  std::set<unsigned> visited,visiting;
  std::map<unsigned,std::set<unsigned>> edges;
  unsigned current=0;
  static void shape(const J &v,unsigned n) { check(v.isArray() && v.size()==n,"unsupported formula shape"); }
  unsigned slot(const J &name) {
    check(name.isString() && name.asString().size()<=128 && !name.asString().empty(),"invalid local slot");
    return locals.emplace(name.asString(),locals.size()).first->second;
  }
  std::string unique(const char *prefix) { return std::string(prefix)+std::to_string(serial++); }
  std::string literal(const J &v,unsigned depth=0) {
    check(depth<=8,"literal depth");
    if(v.isNull()) return "V{}";
    if(v.isBool()) return v.asBool()?"V(true)":"V(false)";
    if((v.type()==Json::intValue || v.type()==Json::uintValue) && v.isInt64()) {
      const auto x=v.asInt64();
      check(x>=-9007199254740991LL && x<=9007199254740991LL,"literal bound");
      return "number("+std::to_string(x)+"LL)";
    }
    check(v.isObject() && v.size()==1,"unsupported constant");
    const auto k=v.getMemberNames().front();
    check((k=="tuple" || k=="list") && v[k].isArray() && v[k].size()<=64,"unsupported constant collection");
    Strings parts; for(const auto &x:v[k]) parts.push_back(literal(x,depth+1));
    return "tagged(\""+k+"\",arr({"+join(parts,",")+"}))";
  }
  std::string bind(const J &pattern,const std::string &value,const std::string &frame,unsigned depth=0) {
    check(depth<=8,"unpacking depth");
    if(pattern.isString()) return "assign("+frame+","+std::to_string(slot(pattern))+","+value+");\n";
    check(pattern.isArray() && !pattern.empty() && pattern.size()<=8,"unsupported binding pattern");
    const auto temp=unique("tmp");
    std::string out="{const V "+temp+"="+value+"; require(sequence("+temp+").size()=="+std::to_string(pattern.size())+");\n";
    for(unsigned i=0;i<pattern.size();++i) out+=bind(pattern[i],"sequence("+temp+")["+std::to_string(i)+"u]",frame,depth+1);
    return out+"}\n";
  }
  std::string args(const J &list,const std::string &frame,unsigned depth) {
    check(list.isArray() && list.size()<=16,"unsupported expression argument list");
    Strings a; for(const auto &v:list) a.push_back(expr(v,frame,depth+1));
    return "arr({"+join(a,",")+"})";
  }
  std::string project(const J &body,const J &clauses,unsigned i,const std::string &f,const std::string &out,unsigned depth) {
    check(depth<=32 && clauses.isArray() && clauses.size()<=8,"comprehension bound");
    if(i==clauses.size()) return "b.tick(); push("+out+","+expr(body,f,depth+1)+");\n";
    const auto &c=clauses[i];
    check(c.isArray() && !c.empty() && c[0u].isString(),"unsupported comprehension clause");
    if(c[0u]=="if") {
      shape(c,2);
      return "b.tick(); if(truth("+expr(c[1u],f,depth+1)+")){\n"+project(body,clauses,i+1,f,out,depth+1)+"}\n";
    }
    check(c[0u]=="for","unsupported comprehension clause"); shape(c,3);
    const auto item=unique("item"),nested=unique("frame");
    return "b.tick(); for(const auto &"+item+":iterable("+expr(c[2u],f,depth+1)+")){\nFrame "+nested+"="+f+";\n"+
      bind(c[1u],item,nested)+project(body,clauses,i+1,nested,out,depth+1)+"}\n";
  }
  std::string expr(const J &v,const std::string &f,unsigned depth=0) {
    check(++nodes<=3000 && depth<=32 && v.isArray() && !v.empty() && v[0u].isString(),"formula expression bound");
    const auto k=v[0u].asString();
    std::string result;
    if(k=="constant") {shape(v,2);result=literal(v[1u]);}
    else if(k=="local") {shape(v,2);result="local("+f+","+std::to_string(slot(v[1u]))+")";}
    else if(k=="unary") {
      shape(v,3);check(v[1u]=="not","unsupported unary operator");result="V(!truth("+expr(v[2u],f,depth+1)+"))";
    } else if(k=="binary") {
      shape(v,4);const auto op=v[1u].asString();
      const auto a=expr(v[2u],f,depth+1),c=expr(v[3u],f,depth+1);
      if(op=="and" || op=="or") {
        const auto temp=unique("lhs");
        result="([&]()->V{const V "+temp+"="+a+";return truth("+temp+")?"+
          (op=="and"?c:temp)+":"+(op=="and"?temp:c)+";}())";
      } else {
        static const std::map<std::string,std::string> operators{{"+","add"},{"-","sub"},{"*","mul"},{"//","quotient"},{"%","modulo"},{"==","equal"},{"<=","le"},{"in","member"}};
        check(operators.contains(op),"unsupported binary operator");
        result=operators.at(op)+"("+a+","+c+")";
      }
    } else if(k=="call" || k=="intrinsic") {
      shape(v,3);const auto name=v[1u].asString();
      if(k=="call") {
        check(functions.contains(name),"unresolved helper");
        const auto target=functions.at(name);edges[current].insert(target);
        result="fn"+std::to_string(target)+"(b,"+args(v[2u],f,depth+1)+")";
      } else {
        static const std::map<std::string,std::string> intrinsics{{"list","as_list"},{"tuple","as_tuple"},{"reversed","reverse"},{"zip","zip"},{"range","range"},{"len","length"},{"sum","sum"},{"all","all"},{"max","maximum"},{"min","minimum"}};
        check(intrinsics.contains(name),"unsupported intrinsic");
        result=intrinsics.at(name)+"("+args(v[2u],f,depth+1)+")";
      }
    } else if(k=="index") {
      shape(v,3);result="at("+expr(v[1u],f,depth+1)+","+expr(v[2u],f,depth+1)+")";
    } else if(k=="slice") {
      shape(v,3);shape(v[2u],3);
      result="slice("+expr(v[1u],f,depth+1);
      for(const auto &x:v[2u]) result+=","+(x.isNull()?std::string("std::nullopt"):"std::optional<V>{"+expr(x,f,depth+1)+"}");
      result+=")";
    } else if(k=="list" || k=="tuple") {
      shape(v,2);result="tagged(\""+k+"\","+args(v[1u],f,depth+1)+")";
    } else if(k=="collect" || k=="scan") {
      shape(v,3);
      const auto out=unique("collected"),nested=unique("frame");
      result="([&]()->V{Frame "+nested+"="+f+";V "+out+"=arr();\n"+
        project(v[1u],v[2u],0,nested,out,depth+1)+"return tagged(\""+(k=="collect"?"list":"scan")+"\","+out+");}())";
    } else throw std::runtime_error("unsupported expression node: "+k);
    return "(b.tick(),"+result+")";
  }
  std::string block(const J &body,const std::string &f,unsigned loops=0,unsigned depth=0) {
    check(depth<=32 && body.isArray() && body.size()<=128,"statement bound");
    std::string out;
    for(const auto &s:body) {
      check(++nodes<=3000 && s.isArray() && !s.empty() && s[0u].isString(),"statement shape");
      const auto k=s[0u].asString();
      out+="b.tick();\n";
      if(k=="return") {shape(s,2);out+="return "+expr(s[1u],f,depth+1)+";\n";}
      else if(k=="set") {shape(s,3);out+=bind(s[1u],expr(s[2u],f,depth+1),f);}
      else if(k=="update") {
        shape(s,4);check(s[2u]=="+" && s[1u].isString(),"unsupported update");
        const auto id=std::to_string(slot(s[1u]));
        out+="assign("+f+","+id+",add(local("+f+","+id+"),"+expr(s[3u],f,depth+1)+"));\n";
      } else if(k=="branch") {
        shape(s,3);check(s[1u].isArray() && !s[1u].empty(),"invalid branch");
        bool first=true;
        for(const auto &arm:s[1u]) {
          shape(arm,2);out+=std::string(first?"if":"else if")+"(truth("+expr(arm[0u],f,depth+1)+")){\n"+block(arm[1u],f,loops,depth+1)+"}\n";
          first=false;
        }
        out+="else{\n"+block(s[2u],f,loops,depth+1)+"}\n";
      } else if(k=="for") {
        shape(s,4);const auto item=unique("item");
        out+="for(const auto &"+item+":iterable("+expr(s[2u],f,depth+1)+")){\nb.tick();\n"+
          bind(s[1u],item,f)+block(s[3u],f,loops+1,depth+1)+"}\n";
      } else if(k=="end_scan") {shape(s,1);check(loops>0,"break outside loop");out+="break;\n";}
      else throw std::runtime_error("unsupported statement node: "+k);
    }
    return out;
  }
  void acyclic(unsigned id) {
    if(visited.contains(id)) return;
    check(visiting.insert(id).second,"recursive helper held");
    for(auto next:edges[id]) acyclic(next);
    visiting.erase(id);visited.insert(id);
  }
public:
  explicit Lower(const J &p):proof(p) {}
  std::string emit() {
    check(proof["schema"]=="unllm.numeric-closed-formula/1" && proof["functions"].isObject() &&
      !proof["functions"].empty() && proof["functions"].size()<=32,"unsupported formula envelope");
    const auto &defs=proof["functions"];
    for(const auto &name:defs.getMemberNames()) functions.emplace(name,functions.size());
    check(functions.contains(proof["entry"].asString()),"missing formula entry");
    std::string code="#include \"closed_formula_native.hpp\"\nusing namespace numeric_native;\nnamespace {\n";
    for(const auto &[name,id]:functions) code+="V fn"+std::to_string(id)+"(Budget&,const V&);\n";
    for(const auto &[name,id]:functions) {
      current=id;locals.clear();
      const auto &def=defs[name],&p=def["parameters"],&d=def["defaults"];
      check(p.isArray() && p.size()<=8 && d.isArray() && d.size()<=p.size(),"unsupported signature");
      const auto required=p.size()-d.size();
      code+="V fn"+std::to_string(id)+"(Budget& b,const V& args){\nb.tick();require(args.isArray() && args.size()>="+std::to_string(required)+" && args.size()<="+std::to_string(p.size())+");\nFrame frame;\n";
      for(unsigned i=0;i<p.size();++i) {
        check(!locals.contains(p[i].asString()),"duplicate parameter");
        const auto value="args["+std::to_string(i)+"u]";
        code+=bind(p[i],i<required?value:"(args.size()>"+std::to_string(i)+"?"+value+":"+literal(d[i-required])+")","frame");
      }
      code+=block(def["body"],"frame")+"return V{};\n}\n";
    }
    for(const auto &[name,id]:functions) acyclic(id);
    code+="}\nint main(int argc,char** argv){return file_main(argc,argv,fn"+std::to_string(functions.at(proof["entry"].asString()))+");}\n";
    check(code.size()<=256*1024,"generated source bound");return code;
  }
};

std::string pinned_bytes(const J &pin,std::uintmax_t limit) {
  const Path path=pin["path"].asString();
  check(path.is_absolute() && fs::is_regular_file(path) && !fs::is_symlink(path) && fs::file_size(path)<=limit,"missing pinned file");
  const auto data=bytes(path);check(sha(data)==pin["sha256"].asString(),"changed pinned file: "+path.string());return data;
}
RunOptions limits(int ms,bool probe=false) {
  RunOptions opts;opts.wall_ms=ms;opts.max_output_bytes=128*1024;opts.own_process_group=true;opts.probe_limits=probe;return opts;
}
J pinned_file(const Path &p) {return object({{"path",p.string()},{"sha256",sha(bytes(p))}});}
J invocation(const Path &program,const Path &dir,const std::string &input,const J *expected,bool existing) {
  check(fs::create_directory(dir) && fs::create_directory(dir/"published"),"fresh case required");
  save(dir/"input.json",input);
  const auto destination=dir/"published"/"result.json";
  constexpr auto sentinel="existing destination must survive\n";
  if(existing) save(destination,sentinel);
  auto cmd=sandbox(program);
  cmd.insert(cmd.end()-1,{"--ro-bind",(dir/"input.json").string(),"/input","--bind",(dir/"published").string(),"/out","--chdir","/out"});
  append(cmd,{"/input","/out/result.json"});
  const auto r=execute(cmd,limits(10000,true));
  save(dir/"stdout",r.out);save(dir/"stderr",r.err);
  auto result=object({{"status","failed"},{"exit_code",r.status},{"expected_refusal",expected==nullptr},{"existing_destination",existing},{"stderr",r.err.substr(0,2048)}});
  try {
    check(!r.timed_out && !r.output_exhausted && bytes(dir/"input.json")==input,"execution resource or input failure");
    if(expected) {
      check(r.status==0 && fs::is_regular_file(fs::symlink_status(destination)) && fs::file_size(destination)<=1024*1024,"no result");
      check(dump(load(destination),false)==dump(*expected,false),"native output mismatch");
      result["checked_rows"]=(*expected)["rows"].size();result["output"]=pinned_file(destination);
    } else {
      check(r.status==2 && r.err=="numeric development refusal\n","not an explicit native refusal");
      check(existing?(fs::is_regular_file(fs::symlink_status(destination)) && bytes(destination)==sentinel):!fs::exists(fs::symlink_status(destination)),"destination changed");
      result["destination_preserved"]=true;
    }
    result["status"]="passed";
  } catch(const std::exception &e) {result["diagnostic"]=e.what();}
  return result;
}

} // namespace
int main(int argc,char **argv) {
  using namespace miner;
  try {
    check(argc==6 && std::string(argv[1])=="--execute-development",
      "usage: v5-numeric-source-lowering --execute-development MANIFEST SHA256 COMPILER_SHA256 NEW_OUTPUT");
    const auto manifest=fs::canonical(argv[2]),work=fs::absolute(argv[5]);
    check_corpus(work);
    check(fs::canonical(work.parent_path())==work.parent_path() && !fs::exists(work),"fresh output required");
    const auto raw=pinned_bytes(object({{"path",manifest.string()},{"sha256",argv[3]}}),32*1024*1024);
    const auto data=parse(raw);
    check(data["schema"]=="unllm.native-file-program-source/1" && data["independent"]["target_executions"]==0 &&
      data["declarations"].isArray() && data["declarations"].size()<=4096,"invalid source evidence");
    const auto compiler=fs::canonical("/usr/bin/g++");
    const auto compiler_pin=pinned_file(compiler);
    check(compiler_pin["sha256"]==argv[4],"compiler fingerprint mismatch");
    const auto reference=fs::canonical("/proc/self/exe").parent_path()/"v5-numeric-source-evidence";
    check(fs::is_regular_file(reference),"build existing source verifier first");
    const auto checked=execute({reference.string(),"--preflight",manifest.string(),argv[3]},limits(120000));
    check(checked.status==0 && !checked.timed_out && !checked.output_exhausted,"source reference verification failed: "+checked.err);
    const auto preflight=parse(checked.out);
    check(preflight["preflight"]=="passed","source verification not passed");
    const auto flags=run({"/usr/bin/pkg-config","--cflags","--libs","jsoncpp"},limits(10000));
    Strings cppflags;
    std::istringstream words(flags);
    for(std::string token;words>>token;) {
      check(std::regex_match(token,std::regex("(-I/usr/include(/[A-Za-z0-9_+./-]+)?|-L/usr/lib(/[A-Za-z0-9_+./-]+)?|-ljsoncpp)")),"unexpected jsoncpp compiler flag");
      cppflags.push_back(token);
    }
    const auto header=bytes(root/"v5/numeric/closed_formula_native.hpp");
    check(fs::create_directory(work),"fresh output required");
    auto report=object({{"schema","unllm.numeric-source-lowering-development/1"},{"scope","source-derived native development; numeric evidence wire only; zero qualification or novelty credit"},
      {"manifest",object({{"path",manifest.string()},{"sha256",argv[3]}})},{"reference",preflight},{"reference_worker",pinned_file(reference)},
      {"compiler",compiler_pin},{"worker",pinned_file(fs::canonical("/proc/self/exe"))},{"runtime_header_sha256",sha(header)},{"rows",array()}});
    unsigned total=0,emitted=0,compiled=0,verified=0,positives=0,refusals=0;
    std::set<std::string> identities;
    for(const auto &row:data["declarations"]) {
      if(row["disposition"]!="prepared_source_fragment_pending_materialization") continue;
      ++total;
      const auto &id=row["identity"],&cases=row["cases"];
      const auto hash=id["closure_sha256"].asString();
      check(std::regex_match(hash,std::regex("[0-9a-f]{64}")) && identities.insert(hash).second,"invalid repeated identity");
      const auto dir=work/hash;check(fs::create_directory(dir),"fresh fragment required");
      auto result=object({{"identity",id},{"status","failed"}});
      std::string phase="lower";
      try {
        const auto formula=parse(pinned_bytes(row["claim"]["closed_formula"],1024*1024));
        check(sha(dump(formula,false))==hash && formula["entry"]==id["qualified_symbol"],"formula identity mismatch");
        const auto source=Lower(formula).emit();
        check(source==Lower(formula).emit(),"nondeterministic lowering");
        save(dir/"program.cpp",source);save(dir/"closed_formula_native.hpp",header);
        result["source"]=pinned_file(dir/"program.cpp");++emitted;
        phase="compile";
        // Compile with only the reviewed toolchain and fresh generated files
        // visible. Expected results and the original source archive are absent.
        Strings command{"/usr/bin/bwrap","--unshare-all","--die-with-parent","--clearenv",
          "--ro-bind","/usr","/usr","--symlink","usr/lib","/lib","--symlink","usr/lib","/lib64",
          "--dev","/dev","--proc","/proc","--tmpfs","/tmp","--bind",dir.string(),"/work",
          "--chdir","/work","--setenv","PATH","/usr/bin","--setenv","LANG","C.UTF-8","--",
          "/usr/bin/prlimit","--core=0:0","--as=2147483648:2147483648","--cpu=60:60","--fsize=16777216:16777216","--",
          "/usr/bin/g++","-std=c++20","-O1","-Wall","-Wextra","program.cpp","-o","program"};
        append(command,cppflags);
        const auto build=execute(command,limits(120000));
        save(dir/"compile.stdout",build.out);save(dir/"compile.stderr",build.err);
        check(build.status==0 && !build.timed_out && !build.output_exhausted && fs::is_regular_file(dir/"program"),"compile failed: "+build.err.substr(0,4096));
        result["program"]=pinned_file(dir/"program");++compiled;
        phase="execute";
        const auto input=pinned_bytes(cases[0u]["input"],256*1024),bad=pinned_bytes(cases[1u]["input"],256*1024);
        const auto expected=parse(pinned_bytes(cases[0u]["expected"],1024*1024));
        check(cases.size()==2 && cases[0u]["kind"]=="positive" && cases[1u]["kind"]=="refusal","changed case envelope");
        auto tests=array();
        const auto positive=invocation(dir/"program",dir/"positive",input,&expected,true);
        tests.append(positive);result["tests"]=tests;
        check(positive["status"]=="passed","positive invocation failed");
        positives+=positive["checked_rows"].asUInt();
        for(bool existing:{true,false}) {
          const auto negative=invocation(dir/"program",dir/(existing?"refusal_existing":"refusal_absent"),bad,nullptr,existing);
          tests.append(negative);result["tests"]=tests;
          check(negative["status"]=="passed","refusal invocation failed");++refusals;
        }
        result["status"]="verified_development_program";++verified;
      } catch(const std::exception &e) { result["first_blocker"]=phase;result["diagnostic"]=e.what(); }
      report["rows"].append(result);
      report["prepared_fragments"]=total;report["emitted"]=emitted;report["compiled"]=compiled;
      report["verified_development_programs"]=verified;report["checked_positive_rows"]=positives;
      report["passed_refusal_invocations"]=refusals;
      report["qualification_credit"]=0;report["production_activation"]=false;
      write(work/"e4d-results.json",report);
    }
    check(total==preflight["prepared_source_fragments"].asUInt(),"fragment denominator changed");
    check(sha(bytes(manifest))==argv[3] && pinned_file(compiler)==compiler_pin &&
      pinned_file(reference)==report["reference_worker"] && pinned_file(fs::canonical("/proc/self/exe"))==report["worker"] &&
      sha(bytes(root/"v5/numeric/closed_formula_native.hpp"))==report["runtime_header_sha256"].asString(),"input pin changed");
    report["pins_preserved"]=true;write(work/"e4d-results.json",report);
    std::cout<<dump(object({{"prepared",total},{"emitted",emitted},{"compiled",compiled},{"verified",verified},{"positive_rows",positives},{"refusals",refusals}}));
    return verified==total && positives==preflight["positive_rows"].asUInt() && refusals==2*total?0:1;
  } catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
}
