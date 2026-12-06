#include "source_evidence.hpp"

#include <algorithm>
#include <numeric>

namespace numeric_parts::evidence {
namespace {
constexpr std::int64_t limit=9007199254740991LL;
using Number=std::int64_t;
using Frame=std::map<std::string,J>;
struct Unsupported { std::string reason; };
struct Outside {};
struct EndScan {};
void require(bool ok,const char *reason) { if (!ok) throw Unsupported{reason}; }
void domain(bool ok) { if (!ok) throw Outside{}; }

std::string between(std::string_view source,Node lhs,Node rhs) {
  return trim(source.substr(ts_node_end_byte(lhs),ts_node_start_byte(rhs)-ts_node_end_byte(lhs)));
}

bool available(const Module &m,const std::string &name) {
  return !m.imports.contains(name) && !m.definitions.contains(name) && !m.uncertain.contains(name);
}

bool unpacking(std::string_view tag) {
  return tag=="pattern_list" || tag=="tuple_pattern" || tag=="list_pattern" ||
      tag=="tuple" || tag=="list" || tag=="expression_list";
}

J binding(std::string_view source,Node node,std::set<std::string> *names=nullptr,unsigned depth=0) {
  require(present(node) && depth<8,"unsupported_unpacking");
  if (kind(node)=="identifier") {
    auto name=view(source,node);
    if (names) names->insert(name);
    return name;
  }
  require(unpacking(kind(node)),"unsupported_unpacking");
  auto parts=array();
  for (const auto child:children(node)) parts.append(binding(source,child,names,depth+1));
  require(!parts.empty() && parts.size()<=8,"unsupported_unpacking");
  return parts;
}

struct Compiler {
  const SourceIndex &index;
  J definitions=object(), support=array();
  std::set<Ref> active;
  unsigned nodes=0;

  static std::string key(const Ref &ref) { return ref.module+"."+ref.name; }

  J expression(const Module &m,Node form,const std::set<std::string> &local,unsigned depth=0) {
    require(present(form) && depth<32 && ++nodes<2000,"formula_bound_exceeded");
    const auto tag=kind(form);
    const auto terms=children(form);
    auto recurse=[&](Node child){return expression(m,child,local,depth+1);};
    if (const auto pure=inert(m.text,form);pure)
      return array({"constant",pure->result});
    if (tag=="identifier") {
      auto name=view(m.text,form);
      require(local.contains(name),"unproved_global_or_parameter");
      return array({"local",name});
    }
    if (tag=="parenthesized_expression" && terms.size()==1) return recurse(terms[0]);
    if (tag=="list" || tag=="tuple" || tag=="expression_list") {
      require(terms.size()<=16,"collection_bound_exceeded");
      auto parts=array();
      for (const auto child:terms) parts.append(recurse(child));
      return array({tag=="list"?"list":"tuple",parts});
    }
    if ((tag=="binary_operator" || tag=="boolean_operator" || tag=="comparison_operator") && terms.size()==2) {
      const auto op=between(m.text,terms[0],terms[1]);
      static const std::set<std::string> operators{
          "+","-","*","//","%","**","&","|","^","<<",">>","and","or","==","!=","<",">","<=",">=","in","not in",
          "is","is not"};
      require(operators.contains(op),"unsupported_arithmetic_or_comparison");
      return array({"binary",op,recurse(terms[0]),recurse(terms[1])});
    }
    if ((tag=="unary_operator" || tag=="not_operator") && terms.size()==1) {
      const auto op=trim(std::string_view(m.text).substr(ts_node_start_byte(form),
          ts_node_start_byte(terms[0])-ts_node_start_byte(form)));
      require(op=="+" || op=="-" || op=="not" || op=="~","unsupported_unary_form");
      return array({"unary",op,recurse(terms[0])});
    }
    if (tag=="conditional_expression" && terms.size()==3)
      return array({"choose",recurse(terms[1]),recurse(terms[0]),recurse(terms[2])});
    if ((tag=="list_comprehension" || tag=="generator_expression") && terms.size()>=2) {
      auto bound=local;
      auto clauses=array();
      for (unsigned i=1;i<terms.size();++i) {
        const auto clause=terms[i];
        if (kind(clause)=="for_in_clause") {
          require(!view(m.text,clause).starts_with("async"),"unsupported_async_iteration");
          const auto input=expression(m,field(clause,"right"),bound,depth+1);
          clauses.append(array({"for",binding(m.text,field(clause,"left"),&bound),input}));
        } else if (kind(clause)=="if_clause" && children(clause).size()==1) {
          clauses.append(array({"if",expression(m,children(clause).front(),bound,depth+1)}));
        } else {
          require(false,"unproved_iteration_clause");
        }
      }
      require(clauses.size()<=5,"collection_bound_exceeded");
      return array({tag=="list_comprehension"?"collect":"scan",
          expression(m,terms[0],bound,depth+1),clauses});
    }
    if (tag=="subscript" && terms.size()==2) {
      if (kind(terms[1])!="slice") return array({"index",recurse(terms[0]),recurse(terms[1])});
      auto bounds=array();
      auto item=J();
      for (unsigned i=0;i<ts_node_child_count(terms[1]);++i) {
        const auto part=ts_node_child(terms[1],i);
        if (kind(part)==":") {
          bounds.append(item);
          item=J();
        } else if (kind(part)!="comment") {
          require(item.isNull() && ts_node_is_named(part),"unsupported_slice");
          item=recurse(part);
        }
      }
      bounds.append(item);
      while (bounds.size()<3) bounds.append(J());
      require(bounds.size()==3,"unsupported_slice");
      return array({"slice",recurse(terms[0]),bounds});
    }
    if (tag=="call") {
      const auto f=field(form,"function");
      const auto argument_node=field(form,"arguments");
      const auto args=kind(argument_node)=="generator_expression"?
          std::vector<Node>{argument_node}:children(argument_node);
      require(args.size()<=8,"argument_bound_exceeded");
      if (kind(f)=="identifier" && view(m.text,f)=="isinstance" && available(m,"isinstance") &&
          !local.contains("isinstance") && args.size()==2 && kind(args[1])=="identifier") {
        const auto type=view(m.text,args[1]);
        require((type=="int" || type=="bool" || type=="list" || type=="tuple") &&
            !local.contains(type) && available(m,type),"unproved_type_test");
        return array({"type_test",type,recurse(args[0])});
      }
      auto arguments=array();
      for (const auto arg:args) arguments.append(recurse(arg));
      if (kind(f)=="identifier") {
        const auto name=view(m.text,f);
        require(!local.contains(name),"callable_argument_or_dynamic_call");
        static const std::set<std::string> intrinsic{
          "len","abs","min","max","bool","int","sum","range","list","tuple","reversed","sorted","all","any","divmod",
          "zip","enumerate"};
        if (intrinsic.contains(name) && available(m,name)) return array({"intrinsic",name,arguments});
        return call({m.name,name},arguments);
      }
      if (kind(f)=="attribute" && kind(field(f,"object"))=="identifier") {
        const auto name=view(m.text,field(f,"object"));
        if (local.contains(name)) {
          const auto method=view(m.text,field(f,"attribute"));
          require((method=="bit_length" || method=="bit_count") && args.empty(),"attribute_on_dynamic_object");
          return array({"intrinsic","integer."+method,array({recurse(field(f,"object"))})});
        }
        require(!local.contains(name) && !m.uncertain.contains(name) && m.imports.contains(name) &&
                m.imports.at(name).target.name.empty(),"attribute_on_dynamic_object");
        const auto &import=m.imports.at(name);
        support.append(object({{"at",import.location.json()},{"module",import.target.module},{"symbol",view(m.text,field(f,"attribute"))},
            {"runtime_match",m.runtime_match}}));
        return call({m.imports.at(name).target.module,view(m.text,field(f,"attribute"))},arguments);
      }
      require(false,"dynamic_dispatch");
    }
    throw Unsupported{"unsupported_expression_"+std::string(tag)};
  }

  J call(const Ref &ref,const J &arguments) {
    auto resolved=index.resolve(ref);
    // An actual unshadowed standard-library import is the only way to reach a
    // math intrinsic through an attribute. Other external imports stay held.
    Ref endpoint=ref;
    for (const auto &edge:resolved.chain) {
      require(edge["runtime_match"].asBool(),"signed_dependency_import_differs");
      endpoint={edge["module"].asString(),edge["symbol"].asString()};
      support.append(edge);
    }
    if (!resolved.definition && endpoint.module=="math") {
      static const std::set<std::string> exact_math{"gcd","lcm","isqrt","factorial","comb","perm"};
      require(exact_math.contains(endpoint.name),"unsupported_math_library_call");
      return array({"intrinsic","math."+endpoint.name,arguments});
    }
    if (!resolved.definition && endpoint.module=="operator" && endpoint.name=="index")
      return array({"intrinsic","operator.index",arguments});
    require(resolved.definition,"unproved_external_or_dynamic_dependency");
    compile(*resolved.definition);
    return array({"call",key(resolved.definition->id),arguments});
  }

  J branch(const Module &m,Node node,const std::set<std::string> &local,unsigned depth) {
    auto alternatives=array();
    alternatives.append(array({expression(m,field(node,"condition"),local),
        block(m,field(node,"consequence"),local,depth+1)}));
    auto fallback=array();
    for (const auto child:children(node)) {
      if (kind(child)=="elif_clause") {
        alternatives.append(array({expression(m,field(child,"condition"),local),
            block(m,field(child,"consequence"),local,depth+1)}));
      } else if (kind(child)=="else_clause") {
        fallback=block(m,field(child,"body"),local,depth+1);
      }
    }
    return array({"branch",alternatives,fallback});
  }

  J block(const Module &m,Node body,const std::set<std::string> &local,unsigned depth=0) {
    require(present(body) && depth<12,"unsupported_control_structure");
    auto result=array();
    for (auto stmt:children(body)) {
      const auto tag=kind(stmt);
      const auto terms=children(stmt);
      require(++nodes<2000,"formula_bound_exceeded");
      if (tag=="return_statement") {
        require(terms.size()<=1,"unsupported_return");
        result.append(array({"return",terms.empty()?array({"constant",J()}):expression(m,terms[0],local)}));
      } else if (tag=="if_statement") {
        result.append(branch(m,stmt,local,depth));
      } else if (tag=="for_statement") {
        const auto target=field(stmt,"left");
        require(!present(field(stmt,"alternative")),"unsupported_loop_alternative");
        result.append(array({"for",binding(m.text,target),expression(m,field(stmt,"right"),local),
            block(m,field(stmt,"body"),local,depth+1)}));
      } else if (tag=="break_statement") {
        result.append(array({"end_scan"}));
      } else if (tag=="try_statement") {
        const auto tail=children(stmt);
        require(!tail.empty() && kind(tail[0])=="block" && tail.size()>1 &&
            std::ranges::all_of(tail.begin()+1,tail.end(),[](auto clause){
              return kind(clause)=="except_clause" &&
                  std::ranges::none_of(children(clause),[](auto term){return kind(term)=="as_pattern";});
            }),
            "unsupported_exception_control");
        // Only the normal, no-exception path is in the proposed domain. No
        // handler can run on an input admitted by this reference.
        result.append(array({"normal_path",block(m,tail[0],local,depth+1)}));
      } else if (tag=="raise_statement" && terms.size()==1 && kind(terms[0])=="identifier") {
        const auto name=view(m.text,terms[0]);
        require(!local.contains(name) && available(m,name) &&
            (name=="ValueError" || name=="TypeError" || name=="ZeroDivisionError"),"unproved_exception_effects");
        result.append(array({"refuse"}));
      } else if (tag=="raise_statement" && terms.size()==1 && kind(terms[0])=="call") {
        const auto callee=field(terms[0],"function");
        const auto name=view(m.text,callee);
        require(kind(callee)=="identifier" && !local.contains(name) && available(m,name) &&
                (name=="ValueError" || name=="TypeError" || name=="ZeroDivisionError"),"unproved_exception_effects");
        const auto args=children(field(terms[0],"arguments"));
        require(args.empty() || (args.size()==1 && kind(args[0])=="string"),"unproved_exception_effects");
        result.append(array({"refuse"}));
      } else if (tag=="pass_statement") {
        continue;
      } else if (tag=="expression_statement" && terms.size()==1) {
        const auto form=terms[0];
        if (kind(form)=="string" && !view(m.text,form).starts_with("f") && !view(m.text,form).starts_with("F")) continue;
        const auto lhs=field(form,"left"),rhs=field(form,"right");
        require(present(lhs) && present(rhs),"external_effect_or_unsupported_statement");
        if (kind(form)=="assignment") {
          require(!present(field(form,"type")),"unproved_runtime_annotation");
          result.append(array({"set",binding(m.text,lhs),expression(m,rhs,local)}));
        } else if (kind(form)=="augmented_assignment") {
          require(kind(lhs)=="identifier","external_effect_or_unsupported_statement");
          const auto name=view(m.text,lhs);
          const auto op=between(m.text,lhs,rhs);
          static const std::set<std::string> updates{"+=","-=","*=","//=","%=","&=","|=","^="};
          require(updates.contains(op),"unsupported_local_update");
          result.append(array({"update",name,op.substr(0,op.size()-1),expression(m,rhs,local)}));
        } else {
          require(false,"external_effect_or_unsupported_statement");
        }
      } else {
        throw Unsupported{"unsupported_statement_"+std::string(tag)};
      }
    }
    return result;
  }

  void find_locals(std::string_view source,Node node,std::set<std::string> &out,unsigned depth=0) {
    require(depth<64,"formula_bound_exceeded");
    const auto tag=kind(node);
    if (tag=="for_statement" || tag=="assignment" || tag=="augmented_assignment") {
      const auto lhs=field(node,"left");
      if (kind(lhs)=="identifier" || unpacking(kind(lhs))) binding(source,lhs,&out);
    }
    for (const auto child:children(node)) find_locals(source,child,out,depth+1);
  }

  void compile(const Definition &def) {
    const auto id=key(def.id);
    if (definitions.isMember(id)) return;
    require(active.size()<12 && active.insert(def.id).second,"cycles_or_dependency_bound");
    require(def.runtime_match,"signed_runtime_member_absent_or_different");
    require(kind(def.declaration)=="function_definition","class_or_non_function");
    require(ts_node_eq(def.outer,def.declaration),"decorator_effects_unproved");
    const auto &m=index.module(def.id);
    const auto header=view(m.text,def.declaration);
    require(header.starts_with("def "),"non_synchronous_definition");
    auto params=array(), defaults=array();
    std::set<std::string> local;
    bool has_default=false;
    for (const auto form:children(field(def.declaration,"parameters"))) {
      auto name=form;
      if (kind(form)=="default_parameter") {
        name=field(form,"name");
        const auto value=inert(m.text,field(form,"value"));
        require(value && !value->result.isObject(),"nonliteral_or_mutable_default");
        defaults.append(value->result);
        has_default=true;
      } else {
        require(!has_default,"unsupported_parameter_order");
      }
      require(kind(name)=="identifier" && params.size()<8,"nonpositional_or_annotated_parameters");
      const auto label=view(m.text,name);
      local.insert(label);
      params.append(label);
    }
    const auto body=field(def.declaration,"body");
    find_locals(m.text,body,local);
    auto terms=block(m,body,local);
    definitions[id]=object({{"parameters",params},{"defaults",defaults},{"body",terms}});
    support.append(object({{"at",def.location.json()},{"function",id},{"definition_sha256",sha(view(m.text,def.outer))}}));
    active.erase(def.id);
  }
};

Number integer(const J &v) {
  domain(v.isInt64() && v.asInt64()>=-limit && v.asInt64()<=limit);
  return v.asInt64();
}
J exact(__int128 value) {
  domain(value>=-limit && value<=limit);
  return J(Json::Int64(value));
}
std::string sequence_tag(const J &v) {
  domain(v.isObject() && v.size()==1);
  const auto tag=v.getMemberNames().front();
  domain((tag=="list" || tag=="tuple") && v[tag].isArray() && v[tag].size()<=64);
  return tag;
}
const J &sequence(const J &v) { return v[sequence_tag(v)]; }
bool scan_value(const J &v) { return v.isObject() && v.isMember("scan"); }
const J &items_of(const J &v) {
  if (scan_value(v)) return v["scan"];
  if (v.isObject() && v.isMember("range")) return v["range"];
  return sequence(v);
}
void bind(Frame &frame,const J &pattern,const J &value) {
  domain(!scan_value(value));
  if (pattern.isString()) {
    frame[pattern.asString()]=value;
    return;
  }
  const auto &parts=sequence(value);
  domain(parts.size()==pattern.size());
  for (unsigned i=0;i<pattern.size();++i) bind(frame,pattern[i],parts[i]);
}
bool truth(const J &v) {
  if (v.isNull()) return false;
  if (v.isBool()) return v.asBool();
  if (v.isInt64()) return integer(v)!=0;
  return !sequence(v).empty();
}
bool equal(const J &a,const J &b) {
  if ((a.isInt64() || a.isBool()) && (b.isInt64() || b.isBool()))
    return (a.isBool()?a.asBool():integer(a))==(b.isBool()?b.asBool():integer(b));
  if (value_type(a)!=value_type(b)) return false;
  if (a.isNull()) return true;
  const auto &left=sequence(a),&right=sequence(b);
  if (left.size()!=right.size()) return false;
  for (unsigned i=0;i<left.size();++i) if (!equal(left[i],right[i])) return false;
  return true;
}
std::pair<Number,Number> divide(Number a,Number b) {
  domain(b!=0);
  auto q=a/b;
  auto r=a%b;
  if (r && ((r<0)!=(b<0))) {
    --q;
    r+=b;
  }
  return {q,r};
}
J binary(const std::string &op,const J &a,const J &b) {
  if (op=="==" || op=="!=") return (op=="==")==equal(a,b);
  if (op=="is" || op=="is not") {
    domain(a.isNull() || a.isBool() || b.isNull() || b.isBool());
    const bool same=(a.isNull() && b.isNull()) || (a.isBool() && b.isBool() && a.asBool()==b.asBool());
    return (op=="is")==same;
  }
  if (op=="in" || op=="not in")
    return (op=="in")==std::ranges::any_of(sequence(b),[&](const J &v){return equal(a,v);});
  if (op=="+" && a.isObject() && b.isObject()) {
    const auto tag=sequence_tag(a);
    domain(tag==sequence_tag(b) && a[tag].size()+b[tag].size()<=64);
    auto joined=a[tag];
    for (const auto &n:b[tag]) joined.append(n);
    return object({{tag,joined}});
  }
  // Bitwise Boolean operations are intentionally withheld. Arithmetic on
  // bool/integers mixed together requires a different typed claim.
  const auto x=integer(a),y=integer(b);
  if (op=="+") return exact(__int128(x)+y);
  if (op=="-") return exact(__int128(x)-y);
  if (op=="*") return exact(__int128(x)*y);
  if (op=="//") return exact(divide(x,y).first);
  if (op=="%") return exact(divide(x,y).second);
  if (op=="**") {
    domain(y>=0 && y<=8);
    J v=exact(1);
    for (Number i=0;i<y;++i) v=exact(__int128(integer(v))*x);
    return v;
  }
  if (op=="&") return exact(x & y);
  if (op=="|") return exact(x | y);
  if (op=="^") return exact(x ^ y);
  if (op=="<<" || op==">>") {
    domain(y>=0 && y<=32);
    const auto base=Number{1}<<y;
    return op=="<<"?exact(__int128(x)*base):exact(divide(x,base).first);
  }
  if (op=="<") return x<y;
  if (op==">") return x>y;
  if (op=="<=") return x<=y;
  if (op==">=") return x>=y;
  throw Outside{};
}

J intrinsic(const std::string &name,const J &args) {
  const auto n=args.size();
  if (name=="operator.index") {
    domain(n==1);
    return exact(args[0].isBool()?args[0].asBool():integer(args[0]));
  }
  if (name=="zip") {
    auto tuples=array();
    unsigned rows=n?64:0;
    for (const auto &a:args) rows=std::min(rows,items_of(a).size());
    for (unsigned i=0;i<rows;++i) {
      auto row=array();
      for (const auto &a:args) row.append(items_of(a)[i]);
      tuples.append(object({{"tuple",row}}));
    }
    return object({{"scan",tuples}});
  }
  if (name=="enumerate") {
    domain(n==1 || n==2);
    const auto &source=items_of(args[0]);
    auto rows=array();
    const auto from=n==2?integer(args[1]):0;
    for (const auto &item:source) rows.append(object({{"tuple",array({exact(from+rows.size()),item})}}));
    return object({{"scan",rows}});
  }
  if (name=="integer.bit_length" || name=="integer.bit_count") {
    domain(n==1);
    auto x=static_cast<std::uint64_t>(std::abs(integer(args[0])));
    Number total=0;
    for (;x;x>>=1) total+=name=="integer.bit_length"?1:x&1U;
    return exact(total);
  }
  if (name=="math.gcd" || name=="math.lcm") {
    Number result=name=="math.gcd"?0:1;
    for (const auto &a:args) {
      const auto v=std::abs(integer(a));
      const auto g=std::gcd(result,v);
      result=name=="math.gcd"?g:(g?integer(exact(__int128(result/g)*v)):0);
    }
    return exact(result);
  }
  if (name=="math.isqrt") {
    domain(n==1 && integer(args[0])>=0);
    const auto a=integer(args[0]);
    Number low=0,high=std::min<Number>(a,94906266)+1;
    while (high-low>1) {
      const auto mid=(high+low)/2;
      if (__int128(mid)*mid<=a) low=mid;
      else high=mid;
    }
    return exact(low);
  }
  if (name=="math.factorial" || name=="math.comb" || name=="math.perm") {
    const bool factorial=name=="math.factorial",choose=name=="math.comb";
    domain(n==(factorial?1:2));
    const auto x=integer(args[0]),k=factorial?x:integer(args[1]);
    domain(x>=0 && x<=128 && k>=0 && k<=128);
    if (k>x) return exact(0);
    const auto count=choose?std::min(k,x-k):k;
    J value=exact(1);
    for (Number i=1;i<=count;++i) value=exact(__int128(integer(value))*(x-i+1)/(choose?i:1));
    return value;
  }
  if (name=="range") {
    domain(n>=1 && n<=3);
    const auto start=n==1?0:integer(args[0]),stop=integer(args[n==1?0:1]),step=n==3?integer(args[2]):1;
    domain(step!=0);
    auto out=array();
    for (auto i=start;step>0?i<stop:i>stop;i+=step) {
      domain(out.size()<64);
      out.append(exact(i));
    }
    // Ranges may be used as a bounded iteration source but are never exported.
    return object({{"range",out}});
  }
  if (name=="divmod") {
    domain(n==2);
    const auto [q,r]=divide(integer(args[0]),integer(args[1]));
    return object({{"tuple",array({exact(q),exact(r)})}});
  }
  if (name=="abs" || name=="bool" || name=="int" || name=="len") {
    domain(n==1);
    if (name=="abs") return exact(std::abs(integer(args[0])));
    if (name=="bool") return truth(args[0]);
    if (name=="int") return exact(args[0].isBool()?args[0].asBool():integer(args[0]));
    if ((args[0].isObject() && args[0].isMember("range"))) return exact(args[0]["range"].size());
    return exact(sequence(args[0]).size());
  }
  if (name=="min" || name=="max") {
    domain(n>0);
    const auto &items=n==1?items_of(args[0]):args;
    domain(!items.empty());
    auto v=integer(items[0]);
    for (const auto &item:items) v=name=="min"?std::min(v,integer(item)):std::max(v,integer(item));
    return exact(v);
  }
  domain(n==1);
  const auto &input=items_of(args[0]);
  if (name=="sum") {
    J total=exact(0);
    for (const auto &v:input) total=exact(__int128(integer(total))+integer(v));
    return total;
  }
  if (name=="all") return std::ranges::all_of(input,truth);
  if (name=="any") return std::ranges::any_of(input,truth);
  if (name=="list" || name=="tuple") return object({{name,input}});
  if (name=="reversed") {
    auto output=array();
    for (unsigned i=input.size();i>0;--i) output.append(input[i-1]);
    return object({{"scan",output}});
  }
  if (name=="sorted") {
    std::vector<Number> values;
    for (const auto &item:input) values.push_back(integer(item));
    std::ranges::sort(values);
    auto output=array();
    for (const auto v:values) output.append(exact(v));
    return object({{"list",output}});
  }
  // iter/reversed produce consumable ambient state. Keep them outside this IR.
  throw Outside{};
}

struct Reference {
  const J &functions;
  unsigned remaining=8000;
  void step() { domain(remaining>0); --remaining; }

  J slice(const J &v,const J &bounds,const Frame &frame) {
    const auto tag=sequence_tag(v);
    const auto &input=v[tag];
    const Number size=input.size();
    const auto skip=bounds[2].isNull()?1:integer(value(bounds[2],frame));
    domain(skip!=0);
    const auto start=[&](const J &bound,Number fallback) {
      if (bound.isNull()) return fallback;
      const auto n=integer(value(bound,frame));
      return std::clamp<Number>(n<0?n+size:n,skip<0?-1:0,skip<0?size-1:size);
    };
    const auto first=start(bounds[0],skip<0?size-1:0),last=start(bounds[1],skip<0?-1:size);
    auto out=array();
    for (Number i=first;skip<0?i>last:i<last;i+=skip) out.append(input[unsigned(i)]);
    return object({{tag,out}});
  }

  void project(const J &body,const J &clauses,unsigned depth,Frame frame,J &out) {
    step();
    if (depth==clauses.size()) {
      domain(out.size()<64);
      const auto generated=value(body,frame);
      domain(!scan_value(generated));
      out.append(generated);
      return;
    }
    const auto &clause=clauses[depth];
    if (clause[0]=="if") {
      if (truth(value(clause[1],frame))) project(body,clauses,depth+1,frame,out);
      return;
    }
    const auto source=value(clause[2],frame);
    for (const auto &item:items_of(source)) {
      bind(frame,clause[1],item);
      project(body,clauses,depth+1,frame,out);
    }
  }

  J value(const J &expr,const Frame &frame) {
    step();
    const auto op=expr[0].asString();
    if (op=="constant") return expr[1];
    if (op=="local") {
      const auto name=expr[1].asString();
      domain(frame.contains(name));
      return frame.at(name);
    }
    if (op=="choose") return value(expr[truth(value(expr[1],frame))?2:3],frame);
    if (op=="type_test") {
      const auto item=value(expr[2],frame);
      const auto type=expr[1].asString();
      if (type=="int") return item.isInt64() || item.isBool();
      if (type=="bool") return item.isBool();
      return value_type(item)==type;
    }
    if (op=="unary") {
      const auto v=value(expr[2],frame);
      const auto symbol=expr[1].asString();
      if (symbol=="not") return !truth(v);
      if (symbol=="~") return exact(~integer(v));
      return exact(symbol=="-"?-integer(v):integer(v));
    }
    if (op=="binary") {
      const auto lhs=value(expr[2],frame);
      const auto symbol=expr[1].asString();
      if (symbol=="and") return truth(lhs)?value(expr[3],frame):lhs;
      if (symbol=="or") return truth(lhs)?lhs:value(expr[3],frame);
      return binary(symbol,lhs,value(expr[3],frame));
    }
    if (op=="index") {
      const auto source=value(expr[1],frame);
      const auto &items=sequence(source);
      const auto i=integer(value(expr[2],frame));
      const auto index=i<0?i+Number(items.size()):i;
      domain(index>=0 && index<Number(items.size()));
      return items[unsigned(index)];
    }
    if (op=="slice") return slice(value(expr[1],frame),expr[2],frame);
    if (op=="collect" || op=="scan") {
      auto output=array();
      project(expr[1],expr[2],0,frame,output);
      return object({{op=="scan"?"scan":"list",output}});
    }
    if (op=="list" || op=="tuple") {
      auto values=array();
      for (const auto &part:expr[1]) {
        const auto item=value(part,frame);
        domain(!scan_value(item));
        values.append(item);
      }
      return object({{op,values}});
    }
    auto args=array();
    for (const auto &part:expr[2]) args.append(value(part,frame));
    if (op=="call") return invoke(expr[1].asString(),args);
    if (op=="intrinsic") return intrinsic(expr[1].asString(),args);
    throw Outside{};
  }

  std::optional<J> statements(const J &body,Frame &frame) {
    for (const auto &stmt:body) {
      step();
      const auto tag=stmt[0].asString();
      if (tag=="return") {
        const auto result=value(stmt[1],frame);
        domain(!scan_value(result));
        return result;
      }
      if (tag=="end_scan") throw EndScan{};
      if (tag=="refuse") throw Outside{};
      if (tag=="normal_path")
        if (auto result=statements(stmt[1],frame)) return result;
      if (tag=="set") bind(frame,stmt[1],value(stmt[2],frame));
      if (tag=="update") {
        const auto target=stmt[1].asString();
        domain(frame.contains(target));
        integer(frame.at(target));
        frame[target]=binary(stmt[2].asString(),frame.at(target),value(stmt[3],frame));
      }
      if (tag=="branch") {
        const J *selected=&stmt[2];
        for (const auto &branch:stmt[1]) {
          if (!truth(value(branch[0],frame))) continue;
          selected=&branch[1];
          break;
        }
        if (auto result=statements(*selected,frame)) return result;
      }
      if (tag=="for") {
        const auto source=value(stmt[2],frame);
        try {
          for (const auto &item:items_of(source)) {
            step();
            bind(frame,stmt[1],item);
            if (auto result=statements(stmt[3],frame)) return result;
          }
        } catch (const EndScan &) {}
      }
    }
    return {};
  }

  J invoke(const std::string &name,const J &args) {
    step();
    const auto &def=functions[name],&parameters=def["parameters"],&defaults=def["defaults"];
    const auto required=parameters.size()-defaults.size();
    domain(args.size()>=required && args.size()<=parameters.size());
    Frame frame;
    for (unsigned i=0;i<parameters.size();++i)
      bind(frame,parameters[i],i<args.size()?args[i]:defaults[i-required]);
    return statements(def["body"],frame).value_or(J());
  }
};

bool result_type(const J &value,unsigned depth=0) {
  if (depth>8) return false;
  if (value.isInt64()) return value.asInt64()>=-limit && value.asInt64()<=limit;
  if (value.isBool() || value.isNull()) return true;
  if (!value.isObject() || value.size()!=1) return false;
  const auto tag=value.getMemberNames().front();
  return (tag=="list" || tag=="tuple") && value[tag].isArray() && value[tag].size()<=64 &&
      std::ranges::all_of(value[tag],[&](const J &item){return result_type(item,depth+1);});
}

std::vector<J> vary(const J &value,unsigned depth=0) {
  if (depth>=3) return {};
  if (value.isBool()) return {J(!value.asBool())};
  if (value.isInt64()) {
    const auto old=value.asInt64();
    return {exact(old-1),exact(old+1),exact(-old),exact(0),exact(2),exact(3),exact(7),exact(16),exact(-13),exact(127)};
  }
  if (!value.isObject()) return {};
  const auto tag=value.getMemberNames().front();
  if (tag!="list" && tag!="tuple") return {};
  const auto &items=value[tag];
  std::vector<J> changed{object({{tag,array()}})};
  auto reversed=array();
  for (unsigned i=0;i<items.size();++i) reversed.append(items[items.size()-i-1]);
  changed.push_back(object({{tag,reversed}}));
  auto shortened=items;
  if (!shortened.empty()) {
    shortened.removeIndex(shortened.size()-1,nullptr);
    changed.push_back(object({{tag,shortened}}));
    auto add=items;
    if (add.size()<8) {
      add.append(items[0]);
      changed.push_back(object({{tag,add}}));
    }
  }
  for (unsigned i=0;i<items.size() && i<3;++i) {
    for (auto member:vary(items[i],depth+1)) {
      auto mutated=items;
      mutated[i]=std::move(member);
      changed.push_back(object({{tag,mutated}}));
    }
  }
  return changed;
}
}

Supported derive(const SourceIndex &index,const Definition &candidate) {
  try {
    Compiler compiler{index,object(),array(),{},0};
    compiler.compile(candidate);
    const auto id=Compiler::key(candidate.id);
    return {object({{"schema","unllm.numeric-closed-formula/1"},{"entry",id},
        {"functions",compiler.definitions},{"closure_evidence",compiler.support}}),{}};
  } catch (const Unsupported &reason) {
    return {J(),reason.reason};
  }
}

std::optional<J> expected_value(const J &proof,const J &arguments) {
  try {
    domain(arguments.isArray() && std::ranges::all_of(arguments,[](const J &item){
      return transport_value(item).has_value() && result_type(item);
    }));
    Reference ref{proof["functions"]};
    auto result=ref.invoke(proof["entry"].asString(),arguments);
    if (result_type(result)) return result;
  } catch (const Outside &) {
  } catch (const EndScan &) {}
  return {};
}

J variation_cases(const J &seed) {
  auto result=array();
  for (unsigned i=0;i<seed.size();++i) {
    for (const auto &item:vary(seed[i])) {
      auto changed=seed;
      changed[i]=item;
      result.append(changed);
    }
  }
  if (seed.size()>1) {
    auto rotated=array();
    for (unsigned i=0;i<seed.size();++i) rotated.append(seed[(i+1)%seed.size()]);
    result.append(rotated);
  }
  return result;
}

namespace {
struct NormalForm {
  const J &functions;
  std::map<std::string,J> normalized;

  using Names=std::map<std::string,unsigned>;
  J name(const J &old,Names &local) {
    if (old.isArray()) {
      auto unpacked=array();
      for (const auto &item:old) unpacked.append(name(item,local));
      return unpacked;
    }
    return local.emplace(old.asString(),local.size()).first->second;
  }

  J rewrite(const J &part,Names &local) {
    if (!part.isArray()) return part;
    const auto tag=(!part.empty() && part[0].isString())?part[0].asString():"";
    if (tag=="constant") return part;
    if (tag=="call") return array({"call",function(part[1].asString()),rewrite(part[2],local)});
    auto result=array();
    for (unsigned i=0;i<part.size();++i) {
      if (i==1 && (tag=="local" || tag=="set" || tag=="update" || tag=="for")) {
        result.append(name(part[i],local));
      } else {
        result.append(rewrite(part[i],local));
      }
    }
    return result;
  }

  J function(const std::string &key) {
    if (normalized.contains(key)) return normalized.at(key);
    Names local;
    const auto &def=functions[key];
    for (const auto &param:def["parameters"]) name(param,local);
    auto body=rewrite(def["body"],local);
    // Represent references by the normalized body digest, which keeps the
    // normalization linear even when a helper is called many times.
    return normalized.emplace(key,sha(dump(array({def["parameters"].size(),def["defaults"],body}),false))).first->second;
  }
};
}

std::string formula_identity(const J &proof) {
  NormalForm normal{proof["functions"],{}};
  return normal.function(proof["entry"].asString()).asString();
}
}
