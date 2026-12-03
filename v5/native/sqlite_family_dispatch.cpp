#include "family_batch.hpp"
#include "digest_qualification.hpp"
#include "sqlite_projection.hpp"
#include <algorithm>
#include <cctype>
#include <regex>
#include <sstream>

namespace v5 {
namespace {
constexpr auto authority_schema = "unllm.family-launch-authorities/1";
constexpr auto fixture_authority = "e7882bef65137988a8f8eb39c5c83c32230f29be5d4f4561a07e4aecb3947b7b";

std::string trim_line(const std::string &s) {
  const auto begin = s.find_first_not_of(" \t*\r");
  return begin == s.npos ? std::string() : s.substr(begin,s.find_last_not_of(" \t*\r")-begin+1);
}

J documented_state(const std::string &comment, const std::string &symbol) {
  // Accept complete explicit clauses in the callable's own API block.
  // Unclassified prose can hide a qualifier, so it leaves the call pending.
  const std::regex state(symbol + R"( (may be called on a read-only statement after sqlite3_step returns SQLITE_ROW|accepts a read-only prepared statement positioned on SQLITE_ROW)\.)");
  const std::regex lifetime(symbol + R"( (borrows the statement and does not close or finalize it|retains caller ownership of the statement and does not finalize it)\.)");
  const std::regex effects("(" + symbol + R"( may change only the supplied statement's cursor and bindings|The effects of )" +
                           symbol + R"( are limited to the supplied statement's cursor and bindings)\.)");
  const std::regex continuation("After " + symbol + R"(, both read statements remain valid for sqlite3_step\.)");
  auto proof = object();
  bool heading = false, method = false, extra = false;
  std::istringstream lines(comment);
  for (std::string raw; std::getline(lines,raw);) {
    const auto line = trim_line(raw);
    if (line.empty())
      continue;
    if (!heading && line.starts_with("CAPI3REF: "))
      heading = true;
    else if (!method && line == "METHOD: sqlite3_stmt")
      method = true;
    else if (!proof.isMember("admissible_state") && std::regex_match(line,state))
      proof["admissible_state"] = line;
    else if (!proof.isMember("ownership") && std::regex_match(line,lifetime))
      proof["ownership"] = line;
    else if (!proof.isMember("effects") && std::regex_match(line,effects))
      proof["effects"] = line;
    else if (!proof.isMember("continued_observation") && std::regex_match(line,continuation))
      proof["continued_observation"] = line;
    else
      extra = true;
  }
  return heading && method && !extra && proof.size() == 4 ? proof : J();
}

J scope_file(const Path &file, const std::string &pin) {
  check(fs::is_regular_file(file) && !fs::is_symlink(file) && fs::file_size(file) <= 1024*1024,
        "Missing or unsafe family proposal");
  const auto text = bytes(file);
  check(sha(text) == pin,"Family proposal pin changed");
  return parse(text);
}
} // namespace

J sqlite_launch_authority(const J &proposal, const Path &file, const std::string &pin) {
  const auto registry_path = v5_root() / "family-launch-authorities.json";
  check(fs::is_regular_file(registry_path) && !fs::is_symlink(registry_path),
        "Missing trusted family launch registry");
  const auto registry = load(registry_path);
  check(registry["schema"] == authority_schema && registry.size() == 2 && registry["approvals"].isObject(),
        "Invalid trusted family launch registry");
  const auto &grant = registry["approvals"][pin];
  if (grant.isNull())
    return {};
  const bool fixture = proposal["intent"] == "development-fixture-only";
  check(grant.isObject() && grant.size() == (fixture ? 3u : 2u) &&
        grant["kind"] == (fixture ? "development-fixture" : "scored-sqlite") &&
        grant["decision_sha256"].isString(),"Family launch grant crossed the proposal's source scope");
  const auto decision = file.parent_path() / "launch-decision.txt";
  check(fs::is_regular_file(decision) && !fs::is_symlink(decision) && fs::file_size(decision) <= 65536 &&
        grant["decision_sha256"] == digest(decision),"Missing or changed independent launch decision");
  if (fixture)
    check(grant["decision_sha256"] == fixture_authority &&
          grant["fixture_sha256"] == digest(v5_root() / sqlite_fixture_member),
          "Development authority does not select the exact isolated declarations");
  return grant;
}

J sqlite_dispatch_declarations(const J &source, const J &material, bool development) {
  const std::string member = development ? sqlite_fixture_member : "usr/include/sqlite3.h";
  const auto header = material[member].asString();
  const auto pin = sha(header);
  check(!header.empty() && source["id"] == "sqlite" &&
        (development ? source["fixture_sha256"] : source["member_sha256"][member]) == pin,
        "SQLite callable evidence is outside the verified source");
  static const std::regex shape(R"((?:^|\n)(SQLITE_API[ \t]+int[ \t]+([a-z][a-zA-Z0-9_]*)\([ \t]*sqlite3_stmt[ \t]*\*[ \t]*(?:[a-zA-Z_][a-zA-Z0-9_]*)?[ \t]*\);))");
  auto rows = array();
  for (std::sregex_iterator it(header.begin(),header.end(),shape), end; it != end; ++it) {
    const auto &match = *it;
    const auto symbol = match[2].str();
    if ((!development && !symbol.starts_with("sqlite3_")) ||
        (development && !symbol.starts_with("lab_")))
      continue;
    const auto at = static_cast<std::size_t>(match.position(1));
    auto past = at;
    while (past && std::isspace(static_cast<unsigned char>(header[past-1])))
      --past;
    const auto begin = past >= 2 && header.compare(past-2,2,"*/") == 0 ? header.rfind("/*",past-2) : header.npos;
    const bool bounded = begin != header.npos && past >= begin+4 && past-begin < 8192 &&
                         header.find("*/",begin+2) == past-2;
    const auto block = bounded ? header.substr(begin,past-begin) : std::string();
    const auto proof = bounded ? documented_state(block.substr(2,block.size()-4),symbol) : J();
    const bool exposed = !development && symbol == "sqlite3_reset";
    const auto previous = at == 0 ? header.npos : header.rfind('\n',at-1);
    auto row = object({{"family","sqlite"},{"form",sqlite_lifecycle_form},{"symbol",symbol},
        {"member",member},{"header_sha256",pin},{"archive_sha256",source["sha256"]},
        {"fixture",development},{"signature",match[1].str()},{"column",Json::UInt64(previous == header.npos ? at : at-previous-1)},
        {"line",Json::UInt64(1+std::count(header.begin(),header.begin()+at,'\n'))},
        {"upstream",block},{"passage_sha256",sha(block)},{"safety",proof},
        {"disposition",exposed ? "exposed_control" : proof.isNull() ? "pending_documented_call_state" : "scheduled"}});
    row["profile"] = family_profile(row);
    rows.append(row);
  }
  return rows;
}

J plan_sqlite_dispatch(const J &preflight, const Path &parent, const Path &proposal,
                       const J &authority, const J &identity, Json::Int64 start) {
  const auto pin = preflight["proposal_sha256"].asString();
  const auto spec = scope_file(proposal,pin);
  check(!authority.isNull() && authority == sqlite_launch_authority(spec,proposal,pin),
        "SQLite dispatch requires an independent launch grant");
  check(spec["novelty_policy"] == sqlite_behavior_policy &&
        compact_hash(preflight["sqlite_behavior_baseline"]) == spec["behavior_baseline_sha256"].asString(),
        "SQLite dispatch requires the pinned observed-behavior baseline");
  const bool fixture = authority["kind"] == "development-fixture";
  auto source = preflight["source"];
  source["isolated_runtime"] = preflight["archived_runtime"];
  if (fixture)
    source["fixture_sha256"] = authority["fixture_sha256"];
  const auto material = fixture ? object({{sqlite_fixture_member,bytes(v5_root() / sqlite_fixture_member)}}) :
                                  family_member_bytes(source);
  auto declarations = sqlite_dispatch_declarations(source,material,fixture), jobs = object();
  const auto cap = spec["limits"]["candidate_cap"].asUInt() - 1u;
  for (auto &row : declarations) {
    if (row["disposition"] != "scheduled")
      continue;
    if (jobs.size() == cap) {
      row["disposition"] = "deferred_family_candidate_cap";
      continue;
    }
    const auto name = "family-sqlite-" + std::to_string(jobs.size()+1);
    row["job"] = name;
    jobs[name] = row;
  }
  const auto proof = spec["inputs"]["archive-freeze.json"].asString();
  const auto archived = scope_file(proposal.parent_path() / "archive-freeze.json",proof);
  auto frozen = object({{"schema",family_batch_schema},{"parent",parent.string()},
      {"parent_sha256",preflight["parent_sha256"]},{"worker_revision",spec["worker"]["revision"]},
      {"environment",environment_pins()},{"time_budget_seconds",spec["limits"]["wall_seconds"]},
      {"initial_family_seconds",spec["limits"]["wall_seconds"]},
      {"packages",array()},{"source_freeze_sha256",proof},{"dispatch_grant_sha256",compact_hash(authority)},
      {"approval_sha256",authority["decision_sha256"]},{"proposal_sha256",pin},
      {"scope_sha256",pin},{"sqlite_archived_runtime",source["isolated_runtime"]},
      {"sqlite_behavior_baseline",preflight["sqlite_behavior_baseline"]}});
  for (const auto &pkg : archived["packages"])
    if (pkg["id"] == "sqlite")
      frozen["packages"].append(pkg);
  check(frozen["packages"].size() == 1,"SQLite dispatch closure is not a single signed package");
  const auto inventory = array({object({{"source",source},{"declarations",declarations},{"scheduled",jobs.size()}})});
  const auto window = spec["limits"]["wall_seconds"].asInt64();
  return object({{"schema",family_batch_schema},{"dispatch_schema",sqlite_dispatch_schema},
      {"proposal",proposal.string()},{"proposal_sha256",pin},{"launch_identity",identity},{"limits",spec["limits"]},
      {"parent",parent.string()},{"parent_sha256",preflight["parent_sha256"]},
      {"freeze",frozen},{"freeze_sha256",sha(dump(frozen))},{"ready_sha256",authority["decision_sha256"]},
      {"release_sha256",authority["decision_sha256"]},{"development_controls",fixture},{"started_at",start},
      {"deadline",start+window},{"inventory",inventory},{"candidates",jobs},
      {"nomination",object({{"comparison_package",parent.string()},{"comparison_manifest_sha256",preflight["parent_sha256"]},
          {"family_batch",object({{"jobs",jobs},{"families",inventory}})}})}});
}

void verify_sqlite_dispatch(const J &batch) {
  const Path proposal = batch["proposal"].asString();
  const auto pin = batch["proposal_sha256"].asString();
  const auto spec = scope_file(proposal,pin);
  const auto authority = sqlite_launch_authority(spec,proposal,pin);
  const auto &frozen = batch["freeze"], &nomination = batch["nomination"]["family_batch"];
  const bool fixture = batch["development_controls"].asBool();
  const auto cap = spec["limits"]["candidate_cap"].asUInt();
  check(!authority.isNull() && batch["dispatch_schema"] == sqlite_dispatch_schema &&
        fixture == (authority["kind"] == "development-fixture") &&
        batch["limits"] == spec["limits"] && cap > 0 && cap <= 4 &&
        frozen["environment"] == environment_pins() &&
        sha(dump(frozen)) == batch["freeze_sha256"].asString() &&
        compact_hash(authority) == frozen["dispatch_grant_sha256"].asString() &&
        batch["parent_sha256"] == spec["parent_sha256"] && batch["parent"] == frozen["parent"] &&
        batch["parent_sha256"] == frozen["parent_sha256"] &&
        batch["release_sha256"] == authority["decision_sha256"] && batch["ready_sha256"] == batch["release_sha256"] &&
        batch["deadline"].asInt64()-batch["started_at"].asInt64() == spec["limits"]["wall_seconds"].asInt64() &&
        spec["limits"]["wall_seconds"].asUInt() <= 600 &&
        family_batch_jobs(batch).size() <= cap &&
        nomination["families"] == batch["inventory"] && nomination["jobs"] == batch["candidates"],
        "SQLite dispatch differs from its independent scope or frozen queue");
  check(batch["inventory"].size() == 1 && frozen["packages"].size() == 1 &&
        frozen["packages"][0u]["id"] == "sqlite","Expected one scoped SQLite package");
  if (frozen.isMember("sqlite_behavior_baseline"))
    check(spec["novelty_policy"] == sqlite_behavior_policy &&
          compact_hash(frozen["sqlite_behavior_baseline"]) == spec["behavior_baseline_sha256"].asString(),
          "SQLite queue differs from its scoped behavior baseline");
  const auto archived_pin = spec["inputs"]["archive-freeze.json"].asString();
  const auto archived = scope_file(proposal.parent_path() / "archive-freeze.json",archived_pin);
  const auto &scope_source = batch["inventory"][0u]["source"];
  const auto &package = frozen["packages"][0u];
  check(frozen["source_freeze_sha256"] == archived_pin &&
        std::count(archived["packages"].begin(),archived["packages"].end(),package) == 1 &&
        package["sha256"] == scope_source["sha256"] && package["archive"] == scope_source["archive"] &&
        package["signature_sha256"] == scope_source["signature_sha256"] &&
        package["version"] == scope_source["version"] &&
        scope_source["isolated_runtime"] == archived["sqlite_archived_runtime"] &&
        (!fixture || scope_source["fixture_sha256"] == authority["fixture_sha256"]),
        "SQLite worker source or isolated runtime crossed the approved package");
  for (const auto &name : batch["candidates"].getMemberNames()) {
    const auto &row = batch["candidates"][name];
    check(std::regex_match(name,std::regex("family-sqlite-[1-4]")) && row["job"] == name &&
          row["safety"].isObject() && row["fixture"] == fixture && row["family"] == "sqlite" &&
          row["profile"] == family_profile(row) && row["form"] == sqlite_lifecycle_form &&
          row["disposition"] == "scheduled","Invalid documented SQLite job");
  }
}

J family_queue_limits(const J &batch, const J &defaults) {
  auto limits = defaults;
  if (batch["dispatch_schema"] == sqlite_dispatch_schema || batch["dispatch_schema"] == sqlite_projection_dispatch ||
      batch["dispatch_schema"] == digest_dispatch_schema)
    for (const auto *name : {"wall_seconds_per_step","cpu_seconds_per_process","address_space_mib_per_process",
                             "disk_mib_per_run","max_attempts"})
      limits[name] = batch["limits"][name];
  return limits;
}
} // namespace v5
