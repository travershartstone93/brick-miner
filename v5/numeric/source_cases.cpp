#include "source_evidence.hpp"

#include <algorithm>
#include <sstream>

namespace numeric_parts::evidence {
namespace {
Node expression(Node statement) {
  const auto body=children(statement);
  if (kind(statement)=="expression_statement" && body.size()==1) return body.front();
  return statement;
}

bool valid_input(const J &values) {
  return std::ranges::all_of(values,[](const J &item){return transport_value(item).has_value();});
}

struct Context {
  Bindings imports;
  Inert values;
  std::set<std::string> shadowed;
};

Ref callable(const Module &module,std::string_view source,Node node,const Context &scope,J &chain) {
  const auto tag=kind(node);
  if (tag=="identifier") {
    const auto local=view(source,node);
    if (scope.values.contains(local) || scope.shadowed.contains(local)) return {};
    if (scope.imports.contains(local)) {
      const auto &in=scope.imports.at(local);
      chain.append(object({{"at",in.location.json()},{"module",in.target.module},{"symbol",in.target.name}}));
      return in.target;
    }
    return {module.name,local};
  }
  if (tag=="attribute") {
    const auto object=field(node,"object");
    if (kind(object)!="identifier") return {};
    const auto local=view(source,object), attribute=view(source,field(node,"attribute"));
    if (!scope.imports.contains(local) || scope.values.contains(local) || scope.shadowed.contains(local)) return {};
    const auto &binding=scope.imports.at(local);
    if (!binding.target.name.empty()) return {};
    chain.append(miner::object({{"at",binding.location.json()},{"module",binding.target.module},{"symbol",attribute}}));
    return {binding.target.module,attribute};
  }
  return {};
}

std::optional<J> arguments_at(const SourceIndex &index,const Definition &def,
                             std::string_view text,Node call,const Context &scope) {
  const auto args=children(field(call,"arguments"));
  if (args.empty() || args.size()>8) return {};
  if (std::ranges::none_of(args,[](Node arg){return kind(arg)=="keyword_argument";})) {
    auto values=array();
    for (const auto arg:args) {
      const auto item=inert(text,arg,scope.values);
      if (!item) return {};
      values.append(item->result);
    }
    return valid_input(values)?std::optional<J>(values):std::nullopt;
  }
  const auto &m=index.module(def.id);
  std::vector<std::string> parameters;
  std::vector<std::optional<J>> defaults;
  for (const auto entry:children(field(def.declaration,"parameters"))) {
    const auto name=kind(entry)=="default_parameter"?field(entry,"name"):entry;
    if (kind(name)!="identifier") return {};
    const auto v=inert(m.text,field(entry,"value"));
    parameters.push_back(view(m.text,name));
    defaults.push_back(v?std::optional<J>(v->result):std::nullopt);
  }
  std::vector<std::optional<J>> supplied(parameters.size());
  unsigned tail=0,positional=0;
  for (const auto arg:args) {
    auto value=arg;
    unsigned index;
    if (kind(arg)=="keyword_argument") {
      const auto key=view(text,field(arg,"name"));
      const auto part=std::ranges::find(parameters,key);
      if (part==parameters.end()) return {};
      index=part-parameters.begin();
      value=field(arg,"value");
    } else {
      index=positional++;
    }
    const auto v=inert(text,value,scope.values);
    if (!v || index>=supplied.size() || supplied[index]) return {};
    supplied[index]=v->result;
    tail=std::max(tail,index+1);
  }
  auto values=array();
  for (unsigned i=0;i<tail;++i) {
    if (supplied[i]) values.append(*supplied[i]);
    else if (defaults[i]) values.append(*defaults[i]);
    else return {};
  }
  return valid_input(values)?std::optional<J>(values):std::nullopt;
}

bool add(const SourceIndex &index,const Module &module,std::string_view text,Node term,Node result,
         const Context &scope,const Location &where,const char *origin,Samples &out) {
  if (kind(term)!="call") return false;
  auto trail=array();
  const auto target=callable(module,text,field(term,"function"),scope,trail);
  if (target.name.empty()) return false;
  const auto join=index.resolve(target);
  if (!join.definition || !join.definition->runtime_match ||
      !std::ranges::all_of(join.chain,[](const J &edge){return edge["runtime_match"].asBool();})) return false;
  const auto arguments=arguments_at(index,*join.definition,text,term,scope);
  if (!arguments) return false;
  const auto expected=inert(text,result,scope.values);
  if (!expected) return false;
  for (const auto &edge:join.chain) trail.append(edge);
  auto &entries=out[join.definition->id];
  const auto key=dump(*arguments,false);
  if (entries.size()<80 && !std::ranges::any_of(entries,[&](const Sample &s){
        return dump(s.arguments,false)==key && dump(s.expected,false)==dump(expected->result,false) &&
            s.origin==origin;
      })) entries.push_back({join.definition->id,where,origin,*arguments,expected->result,trail});
  return true;
}

bool doc_add(const SourceIndex &index,const Module &module,std::string_view call,Node term,std::string_view printed,
             Node result,const Context &scope,const Location &where,Samples &out) {
  const auto value=inert(printed,result,scope.values);
  if (!value) return false;
  // Attach the independent parsing of the printed RHS without feeding the
  // printout back into the call or into a text evaluator.
  if (kind(term)!="call") return false;
  const auto callee=field(term,"function");
  if (kind(callee)=="identifier" && view(call,callee)=="print" && !module.uncertain.contains("print") &&
      !module.definitions.contains("print") && !scope.imports.contains("print") &&
      !scope.shadowed.contains("print")) {
    const auto args=children(field(term,"arguments"));
    if (args.size()!=1 || kind(args.front())!="call") return false;
    term=args.front();
  }
  auto chain=array();
  const auto resolved=callable(module,call,field(term,"function"),scope,chain);
  if (resolved.name.empty()) return false;
  const auto target=index.resolve(resolved);
  if (!target.definition || !target.definition->runtime_match ||
      !std::ranges::all_of(target.chain,[](const J &e){return e["runtime_match"].asBool();})) return false;
  const auto arguments=arguments_at(index,*target.definition,call,term,scope);
  if (!arguments) return false;
  for (const auto &edge:target.chain) chain.append(edge);
  const auto signature=dump(*arguments,false);
  auto &entries=out[target.definition->id];
  if (entries.size()<80 && !std::ranges::any_of(entries,[&](const Sample &s){
        return dump(s.arguments,false)==signature && dump(s.expected,false)==dump(value->result,false) &&
            s.origin=="signed_documented_literal";
      })) entries.push_back({target.definition->id,where,"signed_documented_literal",*arguments,value->result,chain});
  return true;
}

void inert_statement(const Module &unit,std::string_view text,Node node,Context &scope) {
  Bindings introduced;
  if (read_import(unit,text,node,introduced)) {
    for (const auto &[name,target]:introduced) {
      scope.imports[name]=target;
      scope.values.erase(name);
      scope.shadowed.erase(name);
    }
    return;
  }
  node=expression(node);
  if (kind(node)!="assignment") return;
  const auto target=field(node,"left");
  if (kind(target)!="identifier") return;
  const auto name=view(text,target);
  const auto value=inert(text,field(node,"right"),scope.values);
  scope.imports.erase(name);
  scope.values.erase(name);
  scope.shadowed.insert(name);
  if (value) scope.values[name]=*value;
}

void forget_containers(Context &scope) {
  std::erase_if(scope.values,[](const auto &item){return item.second.result.isObject();});
}

void docstrings(const SourceIndex &index,const Module &module,const Parser &parser,Samples &out) {
  const auto examples=[&](Node doc) {
    if (kind(doc)!="string" || view(module.text,doc).find(">>>")==std::string::npos) return;
    std::istringstream lines(view(module.text,doc));
    unsigned line=1+ts_node_start_point(doc).row;
    std::string previous;
    unsigned previous_line=0;
    Context scope{module.imports,{},module.uncertain};
    for (std::string raw;std::getline(lines,raw);++line) {
      const auto text=trim(raw);
      if (text.starts_with(">>> ")) {
        if (!previous.empty()) forget_containers(scope);
        previous.clear();
        const auto source=text.substr(4);
        if (source.size()>512) continue;
        const auto tree=parser.read(source);
        if (!tree || ts_node_has_error(ts_tree_root_node(tree.get()))) continue;
        const auto statements=children(ts_tree_root_node(tree.get()));
        if (statements.size()!=1) continue;
        const auto stmt=statements.front();
        inert_statement(module,source,stmt,scope);
        if (kind(expression(stmt))=="call") {
          previous=source;
          previous_line=line;
        } else if (kind(expression(stmt))!="assignment" && kind(stmt)!="import_statement" &&
                   kind(stmt)!="import_from_statement") {
          scope=Context{module.imports,{},module.uncertain};
        }
        continue;
      }
      if (previous.empty()) continue;
      const auto source=std::exchange(previous,std::string{});
      if (text.empty() || text.starts_with("...") || text.size()>512) continue;
      const auto call=parser.read(source), reply=parser.read(text);
      if (!call || !reply || ts_node_has_error(ts_tree_root_node(reply.get()))) continue;
      const auto left=children(ts_tree_root_node(call.get())),right=children(ts_tree_root_node(reply.get()));
      if (left.size()==1 && right.size()==1)
        doc_add(index,module,source,expression(left[0]),text,expression(right[0]),scope,
                {module.member,module.digest,previous_line},out);
      forget_containers(scope);
    }
  };
  const auto body=children(ts_tree_root_node(module.tree.get()));
  if (!body.empty()) examples(expression(body.front()));
  for (const auto &[name,def]:module.definitions) {
    (void)name;
    const auto block=children(field(def.declaration,"body"));
    if (!block.empty()) examples(expression(block.front()));
  }
}

void assertions(const SourceIndex &index,const Module &module,Samples &out) {
  for (const auto &[name,def]:module.definitions) {
    if (!name.starts_with("test_") || kind(def.declaration)!="function_definition") continue;
    Context scope{module.imports,{},module.uncertain};
    for (auto stmt:children(field(def.declaration,"body"))) {
      if (kind(stmt)=="if_statement" || kind(stmt)=="for_statement" || kind(stmt)=="while_statement" ||
          kind(stmt)=="try_statement" || kind(stmt)=="with_statement" || kind(stmt)=="match_statement") break;
      inert_statement(module,module.text,stmt,scope);
      if (kind(stmt)!="assert_statement" || children(stmt).size()!=1) {
        if (kind(expression(stmt))!="assignment" && kind(stmt)!="import_statement" && kind(stmt)!="import_from_statement")
          forget_containers(scope);
        continue;
      }
      const auto compare=children(stmt).front();
      const auto terms=children(compare);
      if (kind(compare)!="comparison_operator" || terms.size()!=2) continue;
      const auto gap=trim(std::string_view(module.text).substr(ts_node_end_byte(terms[0]),
          ts_node_start_byte(terms[1])-ts_node_end_byte(terms[0])));
      const auto singleton=[](Node term){return kind(term)=="none" || kind(term)=="true" || kind(term)=="false";};
      if (gap!="==" && !(gap=="is" && (singleton(terms[0]) || singleton(terms[1])))) continue;
      const Location at{module.member,module.digest,1U+ts_node_start_point(stmt).row};
      if (!add(index,module,module.text,terms[0],terms[1],scope,at,"signed_test_literal_assertion",out))
        add(index,module,module.text,terms[1],terms[0],scope,at,"signed_test_literal_assertion",out);
      forget_containers(scope);
    }
  }
}
}

Samples extract_samples(const SourceIndex &index,const Parser &parser) {
  Samples out;
  for (const auto &[name,module]:index.modules()) {
    (void)name;
    docstrings(index,module,parser,out);
    if (module.member.find("/tests/")!=std::string::npos || Path(module.member).filename().string().starts_with("test_"))
      assertions(index,module,out);
  }
  return out;
}
}
