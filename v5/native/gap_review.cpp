// Offline Track A intake of the main project's versioned typed-goal
// diagnostics.
#include "pilot.hpp"
#include "gap_admission.hpp"
#include "gap_batch.hpp"
#include <algorithm>
#include <iostream>
#include <string_view>
#include <utility>

using namespace v5;
namespace {
J pinned(const Path &file, const std::string &pin) {
  check(fs::is_regular_file(file) && fs::file_size(file) <= 1024 * 1024,
        "invalid handoff file");
  auto raw = bytes(file);
  check(sha(raw) == pin, "handoff file pin mismatch");
  return parse(raw);
}

void publish(const J &receipt) {
  auto dir = fresh_run("v5-gap-review");
  write(dir / ".receipt", receipt);
  fs::rename(dir / ".receipt", dir / "receipt.json");
  std::cout << (dir / "receipt.json").string() << " "
            << digest(dir / "receipt.json") << '\n';
}

void check_selected_evidence(const J &ports, const J &task, const J &chosen) {
  check(chosen["args"].empty(),
        "selected binding requires unsupported arguments");
  for (const auto *dir : {"input", "output"}) {
    const auto &want = task[dir];
    J found;
    for (const auto &port : ports)
      if (port["direction"] == dir && port["binding"] == chosen["id"] &&
          port["provider"] == chosen["brick"]) {
        check(found.isNull(), "ambiguous selected port evidence");
        found = port;
      }
    check(!found.isNull(), "selected binding lacks staged semantic evidence");
    for (const auto *field : {"role", "unit", "cardinality"})
      if (want.isMember(field))
        check(found[std::string(field) + "_status"] == "observed" &&
                  found[field] == want[field],
              "selected provider contradicts requested semantics");
    if (want.isMember("unit_status"))
      check(want["unit_status"] == "not-applicable" &&
                found["unit_status"] == "not-applicable" &&
                found["unit"].isNull(),
            "selected provider does not discharge the requested unit status");
  }
}
J review(const Path &pack, const J &g, const J &task, const J &selected) {
  auto rows = load(pack / "bundle/providers/contracts.json")["providers"],
       contracts = load(pack / "contracts.json");
  auto input = task["input"]["port"], output = task["output"]["port"];
  const auto ports = fs::exists(pack / "semantic-ports.json")
                         ? load(pack / "semantic-ports.json") : array();
  auto receipt = acquisition_receipt(g);
  receipt["review_scope"] = "Direct bindings in the pinned legacy table and staged "
                            "semantic output evidence. No composition search.";
  receipt["inventory"] = gap_inventory(pack, task, rows, contracts, ports);
  const auto &direct = std::as_const(receipt)["inventory"]["direct"];
  auto route = g["diagnosis"]["route"].asString();
  if (g["environment"] != object({{"artifact", "file-to-file-cli"},
                                  {"language", "C++17"},
                                  {"os", "linux"}})) {
    check(selected.isNull(), "incompatible environment for proposed provider");
    receipt["disposition"] = "incompatible_environment";
    receipt["reason"] = "The pilot qualification context does not cover this "
                        "requested environment.";
  } else if (!selected.isNull()) {
    check(route == "qualification" && selected["status"] == "selected" &&
              selected["search_complete"].isBool() &&
              selected["search_complete"].asBool() &&
              selected["task_sha256"] == compact_hash(task) &&
              selected["eligible"].isArray() &&
              selected["eligible"].size() == 1,
          "consumer decision does not select this admitted task");
    const auto &chosen = selected["eligible"][0];
    check(chosen["from"] == input && chosen["to"] == output &&
              std::count(rows.begin(), rows.end(), chosen) == 1,
          "selected binding differs from reviewed package");
    auto candidate = binding_review_summary(pack, chosen, contracts);
    check_selected_evidence(ports, task, chosen);
    check(candidate["qualification"] == "ordinary-emission-tested",
          "proposed provider lacks staged qualification");
    receipt["proposed_providers"].append(candidate);
    receipt["proposed_catalog_sha256"] = selected["package"];
    receipt["disposition"] = "qualified_provider_proposed";
    receipt["reason"] = "The consumer selected this retained binding in the "
                        "reviewed semantic view. Main owns final gap closure.";
  } else if (route == "catalog_review") {
    receipt["disposition"] = direct.empty()
                                 ? "no_direct_binding_in_reviewed_catalog"
                                 : "direct_bindings_require_contract_review";
    receipt["reason"] =
        direct.empty() ? "The retained planner table has no operation with "
                         "both requested structural ports. Related outputs and "
                         "direct readers are itemized for adapter review."
                       : "Direct structural bindings require semantic and "
                         "qualification review.";
  } else {
    receipt["disposition"] = route == "qualification"
                                 ? "qualification_review_pending"
                                 : "returned_to_" + route;
    receipt["reason"] = "The reported diagnostic belongs to " + route +
                        ". It supplies no authorization for new mining.";
  }
  return receipt;
}
} // namespace
int main(int argc, char **argv) try {
  const bool batch = argc == 11 && std::string_view(argv[6]) == "--reviewed-local-batch";
  check(argc == 6 || argc == 8 || batch,
        "usage: v5-gap-review GAP GAP_PIN ORIGIN_PACKAGE REVIEW_PACKAGE "
        "REVIEW_PIN [MAIN_DECISION DECISION_PIN | "
        "--reviewed-local-batch PARENT QUALIFICATION SELECTION SELECTION_PIN]");
  auto g = pinned(argv[1], argv[2]);
  auto task = admitted_gap_task(g);
  auto origin = fs::canonical(argv[3]), pack = fs::canonical(argv[4]);
  const auto &route = g["diagnosis"]["route"];
  const auto origin_pin = g["catalog_sha256"].asString();
  if (relational_file_gap(g)) {
    check(argc == 6 && origin == pack && origin_pin == argv[5],
          "Relational review requires the original job proof and exact catalog");
    publish(review_relational_file_gap(fs::canonical(argv[1]),argv[2],origin));
    return 0;
  }
  if (batch) {
    check(route == "catalog_review" && origin == pack && origin_pin == argv[5],
          "Reviewed local batch requires the exact catalog-review origin");
    const auto verifier = fs::canonical("/proc/self/exe").parent_path() / "v5-inventory";
    const auto proof = parse(run({verifier, "--verify-reviewed-local-batch", origin, origin_pin,
                                  argv[7], argv[8], argv[9], argv[10]}));
    check(proof["schema"] == "unllm.reviewed-local-batch/1" &&
              proof["manifest_sha256"] == origin_pin && proof["selection_sha256"] == argv[10],
          "Reviewed local batch readback differs from the pinned inputs");
  } else {
    const auto verify_package = route == "intake" ? verify_intake_inventory : verify;
    verify_package(origin, origin_pin);
    if (pack != origin || origin_pin != argv[5])
      verify_package(pack, argv[5]);
  }
  J decision;
  if (argc == 8) {
    decision = pinned(argv[6], argv[7]);
    check(decision["package"].asString() == argv[5],
          "consumer decision belongs to a different reviewed package");
  }
  auto r = review(pack, g, task, decision);
  r["gap_sha256"] = argv[2];
  r["reviewed_catalog_sha256"] = argv[5];
  if (argc == 8)
    r["consumer_decision_sha256"] = argv[7];
  publish(r);
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
