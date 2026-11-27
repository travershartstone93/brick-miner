#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <algorithm>
#include <string_view>

namespace v5 {
namespace {
struct ReadAliasScope {
  const char *canonical;
  const char *component;
  const char *callable;
  const char *port;
  const char *transform;
  const char *outcome;
};

constexpr ReadAliasScope named_sets{"named_sets", "x02", "bricks::named<brick_data::Graph>",
                                    "prerequisites", "schedule", "parallel_layers"};
constexpr ReadAliasScope nested_lists{"nested_lists", "x03", "bricks::groups",
                                       "layers", "reverse_groups", "reverse_order"};
constexpr auto writer_id = "write_nested_lists";

std::string hyphenated(std::string text) {
  std::replace(text.begin(), text.end(), '_', '-');
  return text;
}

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

J reversal_preflight(const Path &bundle, const J &rows, const J &job) {
  const auto ref = job["preflight"];
  const auto file = bytes(project_file(runs, ref["path"].asString()));
  check(sha(file) == ref["sha256"].asString(), "Changed group reversal preflight");
  const auto reply = parse(file);
  const auto &program = reply["providers"][0u];
  const auto &steps = program["plan"]["steps"];
  const auto transform = select_binding(rows, "reverse_order", "x10", "layers", "layers");
  const auto identity = file_binding_identity(transform, bundle);
  check(reply["providers"].size() == 1 && reply["gaps"].empty() &&
            reply["interpretation_errors"].empty() && reply["clarifications"].empty() &&
            program["status"] == "complete" && program["uncovered"].empty() &&
            program["typed_gaps"].empty() && steps.size() == 3 &&
            steps[0u]["provider"] == "read_nested_lists" &&
            steps[1u]["provider"] == nested_lists.transform &&
            steps[2u]["provider"] == writer_id &&
            identity["key"]["binding_id"] == nested_lists.transform &&
            identity["binding_sha256"] == ref["transform_binding_sha256"] &&
            identity["header_sha256"] == ref["transform_header_sha256"],
        "Group reversal preflight differs from the pinned alias, transform or writer");
  return object({{"transform", identity}, {"emission_sha256", sha(program["source"].asString())}});
}

J ordinary(const Path &work, const Path &bundle, const J &raw, const J &fixture,
           const J &previous, const ReadAliasScope &scope) {
  const auto spec = goal(scope.outcome);
  const auto chain = array({raw["id"], scope.transform, writer_id});
  const auto baseline = emit_json_file_suite(work, verified_base(), "baseline", spec,
                                             chain, fixture[scope.transform]);
  const auto staged = emit_json_file_suite(work, bundle, "staged", spec,
                                           chain, fixture[scope.transform]);
  check(baseline == staged, "Active and staged read aliases differ");
  if (previous.isMember("emission_sha256"))
    check(baseline["emission_sha256"] == previous["emission_sha256"],
          "Group reversal emission differs from the pinned preflight");
  else
    check(baseline == previous["waves"]["baseline"],
          "Read alias no longer reproduces the pinned schedule composition");

  const auto cut = work / "control-bundle";
  write_tree(cut, remove_binding(read_tree(bundle), raw));
  const auto reduced = plan(cut, spec, work / "removed");
  const auto &provider = reduced["providers"][0u];
  const auto &gaps = provider["typed_gaps"];
  const auto &steps = provider["plan"]["steps"];
  auto remaining = array();
  for (const auto &step : steps)
    if (step.isMember("provider"))
      remaining.append(step["provider"]);
  check(reduced["interpretation_errors"].empty() && reduced["clarifications"].empty() &&
            reduced["providers"].size() == 1 && provider["status"] == "partial" &&
            provider["uncovered"].empty() && remaining == array({scope.transform, writer_id}) &&
            gaps.size() == 1 && gaps[0u]["from"] == raw["from"] && gaps[0u]["to"] == raw["to"],
        "Read alias removal did not isolate the pipeline input");
  const std::string canonical = scope.canonical;
  const auto remaining_key = "remaining_" + canonical;
  const auto canonical_route = emit_json_file_suite(work, cut, hyphenated(remaining_key), goal(canonical),
      array({canonical, "write_" + canonical}), array({fixture[canonical]}));
  return object({{"baseline", baseline}, {"staged", staged},
                 {"removed", object({{"steps", steps}, {"typed_gaps", gaps},
                                     {"bundle_sha256", digest(cut / "SHA256SUMS")}})},
                 {remaining_key, canonical_route}});
}

Path qualify_alias(const Path &package, const std::string &pin, const Path &registry,
                   const std::string &registry_pin, const ReadAliasScope &scope) {
  verify(package, pin);
  const auto alias_id = "read_" + std::string(scope.canonical);
  const bool reversal = std::string_view(scope.transform) == "reverse_groups";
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
  const auto raw = object({{"id", alias_id}, {"brick", scope.component}, {"header", "structure.hpp"},
                           {"call", scope.callable}, {"args", array()},
                           {"from", "in:application/json"}, {"to", scope.port}});
  check(std::count(rows.begin(), rows.end(), raw) == 1 && job["callable"] == raw["call"],
        "Wrong exact read alias registration");
  const auto record = file_binding_identity(raw, bundle);
  check_priority(job["priority"], pin, record);
  const auto alias = object({{"schema", "unllm.binding-read-alias/1"},
                             {"canonical_scope", job["canonical"]}});
  const auto canonical = review_read_alias(package, pin, alias, raw);
  const auto prior = scope_path(job["canonical"]);
  const auto contract = load(prior / "contract.json");
  check(canonical["capability_id"] == scope.canonical &&
            sha(dump(contract)) == canonical["contract_sha256"].asString(),
        "Canonical structural reader contract no longer reproduces");

  const auto writer = object({{"id", writer_id}, {"brick", "j85"},
                              {"header", "structure.hpp"}, {"call", "bricks::save_groups"},
                              {"args", array()}, {"from", "layers"}, {"to", "out:application/json"}});
  const auto writer_identity = file_binding_identity(writer, bundle);
  auto key = writer_identity["key"];
  key["binding_sha256"] = writer_identity["binding_sha256"];
  key["header_sha256"] = writer_identity["header_sha256"];
  const auto pipeline = review_binding_stage(package, pin, job["pipeline"], key);
  const auto pipeline_stage = scope_path(job["pipeline"]);
  const auto previous = reversal ? reversal_preflight(bundle, rows, job)
                                 : load(pipeline_stage / "integration.json");
  auto cases = load(pipeline_stage / "spec.json")["schedule"];
  if (reversal) {
    const auto raw_cases = bytes(project_file(v5_root().parent_path(), job["tests"].asString()));
    check(sha(raw_cases) == job["tests_sha256"].asString(), "Changed group reversal fixtures");
    cases = parse(raw_cases);
  }
  const auto fixture = object({{scope.transform, cases},
                               {scope.canonical, load(prior / "spec.json")["cases"][0u]}});

  const auto work = fresh_run("v5-" + hyphenated(alias_id)), stage = work / ".stage";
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
  if (reversal)
    source["preflight"] = previous;
  write(stage / "source.json", source);
  write(stage / "alias-fixtures.json", fixture);
  const auto tools = file_qualification_tools();
  const auto env = load(stage / "environment.json");
  for (const auto &field : tools.getMemberNames())
    check(env[field] == tools[field], "Read alias test tool changed: " + field);
  check(digest("/usr/lib/libQt6Core.so.6") == src["qt_core_sha256"].asString() &&
            run({"pkg-config", "--modversion", "pugixml"}) == src["pugixml_version"].asString(),
        "Read alias runtime changed");
  write(stage / "integration.json", ordinary(work, bundle, raw, fixture, previous, scope));
  check(tools == file_qualification_tools(), "Read alias test tools changed during qualification");
  return seal_file_qualification(work, package, pin, array({record}), 0, contract);
}
} // namespace

Path qualify_named_sets_alias(const Path &package, const std::string &pin,
                              const Path &registry, const std::string &registry_pin) {
  return qualify_alias(package, pin, registry, registry_pin, named_sets);
}

Path qualify_nested_lists_alias(const Path &package, const std::string &pin,
                                 const Path &registry, const std::string &registry_pin) {
  return qualify_alias(package, pin, registry, registry_pin, nested_lists);
}
} // namespace v5
