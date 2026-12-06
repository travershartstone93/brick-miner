#pragma once
#include "common.hpp"

#include <tree_sitter/api.h>
#include <memory>
#include <functional>
#include <utility>

namespace numeric_parts::evidence {
using namespace miner;

Path pinned(const J &value, std::uint64_t limit=128*1024*1024);
J pin(const Path &file);
J pinned_json(const J &value, std::uint64_t limit=32*1024*1024);
void publish(const Path &file, const J &value);
using Files = std::map<std::string,std::string>;
Files archive_members(const Path &archive, const std::function<bool(std::string_view)> &select);
std::string archive_member(const Path &archive,const std::string &member);
J authenticate(const J &registry,const J &census,const J &capsule);
void authenticate_grammar(const J &proof);

struct TreeDelete {
  void operator()(TSTree *tree) const { if (tree) ts_tree_delete(tree); }
};
using Tree=std::unique_ptr<TSTree,TreeDelete>;
class Parser {
  void *library_ = nullptr;
  TSParser *parser_ = nullptr;
public:
  explicit Parser(const Path &path);
  Parser(const Parser &) = delete;
  Parser &operator=(const Parser &) = delete;
  ~Parser();
  Tree read(std::string_view source) const;
};

using Node=TSNode;
bool present(Node node);
std::string_view kind(Node node);
Node field(Node node,std::string_view name);
std::vector<Node> children(Node node);
std::string trim(std::string_view value);
std::string view(std::string_view source,Node node);

struct Ref {
  std::string module,name;
  auto operator<=>(const Ref &) const = default;
};

struct Location {
  std::string member,digest;
  unsigned line;
  J json() const;
};

struct Binding {
  Ref target;
  Location location;
};

struct Definition {
  Ref id;
  Location location;
  Node declaration, outer;
  bool runtime_match;
};

struct Module {
  std::string name,member,text,digest;
  bool package, runtime_match;
  Tree tree;
  std::map<std::string,Binding> imports;
  std::map<std::string,Definition> definitions;
  std::set<std::string> uncertain;
  bool wildcard_import=false;
};

struct Resolution {
  const Definition *definition = nullptr;
  J chain = array();
};

class SourceIndex {
  std::map<std::string,Module> modules_;
public:
  SourceIndex(Files files,const std::string &root,const J &installed,const Parser &parser);
  const std::map<std::string,Module> &modules() const { return modules_; }
  const Module &module(const Ref &id) const { return modules_.at(id.module); }
  Resolution resolve(Ref ref) const;
};

using Bindings=std::map<std::string,Binding>;
bool read_import(const Module &context,std::string_view source,Node node,Bindings &bindings);

struct Value {
  J transport;
  J result;
};

using Inert=std::map<std::string,Value>;
std::optional<Value> inert(std::string_view source,Node node,const Inert &locals={},unsigned depth=0);
std::optional<J> transport_value(const J &value);
std::string value_type(const J &node);

struct Sample {
  Ref id;
  Location location;
  std::string origin;
  J arguments, expected, import_chain;
};
using Samples=std::map<Ref,std::vector<Sample>>;
Samples extract_samples(const SourceIndex &index,const Parser &parser);

struct Supported {
  J proof;
  std::string refusal;
};
Supported derive(const SourceIndex &index,const Definition &candidate);
std::string formula_identity(const J &proof);
std::optional<J> expected_value(const J &proof,const J &arguments);
J variation_cases(const J &seed);
}
