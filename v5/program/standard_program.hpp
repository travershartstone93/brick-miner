#pragma once
#include "followthrough.hpp"

namespace miner::program::followthrough {
bool standard_registration_profile(const Archive &archive);
J standard_program_parts(const Release &provider, Cache &cache, const J &screen,
                         const J &plan, const Path &work);

namespace standard {
struct Form {
  enum Kind { atom, text, list, vector, bits, character, quote, complex, opaque };
  Kind kind;
  std::string token;
  std::vector<Form> arguments;
  unsigned line;
};
std::vector<Form> read_forms(const std::string &source);
std::optional<J> literal(const Form &form, bool quoted = false);
using Bindings = std::map<std::string,J>;
std::optional<J> static_value(const Form &form, const Bindings &bindings);
std::string lisp_value(const J &value);
std::string shape(const J &value);
J observe(const Path &binary, const Path &image, const J &libraries, const Path &work,
          const J &requests, J &receipt);
}
}
