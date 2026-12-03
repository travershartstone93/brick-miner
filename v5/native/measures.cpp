#include "database.hpp"
#include "family_semantics.hpp"
#include "migration_reports.hpp"
#include "numeric_demand.hpp"
#include "pilot.hpp"
#include <algorithm>
#include <regex>
#include <sstream>

namespace v5 {
namespace {
const std::string source = "retained-text-measures";
const Strings measures = {"byte_lengths", "item_count"};

bool signed_integer(const J &value) {
  return (value.type() == Json::intValue || value.type() == Json::uintValue) &&
         value.isInt64();
}
bool signed_sequence(const J &values) {
  return values.isArray() && std::all_of(values.begin(), values.end(), signed_integer);
}
bool numeric_abi(const J &row) {
  return row["id"].isString() && row["effect"] == row["id"] &&
         (row["from"] == "strings" || row["from"] == "integers") &&
         row["to"] == "integers" && row["args"].empty() && row["when"].empty();
}
struct NumericProbes {
  J inputs = array();
  J expected = array();
};
NumericProbes numeric_probes(const J &cases, const J &row) {
  const auto id = row["id"].asString();
  check(numeric_abi(row) && cases.isArray() && !cases.empty(),
        "Invalid numeric probe suite: " + id);
  NumericProbes probes;
  std::set<std::string> names;
  for (const auto &c : cases) {
    const auto &records = c["records"], &expected = c[id];
    check(c["name"].isString() && !c["name"].asString().empty() &&
              names.emplace(c["name"].asString()).second && records.isArray() &&
              (row["from"] == "integers" ? signed_sequence(records) :
                 std::all_of(records.begin(), records.end(), [](const J &record) { return record.isString(); })) &&
              signed_sequence(expected),
          "Invalid numeric input or independently expected output: " + id);
    probes.inputs.append(records);
    probes.expected.append(expected);
  }
  return probes;
}
} // namespace

bool reviewed_numeric_pilot(const J &entry, const J &row) {
  const auto &jobs = entry["jobs"];
  return entry["id"] == source && entry["approval"] == "local-pilot" &&
         row["to"] == "integers" &&
         std::count(entry["symbols"].begin(), entry["symbols"].end(), row["call"]) == 1 &&
         std::any_of(jobs.begin(), jobs.end(), [](const J &job) {
           return job["route"] == "direct" && job["selector"] == source;
         });
}

namespace {
J qualify_numeric_sequence(const Path &bundle, const Path &program,
                           const Path &client, const J &row,
                           const NumericProbes &probes, const Path &dependencies) {
  const auto id = row["id"].asString(), callable = row["call"].asString();
  const auto header = binding_header(bundle, row["header"].asString());
  check(std::regex_match(callable, std::regex(R"([a-zA-Z_]\w*(::[a-zA-Z_]\w*)+)")),
        "Unsupported numeric callable: " + id);
  const auto identity = file_binding_identity(row, bundle);
  Strings build = {"g++-15", "-std=c++17", "-O1", "-fPIC",
                   "-I", header.parent_path(), "-I", bundle / "providers",
                   "-DBRICK_HEADER=\"" + header.filename().string() + "\"",
                   "-DBRICK_CALL=" + callable,
                   row["from"] == "strings" ? "-DBRICK_ELEMENT=std::string"
                                            : "-DBRICK_ELEMENT=std::int64_t",
                   client, "-o", program};
  const auto flags = run({"pkg-config", "--cflags", "--libs", "Qt6Core", "jsoncpp"});
  append(build, command_args(object({{"command", flags}})));
  if (!dependencies.empty())
    append(build, {"-MD", "-MF", dependencies});
  run(build);
  const auto argv = sandbox(program);
  const RunOptions opts{.input = dump(probes.inputs), .seconds = 8, .probe_limits = true};
  const auto first = parse(run(argv, opts)), repeat = parse(run(argv, opts));
  check(first == probes.expected && repeat == first,
        "Numeric direct observations differ from the independent oracle: " + id);
  return object({{"schema", numeric_sequence_profile},
                 {"binding", identity["key"]},
                 {"binding_sha256", identity["binding_sha256"]},
                 {"header_sha256", identity["header_sha256"]},
                 {"callable", callable},
                 {"expected", probes.expected},
                 {"observed", first},
                 {"fresh_processes", 2},
                 {"binary_sha256", digest(program)}});
}
} // namespace
J observe_numeric_sequence(const Path &bundle, const Path &program,
                           const Path &client, const Path &oracle, const J &row,
                           const Path &dependencies) {
  return qualify_numeric_sequence(bundle, program, client, row,
                                  numeric_probes(load(oracle), row), dependencies);
}
void extract_measures(const Path &out) {
  auto s = sources()[source],
       receipt = retained_source(out, source, "text-measures-LICENSE");
  auto doc = run({"bsdtar", "-xOf", s["archive"].asString(),
                  s["documentation"].asString()});
  check(sha(doc) == s["documentation_sha256"].asString(),
        "operation documentation digest mismatch");
  auto bindings = load(verified_base() / "providers/contracts.json");
  J selectors = object(), descriptors = object();
  for (const auto &a : load(v5_root() / "fixtures/annotations.json"))
    if (a["source_id"] == source)
      selectors[a["id"].asString()] = a["binding"];
  std::istringstream lines(doc);
  for (std::string line; std::getline(lines, line);)
    for (const auto &key : selectors.getMemberNames()) {
      if (!line.starts_with(key + "|"))
        continue;
      check(!descriptors.isMember(key),
            "duplicate retained operation definition");
      const auto &sel = selectors[key];
      auto row =
          select_binding(bindings["providers"], key, sel["brick"].asString(),
                         sel["from"].asString(), sel["to"].asString());
      Strings parameters;
      const auto &types = bindings["outcomes"][key]["parameters"];
      for (const auto &arg : row["args"]) {
        auto name = arg.asString();
        check(types[name].isString(), "missing parameter type for " + name);
        parameters.push_back(name + ":" + types[name].asString());
      }
      check(std::count(s["symbols"].begin(), s["symbols"].end(), row["call"]) ==
                    1 &&
                line == key + "|" + row["from"].asString() + "|" +
                            row["to"].asString() + "|" +
                            row["call"].asString() + "|" +
                            join(parameters, ",") + "|" +
                            bindings["outcomes"][key]["meaning"].asString(),
            "upstream documentation differs from planner declaration");
      descriptors[key] =
          object({{"documentation_line", line}, {"binding", row}});
    }
  check(descriptors.size() == selectors.size() &&
            descriptors.size() == s["symbols"].size(),
        "incomplete upstream documentation");
  receipt["operations"] = descriptors;
  receipt["documentation_sha256"] = sha(doc);
  write(out / "measure-source.json", receipt);
}
void qualify_measures(const Path &extracted, const Path &out) {
  auto fixture = v5_root() / "fixtures/measure-probes.json",
       client = v5_root() / "fixtures/numeric-sequence-client.cpp";
  const auto source_receipt = extracted / "measure-source.json";
  const auto operations = load(source_receipt)["operations"],
             cases = load(fixture), approved = sources()[source];
  J report = object();
  for (const auto &key : measures) {
    const auto &row = operations[key]["binding"];
    check(row["id"] == key && reviewed_numeric_pilot(approved, row),
          "Unapproved numeric probe binding: " + key);
    const auto probes = numeric_probes(cases, row);
    auto direct = qualify_numeric_sequence(extracted / "original",
        probe_program(out / "numeric" / key), client, row, probes, {});
    direct["source_receipt_sha256"] = digest(source_receipt);
    report[key] = object({{"outcome", "All normalized observations matched twice"},
                          {"client_sha256", digest(client)},
                          {"oracle_sha256", digest(fixture)},
                          {"observations", direct["observed"]},
                          {"numeric_direct", direct}});
  }
  for (const auto &key : measures) {
    const auto &rival = measures[key == measures.front() ? 1 : 0];
    J rejected = array(), coincident = array();
    for (unsigned i = 0; i < cases.size(); ++i) {
      (report[rival]["observations"][i] == cases[i][key] ? coincident : rejected)
          .append(cases[i]["name"]);
    }
    check(!coincident.empty() && !rejected.empty(),
          "frozen witnesses fail to distinguish signatures");
    report[key]["substitution"] = rival;
    report[key]["rejected_cases"] = rejected;
    report[key]["coincident_cases"] = coincident;
  }
  qualify_sequences(extracted, out, report);
  report["prefixed_lines"] = qualify_prefix(extracted, out);
  write(out / "standalone.json", report);
}

J numeric_direct_join(const Path &bundle, const Path &source_receipt,
                      const Path &client, const Path &oracle, const J &row,
                      const J &standalone) {
  const auto id = row["id"].asString();
  const auto &direct = standalone["numeric_direct"];
  const auto origin = load(source_receipt);
  const auto identity = file_binding_identity(row, bundle);
  const auto expected = numeric_probes(load(oracle), row).expected;
  check(direct["schema"] == numeric_sequence_profile &&
            origin["operations"][id]["binding"] == row &&
            direct["source_receipt_sha256"] == digest(source_receipt) &&
            direct["binding"] == identity["key"] &&
            direct["binding_sha256"] == identity["binding_sha256"] &&
            direct["header_sha256"] == identity["header_sha256"] &&
            direct["callable"] == row["call"] &&
            direct["binary_sha256"].isString() &&
            direct["binary_sha256"].asString().size() == 64 &&
            standalone["client_sha256"] == digest(client) &&
            standalone["oracle_sha256"] == digest(oracle) &&
            direct["fresh_processes"] == 2 && direct["expected"] == expected &&
            direct["observed"] == expected && standalone["observations"] == direct["observed"],
        "Missing or inconsistent numeric direct evidence: " + id);
  return object({{"schema", numeric_sequence_profile}, {"binding", identity["key"]},
                 {"binding_sha256", identity["binding_sha256"]},
                 {"header_sha256", identity["header_sha256"]},
                 {"standalone_sha256", sha(dump(standalone))}});
}

J apply_numeric_evidence(J contract, const Path &package, const J &row) {
  const auto id = row["id"].asString();
  const auto evidence = package / "evidence";
  const auto source_receipt = evidence / "measure-source.json";
  const auto origin = load(source_receipt);
  const auto observations = load(evidence / "standalone.json");
  const auto ordinary = load(evidence / "integration.json")[id];
  const auto &direct = observations[id]["numeric_direct"], &staged = ordinary["staged"];
  const auto joined = numeric_direct_join(package / "bundle", source_receipt,
      evidence / "numeric-sequence-client.cpp", evidence / "measure-probes.json",
      row, observations[id]);
  const auto tested = load(evidence / "test-measures-programs.json");
  const auto emitted = load(evidence / "integration-programs.json");
  J measure_results = object();
  for (const auto &operation : origin["operations"].getMemberNames())
    measure_results[operation] = observations[operation];
  const auto checkpoints = load(evidence / "acquisition.json")["checkpoints"];
  const auto extraction = std::find_if(checkpoints.begin(), checkpoints.end(),
      [](const J &entry) { return entry["phase"] == "extract-measures"; });

  const auto requirements = load(evidence / "requirements.json")[id];
  const auto bindings = load(package / "bundle/providers/contracts.json")["providers"];
  auto has_companion = [&](const char *binding, const char *brick,
                           const J &from, const J &to, const char *call) {
    return std::count_if(bindings.begin(), bindings.end(), [&](const J &candidate) {
      return candidate["id"] == binding && candidate["brick"] == brick &&
             candidate["from"] == from && candidate["to"] == to &&
             candidate["call"] == call && candidate["effect"].isNull();
    }) == 1;
  };
  J expected = array();
  for (const auto &fixture : requirements["cases"]) {
    check(fixture["failure"].isString() || signed_sequence(fixture["json"]),
          "Invalid ordinary signed-64 oracle: " + id);
    expected.append(fixture.isMember("failure") ? fixture["failure"] :
                                                   J(compact_hash(fixture["json"])));
  }
  check(origin["source_id"] == contract["source"]["id"] &&
            origin["revision"] == contract["source"]["revision"] &&
            origin["archive_sha256"] == contract["source"]["archive_sha256"] &&
            joined["header_sha256"] == contract["source"]["implementation_sha256"] &&
            tested["schema"] == "unllm.tested-programs/1" && tested["phase"] == "test-measures" &&
            emitted["schema"] == "unllm.tested-programs/1" && emitted["phase"] == "integration" &&
            tested["config_sha256"].isString() && tested["config_sha256"] == emitted["config_sha256"] &&
            extraction != checkpoints.end() &&
            tested["input_checkpoints"]["extract-measures"] == sha(dump(*extraction)) &&
            tested["checked_outputs"]["standalone.json"] == sha(dump(measure_results)) &&
            tested["program_sha256"]["numeric/" + id] == direct["binary_sha256"] &&
            emitted["checked_outputs"]["integration.json"] == digest(evidence / "integration.json") &&
            staged["binary_sha256"].isString() &&
            emitted["program_sha256"][id + "/staged/program"] == staged["binary_sha256"] &&
            requirements["input_type"] == "text/plain" && requirements["output_type"] == "application/json" &&
            joined == ordinary["numeric_direct"] &&
            has_companion("read_lines", "x09", "in:text/plain", row["from"], "bricks::lines") &&
            has_companion("write_numbers", "j85", "integers", "out:application/json",
                          "unllm::write_json_sequence") &&
            staged["chain"] == array({"read_lines", row["id"], "write_numbers"}) &&
            staged["result"] == "passed" && ordinary["baseline"]["result"] == "passed" &&
            ordinary["baseline"]["probes"] == expected &&
            !expected.empty() && staged["probes"] == expected &&
            ordinary["removed"]["result"] == "no complete program" &&
            ordinary["removed"]["gaps"]["r"].asString().find(id) != std::string::npos,
        "Missing or inconsistent ordinary numeric qualification: " + id);
  contract["fingerprint"] = object({
      {"suite_sha256", sha(dump(array({observations[id]["oracle_sha256"],
                                      sha(dump(requirements))})))},
      {"observations_sha256", sha(dump(array({direct["observed"], staged["probes"]})))},
      {"scope", "Fixed signed-64 direct and ordinary file observations on this Linux toolchain"}});
  return contract;
}

J semantic_ports(const J &c, const J &binding, const J &annotation) {
  auto entries = array();
  for (const auto *dir : {"input", "output"}) {
    J port = annotation["port_semantics"][dir];
    auto id = c["capability_id"].asString();
    bool reviewed = !port.isNull();
    if (!reviewed)
      for (const auto *k : {"role", "unit", "cardinality"}) {
        port[k] = J();
        port[std::string(k) + "_status"] = "unknown";
      }
    port["provider"] = c["provider_id"];
    port["binding"] = binding["id"];
    port["direction"] = dir;
    port["contract_hash"] = sha(dump(c));
    port["detail"] = reviewed ? "Evidence covers the selected binding and the "
                                "fixed stored-string probes."
                              : "No reviewed role, unit or cardinality for "
                                "this port in this pilot.";
    port["evidence"] =
        reviewed ? array({id == "line_xxh32" ? "evidence/xxhash-source.json"
                                             : "evidence/measure-source.json",
                          "evidence/standalone.json#" + id,
                          "evidence/integration.json#" + id})
                 : array();
    entries.append(port);
  }
  return entries;
}
namespace {
void check_witnesses(const Path &package, const J &port, const J &c,
                     const J &binding, const J &vocab) {
  const auto key = c["capability_id"].asString();
  auto evidence = package / "evidence";
  auto origin = load(evidence / "measure-source.json");
  check(origin["operations"][key]["binding"] == binding &&
            origin["source_id"] == c["source"]["id"] &&
            origin["revision"] == c["source"]["revision"] &&
            origin["archive_sha256"] == c["source"]["archive_sha256"],
        "measurement evidence belongs to a different binding");
  for (const auto &file : origin["unchanged_members"].getMemberNames())
    check(origin["unchanged_members"][file][1] ==
              digest(project_file(package / "bundle", file)),
          "stale measurement source member");
  check(port["evidence"] == array({"evidence/measure-source.json",
                                   "evidence/standalone.json#" + key,
                                   "evidence/integration.json#" + key}),
        "semantic evidence is not scoped to this binding");
  auto behavior = load(evidence / "standalone.json")[key];
  const auto client = behavior.isMember("numeric_direct")
                          ? "numeric-sequence-client.cpp" : "measure-client.cpp";
  check(behavior["client_sha256"] == digest(evidence / client) &&
            behavior["oracle_sha256"] ==
                digest(evidence / "measure-probes.json"),
        "stale measurement probe context");
  if (port["direction"] == "input") {
    check(port["role"] == "ordered_text_records" &&
              port["cardinality"] == "sequence" &&
              port["unit_status"] == "not-applicable",
          "input claim differs from measurement client");
    return;
  }
  auto cases = load(evidence / "measure-probes.json");
  J matches = array();
  // Compare both independent oracle columns against the same observed values.
  // A single example can agree with both and cannot decide the unit.
  for (const auto &model : vocab["measurement_oracles"]) {
    auto expected = array();
    for (const auto &example : cases)
      expected.append(example[model["column"].asString()]);
    if (expected == behavior["observations"])
      matches.append(model);
  }
  check(matches.size() == 1,
        "measurement observations are ambiguous or contradictory");
  for (const auto *field : {"role", "unit", "cardinality"})
    check(port[field] == matches[0][field],
          "semantic output claim contradicts independent witnesses");
}
} // namespace
void check_semantic_ports(const Path &package, const J &ports,
                          const J &contracts, const J &bindings) {
  auto vocabulary = load(package / "semantic-vocabulary.json");
  check(vocabulary["id"] == "unllm.semantic-ports/1",
        "unknown port vocabulary");
  std::set<std::pair<std::string, std::string>> consumed;
  std::map<std::string, J> by_hash;
  for (const auto &c : contracts)
    check(by_hash.emplace(sha(dump(c)), c).second,
          "duplicate canonical contract");
  for (const auto &p : ports) {
    auto hash = p["contract_hash"].asString(), dir = p["direction"].asString();
    check(by_hash.contains(hash) && (dir == "input" || dir == "output") &&
              consumed.emplace(hash, dir).second,
          "unknown or duplicate semantic port");
    const auto &c = by_hash.at(hash), &iface = c["interface"];
    auto row = select_binding(bindings, c["capability_id"].asString(),
                              c["provider_id"].asString(),
                              iface["structural_input"].asString(),
                              iface["structural_output"].asString());
    check(p["provider"] == c["provider_id"] && p["binding"] == row["id"] &&
              !p["detail"].asString().empty(),
          "semantic port binding mismatch");
    bool supported = false;
    for (const auto &[field, set] :
         std::map<std::string, std::string>{{"role", "roles"},
                                            {"unit", "units"},
                                            {"cardinality", "cardinalities"}}) {
      const auto &status = p[field + "_status"];
      check(p.isMember(field) &&
                (status == "observed" || status == "unknown" ||
                 (field == "unit" && status == "not-applicable")),
            "invalid semantic field status");
      if (status == "observed")
        check(p[field].isString() &&
                  vocabulary[set].isMember(p[field].asString()),
              "unknown qualified semantic identifier");
      else
        check(p[field].isNull(),
              "nonpositive semantic status requires null identifier");
      supported |= status != "unknown";
    }
    check(p["evidence"].isArray() && (!supported || !p["evidence"].empty()),
          "missing semantic port evidence");
    const auto family_witness = std::string(reviewed_family_semantics) + "#" + row["id"].asString();
    if (supported && std::count(p["evidence"].begin(),p["evidence"].end(),J(family_witness)) == 1)
      verify_family_semantic_port(package,p,c,row);
    else if (supported && c["capability_id"] == "line_xxh32")
      check_xxhash_witness(package, p, c, row);
    else if (supported && vocabulary.isMember("measurement_oracles"))
      check_witnesses(package, p, c, row, vocabulary);
    for (const auto &reference : p["evidence"]) {
      auto ref = reference.asString();
      auto sep = ref.find('#');
      check(ref.starts_with("evidence/"), "semantic evidence outside package");
      auto path = project_file(package, ref.substr(0, sep));
      if (sep != ref.npos)
        check(load(path).isMember(ref.substr(sep + 1)),
              "broken semantic evidence fragment");
    }
  }
  check(consumed.size() == 2 * contracts.size(),
        "incomplete semantic port inventory");
}
} // namespace v5

namespace v5 {
namespace {
Strings projection_row(const J &p) {
  return {p["provider"].asString(),           p["binding"].asString(),
          p["direction"].asString(),          p["role"].asString(),
          p["role_status"].asString(),        p["unit"].asString(),
          p["unit_status"].asString(),        p["cardinality"].asString(),
          p["cardinality_status"].asString(), p["contract_hash"].asString()};
}
} // namespace
std::map<std::string, Strings>
index_semantic_ports(const Path &package, Database &db, const J &ports) {
  db.script(
      R"sql(CREATE TABLE semantic_port(provider TEXT,binding TEXT,direction TEXT,role TEXT,role_status TEXT,unit TEXT,unit_status TEXT,cardinality TEXT,cardinality_status TEXT,contract_hash TEXT,PRIMARY KEY(provider,binding,direction));
                  CREATE INDEX by_semantic_output ON semantic_port(direction,role,unit,cardinality);)sql");
  const auto vocabulary = load(package / "semantic-vocabulary.json");
  std::map<std::string, Strings> descriptions;
  for (const auto &p : ports) {
    db.insert("INSERT INTO semantic_port "
              "VALUES(?,?,?,NULLIF(?,''),?,NULLIF(?,''),?,NULLIF(?,''),?,?)",
              projection_row(p));
    for (const auto &[attr, group] :
         std::map<std::string, std::string>{{"role", "roles"},
                                            {"unit", "units"},
                                            {"cardinality", "cardinalities"}})
      if (p[attr + "_status"] == "observed") {
        auto value = p[attr].asString();
        auto &terms = descriptions[p["provider"].asString()];
        terms.push_back(value);
        terms.push_back(vocabulary[group][value].asString());
      }
  }
  return descriptions;
}
void verify_semantic_index(Database &db, const J &ports) {
  std::vector<Strings> expected;
  for (const auto &p : ports)
    expected.push_back(projection_row(p));
  std::sort(expected.begin(), expected.end());
  check(expected ==
            db.query("SELECT "
                     "provider,binding,direction,role,role_status,unit,unit_"
                     "status,cardinality,cardinality_status,contract_hash FROM "
                     "semantic_port ORDER BY provider,binding,direction"),
        "structured semantic ports differ from canonical evidence");
  check(db.query("SELECT provider FROM semantic_port WHERE "
                 "(role_status='observed')!=(role IS NOT NULL) OR "
                 "(unit_status='observed')!=(unit IS NOT NULL) OR "
                 "(cardinality_status='observed')!=(cardinality IS NOT NULL)")
            .empty(),
        "incorrect SQL null semantics");
}
} // namespace v5
