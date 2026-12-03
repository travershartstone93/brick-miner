#include "pilot.hpp"
#include "digest_nomination.hpp"
#include "declaration_rank.hpp"
#include "exploratory.hpp"
#include "upstream_documentation.hpp"

#include <algorithm>
#include <cctype>
#include <regex>
#include <sstream>

namespace v5 {
namespace {
std::string pinned(const Path &path, const J &pin) {
  const auto contents = bytes(path);
  check(pin == sha(contents), "Digest discovery input pin mismatch: " + path.string());
  return contents;
}

Path input_path(const J &reference) {
  check(reference["path"].isString() && reference["sha256"].isString(),
        "Invalid digest discovery input reference");
  const Path path = reference["path"].asString();
  check(path.is_absolute(), "Digest discovery input must have an absolute path");
  return path;
}

J checksum_list(const std::string &contents) {
  std::istringstream input(contents);
  const std::regex record(R"(^([0-9a-f]{64})  (.+)$)");
  auto pins = object();
  for (std::string line; std::getline(input, line);) {
    std::smatch fields;
    check(std::regex_match(line, fields, record) && !pins.isMember(fields[2].str()),
          "Invalid digest discovery checksum list");
    pins[fields[2].str()] = fields[1].str();
  }
  check(!pins.empty(), "Empty digest discovery checksum list");
  return pins;
}

std::string inspect(const Strings &command, const std::string &input = {},
                    bool subprocess_limits = true) {
  const auto result = execute(command, {.input = input, .probe_limits = subprocess_limits,
      .environment = {{"LC_ALL", "C"}, {"LD_PRELOAD", ""}, {"LD_LIBRARY_PATH", ""}, {"LD_AUDIT", ""},
                      {"CPATH", ""}, {"CPLUS_INCLUDE_PATH", ""}},
      .wall_ms = 15000, .max_output_bytes = 16 * 1024 * 1024, .own_process_group = true});
  check(result.status == 0 && !result.timed_out && !result.output_exhausted,
        "Digest discovery inspection failed: " + command.front() +
        " exit=" + std::to_string(result.status) + (result.timed_out ? " timeout" : "") +
        (result.output_exhausted ? " output limit" : "") + " " + result.err);
  return result.out;
}

std::string normalize(const std::string &name) {
  std::string key;
  for (unsigned char ch : name) {
    if (std::isalnum(ch))
      key += static_cast<char>(std::tolower(ch));
    else
      check(ch == '_' || ch == '-', "Unexpected digest name: " + name);
  }
  check(!key.empty(), "Empty digest name");
  return key;
}

J package_metadata(const std::string &contents) {
  auto result = object();
  result["license"] = array();
  result["depend"] = array();
  std::istringstream input(contents);
  for (std::string line; std::getline(input, line);) {
    const auto offset = line.find(" = ");
    if (offset == std::string::npos)
      continue;
    const auto key = line.substr(0, offset), value = line.substr(offset + 3);
    if (key == "license" || key == "depend")
      result[key].append(value);
    if (key == "pkgname" || key == "pkgver" || key == "arch" || key == "url")
      result[key] = value;
  }
  check(result["pkgname"].isString() && result["pkgver"].isString() &&
            !result["license"].empty(), "Package identity or license missing");
  return result;
}

J signed_input_pins(const J &policy) {
  const auto &reference = policy["package_pins"];
  const auto pins = checksum_list(pinned(input_path(reference), reference["sha256"]));
  const auto &locations = policy["package_paths"];
  check(locations.isObject() && locations.size() == 4 && pins.size() == 4,
        "Unexpected package pin scope");
  for (const auto *role : {"archive", "signature", "header", "runtime"}) {
    const Path path = locations[role].asString();
    check(path.is_absolute() && pins.isMember(path.string()) &&
              digest(path) == pins[path.string()].asString(),
          "Pinned package member changed: " + std::string(role));
  }
  const auto &keyring = policy["keyring"];
  check(keyring["sha256"] == digest(input_path(keyring)), "Signature keyring pin mismatch");
  return pins;
}

J source_evidence(const J &policy, const Path &header) {
  const auto pins = signed_input_pins(policy);
  const auto &locations = policy["package_paths"];
  const auto archive = locations["archive"].asString();
  const auto &keyring = policy["keyring"];
  const auto key = input_path(keyring);
  const auto status = inspect({"/usr/bin/gpgv", "--homedir", key.parent_path(), "--keyring",
      key, "--status-fd", "1", locations["signature"].asString(), archive});
  const auto signer = policy["signer"].asString();
  check(std::regex_match(signer, std::regex("[0-9A-F]{40}")) &&
            status.find("[GNUPG:] VALIDSIG " + signer + " ") != std::string::npos,
        "Archive signer differs from the reviewed signature pin");
  for (const auto *role : {"header", "runtime"}) {
    const Path path = locations[role].asString();
    check(pins[path.string()] == sha(inspect({"/usr/bin/bsdtar", "-xOf", archive, path.relative_path()})),
          "Installed member differs from signed archive: " + path.string());
  }
  const auto info = package_metadata(inspect({"/usr/bin/bsdtar", "-xOf", archive, ".PKGINFO"}));
  check(info["pkgname"] == policy["package_name"], "Unexpected source package");
  std::smatch license;
  const auto text = bytes(header);
  check(std::regex_search(text, license, std::regex(R"(SPDX-License-Identifier: ([^\n\r]+))")),
        "No source SPDX evidence on public header");
  const auto dynamic = inspect({"/usr/bin/readelf", "-d", locations["runtime"].asString()});
  const std::regex dependency(R"(\((NEEDED|SONAME)\)[^\n]*\[([^\]]+)\])");
  auto needed = array();
  std::string soname;
  for (auto it = std::sregex_iterator(dynamic.begin(), dynamic.end(), dependency);
       it != std::sregex_iterator(); ++it) {
    if ((*it)[1] == "SONAME")
      soname = (*it)[2];
    else
      needed.append((*it)[2].str());
  }
  check(!soname.empty() && !needed.empty(), "Missing ELF dependency declarations");
  return object({{"package", info}, {"member_sha256", pins}, {"signature_keyring", keyring},
                 {"signer", signer}, {"header_spdx", license[1].str()},
                 {"runtime_soname", soname}, {"runtime_direct_needed", needed}});
}

struct Declaration {
  int value;
  std::string target;
};
using Declarations = std::map<std::string, Declaration>;

struct ApiSurface {
  Declarations parameters;
  J stream_entry_points;
};

void constant_expression(const J &node, std::string &reference,
                         std::optional<int> &value) {
  if (node["kind"] == "ConstantExpr" && node["value"].isString())
    value = std::stoi(node["value"].asString());
  if (node["kind"] == "DeclRefExpr" && node["referencedDecl"]["kind"] == "EnumConstantDecl") {
    check(reference.empty(), "Nontrivial enum alias expression");
    reference = node["referencedDecl"]["name"].asString();
  }
  for (const auto &child : node["inner"])
    constant_expression(child, reference, value);
}

ApiSurface declarations(const Path &header, const J &family, bool compatibility) {
  const auto owner = family["class"].asString();
  const auto macro = family["compatibility_macro"].asString();
  check(std::regex_match(owner, std::regex("[A-Za-z_][A-Za-z_0-9]*")) &&
            std::regex_match(macro, std::regex("[A-Za-z_][A-Za-z_0-9]*")),
        "Invalid declaration family");
  const auto include = header.parent_path();
  const auto ast = inspect({"/usr/bin/prlimit", "--as=1073741824", "--cpu=10", "--core=0", "--",
      "/usr/bin/clang++", "-I", include.parent_path(), "-I", include,
      "-std=c++20", "-fPIC", compatibility ? "-D" + macro + "=1" : "-U" + macro,
      "-fsyntax-only", "-Xclang", "-ast-dump=json", "-Xclang",
      "-ast-dump-filter=" + owner, "-x", "c++", header}, {}, false);
  const auto nodes = parse(inspect({"/usr/bin/jq", "-s", "."}, ast));
  J choices;
  auto entry_points = object();
  for (const auto &node : nodes) {
    if (node["kind"] != "CXXRecordDecl" || node["name"] != owner ||
        node["completeDefinition"] != true)
      continue;
    bool public_access = false;
    for (const auto &member : node["inner"]) {
      const auto kind = member["kind"].asString();
      if (kind == "AccessSpecDecl")
        public_access = member["access"] == "public";
      if (!public_access)
        continue;
      if (kind == "EnumDecl" && member["name"] == family["enum"]) {
        check(choices.isNull(), "Ambiguous public enum declaration");
        choices = member["inner"];
      }
      if (member["isImplicit"] == true || member["storageClass"] == "static")
        continue;
      const auto &type = member["type"]["qualType"];
      for (const auto *role : {"initialize", "append", "finish"}) {
        const auto expected_kind = std::string_view(role) == "initialize" ? "CXXConstructorDecl" : "CXXMethodDecl";
        if (kind != expected_kind || !type.isString() || type != family["stream_signatures"][role])
          continue;
        check(!entry_points.isMember(role), "Ambiguous digest stream declaration for " + std::string(role));
        entry_points[role] = object({{"name", member["name"]}, {"type", type}});
      }
    }
  }
  check(entry_points.size() == 3, "Missing public digest stream declarations");
  check(choices.isArray() && !choices.empty(), "No public digest enum members");
  Declarations result;
  std::set<int> primary_values;
  const auto sentinel = family["sentinel"].asString();
  int last = -1;
  for (const auto &choice : choices) {
    const auto name = choice["name"].asString();
    check(choice["kind"] == "EnumConstantDecl" && !name.empty() && !result.contains(name),
          "Unexpected or duplicate enum declaration");
    std::string reference;
    std::optional<int> explicit_value;
    constant_expression(choice, reference, explicit_value);
    check(choice["inner"].empty() || explicit_value.has_value(),
          "Unable to resolve enum initializer: " + name);
    last = explicit_value.value_or(last + 1);
    if (!reference.empty()) {
      check(result.contains(reference) && result.at(reference).target == reference &&
                result.at(reference).value == last, "Unable to resolve enum alias: " + name);
    } else {
      check(primary_values.insert(last).second, "Ambiguous canonical enum value: " + name);
    }
    result.emplace(name, Declaration{last, reference.empty() ? name : reference});
  }
  check(choices[choices.size() - 1]["name"] == sentinel && result.contains(sentinel),
        "Digest enum sentinel changed");
  result.erase(sentinel);
  return {std::move(result), entry_points};
}

J oracle_catalog() {
  const auto list = inspect({"/usr/bin/nettle-hash", "--list"});
  std::istringstream input(list);
  const std::regex row(R"(^\s*([A-Za-z0-9_-]+)\s+([0-9]+)\s+\([0-9]+, [0-9]+\)\s*$)");
  auto result = object();
  std::string line;
  check(bool(std::getline(input, line)) && line.find("digestsize") != std::string::npos,
        "Unknown nettle algorithm listing format");
  while (std::getline(input, line)) {
    std::smatch fields;
    check(std::regex_match(line, fields, row), "Invalid nettle algorithm listing");
    const auto name = fields[1].str(), key = normalize(name);
    check(!result.isMember(key), "Ambiguous independent algorithm name: " + name);
    result[key] = object({{"name", name}, {"digest_octets", std::stoi(fields[2].str())}});
  }
  check(!result.empty(), "Independent algorithm list is empty");
  return result;
}

std::string hexadecimal(const std::string &raw) {
  std::string out;
  for (const unsigned char ch : raw) {
    out += "0123456789abcdef"[ch >> 4];
    out += "0123456789abcdef"[ch & 15];
  }
  return out;
}

J public_oracle(const J &fixture, const J &algorithm) {
  const auto checksum = input_path(fixture);
  const auto pins = checksum_list(pinned(checksum, fixture["sha256"]));
  const auto base = checksum.parent_path();
  const auto manifest = parse(pinned(base / "manifest.json", pins["manifest.json"]));
  const auto expected = parse(pinned(base / "expected.json", pins["expected.json"]));
  check(normalize(manifest["algorithm"].asString()) == normalize(algorithm["name"].asString()),
        "Public test uses a different digest algorithm");
  auto actual = object({{"missing", array()}, {"changed", array()}, {"unchanged", array()}});
  auto verdicts = array();
  for (const auto &file : manifest["files"]) {
    const auto relative = file["path"].asString();
    const auto observe = [&](const std::string &directory) {
      const auto member = directory + "/" + relative;
      const auto raw = pinned(project_file(base, member), pins[member]);
      const auto hashed = inspect({"/usr/bin/nettle-hash", "-a",
          algorithm["name"].asString(), "--raw"}, raw);
      check(hashed.size() == algorithm["digest_octets"].asUInt(), "Oracle digest width mismatch");
      return object({{"bytes", static_cast<Json::UInt64>(raw.size())},
                     {"input_sha256", pins[member]}, {"oracle_hex", hexadecimal(hashed)}});
    };
    auto trusted = observe("trusted");
    check(trusted["oracle_hex"] == file["sha256"], "Oracle differs from trusted expected digest");
    J live;
    if (fs::exists(base / "live" / relative))
      live = observe("live");
    const auto verdict = live.isNull() ? "missing"
        : live["oracle_hex"] == trusted["oracle_hex"] ? "unchanged" : "changed";
    actual[verdict].append(relative);
    verdicts.append(object({{"path", relative}, {"verdict", verdict}, {"trusted", trusted}, {"live", live}}));
  }
  check(actual == expected && !verdicts.empty(), "Independent public fixture verdicts differ");
  return verdicts;
}

J inventory_comparison(const Path &catalog, const J &manifest, const J &detached,
                       const J &task, const std::string &requested) {
  const std::string raw = "bundle/providers/contracts.json";
  const auto live = parse(pinned(catalog / raw, manifest["files"][raw]))["providers"];
  check(live.isArray() && detached["schema"] == "unllm.h1b-active-binding-reconciliation/1" &&
            detached["active_bindings"].isArray(), "Unknown live or detached binding inventory");
  const auto from = "in:" + task["input_type"].asString(), to = task["output"]["port"].asString();
  const std::regex terms("xxh|digest|checksum|" + requested, std::regex::icase);
  auto scope = [&](const J &rows, bool is_detached) {
    auto hits = array(), exact = array();
    for (const auto &row : rows) {
      const auto &binding = is_detached ? row["binding"] : row;
      const auto &key = is_detached ? binding["key"] : binding;
      const auto id = key[is_detached ? "binding_id" : "id"].asString();
      const auto call = binding["call"].asString();
      if ((key["from"] == from || key["from"] == task["input"]["port"]) && key["to"] == to)
        exact.append(binding);
      if (std::regex_search(id + " " + call, terms))
        hits.append(is_detached ? row : binding);
    }
    return object({{"rows_scanned", rows.size()}, {"exact_structural_matches", exact},
                   {"lexical_leads", hits}});
  };
  return object({{"live", scope(live, false)}, {"detached", scope(detached["active_bindings"], true)},
                 {"live_provider_manifest_member", raw},
                 {"detached_parent_sha256", detached["catalog_sha256"]},
                 {"structural_query", object({{"inputs", array({from, task["input"]["port"]})}, {"output", to}})},
                 {"scope", "Exact structural joins and lexical identifiers only; no semantic equivalence inferred."}});
}
J read_policy(const Path &policy_path, const std::string &pin) {
  const auto policy = parse(pinned(policy_path, pin));
  check(policy["schema"] == "unllm.digest-family-discovery-policy/1", "Unknown digest family policy");
  const auto &tools = policy["tool_sha256"];
  for (const auto *path : {"/usr/bin/bsdtar", "/usr/bin/gpgv", "/usr/bin/clang++", "/usr/bin/jq", "/usr/bin/prlimit",
                           "/usr/bin/readelf", "/usr/bin/nettle-hash", "/usr/lib/libnettle.so.9"})
    check(tools[path].isString() && tools[path] == digest(path), "Discovery tool pin mismatch: " + std::string(path));
  return policy;
}

J read_reference(const J &reference) {
  return parse(pinned(input_path(reference), reference["sha256"]));
}

constexpr auto reference_schema = "brick-miner.exploratory-digest-references/1";
constexpr auto nettle_program = "/usr/bin/nettle-hash";
constexpr auto nettle_runtime = "/usr/lib/libnettle.so.9";

J reference_inventory(const J &ref) {
  check(ref.isObject() && ref.size() == 2 && ref["path"].isString() && ref["sha256"].isString(),
        "Invalid exploratory digest inventory reference");
  const auto file = project_file(runs,ref["path"].asString());
  check(fs::is_regular_file(file) && fs::file_size(file) <= 1024 * 1024,
        "Invalid exploratory digest inventory file");
  const auto receipt = parse(pinned(file,ref["sha256"]));
  const auto &known = receipt["oracle"]["algorithms"], &tools = receipt["input_references"]["tool_sha256"];
  check(receipt["schema"] == "unllm.digest-family-preflight/1" && known.isObject() &&
        !known.empty() && known.size() <= 64, "Unknown pinned Nettle reference inventory");
  for (const auto *tool : {nettle_program,nettle_runtime})
    check(tools[tool].isString() && tools[tool] == digest(tool), "Nettle reference tool pin mismatch");
  for (const auto &id : known.getMemberNames()) {
    const auto &row = known[id];
    check(row["name"].isString() && normalize(row["name"].asString()) == id &&
          row["digest_octets"].isUInt() && row["digest_octets"].asUInt() > 0 &&
          row["digest_octets"].asUInt() <= 128, "Invalid algorithm in pinned Nettle inventory");
  }
  return object({{"algorithms",known},{"inventory_sha256",ref["sha256"]},
      {"tool_sha256",object({{nettle_program,tools[nettle_program]},{nettle_runtime,tools[nettle_runtime]}})}});
}

J sampled_deprecation(const J &family) {
  static const std::regex label(R"(^\s*([A-Za-z0-9_]*DEPRECATED[A-Za-z0-9_]*)(?:[ (]|$))");
  auto citations = array();
  for (const auto &row : family["samples"]) {
    const auto line = row["source_line"].asString();
    std::smatch match;
    if (std::regex_search(line,match,label))
      citations.append(object({{"marker",match[1].str()},{"declaration",row}}));
  }
  return object({{"status",citations.empty() ? "not_observed_in_sample" : "observed_deprecated"},
      {"witnesses",citations}});
}

J assess_digest_family(const J &source, const J &family, const J &algorithms,
                       const std::map<std::string,std::string> &headers) {
  auto row = object({{"family_id",family["id"]},{"module",source["module"]},{"source",source["source"]["source_id"]},
      {"source_sha256",source["source"]["package"]["sha256"]},{"member",family["member"]},{"owner",family["owner"]},
      {"sample_count",family["samples"].size()},{"deprecation",sampled_deprecation(family)},
      {"source_permission",source["source"]["approval"]},{"candidate_execution_authorized",false},
      {"qualification_state","pending_review"}});
  auto candidates = array();
  for (const auto &decl : family["samples"])
    if (one_shot_digest_shape(decl))
      candidates.append(decl);
  if (candidates.size() != 1) {
    row["disposition"] = candidates.empty() ? "no_one_shot_digest_shape_in_sample" : "ambiguous_digest_callables";
    return row;
  }
  const auto &decl = candidates[0];
  row["declaration"] = decl;
  row["declaration_sha256"] = compact_hash(decl);
  const auto &manuals = source["upstream_documentation"]["callables"];
  const auto manual = std::find_if(manuals.begin(),manuals.end(),[&](const J &doc) {
    return doc["declaration_sha256"] == row["declaration_sha256"];
  });
  if (manual == manuals.end() || (*manual)["state"] != "documented_for_review") {
    row["disposition"] = "missing_exact_packaged_manual";
    return row;
  }
  const auto &header = headers.at(decl["member"].asString());
  check(sha(header) == decl["member_sha256"].asString(), "Digest declaration member pin changed");
  const auto claim = documented_digest_shape(decl,*manual,header);
  if (claim.isNull()) {
    row["disposition"] = "missing_bound_algorithm_or_width_evidence";
    return row;
  }
  row["signed_shape"] = claim;
  const auto id = normalize(claim["documented_algorithm"].asString());
  const auto &oracle = algorithms[id];
  row["algorithm_id"] = id;
  if (oracle.isNull())
    row["disposition"] = "no_independent_algorithm";
  else if (oracle["digest_octets"].asUInt() != claim["digest_octets"].asUInt())
    row["disposition"] = "independent_width_mismatch";
  else
    row["disposition"] = "matched";
  return row;
}

J reference_vectors(const J &oracle, const J &frozen, bool wide = false) {
  static const std::regex hex("[0-9a-f]+");
  std::vector<unsigned> lengths{0,1,7,63,64,65};
  if (wide)
    lengths.insert(lengths.end(),{127,128,129,4096});
  check(frozen.isNull() || (frozen.isArray() && frozen.size() == lengths.size()),
        "Frozen Nettle case count changed");
  auto vectors = array();
  for (const auto length : lengths) {
    std::string raw;
    for (unsigned i = 0; i < length; ++i)
      raw += static_cast<char>(static_cast<unsigned char>((i * 131 + i / 3) & 255u));
    auto row = object({{"bytes",length},{"input_hex",hexadecimal(raw)},{"input_sha256",sha(raw)}});
    const auto width = oracle["digest_octets"].asUInt();
    std::string expected;
    if (frozen.isNull()) {
      const auto actual = inspect({nettle_program,"-a",oracle["name"].asString(),"--raw"},raw);
      check(actual.size() == width, "Nettle reference digest width changed");
      expected = hexadecimal(actual);
    } else {
      expected = frozen[vectors.size()]["expected_hex"].asString();
      check(expected.size() == 2 * width && std::regex_match(expected,hex), "Invalid frozen Nettle case digest");
    }
    row["expected_hex"] = expected;
    check(frozen.isNull() || dump(row) == dump(frozen[vectors.size()]), "Frozen Nettle case input changed");
    vectors.append(std::move(row));
  }
  return vectors;
}
} // namespace

J prepare_exploratory_digest_references(const J &registry, const J &exploration, const J &frozen) {
  const auto &policy = registry["exploratory_digest_preparation"];
  const auto &ref = policy["reference_inventory"];
  const auto limit = policy["max_plans_per_cohort"].asUInt();
  check(policy.isObject() && policy.size() == 3 && policy["schema"] == reference_schema &&
        policy["max_plans_per_cohort"].isUInt() && limit > 0 && limit <= 2 &&
        exploration["cohort"].isObject(), "Invalid exploratory digest reference policy or cohort");
  const auto inventory = reference_inventory(ref);
  const auto &algorithms = inventory["algorithms"];
  const auto evidence_pin = sha(dump(exploration)), policy_pin = compact_hash(policy);
  check(frozen.isNull() || (frozen["schema"] == reference_schema && frozen["plans"].isArray() &&
        frozen["plans"].size() <= limit && frozen["exploration_sha256"] == evidence_pin &&
        frozen["policy_sha256"] == policy_pin), "Frozen digest references crossed their cohort or policy");
  auto families = array(), plans = array(), counts = object();
  for (const auto &source : exploration["sources"]) {
    std::set<std::string> wanted;
    for (const auto &family : source["families"])
      for (const auto &sample : family["samples"])
        if (one_shot_digest_shape(sample))
          wanted.insert(sample["member"].asString());
    const auto headers = wanted.empty() ? std::map<std::string,std::string>()
        : packaged_evidence_members(source["source"]["package"]["path"].asString(),wanted);
    for (const auto &family : source["families"]) {
      auto row = assess_digest_family(source,family,algorithms,headers);
      if (row["disposition"] == "matched" && plans.size() == limit)
        row["disposition"] = "matched_deferred_batch_limit";
      if (row["disposition"] == "matched") {
        const auto id = row["algorithm_id"].asString();
        const auto &oracle = algorithms[id];
        const auto cached = frozen.isNull() ? J() : frozen["plans"][plans.size()];
        check(frozen.isNull() || cached.isObject(), "Missing frozen digest reference plan");
        if (!cached.isNull()) {
          check(cached["plan"]["algorithm_id"] == id && dump(cached["plan"]["oracle"]) == dump(oracle),
                "Frozen digest reference oracle differs from the documented algorithm");
          check(cached["plan_sha256"] == sha(dump(cached["plan"])) &&
                cached["plan"]["cases"].isArray(), "Frozen digest reference plan pin changed");
        }
        if (frozen.isNull() && plans.empty())
          check(dump(oracle_catalog()) == dump(algorithms), "Nettle algorithm inventory changed since the reviewed pin");
        auto plan = object({{"family_id",row["family_id"]},{"declaration_sha256",row["declaration_sha256"]},
            {"signed_shape_sha256",compact_hash(row["signed_shape"])},{"algorithm_id",id},{"oracle",oracle},
            {"inventory_sha256",ref["sha256"]},{"case_rule","deterministic raw byte spans/1"},
            {"scope","One-shot byte span and caller-provided output storage"},
            {"cases",reference_vectors(oracle,cached["plan"]["cases"])},{"candidate_execution_authorized",false}});
        plans.append(object({{"plan_sha256",sha(dump(plan))},{"plan",std::move(plan)}}));
        row["disposition"] = "reference_prepared";
      }
      const auto state = row["disposition"].asString();
      counts[state] = counts.get(state,0u).asUInt() + 1;
      families.append(std::move(row));
    }
  }
  const auto result = object({{"schema",reference_schema},{"policy_sha256",policy_pin},
      {"exploration_sha256",evidence_pin},{"policy",policy},{"tool_sha256",inventory["tool_sha256"]},
      {"families",families},{"plans",plans},{"counts",counts},{"allocated_plans",plans.size()},
      {"candidate_executions",0},{"qualification_authorized",false},{"staging_authorized",false}});
  check(frozen.isNull() || dump(result) == dump(frozen), "Frozen digest triage differs from signed evidence or policy");
  return result;
}

J prepare_documented_digest_batch(const J &registry, const J &exploration, const J &frozen) {
  constexpr auto schema = "unllm.documented-digest-batch/1";
  const auto &cohort = exploration["cohort"], &ref = registry["exploratory_digest_preparation"]["reference_inventory"];
  const auto inventory = reference_inventory(ref);
  const auto &algorithms = inventory["algorithms"];
  const auto &snapshots = cohort["source_checkpoints"];
  check(cohort["number"].asUInt() == 1 && snapshots.isArray() && snapshots.size() == exploration["sources"].size() &&
        (frozen.isNull() || frozen["schema"] == schema),"Invalid documented digest starting cohort");
  auto sources = array(), plans = array();
  unsigned total = 0, shape_matches = 0;
  bool checked_reference = false;
  for (Json::ArrayIndex i = 0; i < snapshots.size(); ++i) {
    const auto &saved = snapshots[i];
    const auto checkpoint = parse(pinned(project_file(runs,saved["path"].asString()),saved["sha256"]));
    const auto &packet = checkpoint["packet"], &source = packet["source"], &calls = packet["scanned_callables"];
    const auto &sampled = exploration["sources"][i];
    check(checkpoint["scope_sha256"] == cohort["scope_sha256"] && checkpoint["packet_sha256"] == sha(dump(packet,false)) &&
          sampled["module"] == packet["module"] && sampled["source"] == source &&
          sampled["coverage"] == packet["coverage"] && calls.isArray(),"Digest batch crossed its signed declaration scan");
    total += calls.size();
    auto selected = array();
    std::set<std::string> identities, duplicates;
    for (const auto &row : sampled["duplicates"])
      duplicates.insert(row["declaration"]["symbol"].asString() + "\n" + row["declaration"]["signature"].asString());
    unsigned repeated = 0;
    for (const auto &call : calls) {
      if (!one_shot_digest_shape(call))
        continue;
      const auto identity = call["symbol"].asString() + "\n" + call["signature"].asString();
      if (!identities.insert(identity).second)
        continue;
      if (duplicates.contains(identity)) {
        ++repeated;
        continue;
      }
      if (selected.size() < 20)
        selected.append(call);
    }
    shape_matches += identities.size();
    const auto sites = declaration_sites(packet,selected);
    const auto docs = sites.empty() ? J() : packaged_callable_documentation(source["package"]["path"].asString(),
        source["package"]["sha256"],sites);
    auto rows = array();
    for (Json::ArrayIndex j = 0; j < sites.size(); ++j) {
      const auto &call = sites[j];
      const auto claim = documented_digest_variant(call,docs["callables"][j]);
      auto disposition = std::string("missing_variant_specific_buffer_or_return_evidence");
      if (!claim.isNull()) {
        const auto id = normalize(claim["documented_algorithm"].asString());
        const auto &oracle = algorithms[id];
        const auto width = claim["digest_octets"].asUInt();
        if (width < 28)
          disposition = "outside_modern_digest_width_scope";
        else if (oracle.isNull() || oracle["digest_octets"].asUInt() != width)
          disposition = "no_exact_independent_oracle";
        else if (plans.size() == 4)
          disposition = "deferred_plan_budget";
        else {
          const auto &cached = frozen["plans"][plans.size()];
          if (!frozen.isNull())
            check(cached["algorithm"] == id && cached["declaration_sha256"] == compact_hash(call),
                  "Frozen digest family substituted its algorithm or declaration");
          else if (!checked_reference) {
            check(dump(oracle_catalog()) == dump(algorithms),"Independent digest reference inventory changed");
            checked_reference = true;
          }
          plans.append(object({{"source",source},{"algorithm",id},{"oracle",oracle},
              {"declaration",call},{"declaration_sha256",compact_hash(call)},{"documented_variant",claim},
              {"case_rule","deterministic raw byte spans/2"},{"cases",reference_vectors(oracle,cached["cases"],true)},
              {"candidate_execution_authorized",false}}));
          disposition = "independent_reference_prepared_awaiting_source_grant";
        }
      }
      rows.append(object({{"declaration",call},{"manual_sha256",compact_hash(docs["callables"][j])},
                          {"claim",claim},{"disposition",disposition}}));
    }
    sources.append(object({{"module",packet["module"]},{"source",source},{"scan",saved},
        {"declaration_sites",calls.size()},{"shape_matches",Json::UInt64(identities.size())},
        {"known_exact_duplicates",repeated},{"documented_scope_limit",20},
        {"deferred_before_documentation",Json::UInt64(identities.size() - repeated - selected.size())},
        {"candidates",rows}}));
  }
  auto result = object({{"schema",schema},{"comparison",exploration["comparison"]},
      {"reference_inventory",ref},{"reference_tools",inventory["tool_sha256"]},{"sources",sources},{"plans",plans},
      {"screened_declaration_sites",total},{"signature_matches",shape_matches},{"reference_plans",plans.size()},
      {"whole_file_composition","Still requires independent file reads, hexadecimal conversion and failure evidence."},
      {"candidate_attempts",0},{"qualified",0},{"staged",0},{"new_distinct_capabilities",0}});
  check(frozen.isNull() || dump(frozen) == dump(result),"Frozen documented digest batch differs from its evidence");
  return result;
}

Path prepare_digest_qualification(const Path &queue, const std::string &batch_pin,
                                  const std::string &runtime_member, const std::string &notice_member) {
  check_corpus(queue);
  static const std::regex runtime_name(R"(usr/lib/lib[A-Za-z0-9_-]+\.so\.[0-9][.0-9]*)");
  static const std::regex notice_name(R"(usr/share/licenses/[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+)");
  check(std::regex_match(runtime_member,runtime_name) && std::regex_match(notice_member,notice_name),
        "Expected a versioned library and packaged notice");
  const auto registry = load(v5_root() / "sources.json");
  const auto batch = parse(pinned(queue / "batch.json",batch_pin));
  const auto &nomination = batch["nomination"], &frozen = nomination["documented_digest_batch"];
  const Path baseline = nomination["comparison_package"].asString();
  const auto &pin = nomination["comparison_manifest_sha256"];
  const auto exploration = exploratory_batch(registry,baseline,pin.asString(),nomination["exploratory"],{},batch);
  check(frozen.isObject() && frozen["plans"].isArray() && !frozen["plans"].empty(),
        "Queue has no documented digest references");
  const auto evidence = prepare_documented_digest_batch(registry,exploration,frozen);
  const auto source = evidence["plans"][0u]["source"];
  check(std::all_of(evidence["plans"].begin(),evidence["plans"].end(),[&](const J &plan) { return plan["source"] == source; }),
        "Prepare one signed runtime closure at a time");
  const auto runtime_name_only = Path(runtime_member).filename().string();
  const auto module = std::find_if(exploration["sources"].begin(),exploration["sources"].end(),
      [&](const J &entry) { return entry["source"] == source; });
  check(module != exploration["sources"].end(),"No verified declaration inventory for the digest runtime");
  const auto &header_pins = (*module)["coverage"]["header_sha256"];
  std::set<std::string> wanted{notice_member,".PKGINFO"};
  for (const auto &header : header_pins.getMemberNames())
    wanted.insert(header);
  const auto archive = source["package"]["path"].asString();
  const auto data = packaged_evidence_members(archive,wanted);
  const auto runtime = run({"/usr/bin/bsdtar","-xOf",archive,runtime_member},
                           {.seconds=20,.max_output_bytes=16*1024*1024});
  check(digest(archive) == source["package"]["sha256"].asString(),"Digest source archive changed before packaging");
  const auto work = fresh_run("v5-documented-digest-proposal");
  save(work / "runtime" / runtime_name_only,runtime);
  save(work / "notice",data.at(notice_member));
  save(work / "package-info",data.at(".PKGINFO"));
  for (const auto &header : header_pins.getMemberNames()) {
    check(header_pins[header] == sha(data.at(header)),"Packaged digest header closure changed");
    save(work / header,data.at(header));
  }
  const auto elf = work / "runtime" / runtime_name_only;
  const auto dynamic = run({"/usr/bin/readelf","-dW",elf},{.seconds=10,.max_output_bytes=65536});
  const auto exports = run({"/usr/bin/readelf","--dyn-syms","--wide",elf},{.seconds=10,.max_output_bytes=2*1024*1024});
  check(dynamic.find("(SONAME)") != dynamic.npos && dynamic.find("[" + runtime_name_only + "]") != dynamic.npos,
        "Packaged digest library SONAME differs");
  auto native = object();
  const std::regex needed(R"(.*\(NEEDED\).*\[([A-Za-z0-9_.+-]+)\].*)");
  Strings closure{dynamic};
  for (std::size_t i = 0; i < closure.size(); ++i) {
    std::istringstream dependencies(closure[i]);
    for (std::string line; std::getline(dependencies,line);) {
      std::smatch match;
      if (!std::regex_match(line,match,needed) || native.isMember(match[1].str()))
        continue;
      const auto path = fs::canonical(Path("/usr/lib") / match[1].str());
      check(path.parent_path() == "/usr/lib" && closure.size() <= 16,
            "Digest runtime dependency escaped the bounded system closure");
      native[match[1].str()] = object({{"path",path.string()},{"sha256",digest(path)}});
      closure.push_back(run({"/usr/bin/readelf","-dW",path},{.seconds=10,.max_output_bytes=65536}));
    }
  }
  static const std::regex symbol_name("[A-Za-z][A-Za-z0-9_]*"), algorithm_name("[a-z0-9]+"),
                          include_name(R"(usr/include/[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+\.h)");
  auto candidates = array();
  for (const auto &plan : evidence["plans"]) {
    const auto &decl = plan["declaration"], &claim = plan["documented_variant"];
    const auto name = decl["symbol"].asString(), algorithm = plan["algorithm"].asString(), member = decl["member"].asString();
    check(std::regex_match(name,symbol_name) && std::regex_match(algorithm,algorithm_name) &&
          std::regex_match(member,include_name) && claim["buffer_scope"] == "caller_owned_nonnull_output" &&
          std::regex_search(exports,std::regex(R"(FUNC\s+GLOBAL\s+DEFAULT\s+[0-9]+\s+)" + name + R"((@[^\n]*)?(\n|$))")),
          "Digest candidate does not bind to an exported standalone callable");
    const auto width = claim["digest_octets"].asUInt();
    const auto max_input = plan["cases"][plan["cases"].size()-1u]["bytes"].asUInt();
    const auto function = "digest_" + algorithm + "_records";
    const auto include = member.substr(std::string_view("usr/include/").size());
    const auto code = "#pragma once\n#include <" + include + ">\n#include <algorithm>\n#include <array>\n"
        "#include <stdexcept>\n#include <string>\n#include <utility>\n#include <vector>\n\n"
        "namespace brick_miner {\n"
        "inline std::vector<std::string> " + function + "(const std::vector<std::string>& records) {\n"
        "  constexpr std::size_t width = " + std::to_string(width) + ";\n"
        "  constexpr std::size_t max_bytes = " + std::to_string(max_input) + ";\n"
        "  constexpr char digits[] = \"0123456789abcdef\";\n"
        "  std::vector<std::string> result;\n"
        "  for (const auto& record : records) {\n"
        "    if (record.size() > max_bytes) throw std::runtime_error(\"Digest input exceeds the reviewed span\");\n"
        "    std::array<unsigned char, width + 16> storage{};\n"
        "    std::fill(storage.begin() + width, storage.end(), 0xa5);\n"
        "    if (" + name + "(reinterpret_cast<const unsigned char*>(record.c_str()), record.size(), storage.data()) != storage.data() ||\n"
        "        !std::all_of(storage.begin() + width, storage.end(), [](unsigned char byte) { return byte == 0xa5; }))\n"
        "      throw std::runtime_error(\"Digest call violated its caller-owned buffer contract\");\n"
        "    std::string hexadecimal;\n"
        "    hexadecimal.reserve(width * 2);\n"
        "    for (std::size_t i = 0; i < width; ++i) {\n"
        "      hexadecimal += digits[storage[i] >> 4];\n"
        "      hexadecimal += digits[storage[i] & 15];\n"
        "    }\n"
        "    result.push_back(std::move(hexadecimal));\n"
        "  }\n"
        "  return result;\n"
        "}\n"
        "}\n";
    const auto file = function + ".hpp";
    save(work / file,code);
    candidates.append(object({{"declaration_sha256",plan["declaration_sha256"]},{"reference_plan_sha256",compact_hash(plan)},
        {"algorithm",algorithm},{"adapter",file},{"adapter_sha256",sha(code)},{"call","brick_miner::" + function},
        {"ports",array({"strings","strings"})},{"scope","per-record exact byte spans and lowercase hexadecimal digests"},
        {"max_bytes_per_record",max_input},{"known_test_cases",plan["cases"].size()}}));
  }
  write(work / "references.json",evidence);
  save(work / "runtime.dynamic.txt",dynamic);
  const auto files = tree_hashes(work);
  write(work / "proposal.json",object({{"schema","unllm.proposed-documented-digest-qualification/1"},
      {"permission_requested","offline_bounded_caller_owned_digest_qualification"},
      {"baseline",object({{"path",baseline.string()},{"sha256",pin}})},
      {"discovery_queue",queue.string()},{"discovery_batch_sha256",batch_pin},{"signed_source",source},
      {"runtime_member",runtime_member},{"license_member",notice_member},{"runtime_dependencies",native},
      {"toolchain",object({{"compiler_sha256",digest("/usr/bin/g++-15")},
                           {"loader_sha256",digest("/usr/lib/ld-linux-x86-64.so.2")}})},
      {"limits",object({{"workers",1},{"max_attempts_per_candidate",1},{"wall_seconds",600},
          {"cpu_seconds_per_process",60},{"address_space_mib",1024},{"disk_mib",512},{"download_bytes",0}})},
      {"candidates",candidates},{"files",files},{"candidate_attempts",0},{"qualification_authorized",false},
      {"first_verification","Compare caller-owned raw-byte outputs and refusal with the independent vectors before ordinary planning and emission."},
      {"whole_file_adapter_evidence","open"},{"production_activation",false}}));
  run({"sync","-f",work});
  return work / "proposal.json";
}

J discovery_source(const J &registry, const J &id) {
  check(registry["schema"] == "unllm.source-registry/1" && registry["jobs"].isArray() &&
            registry["sources"].isArray(),
        "Unknown acquisition authority registry");
  J source;
  for (const auto &row : registry["sources"])
    if (row["id"] == id) {
      check(source.isNull(), "Duplicate acquisition source");
      source = row;
    }
  check(id.isString() && !id.asString().empty() && source["approval"] == "discovery-only" &&
            source["rights"]["scope"] == "discovery" && !source.isMember("jobs"),
        "Digest discovery requires a discovery-only source entry");
  for (const auto &job : registry["jobs"])
    check(job["source"] != source["id"], "Source queue already has a job; recheck review scope");
  return source;
}

J discover_digest_family(const Path &policy_path, const std::string &pin) {
  const auto policy = read_policy(policy_path, pin);
  const auto &tools = policy["tool_sha256"];
  const auto source = discovery_source(read_reference(policy["registry"]), policy["source_id"]);
  const auto &catalog_pin = policy["live_manifest"];
  const auto catalog_file = input_path(catalog_pin);
  check_corpus(catalog_file);
  const auto catalog = fs::canonical(catalog_file).parent_path();
  const auto manifest = read_reference(catalog_pin);
  const auto gap = read_reference(policy["demand_gap"]);
  const auto &task = gap["typed_task"];
  const auto identity = object({{"goal_id", gap["goal_id"]}, {"obligation_ids", gap["obligation_ids"]},
                                {"typed_task", task}});
  check(manifest["schema"] == "unllm.staged-acquisition/1" &&
            gap["schema"] == "unllm.capability-gap/1" && gap["mining_authorized"] == false &&
            gap["gap_id"] == compact_hash(identity) && task["version"] == "unllm.semantic-task/1" &&
            gap["catalog_sha256"] == catalog_pin["sha256"] && gap["diagnosis"]["route"] == "intake" &&
            task["input_type"] == "application/octet-stream" && task["input"]["port"] == "raw_file_bytes" &&
            task["input"]["role"] == "whole_file_raw_bytes" && task["input"]["cardinality"] == "singleton" &&
            task["output_type"] == "text/plain" && task["output"]["cardinality"] == "singleton" &&
            task["parameters"].isObject() && task["parameters"].empty(),
        "Demand is outside the raw-byte digest discovery profile");
  const auto port = task["output"]["port"].asString();
  check(port.ends_with("_hex"), "Demand does not identify a hexadecimal digest");
  const auto requested = normalize(port.substr(0, port.size() - 4));
  check(task["output"]["role"].asString() == "whole_file_" + requested,
        "Digest role and port disagree");

  const auto &family = policy["family"];
  const Path header = policy["package_paths"]["header"].asString();
  const auto evidence = source_evidence(policy, header);
  const auto standard = declarations(header, family, false);
  const auto compatibility = declarations(header, family, true);
  const auto &primary = standard.parameters, &alternate = compatibility.parameters;
  check(primary.size() == alternate.size() && standard.stream_entry_points == compatibility.stream_entry_points,
        "Compatibility mode changes the digest declaration surface");
  const auto algorithms = oracle_catalog();
  auto groups = object(), aliases = array(), reviewable = array();
  for (const auto &[name, declaration] : primary) {
    check(alternate.contains(name), "Compatibility mode removes enum member: " + name);
    const auto &other = alternate.at(name);
    if (name == declaration.target) {
      check(other.target == name && declaration.value == other.value,
            "Canonical digest parameter changes across compatibility modes: " + name);
      groups[name] = object({{"enum_value", declaration.value}, {"oracle_names", array()}});
    } else {
      check(other.target != name, "Digest alias becomes canonical under compatibility mode: " + name);
      aliases.append(object({{"name", name}, {"default_target", declaration.target},
          {"compatibility_target", other.target}, {"ambiguous", declaration.target != other.target},
          {"oracle_name", algorithms[normalize(name)]}}));
    }
  }
  unsigned stable_matches = 0, ambiguous_aliases = 0;
  std::set<std::string> requested_groups;
  for (const auto &alias : aliases) {
    const auto name = alias["name"].asString();
    if (alias["ambiguous"].asBool())
      ++ambiguous_aliases;
    check(!(alias["ambiguous"].asBool() && normalize(name) == requested),
          "Requested digest is an ambiguous compatibility alias: " + name);
    if (normalize(name) == requested)
      requested_groups.insert(alias["default_target"].asString());
    if (!alias["ambiguous"].asBool() && !alias["oracle_name"].isNull())
      groups[alias["default_target"].asString()]["oracle_names"].append(alias["oracle_name"]);
  }
  for (const auto &[name, declaration] : primary) {
    if (name != declaration.target)
      continue;
    auto &group = groups[name];
    const auto key = normalize(name);
    if (key == requested)
      requested_groups.insert(name);
    if (!algorithms[key].isNull())
      group["oracle_names"].append(algorithms[key]);
    if (!group["oracle_names"].empty())
      ++stable_matches;
    group["oracle_mapping"] = group["oracle_names"].empty() ? "no_stable_name_match" : "unverified_behavioral_match";
    const bool demand_match = requested_groups.contains(name);
    const bool in_scope = demand_match && !algorithms[requested].isNull();
    group["disposition"] = in_scope ? "reviewable_local_trial"
        : !demand_match ? "outside_pinned_demand" : "unresolved_oracle_mapping";
    if (in_scope)
      reviewable.append(name);
  }
  check(requested_groups.size() == 1 && reviewable.size() == 1,
        "Demand lacks a unique oracle-backed digest parameter");
  const auto matches = inventory_comparison(catalog, manifest, read_reference(policy["detached_review"]),
                                            task, requested);
  check(matches["live"]["exact_structural_matches"].empty() &&
            matches["detached"]["exact_structural_matches"].empty(),
        "An exact structural inventory match requires duplicate review");
  const auto observations = public_oracle(policy["public_fixture"], algorithms[requested]);
  return object({
      {"schema", "unllm.digest-family-preflight/1"}, {"policy_sha256", pin},
      {"source_id", source["id"]}, {"source_upstream", source["upstream"]},
      {"source_approval", source["approval"]}, {"source_rights", source["rights"]},
      {"gap_id", gap["gap_id"]}, {"typed_task", task}, {"package_evidence", evidence},
      {"input_references", object({{"catalog_resolved_path", catalog.string()},
          {"live_manifest", catalog_pin}, {"detached_review", policy["detached_review"]},
          {"demand_gap", policy["demand_gap"]}, {"registry", policy["registry"]},
          {"package_pins", policy["package_pins"]}, {"public_fixture", policy["public_fixture"]},
          {"tool_sha256", tools}})},
      {"family", family}, {"stream_entry_points", standard.stream_entry_points},
      {"groups", groups}, {"aliases", aliases},
      {"inventory_comparison", matches},
      {"oracle", object({{"algorithms", algorithms}, {"public_fixture_verdicts", observations},
                         {"evidence_scope", "Independent nettle verdicts on public bytes"}})},
      {"counts", object({{"enum_names_excluding_sentinel", static_cast<unsigned>(primary.size())},
                         {"parameter_groups", groups.size()}, {"aliases", aliases.size()},
                         {"ambiguous_aliases", ambiguous_aliases}, {"stable_oracle_matches", stable_matches},
                         {"reviewable_parameters", reviewable.size()}, {"candidate_executed", 0},
                         {"qualified", 0}, {"staged", 0}, {"new_capabilities", 0}})},
      {"approval_request", object({{"status", "requires_scoped_approval"},
          {"parameters", reviewable}, {"budget", policy["proposed_trial_budget"]},
          {"scope", "One local offline qualification of whole regular file bytes to lowercase hexadecimal digest."},
          {"redistribution", source["rights"]["redistribute"]}, {"acquisition_authorized", false},
          {"queue_jobs_created", 0}, {"staging_authorized", false}, {"activation_authorized", false},
          {"required_evidence", array({"Resolved runtime and header dependency closure and applicable notices",
              "Candidate support and exact raw-byte results against independent oracle",
              "Empty, binary and stream-boundary behavior; missing or unreadable input",
              "Ordinary emitter, exact-removal and destination-effect checks"})}})}});
}

namespace {
constexpr auto module_registration = "unllm.declaration-family-registration/1";

Path registered_policy(const J &entry) {
  check((entry["schema"] == "unllm.digest-family-registration/1" || entry["schema"] == module_registration) &&
            entry["policy"]["path"].isString() && entry["policy"]["sha256"].isString(),
        "Invalid discovery family registration");
  return project_file(runs, entry["policy"]["path"].asString());
}

Path registered_demand(const J &entry) {
  check(entry["demand"]["path"].isString() && entry["demand"]["sha256"].isString(),
        "Invalid registered declaration demand");
  return project_file(volume / "unllm/experiments", entry["demand"]["path"].asString());
}

std::string nomination_id(const J &entry, const J &packet) {
  if (entry["schema"] == module_registration)
    return compact_hash(array({entry["source"], entry["comparison_manifest_sha256"],
                               packet["policy_sha256"], packet["demand_sha256"]}));
  return compact_hash(array({packet["source_id"], packet["gap_id"], packet["policy_sha256"],
                            packet["input_references"]["live_manifest"]["sha256"]}));
}

void verify_packet_scope(const J &entry, const J &source, const J &packet) {
  if (entry["schema"] == module_registration) {
    const bool evaluation = entry["scope"] == "public_evaluation";
    const bool live_gap = entry["scope"] == "catalog_gap" && packet["gap_id"].isString() &&
                          packet["catalog_sha256"] == entry["comparison_manifest_sha256"];
    check(packet["schema"] == "unllm.upstream-declaration-ranking/2" &&
              packet["source"]["source_id"] == source["id"] && packet["source"]["approval"] == source["approval"] &&
              packet["policy_sha256"] == entry["policy"]["sha256"] &&
              packet["demand_sha256"] == entry["demand"]["sha256"] &&
              (live_gap || (evaluation && packet["gap_id"].isNull() && packet["catalog_sha256"].isNull())) &&
              packet["qualification_authorized"] == false && packet["staging_authorized"] == false,
          "Declaration shortlist differs from its registered source, demand or scope");
    return;
  }
  check(packet["schema"] == "unllm.digest-family-preflight/1" &&
            packet["source_id"] == source["id"] && packet["source_rights"] == source["rights"] &&
            packet["source_approval"] == source["approval"] && packet["source_upstream"] == source["upstream"] &&
            packet["policy_sha256"] == entry["policy"]["sha256"] &&
            packet["input_references"]["live_manifest"]["sha256"] == entry["comparison_manifest_sha256"] &&
            packet["approval_request"]["status"] == "requires_scoped_approval" &&
            packet["approval_request"]["acquisition_authorized"] == false &&
            packet["approval_request"]["queue_jobs_created"].isUInt() &&
            packet["approval_request"]["queue_jobs_created"].asUInt() == 0 &&
            packet["approval_request"]["staging_authorized"] == false &&
            packet["approval_request"]["activation_authorized"] == false,
        "Pending discovery packet differs from its registered source or scope");
}

void recheck_inputs(const Path &path, const std::string &pin) {
  // The frozen receipt records the signature, declarations and oracle results.
  // On resume we only verify their inputs, without rerunning those tools.
  const auto policy = read_policy(path, pin);
  signed_input_pins(policy);
  for (const auto *name : {"registry", "demand_gap", "detached_review"}) {
    const auto &ref = policy[name];
    pinned(input_path(ref), ref["sha256"]);
  }
  const auto &manifest = policy["live_manifest"];
  const auto members = read_reference(manifest)["files"];
  const std::string raw = "bundle/providers/contracts.json";
  pinned(project_file(input_path(manifest).parent_path(), raw), members[raw]);
  const auto &fixture = policy["public_fixture"];
  const auto sums = input_path(fixture);
  const auto pins = checksum_list(pinned(sums, fixture["sha256"]));
  const auto base = sums.parent_path();
  for (const auto &name : pins.getMemberNames())
    pinned(project_file(base, name), pins[name]);
  const auto expected = read_reference(object({{"path", (base / "expected.json").string()},
                                               {"sha256", pins["expected.json"]}}));
  for (const auto &name : expected["missing"])
    check(fs::symlink_status(base / "live" / name.asString()).type() == fs::file_type::not_found,
          "Digest discovery fixture changed: expected absent live file " + name.asString());
}
} // namespace

J plan_discovery_families(const J &registry, const std::string &catalog_pin) {
  const auto &entries = registry["discovery_families"];
  check(entries.isNull() || entries.isObject(), "Invalid discovery family registry");
  auto pending = array();
  std::set<std::string> ids;
  for (const auto &family : entries.getMemberNames()) {
    const auto &entry = entries[family];
    if (entry["comparison_manifest_sha256"] != catalog_pin)
      continue;
    const auto source = discovery_source(registry, entry["source"]);
    const auto policy = registered_policy(entry);
    const auto pin = entry["policy"]["sha256"].asString();
    const auto packet = entry["schema"] == module_registration
        ? rank_upstream_declarations(policy, pin, registered_demand(entry), entry["demand"]["sha256"].asString())
        : discover_digest_family(policy, pin);
    verify_packet_scope(entry, source, packet);
    const auto id = nomination_id(entry, packet);
    check(ids.insert(id).second, "Duplicate pending family nomination");
    auto nomination = object({{"id", id}, {"family", family}, {"state", "pending_approval"},
                           {"stream", "demand-driven"}, {"registration_sha256", compact_hash(entry)},
                           {"packet_sha256", sha(dump(packet))}, {"packet", packet}});
    if (entry["schema"] == module_registration)
      nomination["scope"] = entry["scope"];
    pending.append(std::move(nomination));
  }
  return pending;
}

void verify_pending_families(const J &registry, const J &nomination) {
  if (!nomination.isMember("pending_families"))
    return;
  const auto &pending = nomination["pending_families"];
  check(pending.isArray() && !pending.empty(), "Invalid pending family inventory");
  std::set<std::string> ids;
  for (const auto &record : pending) {
    const auto &entry = registry["discovery_families"][record["family"].asString()];
    const auto &packet = record["packet"];
    check(entry.isObject() && compact_hash(entry) == record["registration_sha256"].asString() &&
              entry["comparison_manifest_sha256"] == nomination["comparison_manifest_sha256"] &&
              record["state"] == "pending_approval" && record["stream"] == "demand-driven" &&
              record["id"] == nomination_id(entry, packet) && ids.insert(record["id"].asString()).second &&
              record["packet_sha256"] == sha(dump(packet)),
          "Pending family nomination changed; start a new unattended run");
    verify_packet_scope(entry, discovery_source(registry, entry["source"]), packet);
    const auto policy = registered_policy(entry);
    const auto pin = entry["policy"]["sha256"].asString();
    if (entry["schema"] == module_registration) {
      check(record["scope"] == entry["scope"], "Frozen declaration nomination scope differs");
      verify_declaration_ranking(policy, pin, registered_demand(entry), entry["demand"]["sha256"].asString(), packet);
    } else
      recheck_inputs(policy, pin);
  }
}
} // namespace v5
