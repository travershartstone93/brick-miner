#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <algorithm>

namespace v5 {
namespace {
const std::string alias_id = "read_named_sets";

Path scope_path(const J &scope) {
  return project_file(runs, scope["manifest"].asString()).parent_path();
}

void check_priority(const J &ref, const std::string &pin, const J &record) {
  const auto bytes_in = bytes(project_file(runs, ref["path"].asString()));
  check(sha(bytes_in) == ref["sha256"].asString(), "Changed alias priority ledger");
  const auto prior = parse(bytes_in);
  const auto &rows = prior["active_bindings"];
  auto identity = record;
  identity.removeMember("contract_sha256");
  identity.removeMember("qualification");
  const auto matches = std::count_if(rows.begin(), rows.end(), [&](const J &row) {
    return row["binding"] == identity && row["ledger_revision"] == ref["ledger_revision"] &&
           row["disposition"] == "pending-qualification" &&
           row["saved_interpretation_requests"].empty() && row["supplied_requests"].empty();
  });
  check(prior["catalog_sha256"] == pin && prior["needs_evidence_with_saved_interpretation_use"].empty() &&
            matches == 1, "Read alias is not the selected pending ledger entry");
}

J goal(const std::string &outcome) {
  return spec_for("application/json", "application/json",
                  object({{"outcome", outcome}, {"parameters", object()}, {"uncovered", array()}}));
}

J ordinary(const Path &work, const Path &bundle, const J &raw, const J &fixture,
           const J &previous) {
  const auto schedule = goal("parallel_layers");
  const auto chain = array({alias_id, "schedule", "write_nested_lists"});
  const auto baseline = emit_json_file_suite(work, verified_base(), "baseline", schedule,
                                             chain, fixture["schedule"]);
  const auto staged = emit_json_file_suite(work, bundle, "staged", schedule,
                                           chain, fixture["schedule"]);
  check(baseline == staged && baseline == previous["waves"]["baseline"],
        "Read alias no longer reproduces the pinned schedule composition");

  const auto cut = work / "control-bundle";
  write_tree(cut, remove_binding(read_tree(bundle), raw));
  const auto reduced = plan(cut, schedule, work / "removed");
  const auto &provider = reduced["providers"][0u];
  const auto &gaps = provider["typed_gaps"];
  const auto &steps = provider["plan"]["steps"];
  auto remaining = array();
  for (const auto &step : steps)
    if (step.isMember("provider"))
      remaining.append(step["provider"]);
  check(reduced["interpretation_errors"].empty() && reduced["clarifications"].empty() &&
            reduced["providers"].size() == 1 && provider["status"] == "partial" &&
            provider["uncovered"].empty() && remaining == array({"schedule", "write_nested_lists"}) &&
            gaps.size() == 1 && gaps[0u]["from"] == raw["from"] && gaps[0u]["to"] == raw["to"],
        "Read alias removal did not isolate the scheduling input");
  const auto named = emit_json_file_suite(work, cut, "remaining-named-sets", goal("named_sets"),
      array({"named_sets", "write_named_sets"}), array({fixture["named_sets"]}));
  return object({{"baseline", baseline}, {"staged", staged},
                 {"removed", object({{"steps", steps}, {"typed_gaps", gaps},
                                     {"bundle_sha256", digest(cut / "SHA256SUMS")}})},
                 {"remaining_named_sets", named}});
}
} // namespace

Path qualify_named_sets_alias(const Path &package, const std::string &pin,
                              const Path &registry, const std::string &registry_pin) {
  verify(package, pin);
  const auto src = sources()["retained-nested-lists"];
  const auto job = retained_binding_job(registry, alias_id, registry_pin);
  check(src["approval"] == "local-pilot" && src["method"] == "reviewed-local-git-archive" &&
            digest(src["archive"].asString()) == src["sha256"].asString() &&
            job == retained_binding_job(v5_root() / "sources.json", alias_id) &&
            job["source"] == src["id"] && job["route"] == "direct" &&
            job["stream"] == "foundational" && !job["approval_reference"].asString().empty(),
        "Unapproved or changed read alias job");
  const auto bundle = package / "bundle";
  const auto rows = load(bundle / "providers/contracts.json")["providers"];
  const auto raw = object({{"id", alias_id}, {"brick", "x02"}, {"header", "structure.hpp"},
                           {"call", "bricks::named<brick_data::Graph>"}, {"args", array()},
                           {"from", "in:application/json"}, {"to", "prerequisites"}});
  check(std::count(rows.begin(), rows.end(), raw) == 1 && job["callable"] == raw["call"],
        "Wrong exact read alias registration");
  const auto record = file_binding_identity(raw, bundle);
  check_priority(job["priority"], pin, record);
  const auto alias = object({{"schema", "unllm.binding-read-alias/1"},
                             {"canonical_scope", job["canonical"]}});
  const auto canonical = review_read_alias(package, pin, alias, raw);
  const auto prior = scope_path(job["canonical"]);
  const auto contract = load(prior / "contract.json");
  check(canonical["capability_id"] == "named_sets" &&
            sha(dump(contract)) == canonical["contract_sha256"].asString(),
        "Canonical named-set contract no longer reproduces");

  const auto writer = object({{"id", "write_nested_lists"}, {"brick", "j85"},
                              {"header", "structure.hpp"}, {"call", "bricks::save_groups"},
                              {"args", array()}, {"from", "layers"}, {"to", "out:application/json"}});
  const auto writer_identity = file_binding_identity(writer, bundle);
  auto key = writer_identity["key"];
  key["binding_sha256"] = writer_identity["binding_sha256"];
  key["header_sha256"] = writer_identity["header_sha256"];
  const auto pipeline = review_binding_stage(package, pin, job["pipeline"], key);
  const auto pipeline_stage = scope_path(job["pipeline"]);
  const auto previous = load(pipeline_stage / "integration.json");
  const auto fixture = object({{"schedule", load(pipeline_stage / "spec.json")["schedule"]},
                               {"named_sets", load(prior / "spec.json")["cases"][0u]}});

  const auto work = fresh_run("v5-read-named-sets"), stage = work / ".stage";
  fs::create_directory(work / ".test-programs");
  auto source = retained_source(stage, src["id"].asString(), "project-LICENSE");
  save_file_registry(stage, src, registry, registry_pin);
  fs::rename(stage / "sources.json", stage / "alias-sources.json");
  check(source["unchanged_members"] == load(prior / "source.json")["unchanged_members"],
        "Read alias source closure changed");
  for (const auto &file : source["unchanged_members"].getMemberNames())
    check(digest(bundle / file) == source["unchanged_members"][file][1u].asString(),
          "Read alias source closure differs from its archive");
  for (const auto *name : {"sources.json", "spec.json", "standalone.json", "client.cpp",
                           "environment.json", "annotation.json"})
    fs::copy_file(prior / name, stage / name);
  for (const auto &notice : src["dependency_notices"]) {
    const auto file = notice["path"].asString();
    const auto contents = bytes(project_file("/usr/share/licenses", file));
    check(sha(contents) == notice["sha256"].asString() &&
              contents == bytes(prior / "notices" / file), "Read alias dependency notice changed");
    save(stage / "notices" / file, contents);
  }
  source["binding"] = raw;
  source["job"] = job;
  source["alias"] = alias;
  source["pipeline"] = pipeline;
  write(stage / "source.json", source);
  write(stage / "alias-fixtures.json", fixture);
  const auto tools = file_qualification_tools();
  const auto env = load(stage / "environment.json");
  for (const auto &field : tools.getMemberNames())
    check(env[field] == tools[field], "Read alias test tool changed: " + field);
  check(digest("/usr/lib/libQt6Core.so.6") == src["qt_core_sha256"].asString() &&
            run({"pkg-config", "--modversion", "pugixml"}) == src["pugixml_version"].asString(),
        "Read alias runtime changed");
  write(stage / "integration.json", ordinary(work, bundle, raw, fixture, previous));
  check(tools == file_qualification_tools(), "Read alias test tools changed during qualification");
  return seal_file_qualification(work, package, pin, array({record}), 0, contract);
}
} // namespace v5
