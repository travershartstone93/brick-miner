#include "database.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <QByteArray>
#include <iostream>

namespace {
using namespace v5;
constexpr auto parent_pin = "e36d8bf5ce6d2b68c75422bd1555db77f463e5be6264c4d69d07c16116223621";
constexpr auto numeric_pin = "f916157ff123d30fac76bb41431f281b206e4c6dc5383f8c29379108a48f0e6b";
constexpr auto lf_pin = "4964118065d084133196a90a9cee44518efc142871a37db43fe6ff0ea741f52e";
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

J package_manifest(const Path &package, const std::string &pin) {
  auto m = pinned(package / "manifest.json", pin);
  auto actual = tree_hashes(package);
  actual.removeMember("manifest.json");
  check(actual == m["files"] && m["schema"] == "unllm.staged-acquisition/1",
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

J read_attachment(const Path &package, const std::string &pin, const std::string &id) {
  auto manifest = package_manifest(package, pin);
  check(manifest["interfaces"][interface_name] == attachment_view(), "Unknown input claim view");
  const auto parent = pinned(package / parent_file, parent_pin);
  auto expected = parent;
  expected["status"] = "disposable input claim format trial";
  expected["interfaces"][interface_name] = attachment_view();
  for (const auto *file : {records_file, parent_file, review_file})
    expected["files"][file] = manifest["files"][file];
  check(expected == manifest, "Input claim trial changed the parent package");

  const auto attachment = load(package / records_file);
  check(attachment["schema"] == version && attachment["records"].size() == 1,
        "Expected one record in the input claim trial");
  const auto raw = unique_row(load(package / "bundle/providers/contracts.json")["providers"], "id", J(id));
  const auto identity = file_binding_identity(raw, package / "bundle");
  const auto record = attachment["records"][0u], key = record["binding"];
  check(key["logical_id"] == identity["logical_id"] && key["binding_sha256"] == identity["binding_sha256"],
        "Input claim attachment differs from the exact requested binding");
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
  check(record == project_record(pinned(package / review_file, numeric_pin)) &&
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
  return object({{"status", "format_trial_verified"}, {"manifest_sha256", pin},
      {"binding_id", id}, {"attachment", record}, {"witness_observations", observations}});
}
} // namespace

int main(int argc, char **argv) try {
  using namespace v5;
  check(argc == 5, "Usage: v5-input-claim-trial stage PARENT NUMERIC_REVIEW LF_FIXTURE | read PACKAGE SHA256 BINDING");
  const std::string mode = argv[1];
  const auto input = fs::canonical(argv[2]);
  if (mode == "read") {
    std::cout << dump(read_attachment(input, argv[3], argv[4]));
    return 0;
  }
  check(mode == "stage", "Unknown input claim trial mode");
  auto manifest = package_manifest(input, parent_pin);
  const auto data = project_record(pinned(argv[3], numeric_pin));
  const auto lf = project_record(pinned(argv[4], lf_pin));
  check(lf["claims"].isMember("record_framing") && lf["claims"].isMember("separator_policy"),
        "Detached LF fixture does not fit the claim record");
  const auto work = fresh_run("v5-input-claim-trial"), package = work / ".package";
  fs::copy(input, package, fs::copy_options::recursive);
  save(package / parent_file, bytes(input / "manifest.json"));
  save(package / review_file, bytes(argv[3]));
  write(package / records_file, object({{"schema", version}, {"records", array({data})}}));
  manifest["status"] = "disposable input claim format trial";
  manifest["interfaces"][interface_name] = attachment_view();
  for (const auto *file : {records_file, parent_file, review_file})
    manifest["files"][file] = digest(package / file);
  write(package / "manifest.json", manifest);
  const auto pin = digest(package / "manifest.json");
  auto receipt = read_attachment(package, pin, reader);
  receipt["detached_lf_shape_only"] = object({{"fixture_sha256", lf_pin},
       {"claim_fields", string_array(lf["claims"].getMemberNames())}});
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
