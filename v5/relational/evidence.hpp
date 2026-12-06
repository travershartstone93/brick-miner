#pragma once
#include "common.hpp"

#include <optional>
#include <string_view>

namespace relational {
using namespace miner;

using Members=std::map<std::string,std::string>;
struct Origin {
  std::string member, digest;
  unsigned line = 0;
  J json() const;
};
struct Readout {
  J source, declarations;
  Members members;
  J sources;
};

Path pinned(const J &pin,std::uint64_t byte_limit=160*1024*1024);
J pin(const Path &path);
void publish(const Path &path,const J &value);
Readout authenticate(const J &plan);

std::string trim(std::string_view data);
std::string lower(std::string value);
std::vector<std::string> split(std::string_view data,char separator);
std::vector<std::string> lines(std::string_view data);

struct Type {
  std::string base;
  std::vector<Type> arguments;
  std::string name() const;
  bool operator==(const Type &) const = default;
};

struct Literal {
  Type type;
  J value;
};
struct Invocation {
  std::string name;
  std::vector<Literal> arguments;
};
using Scope=std::map<std::string,Literal>;
struct Projection {
  std::vector<std::optional<Invocation>> calls;
  std::vector<std::optional<Literal>> anchors;
  bool require_anchor=false;
};
std::optional<std::vector<Projection>> select(std::string_view statement);
std::optional<Invocation> example(std::string_view expression);
std::optional<J> output_value(const Type &type,std::string_view field,char slt_type);
bool transport_supported(const Type &type);
unsigned signed_width(const Type &type);

struct Signature {
  std::vector<Type> arguments;
  Type result;
  std::string callback;
  Origin origin;
  bool has_bind;
  J json() const;
};
struct Factory {
  J census;
  std::vector<Signature> signatures;
  J effects;
  J typed_examples;
};

Factory verify_factory(const Members &members,const J &row);
struct SQLRecord {
  Origin origin;
  std::string header, statement, format;
  std::vector<std::vector<std::string>> rows;
  std::string failure;
  bool error=false;
};
std::vector<SQLRecord> sql_records(const std::string &member,std::string_view contents,J &losses);
void count(J &object,const std::string &key);
}
