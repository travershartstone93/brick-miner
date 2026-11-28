#include "database.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include "retained_import.hpp"
#include <QByteArray>
#include <iostream>

namespace {
using namespace v5;
constexpr auto parent_pin = "e36d8bf5ce6d2b68c75422bd1555db77f463e5be6264c4d69d07c16116223621";
constexpr auto numeric_pin = "f916157ff123d30fac76bb41431f281b206e4c6dc5383f8c29379108a48f0e6b";
constexpr auto lf_pin = "4964118065d084133196a90a9cee44518efc142871a37db43fe6ff0ea741f52e";
constexpr auto lf_qualification_pin = "9f96dcae0c9b6e6744ed9b3c4c7944858b3585652b5c10bad3411f7157e064e6";
constexpr auto lf_original_parent_pin = "d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63";
constexpr auto version = "unllm.input-record-claims/1";
constexpr auto records_file = "input-record-claims.json";
constexpr auto parent_file = "evidence/input-record-claims-parent.json";
constexpr auto review_file = "evidence/input-record-claims-review.json";
constexpr auto interface_name = "input_record_claims";
constexpr auto spec_file = "evidence/numeric-demand/reader/spec.json";
constexpr auto direct_file = "evidence/numeric-demand/reader/standalone.json";
constexpr auto ordinary_file = "evidence/numeric-demand/reader/integration.json";
constexpr auto reader = "read_json_integer_array";

J pinned(const Path &file, const std::string &pin) {
  const auto raw = bytes(file);
  check(sha(raw) == pin, "Input claim pin differs: " + file.string());
  return parse(raw);
}

J package_manifest(const Path &package, const std::string &pin,
                   const char *schema = "unllm.staged-acquisition/1") {
  auto m = pinned(package / "manifest.json", pin);
  auto actual = tree_hashes(package);
  actual.removeMember("manifest.json");
  check(actual == m["files"] && m["schema"] == schema,
        "Input claim package tree differs from its manifest");
  return m;
}

J attachment_view() {
  return object({{"version", version}, {"records", records_file}, {"review", review_file},
                 {"parent_manifest", parent_file}, {"parent_sha256", parent_pin}});
}

bool is_sha256(const J &value) {
  return value.isString() && value.asString().size() == 64 &&
         value.asString().find_first_not_of("0123456789abcdef") == std::string::npos;
}

// Both offline fixtures use named cases within a pinned evidence set.
J project_record(J fixture) {
  check(fixture.isObject() && fixture.size() == 5 &&
            fixture["schema"] == "unllm.reviewed-input-record-claims-fixture/1",
        "Expected a reviewed input-record claims fixture");
  const auto &identity = fixture["binding"];
  check(identity.isObject() && identity.size() == 3 &&
            is_sha256(fixture["qualification_manifest_sha256"]),
        "Invalid claim authority fields");
  for (const auto *key : {"logical_id", "binding_sha256", "contract_sha256"})
    check(is_sha256(identity[key]), "Invalid exact binding pin");
  const auto &claims = fixture["claims"], &evidence = fixture["evidence"];
  check(claims.isObject() && !claims.empty() && evidence.isObject() && !evidence.empty(),
        "Claims require a pinned witness set");
  for (const auto &claim : claims) {
    check(claim.isObject() && claim.size() == 2 && claim["value"].isString() &&
              !claim["value"].asString().empty() && claim["cases"].isArray() && !claim["cases"].empty(),
          "A claim requires a typed value and named cases");
    std::set<std::string> names;
    for (const auto &name : claim["cases"])
      check(name.isString() && !name.asString().empty() && names.insert(name.asString()).second,
            "Invalid or duplicated claim witness");
  }
  for (const auto &pin : evidence)
    check(is_sha256(pin), "Invalid claim evidence pin");
  fixture.removeMember("schema");
  return fixture;
}

J unique_row(const J &rows, const char *key, const J &value, const J &condition = {}) {
  J match;
  for (const auto &row : rows) {
    if (row[key] != value || (!condition.isNull() && row["destination_before"] != condition))
      continue;
    check(match.isNull(), "Ambiguous claim witness or binding");
    match = row;
  }
  check(match.isObject(), "Missing claim witness or binding: " + value.asString());
  return match;
}

std::string input_digest(const J &example) {
  if (example["input"].isString())
    return sha(example["input"].asString());
  const auto hex = QByteArray::fromStdString(example["input_hex"].asString());
  const auto raw = QByteArray::fromHex(hex);
  check(!raw.isEmpty() && raw.toHex() == hex, "Invalid frozen witness bytes");
  return sha(raw.toStdString());
}

J verify_numeric_claim(const Path &package, const J &parent, const J &manifest,
                       const J &raw, const J &identity, const J &record, const J &reviewed) {
  const auto &key = record["binding"], &id = raw["id"];
  const auto contract = select_binding(load(package / "bundle/providers/contracts.json")["providers"],
      raw["effect"].asString(), raw["brick"].asString(), raw["from"].asString(), raw["to"].asString());
  check(contract == raw && raw["effect"].isString(), "Input claim requires the admitted reader row");
  const auto claimed = unique_row(load(package / "contracts.json"), "provider_id", raw["brick"]);
  const auto &iface = claimed["interface"];
  check(key["contract_sha256"] == sha(dump(claimed)) && claimed["capability_id"] == raw["effect"] &&
            iface["callable"] == raw["call"] && iface["structural_input"] == raw["from"] &&
            iface["structural_output"] == raw["to"] &&
            claimed["source"]["implementation_sha256"] == identity["header_sha256"],
        "Input claim attachment differs from the admitted reader contract");
  Database db(package / "contracts.sqlite", true);
  check(db.query("SELECT contract_sha256 FROM binding_category WHERE view='compatibility' AND logical_id=? AND binding_sha256=?",
                 {key["logical_id"].asString(), key["binding_sha256"].asString()}) ==
            std::vector<Strings>{{key["contract_sha256"].asString()}},
        "Input claim binding is outside the admitted compatibility view");
  check(record == reviewed &&
            record["qualification_manifest_sha256"] ==
                parent["interfaces"]["reviewed_local_batch"]["qualification_sha256"],
        "Typed claim differs from its scoped review or qualification");
  const auto &evidence = record["evidence"];
  for (const auto &name : evidence.getMemberNames())
    check(parent["files"][name] == evidence[name] && manifest["files"][name] == evidence[name],
          "Input claim witness differs from the pinned parent: " + name);
  const auto oracle = load(package / spec_file), direct = load(package / direct_file);
  const auto ordinary = load(package / ordinary_file)["standalone_file_route"];
  check(claimed["qualification"]["level"] == "ordinary-emission-tested" &&
            claimed["claims"]["postconditions"]["status"] == "observed" &&
            claimed["fingerprint"]["suite_sha256"] == evidence[spec_file] &&
            claimed["fingerprint"]["observations_sha256"] == evidence[direct_file] &&
            direct["binding"] == identity && direct["fresh_processes_per_case"] == 2 &&
            ordinary["chain"][0u] == id, "Input claim witness provenance differs");
  unsigned observations = 0;
  for (const auto &name : record["claims"]["domain"]["cases"]) {
    const auto expected = unique_row(oracle, "name", name);
    const bool refused = expected.isMember("error");
    const auto direct_case = unique_row(direct["cases"], "case", name);
    const auto input_pin = input_digest(expected);
    check(direct_case["exit"] == (refused ? 1 : 0) && direct_case["input_sha256"] == input_pin &&
              direct_case["value"] == expected["expected"] &&
              (!refused || direct_case["direct_exception"]["type"] == expected["error"]),
          "Direct claim witness differs from its oracle");
    for (const auto *state : {"absent", "existing"}) {
      const auto file_case = unique_row(ordinary["cases"], "case", name, J(state));
      check(file_case["exit"] == direct_case["exit"] && file_case["value"] == direct_case["value"] &&
                file_case["input_sha256"] == input_pin &&
                (!refused || file_case["destination_after_sha256"] ==
                    (J(state) == "existing" ? J(sha("sentinel")) : J())),
            "Ordinary claim witness differs from its oracle");
      ++observations;
    }
    ++observations;
  }
  return object({{"witness_observations", observations}});
}

J rebase_witnesses(J reviewed, const std::string &archive, const J &qualification) {
  check(reviewed["qualification_manifest_sha256"] == lf_qualification_pin,
        "LF claim qualification pin differs");
  auto evidence = object();
  for (const auto *name : {"spec.json", "standalone.json", "integration.json"}) {
    const auto &pin = reviewed["evidence"][name];
    check(is_sha256(pin) && qualification["files"][name] == pin, "Detached LF witness pin differs");
    evidence[archive + "/" + name] = pin;
  }
  check(reviewed["evidence"].size() == evidence.size(), "Unexpected detached LF witness");
  reviewed["evidence"] = evidence;
  return reviewed;
}

struct LfCoverage {
  bool split = false, kept_cr = false, tail = false, empty_record = false, empty_input = false;
};

J lf_records(const J &example, LfCoverage &seen) {
  const auto hex = QByteArray::fromStdString(example["input_hex"].asString());
  const auto bytes = QByteArray::fromHex(hex).toStdString();
  check(example["input_hex"].isString() && QByteArray::fromStdString(bytes).toHex() == hex,
        "Invalid frozen LF bytes");
  auto records = array();
  seen.empty_input |= bytes.empty();
  std::size_t start = 0;
  for (auto end = bytes.find('\n'); end != bytes.npos; end = bytes.find('\n', start)) {
    records.append(hex.mid(2 * start, 2 * (end - start)).toStdString());
    seen.split |= end > start;
    seen.empty_record |= end == start;
    seen.kept_cr |= end > start && bytes[end - 1] == '\r';
    start = end + 1;
  }
  if (start < bytes.size()) {
    records.append(hex.mid(2 * start).toStdString());
    seen.tail = true;
  }
  return records;
}

J verify_lf_claim(const Path &package, const std::string &relative, const J &qualification,
                  const J &raw, J identity, const J &record, const J &reviewed) {
  const auto archive = project_file(package, relative);
  const auto &files = qualification["files"];
  const auto contract = load(archive / "contract.json");
  validate(contract, load(package / "contract.schema.json"));
  const auto &face = contract["interface"], &source = contract["source"];
  const auto origin = load(archive / "source.json"), suite = load(archive / "spec.json"),
             direct = load(archive / "standalone.json"), ordinary = load(archive / "integration.json"),
             tested = load(archive / "tested-programs.json"), payload = load(archive / "payload.json");
  const auto approval = approved_source_entry(load(archive / "sources.json"), source["id"]);
  identity["contract_sha256"] = record["binding"]["contract_sha256"];
  identity["qualification"] = "ordinary-emission-tested";
  check(raw["id"] == "read_lines" && raw["brick"] == "x09" && raw["effect"].isNull() &&
            raw["from"] == "in:text/plain" && raw["to"] == "strings" && raw["args"] == array() &&
            origin["binding"] == raw && files["contract.json"] == identity["contract_sha256"] &&
            payload["schema"] == "unllm.staged-binding-qualifications/1" &&
            payload["catalog_sha256"] == lf_original_parent_pin && payload["contract_file"] == "contract.json" &&
            payload["bindings"] == array({identity}) && payload["qualified_logical_id"] == identity["logical_id"] &&
            qualification["catalog_sha256"] == lf_original_parent_pin &&
            qualification["active_manifest_sha256"] == base_hash &&
            qualification["binding_id"] == identity["logical_id"],
        "Detached LF evidence does not qualify the requested exact reader");
  verify_binding_records(archive, payload["bindings"]);
  const auto job = retained_binding_job(archive / "sources.json", raw["id"].asString(),
                                        files["sources.json"].asString());
  check(job == origin["job"] && job["route"] == "direct" && job["source"] == source["id"] &&
            job["callable"] == raw["call"], "Detached LF reader job differs from its approval");
  const auto &closure = origin["unchanged_members"];
  check(closure.isMember(source["header"].asString()), "Detached LF source closure lacks the reader header");
  for (const auto &name : closure.getMemberNames())
    check(files["original/" + name] == closure[name][1u] &&
              digest(project_file(package / "bundle", name)) == closure[name][1u].asString(),
          "Detached LF source closure differs: " + name);
  check(contract["provider_id"] == raw["brick"] && contract["capability_id"] == raw["id"] &&
            face["callable"] == raw["call"] && face["structural_input"] == raw["from"] &&
            face["structural_output"] == raw["to"] && face["parameters"].empty() &&
            source["id"] == origin["source_id"] && source["revision"] == approval["revision"] &&
            source["archive_sha256"] == approval["sha256"] && source["source_registry_sha256"] == files["sources.json"] &&
            source["implementation_sha256"] == identity["header_sha256"] &&
            files["original/" + source["header"].asString()] == identity["header_sha256"] &&
            files["notices/text-measures-LICENSE"] == approval["rights"]["notice_sha256"] &&
            contract["qualification"]["level"] == identity["qualification"] &&
            contract["claims"]["postconditions"]["status"] == "observed" &&
            contract["fingerprint"]["suite_sha256"] == files["spec.json"] &&
            contract["fingerprint"]["observations_sha256"] == files["standalone.json"],
        "Detached LF contract differs from the reader or its qualification");
  check(suite["binding"] == identity["key"] && direct["processes_per_case"] == 2 &&
            ordinary["chain"][0u] == raw["id"] && tested["verdict"] == "passed" &&
            tested["programs_sha256"]["staged"] == ordinary["staged"]["program_sha256"],
        "Detached LF witness provenance differs");
  for (const std::string field : {"spec", "standalone", "integration", "environment"})
    check(tested[field + "_sha256"] == files[field + ".json"], "Detached LF tested-program pin differs");

  const auto &claims = record["claims"];
  check(claims["record_framing"]["value"] == "lf_delimited_bytes" &&
            claims["separator_policy"]["value"] == "exclude_from_record" &&
            claims["separator_policy"]["cases"].isArray() && !claims["separator_policy"]["cases"].empty(),
        "Missing LF separator evidence or framing claim");
  std::set<std::string> witnesses;
  for (const std::string field : {"record_framing", "separator_policy"}) {
    LfCoverage covered;
    for (const auto &name : claims[field]["cases"]) {
      check(name.isString(), "Invalid LF witness name");
      const auto example = unique_row(suite["cases"], "name", name);
      const auto records = lf_records(example, covered);
      const auto actual = unique_row(direct["cases"], "case", name);
      const auto input_pin = sha(QByteArray::fromHex(QByteArray::fromStdString(example["input_hex"].asString())).toStdString());
      check(records == example["records_hex"] && records == actual["observed"]["records_hex"] &&
                actual["exit"] == 0 && actual["files_sha256"]["in"] == input_pin,
            "Detached LF witness differs from the byte oracle");
      for (const auto *suffix : {"", "-existing"}) {
        const auto composed = unique_row(ordinary["staged"]["cases"], "case", J(name.asString() + suffix));
        check(composed["passed"] == true && composed["exit"] == 0 &&
                  composed["files_sha256"]["in"] == input_pin, "Detached LF ordinary witness differs");
      }
      witnesses.insert(name.asString());
    }
    check(covered.split && covered.kept_cr && covered.empty_record &&
              (field == "separator_policy" || (covered.tail && covered.empty_input)),
          field == "separator_policy" ? "LF separator evidence lacks required witnesses"
                                      : "LF framing evidence lacks required witnesses");
  }
  check(record == rebase_witnesses(reviewed, relative, qualification),
        "LF claims differ from their pinned review");
  return object({{"witness_cases", Json::UInt64(witnesses.size())},
      {"witness_observations", Json::UInt64(3 * witnesses.size())},
      {"detached_qualification", relative + "/manifest.json"}});
}

J read_attachment(const Path &package, const std::string &pin, const std::string &id) {
  const auto manifest = package_manifest(package, pin);
  check(manifest["interfaces"][interface_name] == attachment_view(), "Unknown input claim view");
  const auto parent = pinned(package / parent_file, parent_pin);
  const auto review_pin = manifest["files"][review_file].asString();
  check(review_pin == numeric_pin || review_pin == lf_pin, "Unknown input claim review");
  const auto reviewed = project_record(pinned(package / review_file, review_pin));
  auto expected = parent;
  expected["status"] = "disposable input claim format trial";
  expected["interfaces"][interface_name] = attachment_view();
  for (const auto *file : {records_file, parent_file, review_file})
    expected["files"][file] = manifest["files"][file];
  std::string archive;
  J qualification;
  if (review_pin == lf_pin) {
    archive = retained_import_path(reviewed["binding"]);
    const auto path = project_file(package, archive);
    qualification = package_manifest(path, lf_qualification_pin, "unllm.binding-qualification-stage/1");
    for (const auto &member : qualification["files"].getMemberNames())
      expected["files"][archive + "/" + member] = qualification["files"][member];
    expected["files"][archive + "/manifest.json"] = lf_qualification_pin;
  }
  check(expected == manifest, "Input claim trial changed the parent package");

  const auto attachment = load(package / records_file);
  check(attachment["schema"] == version && attachment["records"].size() == 1,
        "Expected one record in the input claim trial");
  const auto raw = unique_row(load(package / "bundle/providers/contracts.json")["providers"], "id", J(id));
  const auto identity = file_binding_identity(raw, package / "bundle");
  const auto record = attachment["records"][0u], key = record["binding"];
  check(key["logical_id"] == identity["logical_id"] && key["binding_sha256"] == identity["binding_sha256"],
        "Input claim attachment differs from the exact requested binding");
  auto result = archive.empty() ? verify_numeric_claim(package, parent, manifest, raw, identity, record, reviewed)
                               : verify_lf_claim(package, archive, qualification, raw, identity, record, reviewed);
  result["status"] = "format_trial_verified";
  result["manifest_sha256"] = pin;
  result["binding_id"] = id;
  result["attachment"] = record;
  return result;
}
} // namespace

int main(int argc, char **argv) try {
  using namespace v5;
  check(argc == 5, "Usage: v5-input-claim-trial stage PARENT NUMERIC_REVIEW LF_FIXTURE | "
                  "stage-lf PARENT DETACHED_QUALIFICATION LF_FIXTURE | read PACKAGE SHA256 BINDING");
  const std::string mode = argv[1];
  const auto input = fs::canonical(argv[2]);
  if (mode == "read") {
    std::cout << dump(read_attachment(input, argv[3], argv[4]));
    return 0;
  }
  const bool lf_stage = mode == "stage-lf";
  check(mode == "stage" || lf_stage, "Unknown input claim trial mode");
  auto manifest = package_manifest(input, parent_pin);
  const auto lf = project_record(pinned(argv[4], lf_pin));
  check(lf["claims"].isMember("record_framing") && lf["claims"].isMember("separator_policy"),
        "Detached LF fixture does not fit the claim record");
  const Path review = lf_stage ? argv[4] : argv[3];
  auto data = lf_stage ? lf : project_record(pinned(review, numeric_pin));
  const auto archive = lf_stage ? retained_import_path(lf["binding"]) : std::string();
  Path detached;
  if (lf_stage) {
    detached = fs::canonical(argv[3]);
    const auto qualification = package_manifest(detached, lf_qualification_pin, "unllm.binding-qualification-stage/1");
    data = rebase_witnesses(lf, archive, qualification);
  }
  const auto work = fresh_run("v5-input-claim-trial"), package = work / ".package";
  fs::copy(input, package, fs::copy_options::recursive);
  if (lf_stage) {
    check(!fs::exists(package / archive), "Detached qualification would replace inherited evidence");
    fs::create_directories((package / archive).parent_path());
    fs::copy(detached, package / archive, fs::copy_options::recursive);
    const auto archive_files = tree_hashes(package / archive);
    for (const auto &path : archive_files.getMemberNames())
      manifest["files"][archive + "/" + path] = archive_files[path];
  }
  save(package / parent_file, bytes(input / "manifest.json"));
  save(package / review_file, bytes(review));
  write(package / records_file, object({{"schema", version}, {"records", array({data})}}));
  manifest["status"] = "disposable input claim format trial";
  manifest["interfaces"][interface_name] = attachment_view();
  for (const auto *file : {records_file, parent_file, review_file})
    manifest["files"][file] = digest(package / file);
  write(package / "manifest.json", manifest);
  const auto pin = digest(package / "manifest.json");
  auto receipt = read_attachment(package, pin, lf_stage ? "read_lines" : reader);
  if (lf_stage) {
    receipt["review_sha256"] = lf_pin;
    receipt["qualification_manifest_sha256"] = lf_qualification_pin;
    receipt["original_qualification_parent_sha256"] = lf_original_parent_pin;
  } else {
    receipt["detached_lf_shape_only"] = object({{"fixture_sha256", lf_pin},
         {"claim_fields", string_array(lf["claims"].getMemberNames())}});
  }
  write(work / "receipt.json", receipt);
  run({"sync", "-f", work});
  fs::rename(package, work / "package");
  run({"sync", "-f", work});
  std::cout << (work / "package").string() << '\n' << pin << '\n';
  return 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
