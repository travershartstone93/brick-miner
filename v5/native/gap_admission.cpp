#include "gap_admission.hpp"
#include "pilot.hpp"
#include <algorithm>
#include <utility>

namespace v5 {
namespace {
void fields(const J &record, const Strings &required,
            const Strings &optional = {}) {
  check(record.isObject(), "expected handoff object");
  auto allowed = required;
  append(allowed, optional);
  for (const auto &key : record.getMemberNames())
    check(std::find(allowed.begin(), allowed.end(), key) != allowed.end(),
          "unexpected handoff field " + key);
  for (const auto &key : required)
    check(record.isMember(key), "missing handoff field " + key);
}
void identifier(const J &j) {
  auto s = j.asString();
  check(j.isString() && !s.empty() && s.size() <= 128 &&
            s.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrst"
                                "uvwxyz0123456789-_.") == s.npos,
        "invalid goal or obligation identity");
}
void text_field(const J &j) {
  check(j.isString() && !j.asString().empty() && j.asString().size() <= 512,
        "invalid handoff text field");
}
void text_list(const J &j) {
  check(j.isArray(), "expected diagnostic list");
  for (const auto &v : j)
    text_field(v);
}
void check_obligation_ids(const J &ids) {
  check(ids.isArray() && !ids.empty() && ids.size() <= 64,
        "invalid obligations");
  std::string previous;
  for (const auto &id : ids) {
    identifier(id);
    check(previous < id.asString(), "obligation IDs must be sorted and unique");
    previous = id.asString();
  }
}
constexpr auto domain_obligations = "input_domain_obligations";
constexpr auto framing_obligations = "input_record_framing_obligations";
constexpr auto separator_obligations = "input_separator_policy_obligations";

} // namespace

J admitted_gap_task(const J &g) {
  fields(g,
         {"schema", "goal_id", "obligation_ids", "typed_task", "gap_id",
          "catalog_sha256", "environment", "diagnosis", "mining_authorized"},
         {domain_obligations, framing_obligations, separator_obligations});
  check(g["schema"] == "unllm.capability-gap/1" &&
            g["mining_authorized"].isBool() && !g["mining_authorized"].asBool(),
        "unsupported or executable gap export");
  identifier(g["goal_id"]);
  const auto &ids = g["obligation_ids"];
  check_obligation_ids(ids);
  auto task = g["typed_task"];
  fields(task, {"version", "input", "output", "input_type", "output_type",
                "parameters"});
  check(task["version"] == "unllm.semantic-task/1", "unsupported typed task");
  fields(task["parameters"], {});
  text_field(task["input_type"]);
  text_field(task["output_type"]);
  for (const std::string dir : {"input", "output"}) {
    const auto &p = task[dir];
    Strings optional{"role", "unit", "cardinality", "unit_status"};
    if (dir == "input")
      append(optional, {"domain", "record_framing", "separator_policy"});
    fields(p, {"port"}, optional);
    for (const auto &name : p.getMemberNames())
      text_field(p[name]);
    if (p.isMember("unit_status"))
      check(!p.isMember("unit") && (p["unit_status"] == "unknown" ||
                                    p["unit_status"] == "not-applicable"),
            "inconsistent requested unit");
  }
  const auto &input = std::as_const(task)["input"];
  if (input.isMember("domain")) {
    const auto &domain = input["domain"];
    if (domain == "strict_json_int64_array")
      check(task["input_type"] == "application/json" && input["port"] == "integers",
            "strict JSON int64 input domain requires a JSON integer input");
    else if (domain == "valid_utf8")
      check(task["input_type"] == "text/plain" && input["port"] == "strings",
            "valid UTF-8 premise requires a plain text string input");
    else
      check(false, "unsupported file input domain");
  }
  if (input.isMember("record_framing") || input.isMember("separator_policy")) {
    check(task["input_type"] == "text/plain" && input["port"] == "strings" &&
              input["cardinality"] == "sequence",
          "record framing requires a plain text sequence input");
    check(input["record_framing"] == "lf_delimited_bytes" &&
              input["separator_policy"] == "exclude_from_record",
          "unsupported record framing or separator policy");
  }
  auto admission = object({{"goal_id", g["goal_id"]}, {"obligation_ids", ids}});
  for (const auto &[key, obligations] :
       {std::pair{"domain", domain_obligations},
        std::pair{"record_framing", framing_obligations},
        std::pair{"separator_policy", separator_obligations}}) {
    check(input.isMember(key) == g.isMember(obligations),
          "confirmed input field and obligations must travel together: " + std::string(key));
    if (!g.isMember(obligations))
      continue;
    const auto &confirmed = g[obligations];
    check_obligation_ids(confirmed);
    check(std::includes(ids.begin(), ids.end(), confirmed.begin(), confirmed.end()),
          "confirmed input obligations are outside admitted obligations: " + std::string(key));
    admission[obligations] = confirmed;
  }
  auto identity = admission;
  identity["typed_task"] = task;
  check(g["gap_id"] == compact_hash(identity),
        "gap identity differs from admitted obligation");
  fields(g["environment"], {"artifact", "language", "os"});
  for (const auto &k : g["environment"].getMemberNames())
    text_field(g["environment"][k]);
  const auto &d = g["diagnosis"];
  fields(d, {"kind", "route", "scope", "complete_within_scope", "candidates",
             "unrecognized"});
  text_field(d["kind"]);
  text_field(d["route"]);
  text_list(d["unrecognized"]);
  check(d["scope"] == "qualified_direct_bindings" &&
            d["complete_within_scope"].isBool() && d["candidates"].isArray(),
        "unsupported diagnostic scope");
  for (const auto &candidate : d["candidates"]) {
    fields(candidate, {"binding", "provider", "mismatches", "unknown"});
    text_field(candidate["binding"]);
    text_field(candidate["provider"]);
    text_list(candidate["mismatches"]);
    text_list(candidate["unknown"]);
  }
  if (d["route"] == "catalog_review")
    check(d["complete_within_scope"].asBool() && d["unrecognized"].empty() &&
              (d["kind"] == "no_qualified_provider" ||
               d["kind"] == "incompatible"),
          "catalog review requires a complete bounded catalog diagnosis");
  else if (d["route"] == "qualification")
    check(d["kind"] == "missing_evidence" || d["kind"] == "view_unavailable",
          "invalid qualification diagnosis");
  else
    check(d["route"] == "intake" || d["route"] == "construction" ||
              d["route"] == "verification",
          "unknown diagnostic route");
  admission["kind"] = "confirmed-typed-input";
  task["admission"] = admission;
  return task;
}
} // namespace v5
