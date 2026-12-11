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
  std::string emit(const J *profile=nullptr) {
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
    code+="}\n";
    const auto entry="fn"+std::to_string(functions.at(proof["entry"].asString()));
    if(profile) {
      const auto spec=dump(*profile,false);
      check(spec.find(")numwire\"")==spec.npos,"unsafe embedded profile delimiter");
      code+="#include \"closed_formula_standard.hpp\"\nextern \"C\" int unllm_standard_file_1(const char* input,const char* output){return standard_file(input,output,"+entry+",R\"numwire("+spec+")numwire\");}\n";
    } else code+="int main(int argc,char** argv){return file_main(argc,argv,"+entry+");}\n";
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
J invocation(const Path &program,const Path &dir,const std::string &input,const J *expected,bool existing,const Path &service={}) {
  check(fs::create_directory(dir) && fs::create_directory(dir/"published"),"fresh case required");
  save(dir/"input.json",input);
  const auto destination=dir/"published"/"result.json";
  constexpr auto sentinel="existing destination must survive\n";
  if(existing) save(destination,sentinel);
  auto cmd=sandbox(program);
  cmd.insert(cmd.end()-1,{"--ro-bind",(dir/"input.json").string(),"/input","--bind",(dir/"published").string(),"/out","--chdir","/out"});
  if(!service.empty()) cmd.insert(cmd.end()-1,{"--ro-bind",service.string(),"/runtime/part.so"});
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

// Use the existing standard transport kinds. The additional nested type
// contract is retained as development metadata; it is not a qualified
// catalog signature or a new transport version.
void wire_kinds(const J &type,std::set<std::string> &out,unsigned depth=0) {
  check(depth<=8 && type.isObject() && type["type"].isString(),"unsupported observed type");
  const auto k=type["type"].asString();
  if(k=="integer") out.insert("integer");
  else if(k=="boolean") {out.insert("nil");out.insert("truth");}
  else if(k=="null") out.insert("nil");
  else {
    check((k=="list" || k=="tuple") && type["element_types"].isArray(),"unsupported observed sequence type");
    out.insert(k=="list"?"list":"vector");if(k=="list") out.insert("nil");
    for(const auto &element:type["element_types"]) {
      std::set<std::string> nested;wire_kinds(element,nested,depth+1);
    }
  }
}
J profile_for(const J &claim,const J &proof) {
  const auto &patterns=claim["argument_types_observed"],&results=claim["result_types_observed"];
  const auto &def=proof["functions"][proof["entry"].asString()];
  const auto arity=def["parameters"].size(),required=arity-def["defaults"].size();
  check(patterns.isArray() && !patterns.empty() && results.isArray() && !results.empty() &&
        arity<=8 && required<=arity,"missing observed contract");
  std::vector<std::set<std::string>> kinds(arity);
  for(const auto &pattern:patterns) {
    check(pattern.isArray() && pattern.size()>=required && pattern.size()<=arity,"observed arity outside formula signature");
    for(unsigned i=0;i<pattern.size();++i) wire_kinds(pattern[i],kinds[i]);
  }
  auto args=array();for(const auto &slot:kinds) {
    check(!slot.empty(),"unobserved parameter");
    args.append(string_array(Strings(slot.begin(),slot.end())));
  }
  std::set<std::string> result_kinds;
  for(const auto &type:results) wire_kinds(type,result_kinds);
  const auto &domain=claim["domain"];
  check(domain["maximum_absolute_integer_atom"]==128 && domain["maximum_container_length"]==8 &&
    domain["maximum_iteration_steps"]==8000 && domain["maximum_arguments"].asUInt()==arity,"unexpected numeric domain");
  auto sig=object({{"arguments",args},{"required",required},{"values",array({string_array(Strings(result_kinds.begin(),result_kinds.end()))})},
    {"nonzero_arguments",array()},{"input_limits",object({{"numeric_magnitude",128},{"sequence_length",8},
      {"tree_nodes",12000},{"depth",8},{"text_bytes",4096},{"id_bytes",4096},{"tagged_integers",false}})}});
  return object({{"signature",sig},{"argument_patterns",patterns},{"result_patterns",results}});
}
// Independent projection of frozen evidence: this code does not call the
// service bridge, native formula or reference interpreter for expected values.
J expected_wire(const J &value,unsigned depth=0) {
  check(depth<=8,"frozen result depth");
  if(value.isNull()) return {};
  if(value.isBool()) return value.asBool()?J(true):J{};
  if((value.type()==Json::intValue || value.type()==Json::uintValue) && value.isInt64()) return value;
  check(value.isObject() && value.size()==1,"unsupported frozen result");
  const auto key=value.getMemberNames().front();
  check((key=="list" || key=="tuple") && value[key].isArray(),"unsupported frozen result collection");
  auto items=array();for(const auto &item:value[key]) items.append(expected_wire(item,depth+1));
  if(key=="list" && items.empty()) return {};
  return object({{key=="list"?"list":"vector",items}});
}
J atom_wire(const J &a,unsigned depth=0) {
  check(depth<=8 && a.isObject() && a["type"].isString(),"bad frozen atom");
  const auto kind=a["type"].asString();
  if(kind=="integer") {
    const auto text=a["value"].asString();const auto n=std::stoll(text);
    check(a.size()==2 && text==std::to_string(n) && n>=-128 && n<=128,"bad frozen integer");
    return J(Json::Int64(n));
  }
  if(kind=="bool") {
    check(a.size()==2 && a["value"].isBool(),"bad frozen Boolean");
    return a["value"].asBool()?J(true):J{};
  }
  if(kind=="none") {check(a.size()==1,"bad frozen null");return {};}
  check((kind=="List" || kind=="Tuple") && a.size()==2 && a["items"].isArray() && a["items"].size()<=8,"bad frozen sequence");
  auto items=array();for(const auto &item:a["items"]) items.append(atom_wire(item,depth+1));
  if(kind=="List" && items.empty()) return {};
  return object({{kind=="List"?"list":"vector",items}});
}
J project_rows(const J &document,bool expected) {
  const auto key=expected?"values":"arguments";
  auto out=array();
  for(const auto &row:document["rows"]) {
    auto items=array();
    for(const auto &item:row[key]) items.append(expected?expected_wire(item):atom_wire(item));
    out.append(object({{"id",row["id"]},{key,items}}));
  }
  return object({{"schema",document["schema"]},{"rows",out}});
}
// A handoff is a draft for independent review, never a qualification roster.
// Reproduce the authenticated source preparation before projecting any record.
J content_only(const J &value,unsigned depth=0) {
  check(depth<=64,"source replay structure bound");
  if(value.isObject()) {
    if(value.size()==2 && value["path"].isString() && value["sha256"].isString())
      return object({{"sha256",value["sha256"]}});
    auto result=object();
    for(const auto &key:value.getMemberNames()) result[key]=content_only(value[key],depth+1);
    return result;
  }
  if(value.isArray()) {
    auto result=array();
    for(const auto &entry:value) result.append(content_only(entry,depth+1));
    return result;
  }
  return value;
}
J file_ref(const Path &path,const std::string &hash) {
  return object({{"path",path.string()},{"sha256",hash}});
}
J load_pin(const J &pin,std::uintmax_t limit=32*1024*1024) {
  return parse(pinned_bytes(pin,limit));
}
std::map<std::string,J> prepared(const J &manifest) {
  std::map<std::string,J> out;
  check(manifest["schema"]=="unllm.native-file-program-source/1" &&
    manifest["declarations"].isArray() && manifest["declarations"].size()<=4096,
    "unexpected source manifest");
  for(const auto &row:manifest["declarations"])
    if(row["disposition"]=="prepared_source_fragment_pending_materialization")
      check(out.emplace(row["identity"]["canonical_id"].asString(),row).second,"repeated prepared identity");
  check(out.size()==manifest["counts"]["prepared_source_fragment_pending_materialization"].asUInt(),
    "prepared denominator differs from manifest");
  return out;
}
bool forwarding_alias(const J &outer,const J &inner) {
  const auto &entry=outer["functions"][outer["entry"].asString()];
  const auto &body=entry["body"],&params=entry["parameters"];
  if(body.size()!=1 || body[0u].size()!=2 || body[0u][0u]!="return") return false;
  const auto &call=body[0u][1u];
  if(call.size()!=3 || call[0u]!="call" || call[1u]!=inner["entry"] || call[2u].size()!=params.size())
    return false;
  const auto &target=inner["functions"][inner["entry"].asString()];
  if(target["parameters"].size()!=params.size() || target["defaults"]!=entry["defaults"]) return false;
  for(unsigned i=0;i<params.size();++i)
    if(call[2u][i]!=array({"local",params[i]})) return false;
  for(const auto &key:inner["functions"].getMemberNames())
    if(outer["functions"][key]!=inner["functions"][key]) return false;
  return true;
}
J draft_cases(const J &input,const J &output,const J &bad) {
  auto cases=array({object({{"bytes",dump(input,false)},{"expected",output}})});
  const auto refuse=[&](const std::string &data,bool exists) {
    cases.append(object({{"bytes",data},{"refuse",true},{"existing_destination",exists},
      {"refusal_reason","Standard service refused the file"}}));
  };
  refuse(dump(bad,false),true);refuse(dump(bad,false),false);
  refuse("{",true);
  auto duplicate=input;const auto first=input["rows"][0u];
  duplicate["rows"].append(first);refuse(dump(duplicate,false),true);
  auto wrong=input;wrong["rows"][0u]["arguments"][0u]="not a numeric value";
  refuse(dump(wrong,false),true);
  auto late=input,last=first;last["id"]="late_invalid_domain_control";
  last["arguments"][0u]=129;late["rows"].append(last);refuse(dump(late,false),true);
  return cases;
}
int prepare_handoff(const Path &manifest,const std::string &manifest_sha,
                    const Path &receipt_path,const std::string &receipt_sha,const Path &work) {
  check_corpus(work);
  check(fs::canonical(work.parent_path())==work.parent_path() && !fs::exists(work),"fresh handoff directory required");
  const auto manifest_ref=file_ref(manifest,manifest_sha),receipt_ref=file_ref(receipt_path,receipt_sha);
  const auto original=load_pin(manifest_ref),receipt=load_pin(receipt_ref);
  check(receipt["schema"]=="unllm.numeric-standard-service-development/1" &&
    receipt["manifest"]==manifest_ref && receipt["pins_preserved"]==true &&
    receipt["qualification_credit"]==0 && receipt["production_activation"]==false &&
    receipt["rows"].isArray() && receipt["rows"].size()<=4096,"unexpected or incomplete E4e receipt");
  const auto reference=fs::canonical("/proc/self/exe").parent_path()/"v5-numeric-source-evidence";
  const auto reference_pin=pinned_file(reference);
  check(reference_pin["sha256"]==receipt["reference_worker"]["sha256"],"reference worker changed");
  const auto design_ref=original["independent"]["inputs"];
  const auto design=load_pin(design_ref);
  check(design["schema"]=="unllm.numeric-source-evidence-plan/1","unexpected original source preparation plan");
  check(fs::create_directory(work),"fresh handoff directory required");
  auto report=object({{"schema","unllm.numeric-source-derived-handoff/1"},{"scope","draft only; no authority or catalog admission"},
    {"source_manifest",manifest_ref},{"development_receipt",receipt_ref},{"source_preparation_plan",design_ref},
    {"reference_worker",reference_pin},{"worker",pinned_file(fs::canonical("/proc/self/exe"))},
    {"qualification_credit",0},{"candidate_attempts",0},{"eligible_to_launch",false},{"production_activation",false},
    {"rows",array()},{"drafts",object()},{"source_replay_matched",false}});
  const auto output=work/"e4f-results.json";
  try {
    const auto frozen=prepared(original);
    check(!frozen.empty() && frozen.size()==receipt["rows"].size() &&
      receipt["verified_development_programs"].asUInt()==frozen.size(),"development cohort incomplete");
    const auto replay=work/"authenticated-replay";
    const auto replayed=execute({reference.string(),design_ref["path"].asString(),design_ref["sha256"].asString(),replay.string()},
      limits(600000));
    save(work/"replay.stdout",replayed.out);save(work/"replay.stderr",replayed.err);
    check(replayed.status==0 && !replayed.timed_out && !replayed.output_exhausted,
      "authenticated preparation replay failed: "+replayed.err.substr(0,2048));
    const auto fresh=load(replay/"source.json");
    const auto reproduced=prepared(fresh);
    check(fresh["source"]==original["source"] && fresh["counts"]==original["counts"] &&
      fresh["inventory"]==original["inventory"] &&
      content_only(fresh["declarations"])==content_only(original["declarations"]) &&
      reproduced.size()==frozen.size(),"signed source replay differs from frozen declarations");
    report["source_replay_matched"]=true;
    report["replayed_manifest"]=pinned_file(replay/"source.json");
    // Join the original authenticated release registry, not a license or
    // source identity invented from the function name.
    const auto registry=load_pin(design["registry"]);
    const auto &source=original["source"];
    J donor;
    for(const auto &entry:registry["projects"]) if(entry["row"]["package"]==source["package"]) {
      check(donor.isNull(),"repeated source in signed registry");donor=entry["source"];
    }
    check(donor.isObject() && donor["archive"]["artifact"]==source["archive"] &&
      donor["binary"]["artifact"]==source["binary"] && donor["release"]["version"]==source["version"] &&
      donor["recipe"]["artifact"]==source["recipe"] && donor["signature"]==source["signature"] &&
      donor["keyring"]==source["keyring"] && donor["release"]["licenses"].isArray() &&
      !donor["release"]["licenses"].empty() && donor["signer"].isString() && !donor["signer"].asString().empty(),
      "signed release registry or license metadata differs");
    for(const auto &license:donor["release"]["licenses"])
      check(license.isString() && !license.asString().empty(),"invalid release license");
    std::set<std::string> notices;
    for(const auto &notice:source["licenses"]) {
      check(notice["member"].isString() && notice["sha256"].isString(),"missing authenticated notice");
      notices.insert(notice["member"].asString());
    }
    check(!notices.empty(),"missing source notices");
    report["authenticated_source"]=source;
    const auto header=bytes(root/"v5/numeric/closed_formula_native.hpp");
    const auto bridge=bytes(root/"v5/numeric/closed_formula_standard.hpp");
    const auto transport=bytes(root/"v5/fixtures/standard_program_transport.h");
    const auto abi=bytes(root/"v5/fixtures/standard_program_service.h");
    check(sha(header)==receipt["runtime_header_sha256"].asString() && sha(bridge)==receipt["bridge_sha256"].asString() &&
      sha(transport)==receipt["transport_sha256"].asString() && sha(abi)==receipt["service_header_sha256"].asString(),
      "native or transport header differs from tested receipt");
    std::map<std::string,J> observed,formulas,profiles;
    for(const auto &row:receipt["rows"])
      check(observed.emplace(row["identity"]["canonical_id"].asString(),row).second,"repeated development identity");
    for(const auto &[name,row]:frozen) {
      const auto &now=reproduced.at(name);
      const auto proof=load_pin(row["claim"]["closed_formula"],1024*1024);
      check(proof==load_pin(now["claim"]["closed_formula"],1024*1024) &&
        sha(dump(proof,false))==row["identity"]["closure_sha256"].asString(),"formula proof differs");
      formulas.emplace(name,proof);profiles.emplace(name,profile_for(row["claim"],proof));
    }
    unsigned audited=0,rows_checked=0,refusal_checks=0,aliases=0,identity_holds=0,errors=0;
    std::map<std::string,std::string> binary_representative;
    for(const auto &[name,row]:frozen) {
      auto detail=object({{"canonical_id",name},{"status","held"}});
      try {
        const auto &test=observed.at(name),&id=row["identity"],&claim=row["claim"],&cases=row["cases"];
        const auto &profile=profiles.at(name),&formula=formulas.at(name);
        check(test["identity"]==id && test["status"]=="verified_development_program" &&
          dump(test["profile"],false)==dump(profile,false) && test["tests"].isArray() && test["tests"].size()==7,
          "development result crosses formula or nested type scope");
        const auto original_source=Lower(formula).emit();
        const auto emitted=Lower(formula).emit(&profile);
        check(sha(original_source)==test["original_lowered_source_sha256"].asString() &&
          pinned_bytes(test["source"],256*1024)==emitted,"native source reproduction differs");
        const Path service=test["service"]["path"].asString(),source_file=test["source"]["path"].asString();
        const auto service_hash=test["service"]["sha256"].asString();
        check(service.filename()=="part.so" && source_file.filename()=="program.cpp" &&
          service.parent_path()==source_file.parent_path(),"service crosses materialization");
        (void)pinned_bytes(test["service"],32*1024*1024);
        (void)pinned_bytes(test["program"],32*1024*1024);
        for(const auto &[file,expected]:std::map<std::string,std::string>{
          {"closed_formula_native.hpp",header},{"closed_formula_standard.hpp",bridge},
          {"standard_program_transport.h",transport},{"standard_program_service.h",abi}})
          check(bytes(service.parent_path()/file)==expected,"tested source header differs");
        const auto symbols=run({"/usr/bin/nm","-D","--defined-only",service.string()},limits(10000));
        const auto dynamic=run({"/usr/bin/readelf","-dW",service.string()},limits(10000));
        check(symbols.find(" T unllm_standard_file_1\n")!=symbols.npos &&
          dynamic.find("Library soname: [part.so]")!=dynamic.npos,"standard service ABI or soname missing");
        check(cases.size()==2 && cases[0u]["kind"]=="positive" && cases[1u]["kind"]=="refusal","unexpected frozen cases");
        const auto input=project_rows(load_pin(cases[0u]["input"],256*1024),false);
        const auto output_value=project_rows(load_pin(cases[0u]["expected"],1024*1024),true);
        const auto bad=project_rows(load_pin(cases[1u]["input"],256*1024),false);
        const auto ledger=load_pin(cases[0u]["join"]);
        const auto &positive=test["tests"][0u];
        check(positive["status"]=="passed" && positive["exit_code"]==0 &&
          positive["expected_refusal"]==false && positive["checked_rows"].asUInt()==input["rows"].size() &&
          ledger.size()==input["rows"].size() && dump(load_pin(positive["output"],1024*1024),false)==dump(output_value,false),
          "frozen result differs from retained development output");
        unsigned signed_rows=0;
        for(const auto &item:ledger) signed_rows+=item["origin"]!="independent_formula_variation";
        check(signed_rows>0 && signed_rows==row["checked_measures"]["signed_literal_rows"].asUInt(),"missing signed upstream assertions");
        for(unsigned i=1;i<7;++i) {
          const auto &neg=test["tests"][i];
          check(neg["status"]=="passed" && neg["exit_code"]==2 &&
            neg["expected_refusal"]==true && neg["destination_preserved"]==true &&
            neg["existing_destination"].asBool()==(i!=2),"refusal receipt differs");
        }
        ++audited;rows_checked+=input["rows"].size();refusal_checks+=6;
        detail["service_sha256"]=service_hash;detail["checked_rows"]=input["rows"].size();
        detail["signed_literal_rows"]=signed_rows;
        detail["original_lowered_source_sha256"]=sha(original_source);
        const auto [prior,unique]=binary_representative.emplace(service_hash,name);
        if(!unique) {
          detail["status"]="held_exact_binary_alias";detail["alias_of"]=prior->second;++aliases;
        } else {
          std::string delegate;
          for(const auto &[peer,other]:formulas)
            if(peer!=name && profiles.at(peer)==profile && forwarding_alias(formula,other)) {delegate=peer;break;}
          bool identity=true;std::set<std::string> values;
          for(unsigned i=0;i<input["rows"].size();++i) {
            const auto &args=input["rows"][i]["arguments"],&result=output_value["rows"][i]["values"];
            identity&=args.size()==1 && args==result;values.insert(dump(result,false));
          }
          if(!delegate.empty()) {
            detail["status"]="held_exact_forwarding_alias";detail["alias_of"]=delegate;++aliases;
          } else if(identity || values.size()<2) {
            detail["status"]=identity?"held_observed_identity":"held_constant_observations";++identity_holds;
          } else {
            auto retained=notices;
            const auto prefix=source["archive_root"].asString().empty()?"":source["archive_root"].asString()+"/";
            for(const auto &e:formula["closure_evidence"]) {
              check(e["at"]["member"].isString() && e["at"]["sha256"].isString(),"missing source closure location");
              retained.insert(prefix+e["at"]["member"].asString());
            }
            const auto operation="source_derived_numeric_"+sha(name).substr(0,24);
            const auto runtime=object({{"entry","part.so"},{"files",object({{"part.so",service_hash}})}});
            const auto description=id["qualified_symbol"].asString()+": "+
              claim["meaning_source"]["doc_opening"].asString();
            auto candidate=object({{"family",source["package"]},{"runtime_id","native-file-header-stage"},
              {"operation",operation},{"description",description},
              {"declaration",object({{"symbol",id["qualified_symbol"]},{"member",prefix+id["member"].asString()},
                {"line",id["line"]},{"member_sha256",id["member_sha256"]},{"candidate_id",name}})},
              {"source",object({{"package",source["package"]},{"version",source["version"]},{"archive",source["archive"]},
                {"signer",donor["signer"]},{"licenses",donor["release"]["licenses"]},
                {"notice_members",string_array(Strings(retained.begin(),retained.end()))}})},
              {"profile",object({{"id","standard-program-file/1"},{"method","source_derived_cpp"},{"from","application/json"},
                {"scope","Bounded ordered neutral values under the retained nested formula contract. Atomic ordered output or refusal."},
                {"output_file_limit_bytes",1024*1024}})},
              {"materialization",object({{"files",object({{"part.so",test["service"]}})}})},
              {"adapter_sha256",sha(abi)},
              {"standard_program",object({{"operation",id["qualified_symbol"]},{"standard_anchor","source:"+name},
                {"standard_sha256",id["closure_sha256"]},{"signature",profile["signature"]},
                {"effects",array({"bounded_value_only"})},{"runtime",runtime}})},
              {"semantics",object({{"operation",name},{"input_role",dump(claim["argument_roles"],false)},
                {"output_role","One bounded typed formula result per input row."}})},
              {"source_claim",object({{"signature",profile["signature"]},{"nested_contract",profile},
                {"origin",object({{"method","source_derived_cpp"},{"source_manifest",manifest_ref},
                  {"replayed_source",report["replayed_manifest"]},{"development_receipt",receipt_ref},
                  {"closed_formula",claim["closed_formula"]},{"normalized_formula_sha256",id["normalized_formula_sha256"]},
                  {"probe_signature_sha256",id["probe_signature_sha256"]},{"generated_source",test["source"]},
                  {"case_ledger",cases[0u]["join"]}})},
                {"closure_evidence",formula["closure_evidence"]},{"independent_rows",signed_rows},
                {"reference_rows",input["rows"].size()}})},
              {"cases",draft_cases(input,output_value,bad)}});
            const auto job="family-bulk-"+sha(dump(array({"unllm.numeric-source-derived-cpp/1",name,id["closure_sha256"],profile}),false)).substr(0,24);
            check(!report["drafts"].isMember(job),"repeated draft job");
            report["drafts"][job]=candidate;
            detail["status"]="draft_pending_independent_novelty_and_admission";
            detail["draft_id"]=job;detail["draft_sha256"]=sha(dump(candidate,false));
          }
        }
      } catch(const std::exception &error) {detail["status"]="audit_error";detail["diagnostic"]=error.what();++errors;}
      report["rows"].append(detail);
    }
    report["prepared_fragments"]=static_cast<unsigned>(frozen.size());
    report["audited_fragments"]=audited;
    report["verified_prior_positive_rows"]=rows_checked;
    report["verified_prior_refusal_invocations"]=refusal_checks;
    report["exact_alias_holds"]=aliases;report["identity_or_constant_holds"]=identity_holds;
    report["draft_count"]=report["drafts"].size();report["errors"]=errors;
    check(audited==frozen.size() && rows_checked==receipt["checked_positive_rows"].asUInt() &&
      refusal_checks==receipt["passed_refusal_invocations"].asUInt() && !errors,
      "handoff audit incomplete");
    check(sha(bytes(manifest))==manifest_sha && sha(bytes(receipt_path))==receipt_sha &&
      pinned_file(reference)==reference_pin,"handoff input changed");
    report["pins_preserved"]=true;
    report["first_blocker"]="independent_novelty_and_family_admission_review";
    write(output,report);
    std::cout<<dump(object({{"audited",audited},{"drafts",report["draft_count"]},{"aliases",aliases},
      {"identity_or_constant",identity_holds},{"positive_rows",rows_checked},{"prior_refusal_invocations",refusal_checks},
      {"qualification_credit",0}}));
    return 0;
  } catch(const std::exception &error) {
    report["first_blocker"]=error.what();write(output,report);
    std::cerr<<error.what()<<'\n';return 1;
  }
}

constexpr auto standard_driver=R"cpp(#include "standard_program_service.h"
#include <iostream>
int main(int argc,char **argv) {
  if(argc!=3) return 3;
  const auto result=unllm_standard_file_1(argv[1],argv[2]);
  if(result==2) {std::cerr<<"numeric development refusal\n";return 2;}
  return result==0?0:3;
}
)cpp";
} // namespace
int main(int argc,char **argv) {
  using namespace miner;
  try {
    if(argc==7 && std::string(argv[1])=="--prepare-standard-handoff")
      return prepare_handoff(fs::canonical(argv[2]),argv[3],fs::canonical(argv[4]),argv[5],fs::absolute(argv[6]));
    const bool standard=argc==6 && std::string(argv[1])=="--execute-standard-development";
    check(argc==6 && (standard || std::string(argv[1])=="--execute-development"),
      "usage: v5-numeric-source-lowering --execute-development|--execute-standard-development MANIFEST SHA256 COMPILER_SHA256 NEW_OUTPUT\n"
      "       v5-numeric-source-lowering --prepare-standard-handoff MANIFEST SHA256 RECEIPT RECEIPT_SHA256 NEW_OUTPUT");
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
    const auto flags=run(standard?Strings{"/usr/bin/pkg-config","--cflags","--libs","Qt6Core","jsoncpp"}:
      Strings{"/usr/bin/pkg-config","--cflags","--libs","jsoncpp"},limits(10000));
    Strings cppflags;
    std::istringstream words(flags);
    for(std::string token;words>>token;) {
      check(std::regex_match(token,std::regex("(-I/usr/include(/[A-Za-z0-9_+./-]+)?|-I/usr/lib/qt6/mkspecs/[A-Za-z0-9_+./-]+|-L/usr/lib(/[A-Za-z0-9_+./-]+)?|-ljsoncpp|-lQt6Core|-DQT_[A-Z0-9_]+|-pthread)")),"unexpected jsoncpp compiler flag");
      cppflags.push_back(token);
    }
    const auto header=bytes(root/"v5/numeric/closed_formula_native.hpp");
    const auto bridge=standard?bytes(root/"v5/numeric/closed_formula_standard.hpp"):std::string{};
    const auto transport=standard?bytes(root/"v5/fixtures/standard_program_transport.h"):std::string{};
    const auto abi=standard?bytes(root/"v5/fixtures/standard_program_service.h"):std::string{};
    if(standard) check(sha(transport)=="d1139f886b0b572c65bbf10427a54508cc39556042cf58b062b60f3f6aa5cc52" &&
      sha(abi)=="d3c6b2d615dcb2da738085f3337ea66e2a3efdd43c22b76974e0bc459e338210","common transport or ABI changed");
    const auto receipt=work/(standard?"e4e-results.json":"e4d-results.json");
    check(fs::create_directory(work),"fresh output required");
    auto report=object({{"schema","unllm.numeric-source-lowering-development/1"},{"scope","source-derived native development; numeric evidence wire only; zero qualification or novelty credit"},
      {"manifest",object({{"path",manifest.string()},{"sha256",argv[3]}})},{"reference",preflight},{"reference_worker",pinned_file(reference)},
      {"compiler",compiler_pin},{"worker",pinned_file(fs::canonical("/proc/self/exe"))},{"runtime_header_sha256",sha(header)},{"rows",array()}});
    if(standard) {
      report["schema"]="unllm.numeric-standard-service-development/1";
      report["scope"]="standard ABI and common transport; nested observed numeric domain; development only";
      report["bridge_sha256"]=sha(bridge);report["transport_sha256"]=sha(transport);report["service_header_sha256"]=sha(abi);
    }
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
        const auto profile=standard?profile_for(row["claim"],formula):J{};
        const auto source=Lower(formula).emit(standard?&profile:nullptr);
        check(source==Lower(formula).emit(standard?&profile:nullptr),"nondeterministic lowering");
        if(standard) {
          save(dir/"closed_formula_standard.hpp",bridge);
          save(dir/"standard_program_transport.h",transport);
          save(dir/"standard_program_service.h",abi);
          save(dir/"driver.cpp",standard_driver);
          result["profile"]=profile;
          result["original_lowered_source_sha256"]=sha(Lower(formula).emit());
        }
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
        if(standard) {
          command.resize(command.size()-4);
          append(command,{"-fPIC","-shared","-Wl,-soname,part.so","-Wl,-z,defs","program.cpp","-o","part.so"});
        }
        append(command,cppflags);
        const auto build=execute(command,limits(120000));
        save(dir/"compile.stdout",build.out);save(dir/"compile.stderr",build.err);
        check(build.status==0 && !build.timed_out && !build.output_exhausted &&
          fs::is_regular_file(dir/(standard?"part.so":"program")),"compile failed: "+build.err.substr(0,4096));
        Path service;
        if(standard) {
          service=dir/"part.so";
          const auto symbols=run({"/usr/bin/nm","-D","--defined-only",service.string()},limits(10000));
          check(symbols.find(" T unllm_standard_file_1\n")!=symbols.npos,"standard service export absent");
          const auto end=std::find(command.begin(),command.end(),"/usr/bin/g++");
          check(end!=command.end(),"compiler command missing");
          command.erase(end+1,command.end());
          append(command,{"-std=c++20","-O1","driver.cpp","-L.","-l:part.so","-Wl,-rpath,/runtime","-o","program"});
          const auto driver=execute(command,limits(120000));
          save(dir/"driver.stdout",driver.out);save(dir/"driver.stderr",driver.err);
          check(driver.status==0 && !driver.timed_out && !driver.output_exhausted &&
            fs::is_regular_file(dir/"program"),"driver compile failed: "+driver.err.substr(0,4096));
          const auto dynamic=run({"/usr/bin/readelf","-dW",(dir/"program").string()},limits(10000));
          check(dynamic.find("Shared library: [part.so]")!=dynamic.npos && dynamic.find("[/runtime]")!=dynamic.npos,
                "driver does not link the standard service");
          result["service"]=pinned_file(service);
        }
        result["program"]=pinned_file(dir/"program");++compiled;
        phase="execute";
        auto input=pinned_bytes(cases[0u]["input"],256*1024),bad=pinned_bytes(cases[1u]["input"],256*1024);
        auto expected=parse(pinned_bytes(cases[0u]["expected"],1024*1024));
        if(standard) {
          input=dump(project_rows(parse(input),false),false);
          bad=dump(project_rows(parse(bad),false),false);
          expected=project_rows(expected,true);
        }
        check(cases.size()==2 && cases[0u]["kind"]=="positive" && cases[1u]["kind"]=="refusal","changed case envelope");
        auto tests=array();
        const auto positive=invocation(dir/"program",dir/"positive",input,&expected,true,service);
        tests.append(positive);result["tests"]=tests;
        check(positive["status"]=="passed","positive invocation failed");
        positives+=positive["checked_rows"].asUInt();
        for(bool existing:{true,false}) {
          const auto negative=invocation(dir/"program",dir/(existing?"refusal_existing":"refusal_absent"),bad,nullptr,existing,service);
          tests.append(negative);result["tests"]=tests;
          check(negative["status"]=="passed","refusal invocation failed");++refusals;
        }
        if(standard) {
          const auto test=[&](const std::string &name,const std::string &payload) {
            const auto verdict=invocation(dir/"program",dir/name,payload,nullptr,true,service);
            tests.append(verdict);result["tests"]=tests;
            check(verdict["status"]=="passed","additional refusal failed: "+name);++refusals;
          };
          test("malformed","{");
          auto duplicate=parse(input);duplicate["rows"].append(duplicate["rows"][0u]);
          test("duplicate_id",dump(duplicate,false));
          auto wrong=parse(input);wrong["rows"][0u]["arguments"][0u]="not a numeric value";
          test("wrong_type",dump(wrong,false));
          auto late=parse(input);auto last=late["rows"][0u];last["id"]="late_invalid_domain_control";
          last["arguments"][0u]=129;late["rows"].append(last);
          test("late_outside_domain",dump(late,false));
        }
        result["status"]="verified_development_program";++verified;
      } catch(const std::exception &e) { result["first_blocker"]=phase;result["diagnostic"]=e.what(); }
      report["rows"].append(result);
      report["prepared_fragments"]=total;report["emitted"]=emitted;report["compiled"]=compiled;
      report["verified_development_programs"]=verified;report["checked_positive_rows"]=positives;
      report["passed_refusal_invocations"]=refusals;
      report["qualification_credit"]=0;report["production_activation"]=false;
      write(receipt,report);
    }
    check(total==preflight["prepared_source_fragments"].asUInt(),"fragment denominator changed");
    check(sha(bytes(manifest))==argv[3] && pinned_file(compiler)==compiler_pin &&
      pinned_file(reference)==report["reference_worker"] && pinned_file(fs::canonical("/proc/self/exe"))==report["worker"] &&
      sha(bytes(root/"v5/numeric/closed_formula_native.hpp"))==report["runtime_header_sha256"].asString(),"input pin changed");
    if(standard) check(sha(bytes(root/"v5/numeric/closed_formula_standard.hpp"))==sha(bridge) &&
      sha(bytes(root/"v5/fixtures/standard_program_transport.h"))==sha(transport) &&
      sha(bytes(root/"v5/fixtures/standard_program_service.h"))==sha(abi),"bridge or transport pin changed");
    report["pins_preserved"]=true;write(receipt,report);
    std::cout<<dump(object({{"prepared",total},{"emitted",emitted},{"compiled",compiled},{"verified",verified},{"positive_rows",positives},{"refusals",refusals}}));
    return verified==total && positives==preflight["positive_rows"].asUInt() && refusals==(standard?6:2)*total?0:1;
  } catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
}
