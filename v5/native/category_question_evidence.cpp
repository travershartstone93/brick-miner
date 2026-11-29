#include "database.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <iostream>

namespace {
using namespace v5;

J pinned(const Path &file, const J &pin, const std::string &diagnostic) {
  const auto data = bytes(file);
  check(pin.isString() && sha(data) == pin.asString(), diagnostic);
  return parse(data);
}

J reference(const Path &root, const J &record) {
  const auto name = record["file"].asString();
  return pinned(project_file(root, name), record["sha256"], "Source pin differs: " + name);
}

struct Catalog {
  Path root;
  J manifest;

  J file_pin(const std::string &name) const {
    const auto &pin = manifest["files"][name];
    check(pin.isString(), "Catalog file has no pin: " + name);
    return object({{"file", name}, {"sha256", pin}});
  }

  J read(const std::string &name) const { return reference(root, file_pin(name)); }

  J qualification(const J &link) const {
    const auto ref = link.asString();
    const auto hash = ref.find('#');
    check(hash != std::string::npos && hash + 1 < ref.size(), "Unresolved qualification reference");
    auto result = file_pin(ref.substr(0, hash));
    result["member"] = ref.substr(hash + 1);
    check(reference(root, result).isMember(result["member"].asString()),
          "Missing qualification member: " + ref);
    return result;
  }
};

template <typename Match>
J unique(const J &rows, Match matches, const std::string &name) {
  check(rows.isArray(), "Expected a list of " + name);
  J result;
  for (const auto &row : rows) {
    if (!matches(row))
      continue;
    check(result.isNull(), "Ambiguous " + name);
    result = row;
  }
  check(result.isObject(), "Missing " + name);
  return result;
}

J projected_unit(const Catalog &catalog, Database &db, const J &key, const J &witness) {
  const auto provider = witness["provider_id"], binding = witness["binding_id"];
  const auto port = unique(catalog.read("semantic-ports.json"), [&](const J &row) {
    return row["provider"] == provider && row["binding"] == binding && row["direction"] == "output";
  }, "output semantic port");
  const auto unit = port["unit"];
  check(unit.isString() && port["unit_status"] == "observed" &&
            port["contract_hash"] == key["contract_sha256"] &&
            db.query("SELECT unit,unit_status,contract_hash FROM semantic_port "
                     "WHERE provider=? AND binding=? AND direction='output'",
                     {provider.asString(), binding.asString()}) ==
                std::vector<Strings>{{unit.asString(), "observed", key["contract_sha256"].asString()}},
        "Output unit lacks matching observed evidence in the exact port");
  auto sources = array();
  for (const auto &link : port["evidence"]) {
    if (link.asString().find('#') != std::string::npos)
      sources.append(catalog.qualification(link));
    else {
      catalog.read(link.asString());
      sources.append(catalog.file_pin(link.asString()));
    }
  }
  check(!sources.empty(), "Missing observed unit sources");
  return object({{"answer_value", unit}, {"support", "observed_projected_unit"},
                 {"projection", catalog.file_pin("semantic-ports.json")}, {"port", port},
                 {"sources", sources}});
}

J reviewed_domain(const Catalog &catalog, const Path &profile_root, const J &profile,
                  const J &key, const J &contract, const J &qualification) {
  const auto reviewed = reference(profile_root, profile["review"]);
  const auto &claim = reviewed["claims"]["domain"];
  const auto &fingerprint = contract["fingerprint"];
  check(reviewed["schema"] == "unllm.reviewed-input-record-claims-fixture/1" &&
            reviewed["binding"] == key &&
            reviewed["qualification_manifest_sha256"] ==
                catalog.manifest["interfaces"]["reviewed_local_batch"]["qualification_sha256"] &&
            claim["value"].isString() && claim["cases"].isArray() && !claim["cases"].empty(),
        "Domain review is outside the exact retained binding and qualification");
  const auto &direct = qualification["independent"], &ordinary = qualification["integration"];
  const auto direct_record = reference(catalog.root, direct)[direct["member"].asString()];
  const auto ordinary_record = reference(catalog.root, ordinary)[ordinary["member"].asString()];
  const auto &evidence = reviewed["evidence"];
  check(evidence.isObject() && evidence.size() == 3, "Incomplete domain witness set");
  bool suite_matches = false, direct_matches = false, ordinary_matches = false;
  auto sources = array();
  for (const auto &name : evidence.getMemberNames()) {
    const auto file = catalog.file_pin(name);
    check(file["sha256"] == evidence[name], "Domain witness pin differs: " + name);
    const auto data = reference(catalog.root, file);
    suite_matches |= file["sha256"] == fingerprint["suite_sha256"];
    direct_matches |= file["sha256"] == fingerprint["observations_sha256"] && data == direct_record;
    ordinary_matches |= data == ordinary_record;
    sources.append(file);
  }
  const auto &route = ordinary_record["standalone_file_route"];
  check(suite_matches && direct_matches && ordinary_matches &&
            direct_record["binding"]["logical_id"] == key["logical_id"] &&
            direct_record["binding"]["binding_sha256"] == key["binding_sha256"] &&
            route["chain"].isArray() && !route["chain"].empty() &&
            route["chain"][0u] == direct["member"] &&
            !catalog.manifest["interfaces"].isMember("input_record_claims"),
        "Domain review does not match the ordinary route or its projection scope");
  std::set<std::string> cases;
  for (const auto &name : claim["cases"]) {
    check(name.isString() && cases.insert(name.asString()).second, "Invalid repeated domain witness");
    const auto observation = unique(direct_record["cases"], [&](const J &row) {
      return row["case"] == name;
    }, "reviewed direct observation");
    for (const auto *state : {"absent", "existing"}) {
      const auto emitted = unique(route["cases"], [&](const J &row) {
        return row["case"] == name && row["destination_before"] == state;
      }, "reviewed ordinary observation");
      for (const auto *field : {"input_sha256", "exit", "value"})
        check(dump(emitted[field]) == dump(observation[field]), "Direct and ordinary domain witnesses differ");
    }
  }
  return object({{"answer_value", claim["value"]}, {"support", "reviewed_bounded_observations"},
                 {"review", profile["review"]}, {"cases", claim["cases"]}, {"sources", sources},
                 {"discoverable_typed_input_claim", "unsupported_in_pinned_generation"}});
}

J extract(const Catalog &catalog, Database &db, const J &witness, const J &profile,
          const Path &experiments, const Path &profile_root) {
  const auto provider = witness["provider_id"], binding = witness["binding_id"];
  const auto raw = unique(catalog.read("bundle/providers/contracts.json")["providers"],
                         [&](const J &row) { return row["brick"] == provider && row["id"] == binding; },
                         "ordinary binding");
  const auto identity = file_binding_identity(raw, catalog.root / "bundle");
  const auto &logical = identity["logical_id"], &digest = identity["binding_sha256"];
  const auto contract = unique(catalog.read("contracts.json"), [&](const J &row) {
    return row["provider_id"] == provider && row["capability_id"] == raw["effect"] &&
           row["interface"]["structural_input"] == raw["from"] &&
           row["interface"]["structural_output"] == raw["to"];
  }, "qualified contract");
  const auto contract_hash = sha(dump(contract));
  const auto contract_digest = compact_hash(contract);
  const auto &qual = contract["qualification"];
  check(contract["interface"]["callable"] == raw["call"] &&
            contract["source"]["implementation_sha256"] == identity["header_sha256"] &&
            qual["level"] == "ordinary-emission-tested" && J(contract_digest) == profile["contract_digest"],
        "Qualified contract differs from the exact callable or witness");
  const auto category = witness["category_id"];
  check(db.query("SELECT m.binding_sha256,m.contract_sha256,b.input,b.output,b.capability "
                 "FROM category_membership m JOIN binding_category b USING(view,logical_id) "
                 "WHERE m.category=? AND m.view='compatibility' AND m.logical_id=? "
                 "AND b.component_id=? AND b.binding_id=?",
                 {category.asString(), logical.asString(), provider.asString(), binding.asString()}) ==
            std::vector<Strings>{{digest.asString(), contract_hash, raw["from"].asString(),
                                  raw["to"].asString(), raw["effect"].asString()}},
        "Category has no matching exact qualified binding");

  const auto registry = reference(experiments, profile["registry"]);
  check(registry["schema"] == "unllm.goal-questions/1", "Unsupported question registry");
  const auto descriptor = unique(registry["questions"], [&](const J &row) {
    return row["id"] == witness["question_id"];
  }, "question descriptor");
  check(J(compact_hash(descriptor)) == profile["descriptor_sha256"] &&
            descriptor["profile"]["version"] == "unllm.semantic-task/1" &&
            descriptor["answer"]["type"] == "enum", "Question descriptor differs from witness");

  const auto key = object({{"logical_id", logical}, {"binding_sha256", digest},
                           {"contract_sha256", contract_hash}});
  const auto qualification = object({{"independent", catalog.qualification(qual["independent"])},
                                     {"integration", catalog.qualification(qual["integration"])}});
  J evidence;
  if (descriptor["path"] == array({"output", "unit"}))
    evidence = projected_unit(catalog, db, key, witness);
  else if (descriptor["path"] == array({"input", "domain"}))
    evidence = reviewed_domain(catalog, profile_root, profile, key, contract, qualification);
  else
    check(false, "No evidence reader for this question path");
  unique(descriptor["answer"]["options"], [&](const J &option) {
    return option["value"] == evidence["answer_value"];
  }, "supported descriptor option");
  return object({{"witness", witness}, {"view", "compatibility"}, {"binding", key},
                 {"contract_digest", contract_digest}, {"header_sha256", identity["header_sha256"]},
                 {"registry", profile["registry"]},
                 {"descriptor_sha256", profile["descriptor_sha256"]}, {"question_path", descriptor["path"]},
                 {"qualification", qualification},
                 {"relevance", evidence}, {"disposition", "ready_for_relationship_review"},
                 {"reviewed_category_question_relationship", "unsupported_in_pinned_generation"}});
}

J batch(const Path &experiments, const Path &package, const Path &plan, const std::string &pin) {
  const auto inputs = pinned(plan, pin, "Batch plan SHA-256 differs");
  check(inputs["schema"] == "unllm.category-question-evidence-batch/1", "Unsupported batch plan");
  const Catalog catalog{package, pinned(package / "manifest.json", inputs["generation_sha256"],
                                        "Catalog generation SHA-256 differs")};
  auto tree = tree_hashes(package);
  tree.removeMember("manifest.json");
  check(catalog.manifest["schema"] == "unllm.staged-acquisition/1" && tree == catalog.manifest["files"] &&
            catalog.manifest["interfaces"]["category_discovery"]["version"] ==
                "unllm.qualified-category-discovery/2",
        "Catalog tree or category interface differs");
  const auto witnesses = reference(experiments, inputs["witnesses"]);
  const auto &profiles = inputs["profiles"];
  check(witnesses.isArray() && !witnesses.empty() && profiles.isObject() &&
            witnesses.size() == profiles.size(), "Batch profiles and witnesses differ");
  Database db(package / "contracts.sqlite", true);
  db.script("PRAGMA trusted_schema=OFF");
  auto results = array();
  std::set<std::string> seen;
  for (const auto &witness : witnesses) {
    const auto name = witness["case"].asString();
    check(!name.empty() && seen.insert(name).second && profiles.isMember(name), "Missing or duplicate case");
    results.append(extract(catalog, db, witness, profiles[name], experiments, plan.parent_path()));
  }
  return object({{"schema", "unllm.category-question-producer-evidence/1"},
                 {"generation_sha256", inputs["generation_sha256"]},
                 {"batch_sha256", pin}, {"witnesses", inputs["witnesses"]},
                 {"relationship_authority", "none"}, {"results", results}});
}
} // namespace

int main(int argc, char **argv) {
  try {
    check(argc == 5, "Usage: v5-category-question-evidence EXPERIMENTS PACKAGE BATCH.json BATCH_SHA256");
    std::cout << dump(batch(argv[1], argv[2], fs::absolute(argv[3]), argv[4]));
    check(std::cout.good(), "Could not write category question evidence");
    return 0;
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
