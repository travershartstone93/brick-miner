#include "followthrough.hpp"
#include "formula.hpp"
#include "standard_program.hpp"

#include <QLockFile>
#include <QTemporaryDir>
#include <algorithm>
#include <iostream>
#include <regex>
#include <sstream>
#include <tuple>

namespace miner::program::followthrough {
namespace {
bool application_description(const J &row) {
  const auto text = lower(row["description"].asString());
  static const std::regex application(R"(\b(application|tool|multitool|processor|editor|converter|utility|viewer|encoder|decoder)\b)");
  static const std::regex dependency(R"(\b(librar(y|ies)|bindings|plugin|language pack)\b)");
  static const std::regex numeric_program(R"(\b(computer algebra system|calculator language|statistical computing|numerical comput(ing|ations?))\b)");
  const bool numerical = row["family"] == "numerical" && std::regex_search(text, numeric_program) &&
      text.find("frontend") == text.npos;
  if (row["family"] == "sql_engine") {
    static const std::regex extra(R"(\b(client|bindings|plugin|documentation|api|driver|connector|module|toolkit)\b)");
    return !std::regex_search(text, extra);
  }
  return (numerical || row["family"] == "language_interpreter" || std::regex_search(text, application)) &&
      !std::regex_search(text, dependency);
}

int surface_priority(const J &row) {
  const auto text = lower(row["description"].asString());
  if (text.starts_with("spreadsheet application") || text.find("json processor") != text.npos ||
      (row["family"] == "language_interpreter" && text.starts_with("embeddable"))) return 0;
  return 1;
}

bool rank_less(const J &left, const J &right) {
  const auto key = [](const J &row) {
    const auto bytes = row["family"] == "numerical" ? std::stoull(row["compressed_bytes"].asString()) : 0;
    return std::tuple(surface_priority(row), bytes, row["package"].asString(), row["registry"].asString(),
                      row["version"].asString());
  };
  return key(left) < key(right);
}

J rank(const J &screen, const J &quotas) {
  check(quotas.isObject() && quotas.size() <= 8 && !quotas.empty(), "Missing bounded release family quotas");
  unsigned budget = 0;
  for (const auto &family : quotas.getMemberNames()) {
    const auto &size = quotas[family];
    check(size.isUInt() && size.asUInt() <= 4, "Invalid program family quota");
    budget += size.asUInt();
  }
  check(budget > 0 && budget <= 12, "Invalid total release quota");
  auto selected = array(), decisions = array();
  std::map<std::string, std::vector<J>> by_family;
  std::set<std::string> supported_packages;
  for (const auto &row : screen["packages"]) {
    if (arch_row(row) && row["disposition"] == "promising_source_lead" && application_description(row)) {
      by_family[row["family"].asString()].push_back(row);
      supported_packages.insert(row["package"].asString());
    }
  }
  std::set<std::string> seen;
  for (auto &[family, rows] : by_family) {
    std::ranges::sort(rows, rank_less);
    unsigned admitted = 0;
    for (const auto &row : rows) {
      const auto package = row["package_base"].asString();
      std::string reason = "selected";
      if (seen.contains(package)) reason = "duplicate_project_release";
      else if (admitted >= quotas[family].asUInt()) reason = "outside_family_quota";
      if (reason == "selected") {
        seen.insert(package);
        selected.append(row);
        ++admitted;
      }
      decisions.append(object({{"row", row}, {"status", reason}}));
    }
  }
  for (const auto &row : screen["packages"]) {
    if (row["disposition"] != "promising_source_lead") continue;
    std::string reason;
    if (!arch_row(row)) {
      reason = supported_packages.contains(row["package"].asString()) ?
          "arch_release_route_preferred" : "registry_retrieval_profile_unavailable";
    } else if (!application_description(row)) reason = "application_description_unestablished";
    if (!reason.empty()) decisions.append(object({{"row", row}, {"status", reason}}));
  }
  return object({{"selected", selected}, {"decisions", decisions}});
}

std::string signed_elf(const Release &release, const std::regex &member_pattern, Path &name) {
  const auto pkg = verify_pin(release.proof["binary"]["artifact"], 96);
  const auto listing = run({"/usr/bin/bsdtar", "-tf", pkg}, bounded(12000, 2 * mib));
  std::istringstream lines(listing);
  Strings names;
  for (std::string entry; std::getline(lines, entry);)
    if (std::regex_match(entry, member_pattern)) names.push_back(entry);
  check(names.size() == 1, "Signed package has no unique required ELF member");
  name = names.front();
  const auto body = package_member(pkg, names.front(), 16 * mib);
  check(body.starts_with("\x7f" "ELF"), "Signed profile member is not ELF");
  return body;
}

J formula_parts(const Release &release, const J &plan, const J &authority, const Path &work) {
  const auto &proof = release.proof;
  const auto &archive = proof["archive"];
  const auto &settings = plan["openformula"];
  const auto &standard = settings["standard"];
  verify_pin(standard, 4);
  const auto version = release.files.root.substr(std::string("gnumeric-").size());
  const auto package = proof["release"]["package_base"].asString();
  check(release.files.root == "gnumeric-" + version &&
        std::regex_match(version, std::regex(R"([0-9]+\.[0-9]+\.[0-9]+)")) &&
        archive["algorithm"] == "sha256" && package == "gnumeric" && release.files.contains("COPYING"),
        "Boxed formula source compatibility check failed");
  auto binary = proof["binary"]["artifact"];
  binary["signature"] = proof["signature"];
  binary["signer"] = proof["signer"];
  auto source = archive["artifact"];
  source["url"] = archive["locator"];
  source["packaging"] = proof["recipe"]["artifact"];
  const auto opportunity = object({{"schema", "unllm.operator.program-source-scope/1"},
      {"project", "Gnumeric"}, {"version", version}, {"scope", "Passive exact-source followthrough"},
      {"authority", authority}, {"source", source}, {"binary", binary}, {"independent_standard", standard}});
  publish(work / "opportunity.json", opportunity);
  auto formula_input = object({{"schema", "unllm.program-openformula-input/1"}, {"overlap", settings["overlap"]},
      {"opportunity", pin(work / "opportunity.json")}, {"standard", standard}, {"oracle", settings["oracle"]},
      {"source", object({{"source_id", package}, {"revision", version}, {"archive_root", release.files.root},
        {"archive", archive["artifact"]}, {"notices", array({"COPYING"})}, {"approval", authority},
        {"provenance", object({{"method", "signed_arch_recipe"}, {"binary", proof["binary"]["artifact"]},
           {"recipe", proof["recipe"]["artifact"]}, {"keyring", proof["keyring"]},
           {"signature", proof["signature"]}, {"signer", proof["signer"]}, {"url", archive["locator"]}})}})}});
  for (const auto &input : proof["inputs"])
    if (input["name"] == "revert-warnings.patch" && input.isMember("transfer"))
      formula_input["packaging_patch"] = input["transfer"]["artifact"];
  publish(work / "input.json", formula_input);
  const auto input_pin = pin(work / "input.json");
  auto plugins = object();
  const auto prefix = release.files.root + "/plugins/";
  for (const auto &member : release.files.members)
    if (member.starts_with(prefix) && member.ends_with("/functions.c"))
      plugins[Path(member).parent_path().filename().string()] = "development";
  check(!plugins.empty(), "No registered formula plugin sources");
  const auto split = object({{"schema", "unllm.program-openformula-partition/1"},
      {"packet_sha256", input_pin["sha256"]}, {"plugins", plugins}, {"policy", "all plugins full; no holdout claim"}});
  publish(work / "partition.json", split);
  check(fs::create_directory(work / "oracle"), "Cannot allocate formula scratch");
  const auto formula = formula_manifest(formula_input, input_pin["sha256"].asString(), split, "full", work / "oracle");
  publish(work / "reference.json", formula);
  const auto ref = pin(work / "reference.json");
  const auto selection = boxed_selection(formula, ref["sha256"].asString());
  publish(work / "selection.json", selection);
  return object({{"profile", "openformula_boxed_callbacks/1"}, {"input", input_pin},
      {"partition", pin(work / "partition.json")}, {"reference", ref}, {"selection", pin(work / "selection.json")},
      {"counts", formula["counts"]}, {"selected_counts", selection["counts"]},
      {"mine_corpus_source", object({{"kind", "gnumeric_boxed_source"}, {"package", package},
         {"opportunity", pin(work / "opportunity.json")},
         {"reference_handoff", ref}})}});
}

bool alternative_description(const J &row, const std::string &target, const char *field) {
  const auto text = lower(row[field].asString());
  for (const std::string expression : {" clone", " reimplementation", "-compatible", " alternative"})
    if (text.find(target + expression) != text.npos) return true;
  return false;
}

J json_parts(const Release &release, Cache &cache, const J &screen, const J &plan,
             const Path &extractor, const Path &work) {
  const auto project = lower(release.proof["release"]["package_base"].asString());
  auto alternatives = array();
  std::vector<J> matches;
  for (const auto &row : screen["packages"])
    if (arch_row(row) && row["package_base"] != release.proof["release"]["package_base"] &&
        alternative_description(row, project, "description")) matches.push_back(row);
  std::ranges::sort(matches, rank_less);
  check(!matches.empty(), "No independent reference implementation advertised");
  std::optional<Release> reference;
  for (const auto &row : matches) {
    if (alternatives.size() >= 3) break;
    try {
      const auto resolved = resolve(cache, row, plan["arch_keyring"]);
      auto decision = object({{"release", resolved.proof}});
      if (!resolved.files.contains("Cargo.toml") || resolved.files.contains("src/builtin.c") ||
          !alternative_description(resolved.proof, project, "signed_description") ||
          lower(resolved.proof["archive"]["locator"].asString()).find("/" + project + "/") != std::string::npos) {
        decision["status"] = "independent_rust_implementation_unestablished";
        alternatives.append(decision);
        continue;
      }
      decision["status"] = "selected_independent_rust_implementation";
      alternatives.append(decision);
      reference = resolved;
      break;
    } catch (const std::exception &error) {
      alternatives.append(object({{"row", row}, {"status", "reference_source_unresolved"}, {"reason", error.what()}}));
    }
  }
  publish(work / "independent-decisions.json", alternatives);
  check(reference.has_value(), "No signed compatible reference implementation resolved");
  const auto ref_name = reference->proof["release"]["package"].asString();
  check(release_token(ref_name) && ref_name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") == ref_name.npos,
        "Reference executable identity cannot be derived");
  Path lib_member, ref_member;
  const auto library = signed_elf(release, std::regex(R"(usr/lib/libjq\.so\.[0-9]+\.[0-9]+\.[0-9]+)"), lib_member);
  const auto interpreter = signed_elf(*reference, std::regex("usr/bin/" + ref_name), ref_member);
  const auto runtime = cache.store(library);
  const auto executable = work / "independent-reference";
  save(executable, interpreter);
  fs::permissions(executable, fs::perms::owner_exec, fs::perm_options::add);
  const auto input = object({{"schema", "unllm.jq-program-part-input/1"},
      {"source", release.proof["archive"]["artifact"]}, {"runtime", runtime},
      {"independent_reference", pin(executable)}, {"file_driver", plan["json_file_driver"]}});
  verify_pin(plan["json_file_driver"], 1);
  publish(work / "input.json", input);
  const auto input_pin = pin(work / "input.json");
  const auto primary_dir = work / "parts-a", repeat_dir = work / "parts-b";
  for (const auto &output : {primary_dir, repeat_dir})
    run({extractor, work / "input.json", input_pin["sha256"].asString(), output}, bounded(150000, 2 * mib));
  const auto parts = primary_dir / "parts.json", repeated = repeat_dir / "parts.json";
  const auto manifest = load(parts);
  check(manifest["schema"] == "unllm.jq-program-native-parts/1" && manifest["native_target_calls"].asUInt() == 0 &&
        manifest["qualified_or_staged"].asUInt() == 0, "Unexpected JSON parts extractor result");
  const auto normalized = [](J result, const Path &output) {
    // Link failures keep their diagnostics in both manifests. Scratch paths
    // and truncation in those diagnostics do not describe callback behavior.
    for (auto &row : result["declarations"])
      if (row["materialization"].isObject()) row["materialization"].removeMember("diagnostic");
    return replace(dump(result, false), output.string(), "@clean-output");
  };
  check(normalized(manifest, primary_dir) == normalized(load(repeated), repeat_dir),
        "Clean JSON extractor replay differs");
  auto counts = object();
  unsigned prepared = 0, observations = 0;
  for (const auto &row : manifest["declarations"]) {
    const auto status = row["disposition"].asString();
    counts[status] = counts[status].asUInt() + 1;
    if (status == "prepared_reference_and_native_closure") {
      ++prepared;
      observations += row["observations"].asUInt();
    }
  }
  const auto signed_package = [](const Release &resolved) {
    const auto &proof = resolved.proof;
    return object({{"archive", proof["binary"]["artifact"]}, {"signature", proof["signature"]},
                   {"signer", proof["signer"]}, {"packaging", proof["recipe"]["artifact"]}});
  };
  auto provider = signed_package(release), witness = signed_package(*reference);
  provider["runtime_member"] = lib_member.generic_string();
  witness["executable_member"] = ref_member.generic_string();
  const auto primary = pin(parts), repeat = pin(repeated);
  return object({{"profile", "jq_registered_c_json_callbacks/1"}, {"input", input_pin},
      {"independent_decisions", pin(work / "independent-decisions.json")},
      {"runtime_member", lib_member.generic_string()}, {"runtime", runtime},
      {"independent_member", ref_member.generic_string()}, {"independent_reference", pin(executable)},
      {"manifest", primary}, {"repeat", repeat}, {"dispositions", counts},
      {"registered_callbacks", manifest["declarations"].size()},
      {"prepared_groups", prepared}, {"positive_reference_observations", observations},
      {"mine_corpus_source", object({{"kind", "jq_program_parts"}, {"package", project}, {"discovery", primary},
           {"repeat", repeat}, {"signed_jq", provider}, {"signed_jaq", witness}})}});
}

std::string profile(const Release &release) {
  const auto &files = release.files;
  if (files.contains("src/func.h") && files.contains("src/workbook.h") &&
      files.contains("plugins/fn-math/plugin.xml.in")) return "openformula";
  if (files.contains("src/jv.h") && files.contains("src/builtin.c") &&
      files.contains("docs/content/manual/v1.8/manual.yml")) return "jq_parts";
  if (standard_registration_profile(files)) return "standard_program";
  return "passive_source_inventory";
}

void artifact_tree(const J &value, std::set<std::string> &checked, unsigned limit_mib) {
  if (value.isObject() && value["path"].isString() && value["sha256"].isString()) {
    const auto id = value["path"].asString() + " " + value["sha256"].asString();
    if (checked.insert(id).second) verify_pin(value, limit_mib);
  }
  if (value.isArray() || value.isObject())
    for (const auto &child : value) artifact_tree(child, checked, limit_mib);
}

J reconcile_slot(Cache &cache, const J &row, const J &screen, const J &plan, const J &authority,
                 const Path &extractor, const Path &generation, unsigned &reused) {
  const auto slotdir = generation / sha(dump(row, false));
  fs::create_directories(slotdir);
  const auto marker = slotdir / "complete.json";
  if (fs::exists(marker)) {
    const auto result = pinned_json(load(marker), 8);
    // Use the same serialized identity as the slot key. JsonCpp can read a
    // small unsigned discovery score back as a signed integer.
    check(dump(result["row"], false) == dump(row, false) &&
          (result["status"] == "prepared" || result["status"] == "source_verified_adapter_unavailable"),
          "Completed release slot no longer matches selection: " + row["package"].asString());
    std::set<std::string> checked;
    const unsigned limit_mib = cache.download_limit >= 1024*mib && cache.scratch_limit >= 3072*mib ? 768 : 96;
    artifact_tree(result, checked, limit_mib);
    for (const auto *name : {"manifest", "repeat", "independent_decisions"})
      if (!result["dispatch"][name].isNull()) artifact_tree(pinned_json(result["dispatch"][name], 8), checked, limit_mib);
    ++reused;
    return result;
  }
  auto result = object({{"row", row}});
  QTemporaryDir attempt(QString::fromStdString((slotdir / "attempt-XXXXXX").string()));
  check(attempt.isValid(), "Cannot allocate release attempt");
  const Path work = attempt.path().toStdString();
  try {
    const auto release = resolve(cache, row, plan["arch_keyring"]);
    result["source"] = release.proof;
    publish(work / "source-members.json", object({{"archive", release.proof["archive"]["artifact"]},
        {"members", string_array(Strings(release.files.members.begin(), release.files.members.end()))}}));
    result["source_members"] = pin(work / "source-members.json");
    const auto adapter = profile(release);
    result["adapter"] = adapter;
    if (adapter == "openformula") {
      cache.headroom(128 * mib);
      result["dispatch"] = formula_parts(release, plan, authority, work);
    } else if (adapter == "jq_parts") {
      cache.headroom(128 * mib);
      result["dispatch"] = json_parts(release, cache, screen, plan, extractor, work);
    } else if (adapter == "standard_program") {
      cache.headroom(128 * mib);
      result["dispatch"] = standard_program_parts(release,cache,screen,plan,work);
    }
    result["status"] = adapter == "passive_source_inventory" ? "source_verified_adapter_unavailable" : "prepared";
    cache.headroom(0);
    publish(work / "result.json", result);
    publish(marker, pin(work / "result.json"));
    attempt.setAutoRemove(false);
  } catch (const std::exception &error) {
    result["status"] = "retryable_resolution_or_dispatch_failure";
    result["reason"] = error.what();
    // Preserve reported evidence without retaining disposable builds or dangling pins.
    if (fs::exists(work / "independent-decisions.json"))
      result["independent_decisions"] = load(work / "independent-decisions.json");
    result.removeMember("source_members");
  }
  return result;
}
}
}

int main(int argc, char **argv) try {
  using namespace miner;
  using namespace miner::program;
  using namespace miner::program::followthrough;
  check(argc == 4 || (argc == 5 && std::string_view(argv[4]) == "--offline"),
        "Usage: v5-program-source-followthrough PLAN SHA256 CACHE [--offline]");
  const auto authority = object({{"path", argv[1]}, {"sha256", argv[2]}});
  const auto plan = pinned_json(authority, 1);
  check(plan["schema"] == "unllm.program-source-followthrough-plan/1", "Invalid followthrough plan");
  verify_pin(plan["authorization"], 1);
  verify_pin(plan["arch_keyring"], 4);
  const auto registry_scope = pinned_json(plan["registry_scope"], 2);
  const auto budgets = plan["limits"];
  check(budgets["download_mib"].isUInt() && budgets["download_mib"].asUInt() > 0 &&
        budgets["download_mib"].asUInt() <= 4096 && budgets["scratch_mib"].isUInt() &&
        budgets["scratch_mib"].asUInt() >= 128 && budgets["scratch_mib"].asUInt() <= 8192,
        "Invalid followthrough resource bounds");
  const Path dir = fs::weakly_canonical(fs::absolute(argv[3]));
  check_corpus(dir);
  fs::create_directory(dir);
  QLockFile lock(QString::fromStdString((dir / "writer.lock").string()));
  lock.setStaleLockTime(0);
  check(lock.tryLock(), "Another process owns the source workspace");
  Cache cache{dir, argc == 5, budgets["download_mib"].asUInt() * mib, budgets["scratch_mib"].asUInt() * mib};
  if (fs::exists(dir / "download-ledger.json")) {
    const auto ledger = load(dir / "download-ledger.json");
    check(ledger["schema"] == "unllm.program-source-download-budget/1" && ledger["reserved_bytes"].isUInt64(),
          "Invalid source download ledger");
    cache.previously_reserved = ledger["reserved_bytes"].asUInt64();
    check(cache.previously_reserved <= cache.download_limit, "Cache has already reserved this plan's download budget");
  }
  cache.headroom(0);
  fs::create_directory(dir / "objects");
  fs::create_directory(dir / "transfers");
  const auto self = fs::canonical("/proc/self/exe");
  const auto extractor = self.parent_path() / "v5-jq-program-parts";
  const auto tools = object({{"followthrough_sha256", pin(self)["sha256"]},
                             {"json_extractor_sha256", pin(extractor)["sha256"]}});
  const auto generation = dir / sha(dump(array({authority["sha256"], tools}), false));
  fs::create_directory(generation);
  const auto screen = discover_programs(registry_scope, plan["registry_scope"]["sha256"].asString(), 12,
                                        plan["standard_program"].isObject());
  publish(generation / "screen.json", screen);
  const auto selection = rank(screen, plan["family_quota"]);
  publish(generation / "selection.json", selection);
  auto projects = array(), sources = array(), references = array(), counts = object();
  unsigned reused = 0, failures = 0;
  for (const auto &row : selection["selected"]) {
    const auto result = reconcile_slot(cache, row, screen, plan, authority, extractor, generation, reused);
    const auto state = result["status"].asString();
    counts[state] = counts[state].asUInt() + 1;
    failures += state == "retryable_resolution_or_dispatch_failure";
    if (result["dispatch"]["mine_corpus_source"].isObject()) sources.append(result["dispatch"]["mine_corpus_source"]);
    if (result["dispatch"]["reference_intake"].isObject()) references.append(result["dispatch"]["reference_intake"]);
    projects.append(result);
  }
  cache.headroom(0);
  publish(generation / "mine-corpus-sources.json", sources);
  const auto report = object({{"schema", "unllm.program-source-followthrough/1"}, {"plan", authority}, {"tools", tools},
      {"screen", pin(generation / "screen.json")}, {"selection", pin(generation / "selection.json")},
      {"projects", projects}, {"mine_corpus_sources", pin(generation / "mine-corpus-sources.json")},
      {"standard_reference_intakes",references},
      {"status_counts", counts}, {"resumed_slots", reused}, {"transfers", cache.transfers},
      {"reserved_download_bytes", Json::UInt64(cache.reserved)},
      {"cumulative_reserved_download_bytes", Json::UInt64(cache.previously_reserved + cache.reserved)},
      {"policy", "passive-release-source-profiles/1"},
      {"target_executions", 0}, {"qualified", 0}});
  std::cout << dump(report);
  return failures ? 2 : 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
