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
constexpr auto access_obligations = "input_access_obligations";
constexpr auto replacement_obligations = "output_replacement_policy_obligations";
constexpr auto operation_obligations = "operation_obligations";

} // namespace

bool relational_file_gap(const J &gap) {
  const auto &kind = gap["typed_task"]["operation"]["kind"];
  return kind == "relational_report" || kind == "relational_update";
}

J admitted_gap_task(const J &g) {
  const bool relational = relational_file_gap(g);
  const bool update = g["typed_task"]["operation"]["kind"] == "relational_update";
  Strings confirmed_fields{domain_obligations, framing_obligations, separator_obligations};
  if (relational)
    append(confirmed_fields,{access_obligations,replacement_obligations,operation_obligations});
  fields(g,
         {"schema", "goal_id", "obligation_ids", "typed_task", "gap_id",
          "catalog_sha256", "environment", "diagnosis", "mining_authorized"},
         confirmed_fields);
  check(g["schema"] == "unllm.capability-gap/1" &&
            g["mining_authorized"].isBool() && !g["mining_authorized"].asBool(),
        "unsupported or executable gap export");
  identifier(g["goal_id"]);
  const auto &ids = g["obligation_ids"];
  check_obligation_ids(ids);
  auto task = g["typed_task"];
  fields(task, {"version", "input", "output", "input_type", "output_type",
                "parameters"}, relational ? Strings{"operation"} : Strings{});
  check(task["version"] == "unllm.semantic-task/1", "unsupported typed task");
  fields(task["parameters"], {});
  text_field(task["input_type"]);
  text_field(task["output_type"]);
  for (const std::string dir : {"input", "output"}) {
    const auto &p = task[dir];
    Strings optional{"role", "unit", "cardinality", "unit_status"};
    if (dir == "input")
      append(optional, {"domain", "record_framing", "separator_policy"});
    if (relational)
      optional.emplace_back(dir == "input" ? "access" : "replacement_policy");
    fields(p, {"port"}, optional);
    for (const auto &name : p.getMemberNames())
      text_field(p[name]);
    if (p.isMember("unit_status"))
      check(!p.isMember("unit") && (p["unit_status"] == "unknown" ||
                                    p["unit_status"] == "not-applicable"),
            "inconsistent requested unit");
  }
  const auto &input = std::as_const(task)["input"];
  const auto &output = std::as_const(task)["output"];
  if (relational)
    check(input["role"] == "relation_rows" && input["cardinality"] == "sequence" &&
              input["access"] == "read_only" && !input.isMember("unit") && !input.isMember("unit_status") &&
              !output.isMember("unit") && !output.isMember("unit_status") &&
              (update ? task["input_type"] == "text/plain" && input["port"] == "strings" &&
                         input["domain"] == "ascii_text" && input["record_framing"] == "lf_delimited_bytes" &&
                         input["separator_policy"] == "exclude_from_record" && task["output_type"] == "application/vnd.sqlite3" &&
                         output["port"] == "database" && output["role"] == "relational_update" &&
                         !output.isMember("cardinality") && !output.isMember("replacement_policy") :
                        task["input_type"] == "application/vnd.sqlite3" && input["port"] == "rows" &&
                         !input.isMember("domain") && task["output_type"] == "text/tab-separated-values" &&
                         output["port"] == "rows" && output["role"] == "relational_report" &&
                         output["cardinality"] == "sequence" && output["replacement_policy"] == "replace_file"),
          "Unsupported relational file input or destination scope");
  if (input.isMember("domain")) {
    const auto &domain = input["domain"];
    if (domain == "strict_json_int64_array")
      check(task["input_type"] == "application/json" && input["port"] == "integers",
            "strict JSON int64 input domain requires a JSON integer input");
    else if (domain == "valid_utf8")
      check(task["input_type"] == "text/plain" && input["port"] == "strings",
            "valid UTF-8 premise requires a plain text string input");
    else if (update && domain == "ascii_text")
      check(task["input_type"] == "text/plain" && input["port"] == "strings",
            "ASCII premise requires a plain text string input");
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
  const auto bind = [&](const J &scope, const char *key, const char *obligations) {
    check(scope.isMember(key) == g.isMember(obligations),
          "confirmed field and obligations must travel together: " + std::string(key));
    if (!g.isMember(obligations))
      return;
    const auto &confirmed = g[obligations];
    check_obligation_ids(confirmed);
    check(std::includes(ids.begin(), ids.end(), confirmed.begin(), confirmed.end()),
          "confirmed input obligations are outside admitted obligations: " + std::string(key));
    admission[obligations] = confirmed;
  };
  bind(input,"domain",domain_obligations);
  bind(input,"record_framing",framing_obligations);
  bind(input,"separator_policy",separator_obligations);
  if (relational) {
    bind(input,"access",access_obligations);
    bind(output,"replacement_policy",replacement_obligations);
    bind(task,"operation",operation_obligations);
  }
  auto identity = admission;
  identity["typed_task"] = task;
  check(g["gap_id"] == compact_hash(identity),
        "gap identity differs from admitted obligation");
  fields(g["environment"], {"artifact", "language", "os"});
  for (const auto &k : g["environment"].getMemberNames())
    text_field(g["environment"][k]);
  const auto &d = g["diagnosis"];
  Strings extra;
  if (relational) {
    extra = {"required_operation","input_reader_availability",
             update ? "destination_update_lookup" : "relation_reader_lookup"};
    if (update)
      append(extra,{"input_record_claim_evidence","native_row_prefix"});
    for (const auto &field : extra)
      check(d.isMember(field),"Relational diagnostic missing " + field);
    check(d["route"] == "catalog_review" && d["kind"] == "no_qualified_provider" &&
              d["candidates"].empty() && d["input_reader_availability"].isNull() &&
              d["required_operation"] == object({{"operation",task["operation"]},{"unit",J()}}) &&
              g["environment"] == object({{"artifact",update ? "existing-database-update-cli" : "file-to-file-cli"},
                  {"language","C++17"},{"os","linux"}}),
          "Relational diagnostic differs from its admitted operation or environment");
  }
  fields(d, {"kind", "route", "scope", "complete_within_scope", "candidates",
             "unrecognized"},extra);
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
J binding_review_summary(const Path &pack, const J &row, const J &contracts,
                         const J &files) {
  J match;
  for (const auto &c : contracts) {
    auto iface = c["interface"];
    if (c["provider_id"] == row["brick"] &&
        c["capability_id"] == row["effect"] &&
        iface["callable"] == row["call"] &&
        iface["structural_input"] == row["from"] &&
        iface["structural_output"] == row["to"]) {
      check(match.isNull(), "ambiguous qualification record");
      match = c;
    }
  }
  J result = object({{"provider_id", row["brick"]},
                     {"binding_id", row["id"]},
                     {"capability_id", row["effect"]},
                     {"input", row["from"]},
                     {"output", row["to"]},
                     {"qualification", "legacy-only"}});
  if (!match.isNull()) {
    result["contract_sha256"] = sha(dump(match));
    result["source"] = match["source"];
    result["qualification"] = match["qualification"]["level"];
    for (const auto *label : {"independent", "integration"}) {
      auto ref = match["qualification"][label].asString();
      auto at = ref.find('#');
      auto file = project_file(pack, ref.substr(0, at));
      const auto hash = digest(file);
      check(files.isNull() || files[ref.substr(0, at)] == hash,
            "Qualification evidence differs from catalog");
      if (at != ref.npos)
        check(load(file).isMember(ref.substr(at + 1)),
              "missing qualification evidence");
      result["evidence"][label] =
          object({{"reference", ref}, {"sha256", hash}});
    }
  }
  return result;
}

J gap_inventory(const Path &pack, const J &task, const J &rows, const J &contracts,
                const J &ports, const J &files) {
  const auto &input = task["input"]["port"], &output = task["output"]["port"];
  J direct = array(), readers = array(), writers = array(), related = array();
  for (const auto &row : rows) {
    if (row["from"] == input && row["to"] == output)
      direct.append(binding_review_summary(pack, row, contracts, files));
    if (row["from"] == "in:" + task["input_type"].asString() &&
        row["to"] == input)
      readers.append(row["id"]);
    if (row["from"] == output &&
        row["to"] == "out:" + task["output_type"].asString())
      writers.append(row["id"]);
    // Related results support source review. A mismatched input port stays
    // visible.
    if (row["to"] != output || row["from"] == input ||
        !task["output"].isMember("role"))
      continue;
    for (const auto &p : ports) {
      if (p["direction"] != "output" || p["binding"] != row["id"] ||
          p["provider"] != row["brick"])
        continue;
      bool compatible = true;
      for (const auto *attr : {"role", "unit", "cardinality"})
        if (task["output"].isMember(attr))
          compatible &= p[std::string(attr) + "_status"] == "observed" &&
                        p[attr] == task["output"][attr];
      if (task["output"].isMember("unit_status"))
        compatible &= task["output"]["unit_status"] == "not-applicable" &&
                      p["unit_status"] == "not-applicable";
      if (compatible)
        related.append(binding_review_summary(pack, row, contracts, files));
    }
  }
  return object({{"scanned_binding_count",rows.size()},{"direct",direct},
      {"input_readers",readers},{"output_writers",writers},{"related_outputs",related}});
}

J acquisition_receipt(const J &g) {
  return object(
      {{"schema", "unllm.acquisition-receipt/1"},
       {"gap_id", g["gap_id"]},
       {"catalog_sha256", g["catalog_sha256"]},
       {"diagnosis", g["diagnosis"]},
       {"environment", g["environment"]},
       {"goal_id", g["goal_id"]},
       {"obligation_ids", g["obligation_ids"]},
       {"typed_task_sha256", compact_hash(g["typed_task"])},
       {"proposed_catalog_sha256", J()},
       {"proposed_providers", array()},
       {"mining_authorized", false},
       {"scheduled_jobs", array()},
       {"activated", false}});
}
} // namespace v5
