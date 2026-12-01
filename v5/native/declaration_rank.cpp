#include "database.hpp"
#include "pilot.hpp"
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

Module unpack_module(const Path &archive_file, const std::string &scope, const Path &dest) {
  std::unique_ptr<archive, decltype(&archive_read_free)> reader(archive_read_new(), archive_read_free);
  check(bool(reader) && archive_read_support_filter_zstd(reader.get()) == ARCHIVE_OK &&
            archive_read_support_format_tar(reader.get()) == ARCHIVE_OK &&
            archive_read_open_filename(reader.get(), archive_file.c_str(), 65536) == ARCHIVE_OK,
        "Cannot open pinned package as zstd tar");
  const auto prefix = scope + "/";
  std::set<std::string> included;
  Module module;
  archive_entry *entry = nullptr;
  int status;
  while ((status = archive_read_next_header(reader.get(), &entry)) == ARCHIVE_OK) {
    const std::string name = archive_entry_pathname(entry);
    if (!name.starts_with(prefix) || archive_entry_filetype(entry) == AE_IFDIR)
      continue;
    const auto relative = name.substr(prefix.size());
    check(safe_member(relative) && archive_entry_filetype(entry) == AE_IFREG &&
              !archive_entry_hardlink(entry) && included.insert(relative).second && included.size() <= 2048,
          "Unsafe or oversized public module member inventory: " + name);
    const auto size = archive_entry_size(entry);
    check(size >= 0 && size <= 1024 * 1024 && module.bytes + size <= module_byte_limit,
          "Public module exceeds the discovery byte bound");
    std::string content(static_cast<std::size_t>(size), '\0');
    std::size_t offset = 0;
    while (offset < content.size()) {
      auto count = archive_read_data(reader.get(), content.data() + offset, content.size() - offset);
      check(count > 0, "Incomplete public module member: " + name);
      offset += count;
    }
    save(dest / relative, content);
    module.bytes += content.size();
    const Path member(relative);
    if (member.has_parent_path())
      ++module.nested_files;
    else if (member.extension() == ".h")
      module.headers.emplace(relative, std::move(content));
    else
      ++module.flat_forwarders;
  }
  check(status == ARCHIVE_EOF && !module.headers.empty(), "Incomplete or empty public module archive scan");
  return module;
}

J scanner_inventory(const Path &work, const Path &module, const Path &scanner) {
  const auto umbrella = module.filename().string();
  check(fs::is_regular_file(module / umbrella), "Package module has no conventional umbrella header: " + umbrella);
  const auto source = module / ".public-inventory.cpp";
  check(!fs::exists(source), "Generated inventory input conflicts with package member");
  save(source, "#include <" + umbrella + "/" + umbrella + ">\n");
  write(work / "compile_commands.json", array({object({
    {"directory", work.string()}, {"file", source.string()},
    {"arguments", array({"/usr/bin/clang++", "-std=c++20", "-fPIC",
       "-I", module.parent_path().string(), "-I", module.string(), "-fsyntax-only", source.string()})}})}));
  const auto result = execute({"/usr/bin/prlimit", "--as=2147483648", "--cpu=35", "--core=0", "--",
                              scanner, "--public-declarations", work, source, module},
      {.environment = {{"LC_ALL","C"},{"CPATH",""},{"CPLUS_INCLUDE_PATH",""}},
       .wall_ms = 45000, .max_output_bytes = 24 * 1024 * 1024, .own_process_group = true});
  check(!result.status && !result.timed_out && !result.output_exhausted,
        "Public declaration scan failed: " + result.err);
  return parse(result.out);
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

Terms anchors(const J &output) {
  const auto port = terms(output["port"].asString()), role = terms(output["role"].asString());
  auto focus = overlap(port, role);
  if (focus.empty())
    focus = role.empty() ? port : role;
  for (const auto *common : {"text","bytes","string","strings","value","values","output","result","singleton","sequence"})
    focus.erase(common);
  check(!focus.empty() && focus.size() <= 32, "Typed demand has no bounded output anchor");
  return focus;
}

J task_from(const J &input) {
  if (input["schema"] != "unllm.capability-gap/1")
    return input;
  check(input["mining_authorized"] == false && input["gap_id"] ==
            compact_hash(object({{"goal_id", input["goal_id"]}, {"obligation_ids", input["obligation_ids"]},
                                 {"typed_task", input["typed_task"]}})),
        "Gap identity or discovery authority differs");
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
       const J &pins, const Terms &focus, const Terms &context) {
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
  unsigned candidates = 0, top_name_matches = 0;
  auto evidence = [&](const J &row, const std::string &id) {
    const auto name = row["member"].asString(), member = scope + "/" + name;
    const auto line = row["line"].asUInt();
    auto item = witness(member, line, source_line(module.headers.at(name), line), pins);
    for (const auto *key : {"column","symbol","owner","kind","signature"})
      item[key] = row[key];
    item["inventory_row"] = Json::UInt64(std::stoul(id));
    return item;
  };
  // A name match takes priority over weaker signature, scope and comment matches.
  const auto hits = index.query(
      "SELECT rowid,bm25(declarations,12.0,3.0,2.0,1.0),"
      " highlight(declarations,0,'[',']')!=name FROM declarations WHERE declarations MATCH ?"
      " ORDER BY 3 DESC,2 ASC,rowid ASC", {words(focus, " OR ")});
  for (const auto &hit : hits) {
    const auto &row = declarations[static_cast<Json::ArrayIndex>(std::stoul(hit[0]) - 1)];
    const auto name_hits = overlap(focus, terms(row["name"].asString()));
    if (!name_hits.empty()) {
      ++top_name_matches;
      if (owners.size() < 4 && !row["owner"].asString().empty())
        owners.insert(row["owner"].asString());
    }
    ++candidates;
    direct_ids.insert(hit[0]);
    if (direct.size() < result_limit) {
      auto item = evidence(row, hit[0]);
      item["name_anchors"] = string_array(Strings(name_hits.begin(),name_hits.end()));
      item["bm25"] = hit[1];
      direct.append(item);
    }
  }

  std::map<std::size_t, std::string> context_scores;
  for (const auto &hit : index.query(
       "SELECT rowid,bm25(declarations,12.0,3.0,2.0,1.0) FROM declarations WHERE declarations MATCH ?",
       {words(context, " OR ")}))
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
  return object({{"state",candidates == 0 ? "no_match_in_scanned_declarations" : "review_leads"},
      {"direct_matches",candidates},{"exact_name_matches",top_name_matches},
      {"review_ambiguity", top_name_matches > 1 ? "multiple_exact_name_leads" :
          top_name_matches == 1 ? "single_exact_name_lead_behavior_unverified" :
          candidates > 0 ? "no_exact_name_lead" : "no_lead"},
      {"related_count",static_cast<unsigned>(neighbors.size())},{"ranked",direct},{"same_owner_context",related}});
}
} // namespace

J rank_upstream_declarations(const Path &policy_path, const std::string &policy_pin,
                             const Path &demand_path, const std::string &demand_pin) {
  const auto policy_text = bytes(policy_path), demand_text = bytes(demand_path);
  check(sha(policy_text) == policy_pin && sha(demand_text) == demand_pin, "Discovery policy or typed demand pin mismatch");
  const auto policy = parse(policy_text), input = parse(demand_text);
  const auto task = task_from(input);
  check(policy["schema"] == "unllm.upstream-declaration-source/1" &&
            policy["approval"] == "discovery-only" &&
            task["version"] == "unllm.semantic-task/1" &&
            task["input"]["port"].isString() && task["input"]["role"].isString() &&
            task["output"]["port"].isString() && task["output"]["role"].isString(),
        "Unsupported discovery policy or typed task");
  const auto scope = policy["public_module"].asString();
  check(safe_member(scope) && scope.starts_with("usr/include/"), "Invalid public module directory");
  const auto focus = anchors(task["output"]);
  const auto context = terms(task["input"]["role"].asString() + " " + task["input"]["port"].asString() +
      " " + task["output"]["role"].asString() + " " + task["output"]["port"].asString());

  const auto source = verified_path(policy["package"]), signature = verified_path(policy["signature"]),
             keyring = verified_path(policy["keyring"]);
  const auto signer = policy["signer"].asString();
  check(std::regex_match(signer, std::regex("[0-9A-F]{40}")), "Missing reviewed package signer");
  const auto signed_status = run({"/usr/bin/gpgv", "--homedir", keyring.parent_path(), "--keyring", keyring,
      "--status-fd", "1", signature, source}, {.seconds = 12, .max_output_bytes = 65536});
  check(signed_status.find("[GNUPG:] VALIDSIG " + signer + " ") != std::string::npos,
        "Pinned package signature differs");
  const auto scanner = root / ".build/brick-scan";
  const auto scanner_pin = digest(scanner);
  const auto pattern = runs / "v5-public-module-XXXXXX";
  check_corpus(pattern);
  QTemporaryDir scratch(QString::fromStdString(pattern.string()));
  check(scratch.isValid(), "Cannot reserve public-header discovery scratch");
  const Path work = scratch.path().toStdString(), include = work / scope;
  const auto module = unpack_module(source, scope, include);
  const auto inventory = scanner_inventory(work, include, scanner);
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
  return object({{"schema","unllm.upstream-declaration-ranking/1"},
      {"result_scope","Static, access-public declarations in the host configuration reachable from the packaged module umbrella."},
      {"policy_sha256",policy_pin},{"demand_sha256",demand_pin},{"gap_id",input["gap_id"]},{"typed_task",task},
      {"source",policy},{"scanner_sha256",scanner_pin},{"libarchive",archive_version_string()},
      {"sqlite",sqlite3_libversion()},{"output_anchors",string_array(Strings(focus.begin(),focus.end()))},
      {"context_terms",string_array(Strings(context.begin(),context.end()))},
      {"coverage",object({{"scope",scope},{"module_umbrella",scope + "/" + include.filename().string()},
          {"module_bytes",Json::UInt64(module.bytes)},{"flat_header_members",static_cast<unsigned>(module.headers.size())},
          {"entered_headers",static_cast<unsigned>(entered.size())},{"headers_with_declarations",static_cast<unsigned>(producing.size())},
          {"outside_umbrella",unentered},{"flat_non_h_members",module.flat_forwarders},{"nested_members",module.nested_files},
          {"ranked_declaration_inventory",declarations.size()},{"declaration_inventory_sha256",compact_hash(declarations)},
          {"header_sha256",pins}})},
      {"literal",literal_search(module,scope,pins,focus)},{"ranking",rank(declarations,module,scope,pins,focus,context)},
      {"candidate_executions",0},{"qualification_authorized",false},{"staging_authorized",false},{"qualified",0}});
}
} // namespace v5
