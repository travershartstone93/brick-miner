#include "database.hpp"
#include "declaration_rank.hpp"
#include "digest_nomination.hpp"
#include "gap_admission.hpp"
#include "pilot.hpp"
#include "retained_import.hpp"
#include "upstream_documentation.hpp"
#include <QTemporaryDir>
#include <archive.h>
#include <archive_entry.h>
#include <algorithm>
#include <cctype>
#include <regex>
#include <sstream>

namespace v5 {
namespace {
constexpr unsigned result_limit = 20;
constexpr std::size_t module_byte_limit = 16 * 1024 * 1024;
struct Module {
  std::map<std::string, std::string> headers;
  std::set<std::string> nonregular_headers;
  unsigned flat_forwarders = 0, nested_files = 0;
  std::size_t bytes = 0;
};

Path verified_path(const J &ref) {
  const Path path = ref["path"].asString();
  check(path.is_absolute() && ref["sha256"].isString() && ref["sha256"] == digest(path),
        "Upstream declaration input pin mismatch: " + path.string());
  return path;
}

bool safe_member(const Path &path) {
  static const std::regex part("[A-Za-z0-9_.+-]+");
  return !path.empty() && !path.is_absolute() &&
      std::all_of(path.begin(), path.end(), [](const Path &name) {
        return name != "." && name != ".." && std::regex_match(name.string(), part);
      });
}

Module unpack_module(const Path &archive_file, const std::string &scope, const Path &dest,
                     const J &header, const J &package_headers) {
  std::unique_ptr<archive, decltype(&archive_read_free)> reader(archive_read_new(), archive_read_free);
  check(bool(reader) && archive_read_support_filter_zstd(reader.get()) == ARCHIVE_OK &&
            archive_read_support_format_tar(reader.get()) == ARCHIVE_OK &&
            archive_read_open_filename(reader.get(), archive_file.c_str(), 65536) == ARCHIVE_OK,
        "Cannot open pinned package as zstd tar");
  const auto prefix = scope + "/";
  const bool package = !package_headers.isNull();
  const auto max_members = package ? package_headers["max_headers"].asUInt() : 2048;
  const auto max_bytes = package ? package_headers["max_bytes"].asUInt() : module_byte_limit;
  std::set<std::string> included;
  Module module;
  archive_entry *entry = nullptr;
  int status;
  while ((status = archive_read_next_header(reader.get(), &entry)) == ARCHIVE_OK) {
    const std::string name = archive_entry_pathname(entry);
    if (!header.isNull() && header["member"] != name)
      continue;
    if (!name.starts_with(prefix) || archive_entry_filetype(entry) == AE_IFDIR)
      continue;
    const auto relative = name.substr(prefix.size());
    const Path member(relative);
    if (package && member.extension() != ".h")
      continue;
    check(safe_member(relative) && included.insert(relative).second && included.size() <= max_members,
          "Unsafe or oversized public module member inventory: " + name);
    if (archive_entry_filetype(entry) != AE_IFREG || archive_entry_hardlink(entry)) {
      check(package, "Unsafe public module member: " + name);
      module.nonregular_headers.insert(name);
      continue;
    }
    const auto size = archive_entry_size(entry);
    check(size >= 0 && size <= 1024 * 1024 && module.bytes + size <= max_bytes,
          "Public module exceeds the discovery byte bound");
    std::string content(static_cast<std::size_t>(size), '\0');
    std::size_t offset = 0;
    while (offset < content.size()) {
      auto count = archive_read_data(reader.get(), content.data() + offset, content.size() - offset);
      check(count > 0, "Incomplete public module member: " + name);
      offset += count;
    }
    if (!header.isNull())
      check(header["sha256"] == sha(content), "Public header member pin mismatch: " + name);
    save(dest / relative, content);
    module.bytes += content.size();
    if (member.has_parent_path())
      ++module.nested_files;
    if (package || (!member.has_parent_path() && member.extension() == ".h"))
      module.headers.emplace(relative, std::move(content));
    else if (!member.has_parent_path())
      ++module.flat_forwarders;
  }
  check(status == ARCHIVE_EOF && !module.headers.empty(), "Incomplete or empty public module archive scan");
  return module;
}

J scan_public_unit(const Path &work, const Path &module, const Path &search,
                   const Path &scanner, const std::string &includes, bool c_mode) {
  const auto source = module / (c_mode ? ".public-inventory.c" : ".public-inventory.cpp");
  check(!fs::exists(source), "Generated inventory input conflicts with package member");
  save(source, includes);
  write(work / "compile_commands.json", array({object({
    {"directory", work.string()}, {"file", source.string()},
    {"arguments", array({c_mode ? "/usr/bin/clang" : "/usr/bin/clang++",
       c_mode ? "-std=c17" : "-std=c++20", "-fPIC",
       "-I", search.string(), "-I", module.string(), "-fsyntax-only", source.string()})}})}));
  const auto result = execute({"/usr/bin/prlimit", "--as=2147483648", "--cpu=35", "--core=0", "--",
                              scanner, "--public-declarations", work, source, module},
      {.environment = {{"LC_ALL","C"},{"CPATH",""},{"CPLUS_INCLUDE_PATH",""}},
       .wall_ms = 45000, .max_output_bytes = 24 * 1024 * 1024, .own_process_group = true});
  check(!result.status && !result.timed_out && !result.output_exhausted,
        "Public declaration scan failed: " + result.err);
  return parse(result.out);
}

J scanner_inventory(const Path &work, const Path &module, const Path &scanner, const J &header) {
  const bool single = !header.isNull();
  const auto include = single ? Path(header["member"].asString()).filename().string()
                              : module.filename().string();
  check(fs::is_regular_file(module / include), single ? "Missing packaged declaration entry header: " + include
                                                       : "Package module has no conventional umbrella header: " + include);
  return scan_public_unit(work, module, module.parent_path(), scanner,
      "#include <" + (single ? include : include + "/" + include) + ">\n", single);
}

J package_inventory(const Path &work, const Path &include, const Path &scanner,
                    const Module &module, unsigned directory_limit) {
  std::map<Path, std::string> units;
  for (const auto &[member, content] : module.headers)
    units[Path(member).parent_path()] += "#include <" + member + ">\n";
  check(units.size() <= directory_limit, "Public header package exceeds the directory scan bound");
  auto inventory = object({{"entered",array()},{"declarations",array()},{"directories",array()}});
  for (const auto &[directory, includes] : units) {
    const auto root = directory.empty() ? include : include / directory;
    auto part = scan_public_unit(work, root, include, scanner, includes, true);
    inventory["directories"].append(directory.empty() ? "." : directory.generic_string());
    for (const auto &entry : part["entered"])
      inventory["entered"].append((directory / entry.asString()).generic_string());
    for (auto &row : part["declarations"]) {
      row["member"] = (directory / row["member"].asString()).generic_string();
      for (const auto *name : {"symbol", "signature", "owner", "name"})
        row[name] = replace(row[name].asString(), include.string() + "/", "<headers>/");
      inventory["declarations"].append(std::move(row));
    }
  }
  return inventory;
}

using Terms = std::set<std::string>;
std::string lower(std::string text) {
  for (auto &letter : text)
    letter = static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
  return text;
}

Terms terms(std::string_view text) {
  Terms result;
  auto alnum = [](char c) { return std::isalnum(static_cast<unsigned char>(c)); };
  auto upper = [](char c) { return std::isupper(static_cast<unsigned char>(c)); };
  auto low = [](char c) { return std::islower(static_cast<unsigned char>(c)); };
  auto add = [&](std::size_t begin, std::size_t end) {
    if (end - begin < 2 || end - begin > 80)
      return;
    const auto token = lower(std::string(text.substr(begin, end - begin)));
    result.insert(token);
    if (token.size() >= 5 && token.ends_with('s') && !token.ends_with("ss"))
      result.insert(token.substr(0, token.size() - 1));
  };
  for (std::size_t start = 0; start < text.size();) {
    if (!alnum(text[start])) {
      ++start;
      continue;
    }
    auto end = start + 1;
    while (end < text.size() && alnum(text[end]))
      ++end;
    add(start, end);
    auto word = start;
    for (auto i = start + 1; i < end; ++i) {
      if (upper(text[i]) && (low(text[i - 1]) ||
          (upper(text[i - 1]) && i + 1 < end && low(text[i + 1])))) {
        add(word, i);
        word = i;
      }
    }
    add(word, end);
    start = end;
  }
  return result;
}

Terms overlap(const Terms &a, const Terms &b) {
  Terms result;
  std::set_intersection(a.begin(),a.end(),b.begin(),b.end(),std::inserter(result,result.end()));
  return result;
}

std::string words(const Terms &set, const std::string &separator = " ") {
  return join(Strings(set.begin(), set.end()), separator);
}

Terms literal_anchors(const J &output) {
  const auto port = terms(output["port"].asString()), role = terms(output["role"].asString());
  auto focus = overlap(port, role);
  if (focus.empty())
    focus = role.empty() ? port : role;
  for (const auto *common : {"text","bytes","string","strings","value","values","output","result","singleton","sequence"})
    focus.erase(common);
  check(focus.size() <= 32, "Typed demand exceeds the literal query bound");
  return focus;
}

Terms operation_terms(const J &port) {
  auto tokens = terms(port["port"].asString() + " " + port["role"].asString());
  for (const auto *word : {"array","byte","bytes","text","string","strings","raw","binary","data",
          "value","values","input","output","result","sequence","singleton","standard","whole",
          "file","record","records","hex","encoded","encoding","encode","decoded","decoding","decode"})
    tokens.erase(word);
  return tokens;
}

struct DirectionQuery {
  Terms anchors, context, input_only, output_only;
  std::string direction;
};

DirectionQuery request_direction(const J &task) {
  const auto input = operation_terms(task["input"]), output = operation_terms(task["output"]);
  DirectionQuery query;
  std::set_difference(input.begin(), input.end(), output.begin(), output.end(),
                      std::inserter(query.input_only, query.input_only.end()));
  std::set_difference(output.begin(), output.end(), input.begin(), input.end(),
                      std::inserter(query.output_only, query.output_only.end()));
  query.anchors = query.input_only;
  query.anchors.insert(query.output_only.begin(), query.output_only.end());
  if (query.anchors.empty())
    query.anchors = overlap(input, output);
  Terms mixed;
  for (const auto &token : query.anchors)
    if (std::any_of(token.begin(), token.end(), [](unsigned char ch) { return std::isdigit(ch); }) &&
        std::any_of(token.begin(), token.end(), [](unsigned char ch) { return std::isalpha(ch); }))
      mixed.insert(token);
  if (!mixed.empty())
    query.anchors = mixed;
  check(query.anchors.size() <= 32, "Typed demand exceeds the operation query bound");
  const auto input_anchor = !overlap(query.anchors, query.input_only).empty();
  const auto output_anchor = !overlap(query.anchors, query.output_only).empty();
  query.direction = input_anchor == output_anchor ? "undetermined" : input_anchor ? "from" : "to";
  query.context = terms(task["input"]["role"].asString() + " " + task["input"]["port"].asString() +
      " " + task["output"]["role"].asString() + " " + task["output"]["port"].asString());
  return query;
}

J direction_evidence(const J &row, const Terms &name_hits, const std::string &requested) {
  if (row["signature"].asString().empty())
    return object({{"state", "non_callable_declaration"}});
  auto name = lower(row["name"].asString());
  std::erase(name, '_');
  for (const auto &[marker, direction] : std::map<std::string, std::string>{
          {"to", "to"}, {"from", "from"}, {"encode", "to"}, {"decode", "from"},
          {"serialize", "to"}, {"deserialize", "from"}})
    for (const auto &anchor : name_hits)
      if (name.starts_with(marker + anchor) || name == anchor + marker)
        return object({{"state", requested == "undetermined" ? "request_direction_undetermined" :
                                  requested == direction ? "direction_consistent_name" : "opposes_requested_direction"},
                       {"marker", marker}, {"anchor", anchor}, {"lexical_direction", direction}});
  return object({{"state", "no_direction_marker"}});
}

J task_from(const J &input) {
  if (input["schema"] != "unllm.capability-gap/1")
    return input;
  admitted_gap_task(input);
  return input["typed_task"];
}

J witness(const std::string &member, unsigned line, std::string_view text, const J &pins) {
  return object({{"member",member},{"line",line},{"member_sha256",pins[member]},
                 {"line_sha256",sha(std::string(text))},{"source_line",std::string(text.substr(0, 320))}});
}

J literal_search(const Module &module, const std::string &scope, const J &pins, const Terms &focus) {
  unsigned count = 0;
  std::set<std::string> hit_headers;
  auto shown = array();
  for (const auto &[name, content] : module.headers) {
    std::istringstream source(content);
    unsigned line = 0;
    for (std::string text; std::getline(source, text);) {
      ++line;
      const auto folded = lower(text);
      if (std::none_of(focus.begin(), focus.end(), [&](const auto &key) {
            return folded.find(key) != std::string::npos;
          }))
        continue;
      ++count;
      hit_headers.insert(name);
      if (shown.size() < result_limit)
        shown.append(witness(scope + "/" + name, line, text, pins));
    }
  }
  return object({{"strategy","case-insensitive literal substring of any output anchor"},
      {"lines_matched",count},{"headers_matched",static_cast<unsigned>(hit_headers.size())},{"first_lines",shown}});
}

std::string source_line(const std::string &content, unsigned line) {
  std::string_view text(content);
  check(line > 0, "Invalid declaration location");
  for (unsigned n = 1; n < line; ++n) {
    const auto end = text.find('\n');
    check(end != std::string_view::npos, "Declaration line outside package member");
    text.remove_prefix(end + 1);
  }
  return std::string(text.substr(0, text.find('\n')));
}

J rank(const J &declarations, const Module &module, const std::string &scope,
       const J &pins, const DirectionQuery &query) {
  Database index(":memory:");
  index.script("CREATE VIRTUAL TABLE declarations USING fts5(name,scope,signature,documentation); BEGIN;");
  for (const auto &row : declarations)
    index.insert("INSERT INTO declarations VALUES(?,?,?,?)",
        {words(terms(row["name"].asString())),
         words(terms(row["symbol"].asString() + " " + row["member"].asString())),
         words(terms(row["signature"].asString())),
         words(terms(row.get("documentation","").asString()))});
  index.script("COMMIT");
  auto direct = array(), related = array();
  std::set<std::string> owners, direct_ids;
  unsigned name_matches = 0, consistent = 0, opposite = 0;
  auto evidence = [&](const J &row, const std::string &id) {
    const auto name = row["member"].asString(), member = scope + "/" + name;
    const auto line = row["line"].asUInt();
    auto item = witness(member, line, source_line(module.headers.at(name), line), pins);
    for (const auto *key : {"column","symbol","owner","kind","signature"})
      item[key] = row[key];
    item["inventory_row"] = Json::UInt64(std::stoul(id));
    return item;
  };
  const auto hits = query.anchors.empty() ? std::vector<Strings>() : index.query(
      "SELECT rowid,bm25(declarations,12.0,3.0,2.0,1.0) FROM declarations WHERE declarations MATCH ?"
      " ORDER BY 2 ASC,rowid ASC", {words(query.anchors, " OR ")});
  struct Lead { std::string id, score; Terms names; J direction; unsigned priority; };
  std::vector<Lead> leads;
  for (const auto &hit : hits) {
    const auto &row = declarations[static_cast<Json::ArrayIndex>(std::stoul(hit[0]) - 1)];
    auto names = overlap(query.anchors, terms(row["name"].asString()));
    auto direction = direction_evidence(row, names, query.direction);
    const bool supports = direction["state"] == "direction_consistent_name";
    const bool conflicts = direction["state"] == "opposes_requested_direction";
    const bool exact_callable = !row["signature"].asString().empty() &&
                                query.anchors.contains(lower(row["name"].asString()));
    consistent += supports;
    opposite += conflicts;
    name_matches += !names.empty();
    const unsigned priority = supports ? 4 : conflicts ? 0 : exact_callable ? 3 : names.empty() ? 1 : 2;
    leads.push_back({hit[0], hit[1], std::move(names), std::move(direction), priority});
  }
  std::stable_sort(leads.begin(), leads.end(), [](const Lead &a, const Lead &b) { return a.priority > b.priority; });
  for (const auto &lead : leads) {
    const auto &row = declarations[static_cast<Json::ArrayIndex>(std::stoul(lead.id) - 1)];
    if (!lead.names.empty() && lead.priority != 0) {
      if (owners.size() < 4 && !row["owner"].asString().empty())
        owners.insert(row["owner"].asString());
    }
    direct_ids.insert(lead.id);
    if (direct.size() < result_limit) {
      auto item = evidence(row, lead.id);
      item["name_anchors"] = string_array(Strings(lead.names.begin(), lead.names.end()));
      item["bm25"] = lead.score;
      item["direction_evidence"] = lead.direction;
      direct.append(item);
    }
  }

  std::map<std::size_t, std::string> context_scores;
  if (!owners.empty())
    for (const auto &hit : index.query(
       "SELECT rowid,bm25(declarations,12.0,3.0,2.0,1.0) FROM declarations WHERE declarations MATCH ?",
       {words(query.context, " OR ")}))
      context_scores.emplace(std::stoul(hit[0]), hit[1]);
  std::vector<std::pair<double, Json::ArrayIndex>> neighbors;
  for (Json::ArrayIndex i = 0; i < declarations.size(); ++i) {
    const auto &row = declarations[i];
    if (row["signature"].asString().empty() || !owners.contains(row["owner"].asString()) ||
        direct_ids.contains(std::to_string(i + 1)))
      continue;
    const auto score = context_scores.find(i + 1);
    neighbors.emplace_back(score == context_scores.end() ? 0.0 : std::stod(score->second), i);
  }
  std::sort(neighbors.begin(), neighbors.end());
  constexpr std::size_t related_limit = 32;
  for (const auto &[score, i] : neighbors) {
    if (related.size() == related_limit)
      break;
    auto item = evidence(declarations[i], std::to_string(i + 1));
    item["context_bm25"] = score;
    related.append(item);
  }
  return object({{"state",query.anchors.empty() ? "no_operation_anchor" :
                          leads.empty() ? "no_match_in_scanned_declarations" : "review_leads"},
      {"direct_matches",static_cast<unsigned>(leads.size())},{"exact_name_matches",name_matches},
      {"direction_consistent_callables",consistent},{"opposite_direction_callables",opposite},
      {"review_ambiguity", consistent > 1 ? "multiple_direction_consistent_callables" :
          consistent == 1 ? "single_directional_lead_behavior_unverified" :
          name_matches > 1 ? "multiple_exact_name_leads_direction_unresolved" :
          name_matches == 1 ? "single_exact_name_lead_direction_unresolved" :
          leads.empty() ? "no_lead" : "no_exact_name_lead"},
      {"related_count",static_cast<unsigned>(neighbors.size())},{"ranked",direct},{"same_owner_context",related}});
}
struct Request {
  J policy, tools;
  Path archive, signature, keyring, scanner;
  std::string scope;
};

J read_demand(const Path &path, const std::string &pin) {
  const auto text = bytes(path);
  check(sha(text) == pin, "Discovery policy or typed demand pin mismatch");
  const auto input = parse(text), task = task_from(input);
  check(task["version"] == "unllm.semantic-task/1" &&
            task["input"]["port"].isString() && task["input"]["role"].isString() &&
            task["output"]["port"].isString() && task["output"]["role"].isString(),
        "Unsupported discovery policy or typed task");
  return input;
}

Request read_request(const Path &policy_path, const std::string &policy_pin) {
  const auto policy_text = bytes(policy_path);
  check(sha(policy_text) == policy_pin, "Discovery policy or typed demand pin mismatch");
  const auto policy = parse(policy_text);
  check(policy["schema"] == "unllm.upstream-declaration-source/1" && policy["approval"] == "discovery-only",
        "Unsupported discovery policy or typed task");
  const auto &header = policy["public_header"];
  const auto &package_headers = policy["public_headers"];
  check(int(policy.isMember("public_module")) + int(policy.isMember("public_header")) +
            int(policy.isMember("public_headers")) == 1,
        "Expected one public declaration scan entry");
  auto scope = policy["public_module"].asString();
  if (policy.isMember("public_header")) {
    const Path member = header["member"].asString();
    check(header.isObject() && header.size() == 2 && header["member"].isString() &&
              safe_member(member) && member.string().starts_with("usr/include/") && member.extension() == ".h" &&
              header["sha256"].isString() && std::regex_match(header["sha256"].asString(), std::regex("[0-9a-f]{64}")),
          "Invalid exact public header pin");
    scope = member.parent_path().generic_string();
  } else if (policy.isMember("public_headers")) {
    check(package_headers.isObject() && package_headers.size() == 4 && package_headers["root"] == "usr/include" &&
              package_headers["max_headers"].isUInt() && package_headers["max_headers"].asUInt() > 0 &&
              package_headers["max_headers"].asUInt() <= 256 && package_headers["max_directories"].isUInt() &&
              package_headers["max_directories"].asUInt() > 0 && package_headers["max_directories"].asUInt() <= 8 &&
              package_headers["max_bytes"].isUInt() && package_headers["max_bytes"].asUInt() > 0 &&
              package_headers["max_bytes"].asUInt() <= module_byte_limit,
          "Invalid bounded public header package policy");
    scope = package_headers["root"].asString();
  } else
    check(safe_member(scope) && scope.starts_with("usr/include/"), "Invalid public module directory");
  const auto source = verified_path(policy["package"]), signature = verified_path(policy["signature"]),
             keyring = verified_path(policy["keyring"]);
  const auto scanner = root / ".build/brick-scan";
  const auto tools = object({{"scanner", digest(scanner)}, {"gpgv", digest("/usr/bin/gpgv")},
                             {"prlimit", digest("/usr/bin/prlimit")}});
  return {policy, tools, source, signature, keyring, scanner, scope};
}
struct DeclarationScan {
  Module module;
  J declarations, coverage;
};

DeclarationScan scan_declarations(const Request &request) {
  const auto &policy = request.policy;
  const auto &scope = request.scope;
  const auto signer = policy["signer"].asString();
  check(std::regex_match(signer, std::regex("[0-9A-F]{40}")), "Missing reviewed package signer");
  const auto signed_status = run({"/usr/bin/gpgv", "--homedir", request.keyring.parent_path(), "--keyring", request.keyring,
      "--status-fd", "1", request.signature, request.archive}, {.seconds = 12, .max_output_bytes = 65536});
  check(signed_status.find("[GNUPG:] VALIDSIG " + signer + " ") != std::string::npos,
        "Pinned package signature differs");
  const auto pattern = runs / "v5-public-module-XXXXXX";
  check_corpus(pattern);
  QTemporaryDir scratch(QString::fromStdString(pattern.string()));
  check(scratch.isValid(), "Cannot reserve public-header discovery scratch");
  const Path work = scratch.path().toStdString(), include = work / scope;
  const auto &header = policy["public_header"];
  const auto &package_headers = policy["public_headers"];
  auto module = unpack_module(request.archive, scope, include, header, package_headers);
  auto inventory = package_headers.isNull() ? scanner_inventory(work, include, request.scanner, header)
      : package_inventory(work, include, request.scanner, module, package_headers["max_directories"].asUInt());
  const auto seen = strings(inventory["entered"]);
  const auto &declarations = inventory["declarations"];
  check(!seen.empty() && declarations.isArray() && !declarations.empty(), "Empty compiler declaration inventory");
  std::set<std::string> entered(seen.begin(),seen.end()), producing;
  for (const auto &row : declarations) {
    const auto member = row["member"].asString();
    check(entered.contains(member) && module.headers.contains(member),
          "Declaration does not belong to an entered pinned header");
    producing.insert(member);
  }
  auto pins = object(), unentered = array();
  for (const auto &[name, content] : module.headers) {
    pins[scope + "/" + name] = sha(content);
    if (!entered.contains(name))
      unentered.append(scope + "/" + name);
  }
  check(entered.size() + unentered.size() == module.headers.size(), "Unexpected or duplicated header visitation");
  auto coverage = object({{"scope",scope},{"module_umbrella",scope + "/" + include.filename().string()},
          {"module_bytes",Json::UInt64(module.bytes)},{"flat_header_members",static_cast<unsigned>(module.headers.size())},
          {"entered_headers",static_cast<unsigned>(entered.size())},{"headers_with_declarations",static_cast<unsigned>(producing.size())},
          {"outside_umbrella",unentered},{"flat_non_h_members",module.flat_forwarders},{"nested_members",module.nested_files},
          {"ranked_declaration_inventory",declarations.size()},{"declaration_inventory_sha256",compact_hash(declarations)},
          {"header_sha256",pins}});
  if (!header.isNull()) {
    coverage.removeMember("module_umbrella");
    coverage.removeMember("outside_umbrella");
    coverage["public_header"] = header;
  } else if (!package_headers.isNull()) {
    auto skipped = array();
    for (const auto &name : module.nonregular_headers)
      skipped.append(object({{"member",name},{"reason","non-regular archive header"}}));
    for (const auto &[name, content] : module.headers)
      if (!producing.contains(name))
        skipped.append(object({{"member",scope + "/" + name},
          {"reason",entered.contains(name) ? "entered with no indexable declarations" : "not entered by the C17 scanner"}}));
    coverage = object({{"scope",scope},{"public_headers",package_headers},
        {"archive_header_members",Json::UInt(module.headers.size() + module.nonregular_headers.size())},
        {"eligible_headers",Json::UInt(module.headers.size())},{"entered_headers",Json::UInt(entered.size())},
        {"headers_with_declarations",Json::UInt(producing.size())},{"directories_scanned",inventory["directories"]},
        {"archive_bytes_extracted",Json::UInt64(module.bytes)},{"ranked_declaration_inventory",declarations.size()},
        {"declaration_inventory_sha256",compact_hash(declarations)},{"header_sha256",pins},{"skipped_headers",skipped}});
  }
  return {std::move(module),std::move(inventory["declarations"]),std::move(coverage)};
}
void verify_coverage(const Request &request, const J &coverage) {
  check(coverage["scope"] == request.scope && coverage["header_sha256"].isObject() &&
            coverage["ranked_declaration_inventory"].isUInt() && coverage["ranked_declaration_inventory"].asUInt() > 0,
        "Invalid frozen public declaration coverage");
  const auto &header = request.policy["public_header"];
  if (!header.isNull()) {
    check(coverage["public_header"] == header &&
              coverage["header_sha256"] == object({{header["member"].asString(),header["sha256"]}}) &&
              coverage["entered_headers"].isUInt() && coverage["entered_headers"].asUInt() == 1,
          "Frozen public header discovery differs from the pinned entry");
  } else if (request.policy.isMember("public_headers")) {
    const auto &policy = request.policy["public_headers"];
    const auto &pins = coverage["header_sha256"];
    const auto &directories = coverage["directories_scanned"];
    check(coverage["public_headers"] == policy && pins.isObject() && !pins.empty() &&
              pins.size() <= policy["max_headers"].asUInt() && directories.isArray() && !directories.empty() &&
              directories.size() <= policy["max_directories"].asUInt() &&
              coverage["archive_bytes_extracted"].isUInt64() &&
              coverage["archive_bytes_extracted"].asUInt64() <= policy["max_bytes"].asUInt() &&
              coverage["skipped_headers"].isArray(), "Frozen package header discovery differs from the pinned policy");
  }
}
} // namespace

DiscoveryModule registered_module(const J &registry, const std::string &name) {
  const auto &module = registry["discovery_modules"][name];
  check(module["schema"] == "unllm.declaration-module-registration/1", "Unknown discovery-only module: " + name);
  const auto &ref = module["policy"];
  check(ref.isObject() && ref.size() == 2 && ref["path"].isString() && ref["sha256"].isString(),
        "Invalid registered discovery policy reference");
  const auto path = project_file(runs, ref["path"].asString());
  check(fs::is_regular_file(path) && fs::file_size(path) <= 1024 * 1024, "Invalid registered discovery policy file");
  const auto raw = bytes(path);
  check(sha(raw) == ref["sha256"].asString(), "Gap-batch evidence pin mismatch: " + ref["path"].asString());
  const auto policy = parse(raw);
  check(policy["source_id"] == module["source"] && policy["approval"] == "discovery-only",
        "Gap-batch policy differs from its registered source");
  J source;
  if (policy.isMember("public_header")) {
    const auto approved = approved_source_entry(registry, module["source"]);
    const auto &header = policy["public_header"];
    check(module["declaration_scope"] == "signed-public-header" && approved["method"] == "signed-local-package" &&
              policy["package"]["path"] == approved["archive"] && policy["package"]["sha256"] == approved["sha256"] &&
              policy["signature"]["path"] == approved["archive"].asString() + ".sig" &&
              header["member"].isString() && header["sha256"].isString() &&
              approved["files"]["/" + header["member"].asString()] == header["sha256"],
          "Public header discovery differs from the registered signed package or member pin");
    source = object({{"id",approved["id"]},{"approval","discovery-only"}});
  } else {
    source = discovery_source(registry, module["source"]);
    if (policy.isMember("public_headers")) {
      check(module["declaration_scope"] == "signed-package-headers" && source["method"] == "signed-local-package" &&
                policy["package"]["path"] == source["archive"] &&
                policy["package"]["sha256"] == source["sha256"] &&
                policy["signature"]["path"] == source["archive"].asString() + ".sig",
            "Public header package discovery differs from the registered signed package pin");
    } else
      check(!module.isMember("declaration_scope"), "Declaration policy lacks its registered public headers");
  }
  return {name, module, source, path};
}

J scan_public_callables(const DiscoveryModule &module) {
  const auto &pin = module.registration["policy"]["sha256"];
  const auto request = read_request(module.policy, pin.asString());
  auto scan = scan_declarations(request);
  auto calls = array();
  unsigned index = 0;
  static const std::regex identifier("[A-Za-z][A-Za-z0-9_]*");
  for (const auto &row : scan.declarations) {
    ++index;
    if ((row["kind"] != "Function" && row["kind"] != "CXXMethod") ||
        row["signature"].asString().empty() || !std::regex_match(row["name"].asString(), identifier))
      continue;
    const auto member = request.scope + "/" + row["member"].asString();
    auto call = object({{"member",member},{"member_sha256",scan.coverage["header_sha256"][member]},
        {"inventory_row",index}});
    for (const auto *key : {"line","column","symbol","name","owner","kind","signature"})
      call[key] = row[key];
    calls.append(std::move(call));
  }
  return object({{"module",module.name},{"registration_sha256",compact_hash(module.registration)},
      {"source",request.policy},{"policy_sha256",pin},{"tools",request.tools},{"libarchive",archive_version_string()},
      {"coverage",std::move(scan.coverage)},{"scanned_callables",std::move(calls)}});
}

void verify_public_callable_source(const DiscoveryModule &module, const J &packet) {
  const auto &pin = module.registration["policy"]["sha256"];
  const auto request = read_request(module.policy, pin.asString());
  check(packet["module"] == module.name && packet["registration_sha256"] == compact_hash(module.registration) &&
            packet["source"] == request.policy && packet["policy_sha256"] == pin && packet["tools"] == request.tools &&
            packet["libarchive"] == archive_version_string(), "Frozen exploratory source or declaration tools changed");
  verify_coverage(request, packet["coverage"]);
}

J declaration_sites(const J &source, const J &rows) {
  const auto &coverage = source["coverage"], &pins = coverage["header_sha256"];
  std::set<std::string> wanted;
  for (const auto &row : rows) {
    const auto member = row["member"].asString();
    check(safe_member(member) && member.starts_with(coverage["scope"].asString() + "/") && member.ends_with(".h") &&
              pins[member].isString() && pins[member] == row["member_sha256"] &&
              row["inventory_row"].isUInt() && row["inventory_row"].asUInt() > 0 &&
              row["inventory_row"].asUInt() <= coverage["ranked_declaration_inventory"].asUInt() &&
              row["line"].isUInt() && row["column"].isUInt() && !row["signature"].asString().empty() &&
              (row["kind"] == "Function" || row["kind"] == "CXXMethod"),
          "Invalid exploratory declaration witness");
    wanted.insert(member);
  }
  auto witnessed = rows;
  if (wanted.empty())
    return witnessed;
  const auto headers = packaged_evidence_members(source["source"]["package"]["path"].asString(), wanted);
  for (const auto &[name, content] : headers)
    check(sha(content) == pins[name].asString(), "Exploratory declaration member differs from the signed package");
  for (auto &row : witnessed) {
    const auto spelling = source_line(headers.at(row["member"].asString()), row["line"].asUInt());
    row["source_line"] = spelling;
    row["line_sha256"] = sha(spelling);
  }
  return witnessed;
}

void verify_declaration_ranking(const Path &policy, const std::string &policy_pin,
                                const Path &demand, const std::string &demand_pin, const J &report,
                                const J &measurement, std::string_view measurement_schema) {
  const auto request = read_request(policy, policy_pin);
  const auto input = read_demand(demand, demand_pin);
  check(report["schema"] == "unllm.upstream-declaration-ranking/2" && report["source"] == request.policy &&
            report["policy_sha256"] == policy_pin && report["demand_sha256"] == demand_pin &&
            report["gap_id"] == input["gap_id"] && report["catalog_sha256"] == input["catalog_sha256"] &&
            report["typed_task"] == task_from(input) && report["tools"] == request.tools &&
            report["scanner_sha256"] == request.tools["scanner"] && report["libarchive"] == archive_version_string() &&
            report["sqlite"] == sqlite3_libversion() && report["qualification_authorized"] == false &&
            report["staging_authorized"] == false && report["candidate_executions"].isUInt() &&
            report["candidate_executions"].asUInt() == 0,
        "Frozen upstream declaration evidence differs from the pinned request or scanner");
  verify_coverage(request, report["coverage"]);
  verify_measurement_screen(measurement,request.archive,report,measurement_schema);
  if (report.isMember("upstream_documentation"))
    check(request.policy.isMember("public_headers") &&
              dump(report["upstream_documentation"]) == dump(packaged_callable_documentation(
                request.archive, request.policy["package"]["sha256"], report["ranking"]["ranked"])),
          "Frozen packaged documentation differs from callable-bound archive evidence");
}

J rank_upstream_declarations(const Path &policy_path, const std::string &policy_pin,
                             const Path &demand_path, const std::string &demand_pin,
                             const J &measurement, std::string_view measurement_schema) {
  const auto request = read_request(policy_path, policy_pin);
  const auto input = read_demand(demand_path, demand_pin), task = task_from(input);
  const auto &policy = request.policy;
  const auto &scope = request.scope;
  const auto query = request_direction(task);
  const auto baseline = literal_anchors(task["output"]);
  const auto scan = scan_declarations(request);
  auto report = object({{"schema","unllm.upstream-declaration-ranking/2"},
      {"result_scope",!policy.isMember("public_header") ? "Static, access-public declarations in the host configuration reachable from the packaged module umbrella."
                                      : "Static public declarations from the exact packaged header in the host C17 configuration."},
      {"policy_sha256",policy_pin},{"demand_sha256",demand_pin},{"gap_id",input["gap_id"]},
      {"catalog_sha256",input["catalog_sha256"]},{"typed_task",task},
      {"source",policy},{"scanner_sha256",request.tools["scanner"]},{"tools",request.tools},{"libarchive",archive_version_string()},
      {"sqlite",sqlite3_libversion()},{"output_anchors",string_array(Strings(baseline.begin(),baseline.end()))},
      {"direction_query",object({{"requested",query.direction},
          {"operation_anchors",string_array(Strings(query.anchors.begin(),query.anchors.end()))},
          {"input_only",string_array(Strings(query.input_only.begin(),query.input_only.end()))},
          {"output_only",string_array(Strings(query.output_only.begin(),query.output_only.end()))}})},
      {"context_terms",string_array(Strings(query.context.begin(),query.context.end()))},
      {"coverage",scan.coverage},
      {"literal",literal_search(scan.module,scope,scan.coverage["header_sha256"],baseline)},{"ranking",rank(scan.declarations,scan.module,scope,scan.coverage["header_sha256"],query)},
      {"candidate_executions",0},{"qualification_authorized",false},{"staging_authorized",false},{"qualified",0}});
  if (policy.isMember("public_headers")) {
    report["result_scope"] = "Static packaged C public declarations in the host C17 configuration, one include unit per directory.";
    if (!report["ranking"]["ranked"].empty())
      report["upstream_documentation"] = packaged_callable_documentation(request.archive,
          policy["package"]["sha256"], report["ranking"]["ranked"]);
  }
  if (!measurement.isNull()) {
    check(measurement["typed_task_sha256"] == compact_hash(task), "Measured API request differs from the scanned task");
    report["measurement_screen"] = screen_measurements(measurement,scan.declarations,scan.module.headers,scope,
        scan.coverage["header_sha256"],report["ranking"]["direct_matches"].asUInt(),measurement_schema);
  }
  return report;
}
} // namespace v5
