#include "family_semantics.hpp"
#include "family_batch.hpp"
#include "retained_import.hpp"
#include "digest_qualification.hpp"
#include <algorithm>

namespace v5 {
namespace {
constexpr auto position_unit = "zero_based_record_position";
constexpr auto position_definition = "Zero-based position in the input record sequence. A role may designate the past-end position.";
constexpr auto witness_scope = "Pinned bounded direct observations and separately checked ordinary output. No formal generalization.";

struct Meaning {
  const char *role, *definition, *operator_id;
};

Meaning meaning(const J &form, const J &reference) {
  if (form == "two-iterator-position") {
    if (reference == "maximum")
      return {"first_maximum_record_position",
              "Position of the first lexicographically greatest stored byte record. Empty input returns zero.",
              "first_lexicographic_maximum"};
    if (reference == "equal-neighbors")
      return {"first_adjacent_equal_pair_position",
              "Position of the start of the first adjacent pair of byte-identical records. With no pair, return the input record count.",
              "first_adjacent_equality"};
  }
  if (form == "bytearray-transform") {
    if (reference == "lower")
      return {"ascii_lowercased_record_sequence","ASCII uppercase letters changed to lowercase within each input record.","ascii_lowercase"};
    if (reference == "upper")
      return {"ascii_uppercased_record_sequence","ASCII lowercase letters changed to uppercase within each input record.","ascii_uppercase"};
    if (reference == "collapse")
      return {"ascii_whitespace_collapsed_record_sequence","ASCII whitespace trimmed from both ends of each record, with internal runs changed to one space.","ascii_whitespace_collapse"};
  }
  throw std::runtime_error("No reviewed semantics for this observed reference operation");
}

J port(const char *role, const char *cardinality, const char *unit = nullptr) {
  return object({{"role",role},{"role_status","observed"},
      {"cardinality",cardinality},{"cardinality_status","observed"},
      {"unit",unit ? J(unit) : J()},{"unit_status",unit ? "observed" : "not-applicable"}});
}

bool byte_less(const std::string &a, const std::string &b) {
  return std::lexicographical_compare(a.begin(),a.end(),b.begin(),b.end(),
      [](unsigned char first, unsigned char second) { return first < second; });
}

bool ascii_folded_less(std::string a, std::string b) {
  const auto fold = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 'a' - 'A') : c; };
  for (auto &c : a) c = fold(c);
  for (auto &c : b) c = fold(c);
  return byte_less(a,b);
}

J prove_positions(const J &cases, const J &observed, bool maximum) {
  auto witnesses = object();
  for (Json::ArrayIndex i=0; i<cases.size(); ++i) {
    const auto text = strings(cases[i]["records"]);
    const auto &out = observed[i];
    check(out.isArray() && out.size() == 1 && out[0u].isUInt64(),
          "Position result must be one nonnegative integer");
    const auto index = out[0u].asUInt64();
    auto matches = std::vector<std::size_t>{};
    if (maximum) {
      for (std::size_t j=0; j<text.size(); ++j) {
        if (matches.empty() || byte_less(text[matches.front()],text[j]))
          matches = {j};
        else if (text[matches.front()] == text[j])
          matches.push_back(j);
      }
    } else {
      for (std::size_t j=1; j<text.size(); ++j)
        if (text[j-1] == text[j])
          matches.push_back(j-1);
    }
    const auto expected = matches.empty() ? (maximum ? 0u : text.size()) : matches.front();
    check(index == expected,"Recorded output contradicts the derived first-position boundary");
    if (text.empty())
      witnesses["empty_input"] = i;
    if (matches.size() > 1)
      witnesses["first_among_multiple_matches"] = i;
    if (!text.empty() && matches.empty())
      witnesses["nonempty_no_match"] = i;
    if (index > 0 && !matches.empty())
      witnesses["nonzero_result"] = i;
    if (maximum && !text.empty()) {
      const auto folded = std::distance(text.begin(),std::max_element(text.begin(),text.end(),ascii_folded_less));
      if (index != static_cast<Json::UInt64>(folded))
        witnesses["byte_order_discriminates_ascii_folded_order"] = i;
    }
  }
  check(witnesses.isMember("empty_input") && witnesses.isMember("first_among_multiple_matches") &&
        witnesses.isMember("nonzero_result") && witnesses.isMember(maximum ?
            "byte_order_discriminates_ascii_folded_order" : "nonempty_no_match"),
        "Missing a distinguishing position or sentinel observation");
  return object({{"witness_cases",witnesses},{"position_origin",0},{"multiple_matches","first"},
      {"empty_result",0},{"nonempty_no_match",maximum ? "not-applicable" : "input_record_count"},
      {"comparison",maximum ? "lexicographic_stored_bytes" : "adjacent_stored_byte_equality"}});
}

void insert_term(J &terms, const std::string &name, const std::string &definition) {
  if (terms.isMember(name))
    check(terms[name] == definition,"Semantic vocabulary collision: " + name);
  else
    terms[name] = definition;
}
} // namespace

namespace {
bool guarded_digest(const J &facts) {
  return facts["operator"] == "bounded_record_digest" &&
      facts["relation"] == object({{"kind","map_each_record"},{"order","input"}}) &&
      dump(facts["input_restriction"]) == dump(object({{"status","declared_by_adapter"},
          {"discharge_required",true},{"argument_index",0},{"domain",object({{"max_bytes",4096}})}}));
}

J derive_digest_semantics(const Path &evidence, const J &result) {
  const auto grant = load(evidence.parent_path() / "grant.json");
  verify_digest_ordinary_member(evidence,result,grant);
  const auto scope = load(evidence / "scope.json");
  const auto algorithm = scope["algorithm"].asString();
  const auto output_role = "record_" + algorithm + "_lowercase_hex";
  auto pins = object();
  for (const auto *name : {"adapter.hpp","result.json","scope.json","inference.json","cases.json",
                           "standalone.json","integration.json","tested-programs.json","terminal-checkpoint.json",
                           "main.cpp","component.hpp","resolved-runtime.txt"})
    pins[name] = digest(evidence / name);
  return object({{"schema",family_semantics_version},{"operator","bounded_record_digest"},
      {"relation",object({{"kind","map_each_record"},{"order","input"}})},
      {"input",port("ordered_text_records","sequence")},
      {"output",port(output_role.c_str(),"per_input_item")},
      {"output_role_definition","The lowercase hexadecimal " + algorithm + " digest of one byte record."},
      {"observation_scope",witness_scope},{"witness_sha256",pins},
      {"input_restriction",object({{"status","declared_by_adapter"},{"discharge_required",true},
          {"argument_index",0},{"domain",object({{"max_bytes",scope["input"]["max_bytes_per_record"]}})}})}});
}
} // namespace

J derive_family_semantics(const Path &evidence) {
  const auto result = load(evidence / "result.json");
  if (result["declaration"]["form"] == digest_ordinary_form)
    return derive_digest_semantics(evidence,result);
  const auto &profile = result["profile"];
  const auto inference = load(evidence / "inference.json");
  const auto cases = load(evidence / "cases.json");
  const auto direct = load(evidence / "standalone.json");
  const auto ordinary = load(evidence / "integration.json");
  const auto &form = result["declaration"]["form"], &ref = profile["reference"];
  const auto &observed = direct["observations"], &arms = ordinary["arms"];
  check(result["disposition"] == "ordinary-qualified" && inference["signature_family"] == form,
        "Missing qualified family observation");
  verify_family_observation(inference,profile);
  verify_family_adapter(result,bytes(evidence / "adapter.hpp"));
  check(inference["observed"]["observations"] == observed &&
        cases.size() == observed.size() && cases.size() == inference["inputs"].size() &&
        !cases.empty() && cases.size() == arms["staged"]["observations"].size() &&
        arms["baseline"]["plans"] == 0 && arms["removed"]["plans"] == 0 &&
        arms["staged"]["plans"] == 1,
        "Independent and ordinary case evidence does not align");
  const bool position = form == "two-iterator-position";
  const auto description = meaning(form,ref);
  auto proof = object({{"schema",family_semantics_version},{"operator",description.operator_id},
      {"output_role_definition",description.definition},{"observation_scope",witness_scope},
      {"input",port("ordered_text_records","sequence")},
      {"output",port(description.role,position ? "singleton" : "per_input_item",position ? position_unit : nullptr)},
      {"input_restriction",position ?
          object({{"domain","finite_ordered_byte_records"},{"status","declared"},{"discharge_required",false}}) :
          object({{"domain","ascii_byte_records"},{"status","declared_by_adapter"},{"discharge_required",true},
                  {"invalid_input_behavior","unobserved_in_the_frozen_case_set"}})}});
  bool empty = false, multiple = false;
  for (Json::ArrayIndex i=0; i<cases.size(); ++i) {
    const auto &input = cases[i]["records"];
    check(input.isArray() && input == inference["inputs"][i]["records"] &&
          cases[i]["input"] == inference["inputs"][i]["input"] && cases[i]["json"] == observed[i] &&
          !cases[i]["reject"].asBool(),"Case input, observation or reference crossed its frozen scope");
    empty |= input.empty();
    multiple |= input.size() > 1;
    if (!position)
      check(observed[i].isArray() && observed[i].size() == input.size(),
            "Text observation contradicts one result per input record");
  }
  check(empty && multiple,"Cardinality needs empty and multi-record observations");
  if (position)
    proof["boundary"] = prove_positions(cases,observed,ref == "maximum");
  auto pins = object();
  for (const auto *name : {"adapter.hpp","result.json","inference.json","cases.json","standalone.json","integration.json"})
    pins[name] = digest(evidence / name);
  proof["witness_sha256"] = pins;
  return proof;
}

void extend_family_vocabulary(J &vocabulary, const J &facts) {
  check(facts["input_restriction"]["discharge_required"] == false || guarded_digest(facts),
        "Restricted observations cannot extend the ordinary selector");
  insert_term(vocabulary["roles"],facts["output"]["role"].asString(),facts["output_role_definition"].asString());
  if (facts["output"]["unit"] == position_unit)
    insert_term(vocabulary["units"],position_unit,position_definition);
}

J family_semantic_ports(const J &contract, const J &raw, const J &facts, const std::string &citation) {
  check(facts["input_restriction"]["discharge_required"] == false || guarded_digest(facts),
        "Refinement lacks a supported ordinary input-discharge path");
  auto result = array();
  const auto id = raw["id"].asString();
  for (const auto *direction : {"input","output"}) {
    auto row = facts[direction];
    row["provider"] = contract["provider_id"];
    row["binding"] = id;
    row["direction"] = direction;
    row["contract_hash"] = sha(dump(contract));
    row["detail"] = facts["observation_scope"];
    // The ordinary reader accepts direct evidence files and named fragments.
    // The fragment itself carries the nested witness digests for producer replay.
    row["evidence"] = array({citation.empty() ? std::string(reviewed_family_semantics) + "#" + id : citation});
    result.append(row);
  }
  return result;
}

void verify_family_semantic_port(const Path &package, const J &port, const J &contract, const J &raw) {
  const auto id = raw["id"].asString();
  const auto declarations = load(package / reviewed_family_semantics);
  const auto &reviewed = declarations[id];
  check(declarations["schema"] == family_semantics_version &&
        reviewed["disposition"] == "selectable" &&
        reviewed["binding"] == raw && reviewed["contract_sha256"] == sha(dump(contract)),
        "Semantic evidence does not bind the exact qualified member");
  if (reviewed["retained_import"] == current_import_record) {
    const auto record = load(project_file(package,current_import_record));
    const auto &scope = record["requested_scope"], &facts = record["facts"];
    const auto &entry = record["exact_entry"], &identity = entry["binding"];
    check(record["schema"] == "unllm.current-contract-import/1" &&
          scope["binding"] == identity && identity["key"]["binding_id"] == id &&
          identity["binding_sha256"] == compact_hash(raw) &&
          identity["contract_sha256"] == sha(dump(contract)) &&
          digest(project_file(package,entry["contract"].asString())) == identity["contract_sha256"].asString() &&
          record["request_sha256"] == compact_hash(scope) &&
          record["authority"]["status"] == "approved" &&
          record["observation"]["status"] == "observed" &&
          scope["observation_sha256"] == compact_hash(record["observation"]) &&
          facts["relation"] == record["observation"]["relation"] &&
          dump(facts) == dump(reviewed["facts"]) &&
          record["original_postcondition_evidence"] == contract["claims"]["postconditions"]["evidence"],
          "Retained semantic evidence differs from the admitted scope");
    const auto original = load(project_file(package,record["review"].asString()));
    const auto expected = family_semantic_ports(contract,raw,facts);
    for (const auto &projected : expected) {
      unsigned matches = 0;
      for (auto proposed : original["proposed_ports"])
        if (proposed["direction"] == projected["direction"]) {
          proposed["evidence"] = projected["evidence"];
          proposed["detail"] = projected["detail"];
          matches += proposed == projected;
        }
      check(matches == 1,"Retained observations differ from the projected semantic fields");
    }
    check(digest(project_file(package,record["review"].asString())) == scope["current_review_sha256"].asString() &&
          scope["ordered_ports_sha256"] == compact_hash(original["proposed_ports"]) &&
          std::count(expected.begin(),expected.end(),port) == 1,
          "Retained review or projected semantic port changed");
    return;
  }
  const auto evidence = project_file(package,"evidence/family-batch/" + id);
  const auto facts = derive_family_semantics(evidence);
  const auto expected = family_semantic_ports(contract,raw,facts);
  check(dump(facts) == dump(reviewed["facts"]) &&
        std::count(expected.begin(),expected.end(),port) == 1,
        "Derived family annotation disagrees with the projected fact");
}
} // namespace v5
