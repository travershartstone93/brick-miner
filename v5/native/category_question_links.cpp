#include "pilot.hpp"
#include <iostream>

namespace {
using namespace v5;
constexpr auto review_name = "links.review.json";

std::string required_text(const J &record, const char *field) {
  const auto &value = record[field];
  check(value.isString() && !value.asString().empty(), std::string("Missing text field: ") + field);
  return value.asString();
}

std::string required_digest(const J &record, const char *field) {
  const auto digest = required_text(record, field);
  check(digest.size() == 64 && digest.find_first_not_of("0123456789abcdef") == std::string::npos,
        std::string("Invalid digest: ") + field);
  return digest;
}

std::string qualification_ref(const J &ref) {
  required_digest(ref, "sha256");
  const auto file = required_text(ref, "file");
  check(file.find('#') == std::string::npos, "Invalid qualification path");
  return file + "#" + required_text(ref, "member");
}

J project_link(const J &row) {
  const auto &witness = row["witness"], &binding = row["binding"], &refs = row["qualification"];
  const auto category = required_text(witness, "category_id");
  check(category.starts_with("application/") && row["view"] == "compatibility" &&
            row["disposition"] == "ready_for_relationship_review" &&
            row["reviewed_category_question_relationship"] == "unsupported_in_pinned_generation",
        "Evidence row is outside the retained application review scope");
  const auto member = object({{"view", row["view"]}, {"provider_id", required_text(witness, "provider_id")},
                              {"binding_id", required_text(witness, "binding_id")},
                              {"logical_id", required_digest(binding, "logical_id")},
                              {"binding_sha256", required_digest(binding, "binding_sha256")},
                              {"contract_sha256", required_digest(binding, "contract_sha256")}});
  const auto evidence = object({{"independent", qualification_ref(refs["independent"])},
                                {"integration", qualification_ref(refs["integration"])}});
  return object({{"category_id", category}, {"question_id", required_text(witness, "question_id")},
                 {"descriptor_sha256", required_digest(row, "descriptor_sha256")},
                 {"member", member}, {"evidence", evidence}});
}

struct Registry {
  J source;
  J links = array();
  J findings = array();
  std::set<std::string> link_digests;
};

using Files = std::map<std::string, std::string>;

Files prepare(const J &evidence, const J &decision, const std::string &decision_bytes,
              const std::string &decision_pin) {
  const auto generation = required_digest(decision, "generation_sha256");
  const auto evidence_pin = required_digest(decision, "evidence_sha256");
  const auto &approvals = decision["findings"], &results = evidence["results"];
  check(evidence["schema"] == "unllm.category-question-producer-evidence/1" &&
            evidence["relationship_authority"] == "none" && evidence["generation_sha256"] == generation &&
            approvals.isObject() && results.isArray() && !results.empty() && approvals.size() == results.size(),
        "Evidence generation or inventory differs from the scoped decision");

  std::map<std::string, Registry> registries;
  std::set<std::string> reviewed_cases;
  for (const auto &row : results) {
    const auto id = required_text(row["witness"], "case");
    const auto &approval = approvals[id];
    check(reviewed_cases.insert(id).second && approvals.isMember(id), "Unreviewed or repeated case: " + id);
    const auto result_pin = compact_hash(row);
    check(required_digest(approval, "result_sha256") == result_pin,
          "Reviewed evidence row differs: " + id);

    const auto link = project_link(row);
    const auto link_pin = compact_hash(link);
    const auto &registry = row["registry"];
    const auto registry_pin = required_digest(registry, "sha256");
    required_text(registry, "file");
    auto &group = registries[registry_pin];
    if (group.source.isNull())
      group.source = registry;
    check(group.source == registry && group.links.size() < 256 &&
              group.link_digests.insert(link_pin).second, "Duplicate link or inconsistent registry: " + id);

    // The decision pins the entire result, including the detailed source and qualification hashes.
    const auto rationale = required_text(approval, "rationale") +
        " Evidence SHA-256 " + evidence_pin + ", result SHA-256 " + result_pin +
        ", scoped evaluator decision SHA-256 " + decision_pin + ".";
    group.links.append(link);
    group.findings.append(object({{"link_sha256", link_pin}, {"rationale", rationale}}));
  }

  Files files{{"decision.json", decision_bytes}};
  auto bundles = array();
  for (const auto &[pin, group] : registries) {
    auto review = dump(object({{"schema", "unllm.category-question-review/1"}, {"scope", "catalog-review"},
                               {"generation_sha256", generation}, {"question_registry_sha256", pin},
                               {"findings", group.findings}}));
    const auto review_pin = sha(review);
    const auto link_file = pin + "/links.json";
    const auto review_file = pin + "/" + review_name;
    auto links = dump(object({{"schema", "unllm.category-question-links/1"}, {"generation_sha256", generation},
                              {"question_registry_sha256", pin}, {"links", group.links},
                              {"review", object({{"file", review_name}, {"sha256", review_pin}})}}));
    bundles.append(object({{"registry", group.source}, {"links", link_file}, {"review", review_file}}));
    files.emplace(link_file, std::move(links));
    files.emplace(review_file, std::move(review));
  }

  auto pins = object();
  for (const auto &[file, data] : files)
    pins[file] = sha(data);
  files.emplace("manifest.json",
                dump(object({{"schema", "unllm.local-category-question-bundle/1"},
                             {"scope", "local-advisory"}, {"generation_sha256", generation},
                             {"evidence_sha256", evidence_pin}, {"decision_sha256", decision_pin},
                             {"consumer", decision["consumer"]}, {"registries", bundles}, {"files", pins}})));
  return files;
}
} // namespace

int main(int argc, char **argv) {
  try {
    check(argc == 4, "Usage: v5-category-question-links EVIDENCE.json DECISION.json DECISION_SHA256");
    const auto decision_bytes = bytes(argv[2]);
    const auto decision_pin = sha(decision_bytes);
    check(decision_pin == argv[3], "Scoped decision SHA-256 differs");
    const auto decision = parse(decision_bytes);
    check(decision["schema"] == "unllm.local-category-question-decision/1" &&
              decision["scope"] == "local-advisory" && decision["reviewer"] == "V5 project evaluator",
          "Expected a scoped local advisory decision");
    required_text(decision["consumer"], "revision");
    required_digest(decision["consumer"], "format_sha256");
    const auto evidence = bytes(argv[1]);
    check(sha(evidence) == required_digest(decision, "evidence_sha256"), "Producer evidence SHA-256 differs");
    const auto files = prepare(parse(evidence), decision, decision_bytes, decision_pin);

    const auto run = fresh_run("v5-s4-reviewed-links");
    const auto stage = run / "pending", sealed = run / "bundle";
    for (const auto &[file, data] : files)
      save(stage / file, data);
    fs::rename(stage, sealed);
    std::cout << sealed.string() << '\n';
    return 0;
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
