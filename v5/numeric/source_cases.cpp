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
};

Ref callable(const Module &module,std::string_view source,Node node,const Context &scope,J &chain) {
  const auto tag=kind(node);
  if (tag=="identifier") {
    const auto local=view(source,node);
    if (scope.values.contains(local)) return {};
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
    if (!scope.imports.contains(local) || scope.values.contains(local)) return {};
    const auto &binding=scope.imports.at(local);
    if (!binding.target.name.empty()) return {};
    chain.append(miner::object({{"at",binding.location.json()},{"module",binding.target.module},{"symbol",attribute}}));
    return {binding.target.module,attribute};
  }
  return {};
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
  const auto args=children(field(term,"arguments"));
  if (args.empty() || args.size()>8) return false;
  auto arguments=array();
  for (const auto form:args) {
    const auto item=inert(text,form,scope.values);
    if (!item) return false;
    arguments.append(item->result);
  }
  if (!valid_input(arguments)) return false;
  const auto expected=inert(text,result,scope.values);
  if (!expected) return false;
  for (const auto &edge:join.chain) trail.append(edge);
  auto &entries=out[join.definition->id];
  const auto key=dump(arguments,false);
  if (entries.size()<80 && !std::ranges::any_of(entries,[&](const Sample &s){
        return dump(s.arguments,false)==key && dump(s.expected,false)==dump(expected->result,false) &&
            s.origin==origin;
      })) entries.push_back({join.definition->id,where,origin,arguments,expected->result,trail});
  return true;
}

bool doc_add(const SourceIndex &index,const Module &module,std::string_view call,Node term,std::string_view printed,
             Node result,const Context &scope,const Location &where,Samples &out) {
  const auto value=inert(printed,result,scope.values);
  if (!value) return false;
  // Attach the independent parsing of the printed RHS without feeding the
  // printout back into the call or into a text evaluator.
  if (kind(term)!="call") return false;
  auto chain=array();
  const auto resolved=callable(module,call,field(term,"function"),scope,chain);
  if (resolved.name.empty()) return false;
  const auto target=index.resolve(resolved);
  if (!target.definition || !target.definition->runtime_match ||
      !std::ranges::all_of(target.chain,[](const J &e){return e["runtime_match"].asBool();})) return false;
  auto arguments=array();
  for (const auto node:children(field(term,"arguments"))) {
    const auto arg=inert(call,node,scope.values);
    if (!arg || arguments.size()>=8) return false;
    arguments.append(arg->result);
  }
  if (arguments.empty() || !valid_input(arguments)) return false;
  for (const auto &edge:target.chain) chain.append(edge);
  const auto signature=dump(arguments,false);
  auto &entries=out[target.definition->id];
  if (entries.size()<80 && !std::ranges::any_of(entries,[&](const Sample &s){
        return dump(s.arguments,false)==signature && dump(s.expected,false)==dump(value->result,false) &&
            s.origin=="signed_documented_literal";
      })) entries.push_back({target.definition->id,where,"signed_documented_literal",arguments,value->result,chain});
  return true;
}

void inert_statement(const Module &unit,std::string_view text,Node node,Context &scope) {
  if (read_import(unit,text,node,scope.imports)) return;
  node=expression(node);
  if (kind(node)!="assignment") return;
  const auto target=field(node,"left");
  if (kind(target)!="identifier") return;
  const auto name=view(text,target);
  const auto value=inert(text,field(node,"right"),scope.values);
  scope.imports.erase(name);
  scope.values.erase(name);
  if (value) scope.values[name]=*value;
}

void docstrings(const SourceIndex &index,const Module &module,const Parser &parser,Samples &out) {
  const auto examples=[&](Node doc) {
    if (kind(doc)!="string" || view(module.text,doc).find(">>>")==std::string::npos) return;
    std::istringstream lines(view(module.text,doc));
    unsigned line=1+ts_node_start_point(doc).row;
    std::string previous;
    unsigned previous_line=0;
    Context scope{module.imports,{}};
    for (std::string raw;std::getline(lines,raw);++line) {
      const auto text=trim(raw);
      if (text.starts_with(">>> ")) {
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
    Context scope{module.imports,{}};
    for (auto stmt:children(field(def.declaration,"body"))) {
      inert_statement(module,module.text,stmt,scope);
      if (kind(stmt)!="assert_statement" || children(stmt).size()!=1) continue;
      const auto compare=children(stmt).front();
      const auto terms=children(compare);
      if (kind(compare)!="comparison_operator" || terms.size()!=2) continue;
      const auto gap=trim(std::string_view(module.text).substr(ts_node_end_byte(terms[0]),
          ts_node_start_byte(terms[1])-ts_node_end_byte(terms[0])));
      if (gap!="==") continue;
      const Location at{module.member,module.digest,1U+ts_node_start_point(stmt).row};
      if (!add(index,module,module.text,terms[0],terms[1],scope,at,"signed_test_literal_assertion",out))
        add(index,module,module.text,terms[1],terms[0],scope,at,"signed_test_literal_assertion",out);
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
