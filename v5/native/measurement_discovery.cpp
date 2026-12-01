#include "measurement_discovery.hpp"
#include "upstream_documentation.hpp"
#include "pilot.hpp"
#include <limits>
#include <regex>
#include <sstream>
#include <tuple>

namespace v5 {
namespace {
constexpr unsigned max_witnesses = 12;
constexpr unsigned alias_window = 96;

using Lines = std::vector<std::string>;
Lines lines_of(const std::string &text) {
  std::istringstream in(text);
  Lines result(1); // Physical source lines are one-based.
  for (std::string line; std::getline(in, line);)
    result.push_back(std::move(line));
  return result;
}

const std::string &at(const Lines &lines, unsigned number) {
  check(number > 0 && number < lines.size(), "Measured API source line outside header");
  return lines[number];
}

std::string range_extent(const std::string &end) {
  static const std::regex expression(R"(\{\s*return\s+begin\(\)\s*\+\s*([A-Za-z_][A-Za-z0-9_]*)\(\);\s*\}\s*$)");
  std::smatch match;
  return std::regex_search(end, match, expression) ? match[1].str() : "";
}

std::string iterator_alias(const J &method) {
  static const std::regex prototype(R"(([A-Za-z_][A-Za-z0-9_]*) \(\) const(?: noexcept)?)");
  const auto signature = method["signature"].asString();
  std::smatch match;
  return std::regex_match(signature, match, prototype) ? match[1].str() : "";
}

bool integer_extent(const J &method) {
  static const std::regex prototype(R"((?:qsizetype|size_t|std::size_t|ptrdiff_t|std::ptrdiff_t|int|unsigned int|long|unsigned long) \(\) const(?: noexcept)?)");
  return std::regex_match(method["signature"].asString(), prototype);
}

unsigned char_alias_line(const Lines &lines, unsigned begin, const std::string &alias) {
  const std::regex declaration("^\\s*(?:typedef\\s+const\\s+char\\s*\\*\\s*" + alias +
                              "|using\\s+" + alias + "\\s*=\\s*const\\s+char\\s*\\*)\\s*;\\s*$");
  unsigned found = 0;
  for (unsigned i = begin > alias_window ? begin - alias_window : 1; i < begin; ++i) {
    if (!std::regex_match(at(lines,i),declaration))
      continue;
    if (found)
      return 0;
    found = i;
  }
  return found;
}

J site(const J &row, const Lines &lines, const std::string &member, const J &pin) {
  const auto line = row["line"].asUInt();
  const auto &text = at(lines,line);
  return object({{"member",member},{"member_sha256",pin},{"line",line},
      {"column",row["column"]},{"line_sha256",sha(text)},{"source_line",text},
      {"owner",row["owner"]},{"symbol",row["symbol"]},{"signature",row["signature"]},{"kind",row["kind"]}});
}

J byte_witness(const std::string &member, const J &pin, const Lines &lines,
               const J &begin, const J &end, const J &extent) {
  const auto &owner = end["owner"];
  if (owner.asString().empty() || begin["owner"] != owner || extent["owner"] != owner ||
      begin["kind"] != "CXXMethod" || end["kind"] != "CXXMethod" || extent["kind"] != "CXXMethod" ||
      begin["symbol"] != owner.asString() + "::begin" || end["symbol"] != owner.asString() + "::end" ||
      begin["signature"] != end["signature"] || !integer_extent(extent))
    return {};
  const auto first = begin["line"].asUInt(), last = end["line"].asUInt();
  if (first >= last || last - first > alias_window)
    return {};
  const auto alias = iterator_alias(end), extent_name = range_extent(at(lines,last));
  if (alias.empty() || extent_name.empty() || extent["symbol"] != owner.asString() + "::" + extent_name)
    return {};
  const auto alias_line = char_alias_line(lines,first,alias);
  if (!alias_line || std::numeric_limits<unsigned char>::digits != 8)
    return {};
  const auto names_line = [&](const J &row, const std::string &name) {
    const auto &line = at(lines,row["line"].asUInt());
    const auto column = row["column"].asUInt();
    return column > 0 && column <= line.size() && line.compare(column - 1, name.size() + 1, name + "(") == 0;
  };
  if (!names_line(begin,"begin") || !names_line(end,"end") || !names_line(extent,extent_name))
    return {};
  const auto &type = at(lines,alias_line);
  return object({{"rule","const_char_pointer_range_extent"},{"unit","byte"},
      {"extent",site(extent,lines,member,pin)},{"begin",site(begin,lines,member,pin)},
      {"end",site(end,lines,member,pin)},
      {"iterator_alias",object({{"line",alias_line},{"line_sha256",sha(type)},{"source_line",type}})}});
}

J screen(const J &request, const J &witnesses, unsigned raw_matches) {
  auto evidence = array();
  unsigned matches = 0;
  for (auto item : witnesses) {
    const bool fits = item["unit"] == request["unit"]["id"];
    matches += fits;
    item["relation_to_requested_unit"] = fits ? "matches" : "different_unit";
    evidence.append(std::move(item));
  }
  return object({{"schema",measurement_screen_schema},{"request",request},{"raw_ranked_matches",raw_matches},
      {"state",matches ? "plausible_unit_lead" : "measurement_evidence_gap"},
      {"matching_unit_leads",matches},{"signed_unit_witnesses",evidence},
      {"scope","Bounded static recognition of octet extents from signed C++ pointer ranges. Other measures require their own evidence."},
      {"unresolved",matches
          ? array({"record adapter and exact per-input ordering", "runtime ABI and behavior"})
          : array({"no supported signed declaration establishes the requested quantity",
                   "lexical hits do not establish a measured unit"})},
      {"qualification_authorized",false}});
}
} // namespace

J measurement_request(const J &task, const J &vocabulary, const std::string &vocabulary_pin) {
  const auto &input = task["input"], &output = task["output"];
  const auto unit = output["unit"].asString(), role = output["role"].asString();
  if (task["version"] != "unllm.semantic-task/1" || task["input_type"] != "text/plain" ||
      task["output_type"] != "application/json" || !task["parameters"].empty() ||
      input["port"] != "strings" || input["role"] != "ordered_text_records" || input["cardinality"] != "sequence" ||
      output["port"] != "integers" || output["cardinality"] != "per_input_item" ||
      !((unit == "byte" && role == "record_byte_length") ||
        (unit == "unicode_code_point" && role == "record_code_point_length")))
    return {};
  const auto &quantity = vocabulary["units"][unit], &measure = vocabulary["roles"][role];
  const auto &items = vocabulary["cardinalities"]["per_input_item"];
  check(quantity.isString() && measure.isString() && items.isString(),
        "Measured request lacks typed unit, role or cardinality in the pinned vocabulary");
  return object({{"vocabulary_sha256",vocabulary_pin},{"typed_task_sha256",compact_hash(task)},
      {"unit",object({{"id",unit},{"description",quantity}})},
      {"role",object({{"id",role},{"description",measure}})},
      {"cardinality",object({{"id","per_input_item"},{"description",items}})},
      {"input_encoding",input.isMember("domain") ? object({{"state","domain_declared"},{"domain",input["domain"]}})
                                                 : object({{"state","unspecified"}})}});
}

J screen_measurements(const J &request, const J &declarations,
                      const std::map<std::string, std::string> &headers,
                      const std::string &scope, const J &pins, unsigned raw_matches) {
  using Key = std::tuple<std::string,std::string,std::string>;
  std::map<Key,std::vector<const J *>> methods;
  for (const auto &row : declarations)
    if (row["kind"] == "CXXMethod")
      methods[{row["member"].asString(),row["owner"].asString(),row["name"].asString()}].push_back(&row);
  auto witnesses = array();
  std::set<std::pair<std::string,std::string>> witnessed;
  std::map<std::string,Lines> line_cache;
  for (const auto &row : declarations) {
    if (row["kind"] != "CXXMethod" || row["name"] != "end" || iterator_alias(row).empty())
      continue;
    const auto member = row["member"].asString(), owner = row["owner"].asString();
    const auto pos = line_cache.find(member);
    const auto &lines = pos == line_cache.end() ? line_cache.emplace(member,lines_of(headers.at(member))).first->second
                                               : pos->second;
    const auto extent_name = range_extent(at(lines,row["line"].asUInt()));
    if (extent_name.empty() || witnessed.contains({member,owner}))
      continue;
    const auto begin = methods.find({member,owner,"begin"}), extent = methods.find({member,owner,extent_name});
    if (begin == methods.end() || extent == methods.end())
      continue;
    const auto full = scope + "/" + member;
    for (const auto *origin : begin->second)
      for (const auto *count : extent->second) {
        auto item = byte_witness(full,pins[full],lines,*origin,row,*count);
        if (!item.isNull() && witnessed.emplace(member,owner).second)
          witnesses.append(std::move(item));
      }
    if (witnesses.size() == max_witnesses)
      break;
  }
  return screen(request,witnesses,raw_matches);
}

void verify_measurement_screen(const J &request, const Path &archive, const J &report) {
  if (request.isNull()) {
    check(!report.isMember("measurement_screen"), "Unexpected measured API evidence");
    return;
  }
  const auto &saved = report["measurement_screen"];
  const auto &witnesses = saved["signed_unit_witnesses"], &pins = report["coverage"]["header_sha256"];
  check(witnesses.isArray() && witnesses.size() <= max_witnesses, "Invalid frozen measured API witnesses");
  std::set<std::string> members;
  for (const auto &item : witnesses) {
    const auto member = item["extent"]["member"].asString();
    check(pins[member].isString() && !member.empty(), "Measured API witness is outside signed declaration coverage");
    members.insert(member);
  }
  const auto contents = members.empty() ? std::map<std::string,std::string>() : packaged_evidence_members(archive,members);
  auto checked = array();
  std::set<std::pair<std::string,std::string>> seen;
  for (const auto &item : witnesses) {
    const auto &extent = item["extent"];
    const auto name = extent["member"].asString();
    const auto &bytes = contents.at(name);
    check(sha(bytes) == pins[name].asString() && seen.emplace(name,extent["owner"].asString()).second,
          "Measured API witness bytes or owner changed");
    auto proof = byte_witness(name,pins[name],lines_of(bytes),item["begin"],item["end"],extent);
    check(!proof.isNull(), "Frozen measured API witness lacks a signed octet extent");
    checked.append(std::move(proof));
  }
  check(dump(saved) == dump(screen(request,checked,report["ranking"]["direct_matches"].asUInt())),
        "Frozen measured API evidence differs from its typed request or signed witnesses");
}
} // namespace v5
