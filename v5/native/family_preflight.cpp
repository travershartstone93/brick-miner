#include "family_batch.hpp"
#include <algorithm>
#include <charconv>
#include <optional>
#include <regex>

namespace v5 {
namespace {
J pinned_input(const Path &file, const J &pin) {
  check(pin.isString() && fs::is_regular_file(file) && !fs::is_symlink(file) &&
        fs::file_size(file) <= 2 * 1024 * 1024,"Missing or unsafe family preflight input");
  const auto input = bytes(file);
  check(sha(input) == pin.asString(),"Family preflight input pin differs: " + file.filename().string());
  return parse(input);
}

J lifecycle_reference(const J &fixture) {
  // Model the declared query with integers and indices only. The already
  // reviewed fixture supplies signed values, duplicate keys and row order.
  std::vector<Json::Int64> records;
  for (const auto &row : fixture["cases"][0u]["rows"]) {
    const auto sequence = row[4u].asString();
    Json::Int64 value{};
    const auto number = std::from_chars(sequence.data(),sequence.data()+sequence.size(),value);
    check(number.ec == std::errc{} && number.ptr == sequence.data()+sequence.size(),
          "Reference fixture does not contain an exact signed record key");
    records.push_back(value);
  }
  check(fixture["cases"][0u]["name"] == "ordered" && records.size() > 3 &&
        std::is_sorted(records.begin(),records.end()) &&
        std::adjacent_find(records.begin(),records.end()) != records.end(),
        "Reference fixture lacks ordered duplicate records");
  const auto prefix_control = fixture["cases"][0u]["rows"][0u][3u].asString();
  const auto negative_control = fixture["cases"][0u]["rows"][2u][3u].asString();
  check(prefix_control == "0" && negative_control == "-1","Signed reference controls changed");
  records.insert(records.begin(),{ -1,0 });
  struct Cursor {
    std::optional<Json::Int64> bound;
    std::size_t next = 0;
  };
  const auto drain = [&](Cursor cursor) {
    auto out = array();
    for (; cursor.bound && cursor.next < records.size(); ++cursor.next)
      if (records[cursor.next] >= *cursor.bound)
        out.append(records[cursor.next]);
    return out;
  };
  const auto lower = records[3];
  const auto first = std::lower_bound(records.begin(),records.end(),lower);
  const Cursor a{lower,static_cast<std::size_t>(first-records.begin()+1)}, b{records[0],1};
  const auto trace = [&](Cursor first_handle, Cursor second_handle) {
    return object({{"a_remaining",drain(first_handle)},{"b_remaining",drain(second_handle)}});
  };
  const auto rewind = trace({a.bound,0},b);
  const auto noop = trace(a,b);
  const auto reset_and_clear = trace({std::nullopt,0},b);
  const auto shared_state = trace({a.bound,0},{b.bound,0});
  check(rewind["a_remaining"].size() == noop["a_remaining"].size()+1u &&
        rewind["b_remaining"] == noop["b_remaining"] && reset_and_clear["a_remaining"].empty() &&
        !rewind["a_remaining"].empty() && rewind["b_remaining"] != shared_state["b_remaining"],
        "Independent reference cannot distinguish these lifecycle outcomes");
  auto rows = array();
  for (auto value : records)
    rows.append(value);
  return object({{"model","ordered-bound-integer-statement/1"},{"rows",rows},
      {"query","Finite ordered integer rows with value >= one signed parameter. An unbound parameter matches no rows."},
      {"initial",object({{"a_bound",lower},{"b_bound",*b.bound},{"passed_rows_per_handle",1}})},
      {"predictions",object({{"rewind_preserve_binding",rewind},{"unchanged_cursor",noop},
          {"rewind_clear_binding",reset_and_clear},{"incorrect_shared_reset",shared_state}})},
      {"scope","Reference traces only. Exact admissible states, observable errors and ownership must be established before invoking a declaration."}});
}

bool mentions_lifecycle(const J &name) {
  static const std::regex label(R"((statement|cursor).*(rewind|reset|binding)|(rewind|reset|binding).*(statement|cursor))");
  return std::regex_search(name.asString(),label);
}
} // namespace

J preflight_family_batch(const Path &parent, const std::string &pin, const Path &proposal,
                         const std::string &proposal_pin) {
  check_corpus(proposal);
  const auto spec = pinned_input(proposal,proposal_pin);
  check(spec["schema"] == family_proposal_schema && spec.size() == 9 && spec["intent"] == "proposal-only" &&
        spec["parent_sha256"] == pin && spec["family"] == "sqlite" &&
        spec["reference_model"] == "ordered-bound-integer-statement/1" &&
        spec["novelty_policy"] == "unique-lifecycle-trace-plus-live-detached-and-ordinary-removal/1",
        "Expected a proposal-only family scope on this pinned parent");
  const auto &limits = spec["limits"], &worker = spec["worker"], &inputs = spec["inputs"];
  const auto caps = load(v5_root() / "sources.json")["queue_policy"]["limits"];
  check(limits.isObject() && limits.size() == 10 && limits["workers"] == 1 &&
        limits["candidate_cap"].isUInt() && limits["candidate_cap"].asUInt() > 0 &&
        limits["candidate_cap"].asUInt() <= 12 && limits["wall_seconds"].isUInt() &&
        limits["wall_seconds"].asUInt() > 0 && limits["wall_seconds"].asUInt() <= 3600 &&
        limits["reserve_mib"] == caps["reserve_mib"] && limits["download_bytes"] == 0,
        "Invalid proposed family resource scope");
  for (const auto *key : {"wall_seconds_per_step","cpu_seconds_per_process","address_space_mib_per_process",
                         "disk_mib_per_run","max_attempts"})
    check(limits[key].isUInt() && limits[key].asUInt() > 0 && limits[key].asUInt() <= caps[key].asUInt(),
          "Proposed resource cap exceeds the queue policy: " + std::string(key));
  check(worker.isObject() && worker.size() == 3 &&
        std::regex_match(worker["revision"].asString(),std::regex("[a-f0-9]{40}")) &&
        worker["sha256"] == digest("/proc/self/exe") &&
        worker["preflight_source_sha256"] == digest(v5_root() / "native/family_preflight.cpp"),
        "Proposed worker or reference model changed");
  check(inputs.isObject() && inputs.size() == 4,"Unknown proposed evidence inputs");
  const auto dir = proposal.parent_path();
  const auto frozen = pinned_input(dir / "archive-freeze.json",inputs["archive-freeze.json"]);
  const auto prior = pinned_input(dir / "archive-receipt.json",inputs["archive-receipt.json"]);
  const auto history = load(v5_root() / "reviewed-family-exports.json");
  const auto &scope = history["scopes"][inputs["archive-freeze.json"].asString()];
  check(scope["decision_kind"] == "historical-completion-migration" &&
        scope["evidence"]["completion.json"] == inputs["archive-receipt.json"] &&
        prior["freeze_sha256"] == inputs["archive-freeze.json"] && prior["status"] == "exhausted" &&
        prior["parent_sha256"] == pin && frozen["parent_sha256"] == pin,
        "Proposal cites an unrelated family history");
  const auto &archived = prior["discovery"];
  const auto prior_family = std::find_if(archived.begin(),archived.end(),[&](const J &entry) {
    return entry["source"] == spec["family"];
  });
  check(prior_family != archived.end() && (*prior_family)["candidate_attempts"] == 0 &&
        (*prior_family)["signature_matches"] == (*prior_family)["dispositions"]["blocked_no_independent_profile"],
        "Historical SQLite counts do not support the proposed starting cohort");
  const auto source = family_preflight_source(frozen,spec["family"].asString());
  const auto &runtime = frozen["sqlite_archived_runtime"];
  check(runtime["archive_sha256"] == source["sha256"] &&
        runtime["exact_header_sha256"] == source["member_sha256"]["usr/include/sqlite3.h"] &&
        runtime["exact_runtime_sha256"] == source["member_sha256"][runtime["member"].asString()],
        "SQLite archived runtime is outside the signed family package");
  for (const auto &lib : runtime["native_dependencies"].getMemberNames())
    check(digest(Path("/usr/lib") / lib) == runtime["native_dependencies"][lib].asString(),
          "An archived SQLite runtime dependency changed");
  const auto fixture = pinned_input(dir / "reference-input.json",inputs["reference-input.json"]);
  check(inputs["reference-input.json"] == digest(v5_root() / "fixtures/sqlite-records.json"),
        "Expected the checked-in prior SQLite oracle material");
  const auto reference = lifecycle_reference(fixture);
  const auto detached = pinned_input(dir / "detached-inventory.json",inputs["detached-inventory.json"]);
  check(inputs["detached-inventory.json"] == digest(runs / family_detached_review),
        "Expected the existing scoped detached inventory");
  verify(parent,pin);
  const auto raw = load(parent / "bundle/providers/contracts.json")["providers"];
  unsigned known_live = 0, named_live = 0, known_detached = 0, named_detached = 0, retained = 0;
  for (const auto &row : raw) {
    known_live += row["from"] == "in:application/vnd.sqlite3";
    named_live += mentions_lifecycle(row["id"]);
  }
  for (const auto &row : detached["active_bindings"]) {
    if (row["disposition"] != "detached-current-parent" && row["disposition"] != "isolated-stage")
      continue;
    ++retained;
    const auto &key = row["binding"]["key"];
    known_detached += key["from"] == "in:application/vnd.sqlite3";
    named_detached += mentions_lifecycle(key["binding_id"]);
  }
  const auto scope_id = "v5-family-" + proposal_pin;
  const auto target = runs / scope_id;
  const auto reservation = runs / ("." + scope_id + "-reservation.json");
  check(!fs::exists(target) && !fs::exists(reservation),"Prospective destination already exists");
  const auto required = (limits["disk_mib_per_run"].asUInt64()+limits["reserve_mib"].asUInt64())*1048576;
  check(fs::space(runs).available >= required,"Insufficient corpus capacity for this proposed scope");
  const auto profile = family_profile(object({{"form","sqlite-handle-int"}}));
  check(profile.isNull(),"SQLite worker changed; reassess the proposal with the current route");
  return object({{"schema","unllm.family-batch-preflight/1"},{"scope_id",scope_id},{"proposal_sha256",proposal_pin},
      {"authorization","requires_independent_operator_approval"},{"first_blocker","missing ordinary SQLite statement-lifecycle qualification profile"},
      {"can_launch",false},{"reserved",false},{"candidate_attempts",0},{"candidate_implementations_examined",0},{"qualified",0},
      {"production_activation",false},{"worker",worker},{"parent_sha256",pin},{"limits",limits},
      {"proposed_locations",object({{"root",target.string()},{"queue",(target / "scored").string()},
          {"reservation",reservation.string()},{"readiness",(target / "BASELINE.READY").string()}})},
      {"history",*prior_family},{"source",source},{"archived_runtime",runtime},{"reference",reference},
      {"novelty_policy",spec["novelty_policy"]},{"comparison",object({{"raw_live",raw.size()},
          {"legacy_inventory_rows",detached["active_bindings"].size()},{"retained_dispositions_compared",retained},
          {"sqlite_file_input_live",known_live},
          {"sqlite_file_input_retained",known_detached},{"lifecycle_name_hits_live",named_live},
          {"lifecycle_name_hits_retained",named_detached},{"scope","name-and-port screen only"}})}});
}
} // namespace v5
