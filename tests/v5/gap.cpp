#include "pilot.hpp"
#include <iostream>
#include <sstream>
using namespace v5;
namespace {
const std::string successor =
    "4f87953e1e215409febd74393e3f319c7732b78cbd3f628d2412c05d2e2d3bd4";
J receipt(const Strings &args, const std::string &disposition) {
  auto raw = run(args);
  auto split = raw.rfind(' ');
  check(split != raw.npos, "missing receipt pin");
  Path file = raw.substr(0, split);
  check_corpus(file);
  std::string pin;
  std::istringstream(raw.substr(split + 1)) >> pin;
  check(digest(file) == pin, "published receipt pin mismatch");
  auto result = load(file);
  check(result["disposition"] == disposition &&
            result["scheduled_jobs"].empty() &&
            result["mining_authorized"] == false &&
            result["activated"] == false,
        "incorrect disposition or authority");
  return object(
      {{"file", file.string()}, {"sha256", pin}, {"receipt", result}});
}
void rejected(const Strings &args, const std::string &reason) {
  auto p = execute(args);
  check(p.status != 0 && p.out.empty() && p.err.find(reason) != p.err.npos,
        "expected rejection " + reason + ", observed " + p.err);
}

Strings intake_args(const Path &cli, const Path &gap, const std::string &gap_pin) {
  const auto package = runs / "v5-input-claim-trial-XX6EazNk/package";
  return {cli, gap, gap_pin, package, package,
          "0a7449074b90d2ed13c1a85966a636ddfa6be5eec448beaaa033615088c22e1f"};
}

J check_open_replay(const Strings &args, const J &input, const std::string &disposition) {
  const auto first = receipt(args, disposition);
  const auto repeat = receipt(args, disposition);
  const auto &result = first["receipt"];
  check(first["sha256"] == repeat["sha256"] &&
            result["gap_sha256"] == J(args[2]) &&
            result["catalog_sha256"] == input["catalog_sha256"] &&
            result["reviewed_catalog_sha256"] == J(args[5]) &&
            result["gap_id"] == input["gap_id"] &&
            result["obligation_ids"] == input["obligation_ids"] &&
            result["typed_task_sha256"] == J(compact_hash(input["typed_task"])) &&
            result["diagnosis"] == input["diagnosis"] &&
            result["proposed_providers"] == array() &&
            result.isMember("proposed_catalog_sha256") &&
            result["proposed_catalog_sha256"].isNull(),
        "Open gap return changed the admitted task, diagnosis, or authority");
  return object({{"path", first["file"]}, {"repeat_path", repeat["file"]},
                 {"sha256", first["sha256"]}, {"gap_id", result["gap_id"]},
                 {"typed_task_sha256", result["typed_task_sha256"]}});
}

void refused_input(Strings args, const Path &controls, const J &mutated,
                   const std::string &name, const std::string &why) {
  const auto file = controls / (name + ".json");
  write(file, mutated);
  args[1] = file;
  args[2] = digest(file);
  rejected(args, why);
}

void rehash_identity(J &gap) {
  auto identity = object();
  for (const auto *field : {"goal_id", "obligation_ids", "typed_task", "input_domain_obligations",
                           "input_record_framing_obligations", "input_separator_policy_obligations"})
    if (gap.isMember(field))
      identity[field] = gap[field];
  gap["gap_id"] = compact_hash(identity);
}

J check_lf_gap(const Path &cli, const Path &controls) {
  const auto gap = volume / "unllm/experiments/v5-h5b-code-point-intent-gap-7Lm87kNh"
                            "/verified-a/scalars/gap/gap.json";
  const auto args = intake_args(cli, gap,
      "55aa4afffdedd32abb7dd830be4c0a196ce441dbb9d30a4f75b10d2a58e53a7b");
  const auto input = load(gap);
  auto result = check_open_replay(args, input, "returned_to_intake");
  check(result["sha256"] == "402e2ae109332ecbf30cd495af3870345eb34b8822ed395fcceef58d2b35f7ba",
        "Earlier LF intake receipt bytes changed");
  auto refusal = [&](const J &mutated, const std::string &name, const std::string &why) {
    refused_input(args, controls, mutated, name, why);
  };
  auto mutated = input;
  mutated["input_record_framing_obligations"][0] = "S3";
  refusal(mutated, "lf-rebound-obligation", "gap identity differs");
  mutated["input_record_framing_obligations"][0] = "Q1";
  // Even an internally consistent replacement digest cannot cite an unadmitted ID.
  rehash_identity(mutated);
  refusal(mutated, "lf-unadmitted-obligation", "outside admitted obligations");
  mutated = input;
  mutated.removeMember("input_separator_policy_obligations");
  refusal(mutated, "lf-missing-separator-obligations", "must travel together: separator_policy");
  mutated = input;
  mutated["typed_task"]["input"]["separator_policy"] = "include_in_record";
  refusal(mutated, "lf-invalid-separator", "unsupported record framing or separator policy");
  mutated = input;
  mutated["typed_task"]["input_type"] = "application/json";
  refusal(mutated, "lf-wrong-input-type", "record framing requires a plain text sequence input");
  mutated = input;
  mutated["diagnosis"]["route"] = "construction";
  refusal(mutated, "lf-attachment-outside-intake", "Qualified view changed inherited manifest metadata");

  result["negative_controls"] = array({"rebound obligation with stale gap identity",
                                       "unadmitted obligation with recomputed identity",
                                       "missing separator obligations",
                                       "unsupported separator policy", "wrong input type",
                                       "claim attachment outside intake"});
  return result;
}

J check_utf8_gap(const Path &cli, const Path &controls) {
  const auto handoff = volume / "unllm/experiments/v5-h5b-utf8-premise-JzmeTSwS/verified-a";
  const auto plain = handoff / "plain/jobs/file-build-reKjqD/gap.json";
  const auto utf8 = handoff / "scalars/jobs/file-build-VeAQLY/gap.json";
  const auto plain_args = intake_args(cli, plain,
      "a2989aa96e50224dbde7163935e719f1b81bc2bfcb1d58bea5090d17a29b2661");
  const auto plain_result = check_open_replay(plain_args, load(plain), "returned_to_intake");
  check(plain_result["sha256"] == "bb83a5a4a6948247f2b04ea7861037237e4931b351443f094fadaaf69ae9b951",
        "Plain intake receipt bytes changed");
  const auto args = intake_args(cli, utf8,
      "ee90f729ef2b542c0a548854ef1315a08f7dce6f26d0f201da3808a190375461");
  const auto input = load(utf8);
  check(input["typed_task"]["input"]["domain"] == "valid_utf8" &&
            input["input_domain_obligations"] == array({"S1", "field.file.input.domain"}),
        "Frozen UTF-8 premise or its S1 obligation link differs");
  auto result = check_open_replay(args, input, "returned_to_intake");
  check(result["gap_id"] != plain_result["gap_id"] &&
            result["typed_task_sha256"] != plain_result["typed_task_sha256"],
        "Plain input and UTF-8 premise shared an identity");

  auto refusal = [&](const J &mutated, const std::string &name, const std::string &why) {
    refused_input(args, controls, mutated, name, why);
  };
  auto mutated = input;
  mutated.removeMember("input_domain_obligations");
  refusal(mutated, "utf8-missing-obligations", "must travel together: domain");
  mutated = input;
  mutated["typed_task"]["input"].removeMember("domain");
  refusal(mutated, "utf8-missing-premise", "must travel together: domain");
  mutated = input;
  mutated["input_domain_obligations"][0] = "S2";
  refusal(mutated, "utf8-rebound-obligation", "gap identity differs");
  mutated["input_domain_obligations"][0] = "Q1";
  rehash_identity(mutated);
  refusal(mutated, "utf8-unadmitted-obligation", "outside admitted obligations: domain");
  mutated = input;
  mutated["typed_task"]["input"]["domain"] = "repair_utf8";
  refusal(mutated, "utf8-unknown-domain", "unsupported file input domain");
  mutated = input;
  mutated["typed_task"]["input_type"] = "application/json";
  refusal(mutated, "utf8-wrong-input-type", "valid UTF-8 premise requires a plain text string input");
  return object({{"premise", result}, {"plain", plain_result},
                 {"negative_controls", array({"missing domain obligations", "missing UTF-8 premise",
                                              "rebound obligation with stale identity",
                                              "unadmitted obligation with recomputed identity",
                                              "unsupported domain", "wrong input type"})}});
}

J check_strict_json_gap(const Path &cli, const Path &wrong_origin, const Path &controls) {
  const auto gap = volume / "unllm/experiments/v5-h5b-catalog-miss-E4myqk15"
                            "/verified-a/reader-only/jobs/file-build-ACDMrw/gap.json";
  const auto review = runs / "v5-reviewed-local-batch-XXXWCWK2/package";
  Strings args{cli, gap,
               "bf9fb1191ed0a4539e8deb0613b93556aee5d9eda89638608fc1816a812ef636",
               review, review,
               "cb664994c9cbf1aa7489bd6e4f1ff7740f4609fa52b820afefe6be9a21793f47"};
  const auto input = load(gap);
  check(input["typed_task"]["input"]["domain"] == "strict_json_int64_array" &&
            input["input_domain_obligations"] == array({"S2", "S6", "field.file.input.domain"}) &&
            input["diagnosis"]["route"] == "catalog_review",
        "Frozen JSON domain, obligation links, or diagnosis differ");
  auto bad = args;
  bad[3] = wrong_origin;
  rejected(bad, "handoff manifest digest mismatch");
  rejected(args, "Qualified view changed inherited manifest metadata");

  auto refusal = [&](const J &mutated, const std::string &name, const std::string &why) {
    refused_input(args, controls, mutated, name, why);
  };
  auto mutated = input;
  mutated["typed_task"]["input_type"] = "text/plain";
  refusal(mutated, "strict-json-wrong-mime", "strict JSON int64 input domain requires a JSON integer input");
  mutated = input;
  mutated["typed_task"]["input"]["port"] = "strings";
  refusal(mutated, "strict-json-wrong-port", "strict JSON int64 input domain requires a JSON integer input");
  mutated = input;
  mutated.removeMember("input_domain_obligations");
  refusal(mutated, "strict-json-missing-obligations", "must travel together: domain");
  mutated = input;
  mutated["input_domain_obligations"][1] = "S5";
  refusal(mutated, "strict-json-rebound-obligation", "gap identity differs");

  append(args, {"--reviewed-local-batch",
                runs / "v5-qualified-category-stage-XXA2RjPW/stage/package",
                runs / "v5-numeric-demand-XXPP3Ge2/package",
                root / "v5/fixtures/reviewed-local-reader.json",
                "b1ded64dc811d7c0f69db65b72a9c52cbeb905903ef5774eb9800d94b3db4b56"});
  auto result = check_open_replay(args, input, "no_direct_binding_in_reviewed_catalog");
  const auto inventory = load(result["path"].asString())["inventory"];
  check(inventory["scanned_binding_count"] == 110 && inventory["direct"] == array() &&
            inventory["input_readers"] == array({"read_json_integer_array", "read_json_integer_array_input"}) &&
            inventory["output_writers"] == array({"write_numbers"}),
        "Reader-only inventory differs from the pinned catalog");
  bad = args;
  bad[9] = root / "v5/fixtures/reviewed-local-pair.json";
  rejected(bad, "Reviewed selection pin differs");
  bad[10] = "8cd9d1f9d2bce91b83d7aed5c35e0c1c2962fe654a9a44ca7ad72e4f1cbba944";
  rejected(bad, "Reviewed batch inventory or inherited release metadata differs");
  bad = args;
  bad[4] = wrong_origin;
  rejected(bad, "Reviewed local batch requires the exact catalog-review origin");
  result["negative_controls"] = array({"wrong origin manifest", "generic verifier without batch authority",
                                       "wrong input MIME", "wrong input port", "missing domain obligations",
                                       "rebound obligation with stale identity", "selection pin mismatch",
                                       "approved pair selection substituted for reader", "review is not origin"});
  return result;
}
} // namespace
int main() try {
  const Path handoff =
                 volume / "unllm/experiments/v5-h1-semantic-fVfGorYZ/handoff",
             before = runs / "v5-queue-XX9hlImk/stage/package",
             after = runs / "v5-queue-XXkyvO7O/stage/package",
             cli = root / ".build/v5-gap-review";
  auto ev = fresh_run("v5-gap-controls");
  J results = object();
  Strings
      catalog =
          {cli,
           handoff / "catalog/gap.json",
           "a05906986c76883439b95c0f0826b59879f5d5b92eba8bf352230f034b9fc143",
           after,
           after,
           successor},
      qualification =
          {cli,
           handoff / "old/gap.json",
           "a564bc87e7a64dbc4277027841e6fa43f888f99e692c5082a99c366101d4f9ba",
           before,
           after,
           successor,
           handoff / "closed/decision.json",
           "05eec7346c58c2657a1dda2237fa9158bbbf931e84916da169641f988fde56ef"},
      constructor = {
          cli,
          handoff / "reader/gap.json",
          "a5b99c813b74991501f20f31be3ecec135dcd30c25b2b27091f769368f5503fe",
          after,
          after,
          successor};
  auto cat = receipt(catalog, "no_direct_binding_in_reviewed_catalog"),
       pos = receipt(qualification, "qualified_provider_proposed"),
       builder = receipt(constructor, "returned_to_construction");
  check(cat["sha256"] == "2974cb0b8c360616149e6e31b46ed645f9766de2aa2255fd33f4df945f0f876b" &&
            pos["sha256"] == "6be29da5506ddcd95d730d37c921b2a3774db4998d575076b52c247d5a7d0bad" &&
            builder["sha256"] == "5f2b551b28941e0d94ea67681db862a853354b5b0f1ecb66158c28b035e81585",
        "Legacy gap receipt bytes changed");
  check(cat["receipt"]["inventory"]["direct"].empty() &&
            cat["receipt"]["inventory"]["related_outputs"][0]["provider_id"] ==
                "x20" &&
            pos["receipt"]["proposed_providers"][0]["provider_id"] == "x19" &&
            builder["receipt"]["proposed_providers"].empty(),
        "wrong candidate identities");
  check(receipt(catalog, "no_direct_binding_in_reviewed_catalog")["sha256"] ==
            cat["sha256"],
        "receipt is not deterministic");
  for (const auto &[name, v] : std::map<std::string, J>{
           {"catalog", cat}, {"qualification", pos}, {"construction", builder}})
    results[name] = object({{"path", v["file"]},
                            {"sha256", v["sha256"]},
                            {"gap_id", v["receipt"]["gap_id"]}});
  auto mutation = [&](const J &j, const std::string &name) {
    auto f = ev / (name + ".json");
    write(f, j);
    return f;
  };
  auto bad = catalog;
  bad[2] = successor;
  rejected(bad, "handoff file pin mismatch");
  auto g = load(catalog[1]);
  const auto original = g;
  auto invalid = [&](const std::string &label, const std::string &why) {
    auto file = mutation(g, label);
    auto args = catalog;
    args[1] = file;
    args[2] = digest(file);
    rejected(args, why);
    g = original;
  };
  g["goal_id"] = "changed";
  invalid("changed-id", "gap identity differs");
  g["mining_authorized"] = true;
  invalid("grant", "executable gap export");
  g["typed_task"]["expected_outputs"] = array();
  invalid("unexpected-field", "unexpected handoff field");
  g["diagnosis"]["complete_within_scope"] = false;
  invalid("incomplete", "requires a complete bounded catalog diagnosis");
  bad = catalog;
  bad[3] = before;
  rejected(bad, "manifest digest mismatch");
  bad = qualification;
  auto d = load(qualification[6]);
  const auto selected = d;
  d["task_sha256"] = std::string(64, '0');
  auto file = mutation(d, "another-goal");
  bad[6] = file;
  bad[7] = digest(file);
  rejected(bad, "does not select this admitted task");
  d = selected;
  auto registry = load(after / "bundle/providers/contracts.json");
  for (const auto &row : registry["providers"])
    if (row["id"] == "item_count")
      d["eligible"] = array({row});
  file = mutation(d, "wrong-callable");
  bad[6] = file;
  bad[7] = digest(file);
  rejected(bad, "contradicts requested semantics");
  results["negative_controls"] =
      array({"untrusted file pin", "changed goal identity", "mining grant",
             "unexpected expected-output field", "incomplete catalog review",
             "wrong origin catalog", "selection for another obligation",
             "same-signature substitution"});
  results["intake"] = check_lf_gap(cli, ev);
  results["utf8_intake"] = check_utf8_gap(cli, ev);
  results["strict_json_catalog_gap"] = check_strict_json_gap(cli, after, ev);
  write(ev / "controls.json", results);
  std::cout << (ev / "controls.json").string() << " "
            << digest(ev / "controls.json") << '\n';
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
