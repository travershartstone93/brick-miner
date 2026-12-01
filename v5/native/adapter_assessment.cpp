#include "adapter_assessment.hpp"
#include "pilot.hpp"
#include <algorithm>
#include <cctype>
#include <sstream>

namespace v5 {
using namespace miner;
namespace {
std::string trim_type(const std::string &text) {
  const auto first = text.find_first_not_of(" \t");
  return first == text.npos ? std::string() : text.substr(first, text.find_last_not_of(" \t") - first + 1);
}
} // namespace

std::optional<FlatCPrototype> flat_c_prototype(const std::string &signature) {
  const auto opening = signature.find('(');
  if (opening == signature.npos || !signature.ends_with(')'))
    return {};
  const auto returned = trim_type(signature.substr(0, opening));
  const auto arguments = trim_type(signature.substr(opening + 1, signature.size() - opening - 2));
  if (returned.empty() || arguments.empty() || arguments.find_first_of("()[]") != arguments.npos)
    return {};
  Strings parameters;
  if (arguments != "void") {
    std::istringstream list(arguments);
    for (std::string type; std::getline(list, type, ',');)
      parameters.push_back(trim_type(type));
    if (arguments.ends_with(',') || std::any_of(parameters.begin(), parameters.end(),
          [](const auto &type) { return type.empty() || type == "..."; }))
      return {};
  }
  return FlatCPrototype{returned,parameters};
}

namespace {

std::string type_key(std::string type) {
  std::erase_if(type, [](unsigned char c) { return std::isspace(c); });
  return type;
}

bool constant_byte_pointer(const std::string &type) {
  const auto key = type_key(type);
  return key == "constunsignedchar*" || key == "constvoid*";
}

J assess_declaration(const J &declaration, const std::string &algorithm) {
  const auto signature = declaration["signature"].asString();
  auto evidence = object({{"sha256",compact_hash(declaration)}});
  for (const auto *key : {"symbol","kind","signature","member","member_sha256","line","line_sha256"})
    evidence[key] = declaration[key];
  auto result = object({{"declaration",evidence},{"shape","unrecognized_prototype"},
      {"direct_file_digest_established",false}, {"one_shot_review_candidate",false},
      {"unknown",array({"primitive contract outside the supported prototype forms"})}});
  if (declaration["kind"] != "Function") {
    result["shape"] = "outside_flat_c_function_scope";
    return result;
  }
  const auto prototype = flat_c_prototype(signature);
  if (!prototype)
    return result;
  const auto &[returned, parameters] = *prototype;
  auto spans = array(), writable = array();
  for (unsigned i = 0; i < parameters.size(); ++i) {
    if (i + 1 < parameters.size() && constant_byte_pointer(parameters[i]) && type_key(parameters[i + 1]) == "size_t")
      spans.append(object({{"pointer_index",i},{"length_index",i + 1}}));
    if (type_key(parameters[i]) == "unsignedchar*")
      writable.append(i);
  }
  const bool one_shot_shape = parameters.size() == 3 && constant_byte_pointer(parameters[0]) &&
      type_key(parameters[1]) == "size_t" && type_key(parameters[2]) == "unsignedchar*" &&
      type_key(returned) == "unsignedchar*";
  auto symbol = declaration["symbol"].asString();
  std::transform(symbol.begin(), symbol.end(), symbol.begin(),
      [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  result["shape"] = one_shot_shape ? "byte_span_and_output_buffer" :
      parameters.empty() ? "no_input_parameters" :
      !spans.empty() ? "byte_span_without_one_shot_output_shape" : "no_byte_span_parameters";
  result["one_shot_review_candidate"] = one_shot_shape && symbol == algorithm;
  result["abi"] = object({{"return_type",returned},{"parameters",string_array(parameters)},
      {"candidate_byte_spans",spans},{"writable_byte_pointer_indices",writable},
      {"index_base",0},{"pointer_roles","inferred from types for review"}});
  auto unknown = array({"actual digest behavior", "return and error semantics", "resource limits and external effects"});
  if (!spans.empty())
    unknown.append("input extent, null and empty input rules");
  if (!writable.empty())
    unknown.append("writable buffer extent and overlap rules");
  if (type_key(returned).ends_with('*'))
    unknown.append("returned pointer ownership and lifetime");
  if (!one_shot_shape)
    unknown.append("whether companion calls or state are required");
  result["unknown"] = std::move(unknown);
  return result;
}
} // namespace

J assess_file_digest_adapters(const J &task, const J &roles, const J &declarations, const J &documentation) {
  const auto &input = task["input"], &output = task["output"];
  const auto port = output["port"].asString();
  constexpr std::string_view suffix = "_hex";
  if (task["version"] != "unllm.semantic-task/1" || task["input_type"] != "application/octet-stream" ||
      task["output_type"] != "text/plain" || !task["parameters"].empty() ||
      input.size() != 3 || output.size() != 3 || input["port"] != "raw_file_bytes" ||
      input["role"] != "whole_file_raw_bytes" || input["cardinality"] != "singleton" ||
      output["cardinality"] != "singleton" || !port.ends_with(suffix) || port.size() <= suffix.size())
    return {};
  const auto algorithm = port.substr(0, port.size() - suffix.size());
  if (output["role"] != "whole_file_" + algorithm)
    return {};

  const auto &input_meaning = roles[input["role"].asString()], &output_meaning = roles[output["role"].asString()];
  check(input_meaning.isString() && output_meaning.isString(),
        "Missing admitted file digest role descriptions");
  const bool lower_hex = output_meaning.asString().find("lowercase hexadecimal") != std::string::npos;
  auto candidates = array();
  const auto &manuals = documentation["callables"];
  check(documentation.isNull() || (manuals.isArray() && manuals.size() == declarations.size()),
        "Packaged documentation differs from ranked declaration count");
  for (Json::ArrayIndex i = 0; i < declarations.size(); ++i) {
    auto candidate = assess_declaration(declarations[i], algorithm);
    if (!documentation.isNull()) {
      const auto &manual = manuals[i];
      check(manual["declaration_sha256"] == candidate["declaration"]["sha256"],
            "Crossed callable documentation assessment");
      auto unknown = array();
      for (const auto *category : {"buffer", "ownership", "return", "interaction"})
        if (manual["claims"][category].empty())
          unknown.append(category);
      candidate["prototype_unknown"] = candidate["unknown"];
      candidate.removeMember("unknown");
      candidate["upstream_documentation"] = object({{"state",manual["state"]},{"page",manual["page"]},
          {"record_sha256",compact_hash(manual)},{"claims",manual["claims"]},{"unknown_categories",unknown}});
    }
    candidates.append(std::move(candidate));
  }
  return object({{"schema","unllm.static-adapter-assessment/1"},{"state","review_required"},
      {"algorithm_requested",algorithm},{"typed_task_sha256",compact_hash(task)},
      {"role_contracts",object({{"input",input_meaning},{"output",output_meaning}})},
      {"caller_obligations",array({
          object({{"id","read_complete_file_bytes"},{"state","required_unqualified"},
              {"contract",input_meaning},{"unknown","supported size, buffering strategy and file read limits"}}),
          object({{"id","encode_digest_hex"},{"state","required_unqualified"},{"contract",output_meaning},
              {"letter_case",lower_hex ? "lowercase" : "unknown"},
              {"unknown","primitive output extent and binding to the text representation"}}),
          object({{"id","handle_failures"},{"state","required_unqualified"},
              {"contract","Keep open, read, digest and output failures distinguishable from a successful digest."},
              {"unknown","reporting policy for missing and unreadable files, short reads, limits and primitive failure"}})
        })},
      {"ranked_primitive_assessments",candidates},{"whole_file_adapter_established",false},
      {"implementation_reuse_established",false},{"qualification_authorized",false},{"staging_authorized",false}});
}
} // namespace v5
