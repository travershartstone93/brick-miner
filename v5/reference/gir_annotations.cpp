#include "gir_annotations.hpp"
#include <algorithm>
#include <archive.h>
#include <archive_entry.h>
#include <memory>
#include <regex>
#include <sstream>

namespace gir_annotation {
namespace {
constexpr std::size_t mib = 1024 * 1024;

std::string pinned_bytes(const Path &file, const std::string &digest, std::size_t bound) {
  check(fs::is_regular_file(file) && !fs::is_symlink(file) && fs::file_size(file) <= bound,
        "Missing or oversized input: " + file.string());
  const auto text = bytes(file);
  check(!digest.empty() && sha(text) == digest,"Input digest differs: " + file.string());
  return text;
}
J read_pin(const J &pin) {
  return parse(pinned_bytes(pin["path"].asString(),pin["sha256"].asString(),16*mib));
}
J reference(const Path &path, const std::string &pin) {
  return object({{"path",path.string()},{"sha256",pin}});
}
RunOptions bounded(int milliseconds, std::size_t output) {
  RunOptions options;
  options.wall_ms = milliseconds;
  options.max_output_bytes = output;
  options.own_process_group = true;
  return options;
}

bool gir_member(const std::string &member) {
  static const std::regex path(R"(^usr/share/gir-1\.0/[A-Za-z0-9_.+-]+\.gir$)");
  return std::regex_match(member,path);
}

Strings find_members(const J &source) {
  const auto &archive = source["archive"];
  (void)pinned_bytes(archive["path"].asString(),archive["sha256"].asString(),64*mib);
  std::istringstream listing(run({"/usr/bin/bsdtar","-tf",archive["path"].asString()},bounded(15000,4*mib)));
  Strings docs;
  std::string member;
  while (std::getline(listing,member))
    if (gir_member(member)) docs.push_back(member);
  std::sort(docs.begin(),docs.end());
  check(docs.size() <= 32 && std::adjacent_find(docs.begin(),docs.end()) == docs.end(),
        "Duplicate or too many signed GIR members");
  return docs;
}

using Members = std::map<std::string,std::string>;
Members extract(const J &source, const J &keyring, const Strings &documents, const J &signed_headers) {
  const Path path = source["archive"]["path"].asString(), sig = source["signature"]["path"].asString(),
             ring = keyring["path"].asString();
  (void)pinned_bytes(sig,source["signature"]["sha256"].asString(),1*mib);
  (void)pinned_bytes(ring,keyring["sha256"].asString(),4*mib);
  const auto signature = run({"/usr/bin/gpgv","--homedir",ring.parent_path(),"--keyring",ring,
        "--status-fd","1",sig,path},bounded(12000,65536));
  check(signature.find("[GNUPG:] VALIDSIG " + source["signer"].asString() + " ") != std::string::npos,
        "GIR package signer differs");
  std::set<std::string> wanted(documents.begin(),documents.end());
  for (const auto &member : signed_headers.getMemberNames())
    if (!signed_headers[member].asString().empty()) wanted.insert(member);
  wanted.insert(".PKGINFO");
  std::unique_ptr<archive,decltype(&archive_read_free)> reader(archive_read_new(),archive_read_free);
  check(reader && archive_read_support_filter_zstd(reader.get()) == ARCHIVE_OK &&
        archive_read_support_format_tar(reader.get()) == ARCHIVE_OK &&
        archive_read_open_filename(reader.get(),path.c_str(),65536) == ARCHIVE_OK,"Cannot read signed GIR package");
  Members result;
  archive_entry *entry = nullptr;
  int status;
  std::size_t total = 0;
  while ((status = archive_read_next_header(reader.get(),&entry)) == ARCHIVE_OK) {
    const std::string member = archive_entry_pathname(entry);
    if (!wanted.contains(member)) continue;
    const auto size = archive_entry_size(entry);
    check(size >= 0 && size <= 16*static_cast<std::int64_t>(mib) && total+size <= 64*mib &&
          archive_entry_filetype(entry) == AE_IFREG && !archive_entry_hardlink(entry),
          "Inadmissible signed GIR archive member: " + member);
    std::string text(size,'\0');
    std::size_t offset = 0;
    while (offset < text.size()) {
      const auto got = archive_read_data(reader.get(),text.data()+offset,text.size()-offset);
      check(got > 0,"Truncated signed GIR archive member");
      offset += got;
    }
    total += text.size();
    if (signed_headers.isMember(member))
      check(sha(text) == signed_headers[member].asString(),"Signed header digest crossed discovery: " + member);
    check(result.emplace(member,std::move(text)).second,"Duplicate signed archive member: " + member);
  }
  check(status == ARCHIVE_EOF && result.size() == wanted.size(),"Signed GIR member set changed");
  check(sha(bytes(path)) == source["archive"]["sha256"].asString(),"Signed archive changed during GIR extraction");
  const auto info = "\n"+result.at(".PKGINFO")+"\n";
  check(info.find("\npkgname = " + source["package"].asString() + "\n") != info.npos &&
        info.find("\npkgver = " + source["version"].asString() + "\n") != info.npos,
        "GIR package metadata differs");
  return result;
}

template<class F> void json_lines(const std::string &text, F read) {
  std::istringstream stream(text);
  std::string line;
  while (std::getline(stream,line))
    read(parse(line));
}

std::vector<std::size_t> line_breaks(const std::string &text) {
  std::vector<std::size_t> breaks;
  for (std::size_t i = 0; i < text.size(); ++i)
    if (text[i] == '\n') breaks.push_back(i);
  return breaks;
}

struct GirView {
  J document, annotation;
};
struct ParsedSource {
  J documents = array();
  std::map<std::string,std::vector<GirView>> by_symbol;
};

ParsedSource parse_documents(const Strings &members, const Members &content) {
  ParsedSource parsed;
  for (const auto &member : members) {
    const auto &bytes = content.at(member);
    const gir::Document doc(bytes);
    const auto ns = doc.xml.document_element().child("namespace");
    check(ns && ns.attribute("name") && member.ends_with("/" + std::string(attr(ns,"name")) +
          "-" + std::string(attr(ns,"version")) + ".gir"),"GIR namespace and signed member name differ");
    const auto evidence = object({{"member",member},{"sha256",sha(bytes)},{"namespace",std::string(attr(ns,"name"))},
        {"version",std::string(attr(ns,"version"))},{"c_symbol_prefixes",std::string(attr(ns,"c:symbol-prefixes"))}});
    auto summary = evidence;
    const auto lines = line_breaks(bytes);
    const auto nodes = doc.callables();
    summary["callable_entries"] = Json::UInt64(nodes.size());
    for (const auto node : nodes) {
      const auto symbol = attr(node,"c:identifier");
      check(identifier(symbol),"Invalid C identifier in signed GIR member: " + member);
      parsed.by_symbol[std::string(symbol)].push_back({evidence,facts(node,member,lines)});
    }
    parsed.documents.append(std::move(summary));
  }
  return parsed;
}

bool header_witness(const J &lead, const Members &content, const std::string &symbol) {
  const auto &bytes = content.at(lead["member"].asString());
  std::size_t offset = 0;
  for (unsigned line = 1; line < lead["line"].asUInt(); ++line) {
    const auto end = bytes.find('\n',offset);
    if (end == bytes.npos) return false;
    offset = end + 1;
  }
  const auto line = bytes.substr(offset,bytes.find('\n',offset)-offset);
  return std::regex_search(line,std::regex("\\b" + symbol + "\\b"));
}

J semantics(J annotation) {
  for (const auto *key : {"location","source_position","name","node_kind","aliases"})
    annotation.removeMember(key);
  auto deprovenance = [](auto &self, J &node) -> void {
    if (node.isObject()) node.removeMember("location");
    if (node.isObject() || node.isArray()) for (auto &value : node) self(self,value);
  };
  deprovenance(deprovenance,annotation);
  return annotation;
}

bool owners_present(const J &facts) {
  if (facts["return"]["ownership"]["status"] != "explicit") return false;
  for (const auto &argument : facts["parameters"])
    if (argument["ownership"]["status"] != "explicit") return false;
  return true;
}

void increment(J &counts, const std::string &name) {
  counts[name] = counts.get(name,0).asUInt64() + 1;
}

J join_candidate(const J &lead, const std::string &symbol, const std::vector<GirView> *views,
                 const Members &materials, bool unique_archive_basename, const std::string &id, J &witnesses) {
  auto result = object({{"candidate_id",id},{"site_id",lead["site_id"]},{"symbol",symbol},
      {"package",lead["package"]},{"source_archive_sha256",lead["archive_sha256"]},
      {"header",object({{"member",lead["member"]},{"sha256",lead["header_sha256"]},
          {"line",lead["line"]},{"column",lead["column"]},{"signature",lead["signature"]}})},
      {"discovery_disposition",lead["disposition"]},{"views",array()}});
  if (!views) {
    result["disposition"] = "no_c_identifier_in_signed_gir";
    return result;
  }
  const bool verified_header = header_witness(lead,materials,symbol);
  result["literal_header_symbol_verified"] = verified_header;
  std::vector<unsigned> matches;
  for (const auto &view : *views) {
    const auto abi = verified_header ? match_abi(lead,view.annotation,unique_archive_basename) :
        object({{"status","unresolved"},{"reason","header_symbol_not_literal_at_site"}});
    if (abi["status"] == "exact_c_prototype") matches.push_back(result["views"].size());
    result["views"].append(object({{"document",view.document},{"annotation",view.annotation},{"abi",abi}}));
  }
  if (matches.empty()) {
    result["disposition"] = "gir_found_abi_unresolved";
    return result;
  }
  const auto &selected = (*views)[matches.front()].annotation;
  auto expected = semantics(selected);
  if (std::any_of(matches.begin(),matches.end(),[&](auto index) {
        return semantics((*views)[index].annotation) != expected;
      })) {
    result["disposition"] = "non_equivalent_abi_matching_gir_views";
    return result;
  }
  result["compatible_views"] = array();
  for (auto index : matches) result["compatible_views"].append(index);
  if (matches.size() != views->size())
    result["alternate_gir_views"] = "excluded_or_abi_unresolved";
  if (!owners_present(selected)) {
    result["disposition"] = "gir_abi_confirmed_ownership_incomplete";
    return result;
  }
  result["annotation_view"] = matches.front();
  result["disposition"] = "usable_annotation";
  auto cases = extract_witnesses(selected,symbol);
  for (auto &witness : cases) {
    witness["candidate_id"] = id;
    witness["document_sha256"] = (*views)[matches.front()].document["sha256"];
    witnesses.append(std::move(witness));
  }
  result["source_grounded_example_count"] = cases.size();
  return result;
}
} // namespace

J build(const Path &handoff, const std::string &handoff_pin, const Path &batch, const std::string &batch_pin,
        const std::string &source_filter) {
  const auto return_ref = reference(handoff,handoff_pin), batch_ref = reference(batch,batch_pin);
  const auto receipt = read_pin(return_ref), proposal = read_pin(batch_ref);
  const auto inventory = read_pin(receipt["inventory"]);
  const auto &inputs = inventory["inputs"];
  check(inventory["schema"] == "unllm.bulk-declaration-inventory/1" && inventory["state"] == "complete" &&
        inventory["stage_counts"] == receipt["stage_counts"] && inputs["batch"] == batch_ref &&
        inputs["keyring"] == proposal["source_keyring"],"Batch and sealed GIR discovery handoff differ");
  const auto registry = load(root/"v5/family-launch-authorities.json");
  const auto authority = registry["approvals"][batch_pin];
  check(authority["kind"] == "scored-corpus-batch" && authority["decision_sha256"] == inputs["decision"]["sha256"],
      "No matching registered batch authority");
  const auto decision = read_pin(inputs["decision"]);
  check(decision["kind"] == authority["kind"] && decision["decision"] == "approved" && decision["proposal"] == batch_ref,
      "Signed GIR discovery crossed the batch decision");
  const auto base = Path(receipt["inventory"]["path"].asString()).parent_path();
  const auto headers = pinned_bytes(base/"headers.jsonl",inventory["outputs"]["headers.jsonl"].asString(),32*mib);
  const auto declarations = pinned_bytes(base/"declarations.jsonl",inventory["outputs"]["declarations.jsonl"].asString(),64*mib);
  auto sources = object(), document_sources = object(), count = object(), per_source = object();
  for (const auto &source : proposal["sources"]) {
    const auto name = source["package"].asString();
    if (!source_filter.empty() && name != source_filter) continue;
    const bool admitted = std::any_of(inventory["sources"].begin(),inventory["sources"].end(),
        [&](const auto &seen){ return seen["source"] == source; });
    check(admitted,"GIR source not admitted in discovery: " + name);
    const auto docs = find_members(source);
    sources[name] = object({{"source",source},{"signed_gir_members",string_array(docs)}});
    if (!docs.empty()) document_sources[name] = string_array(docs);
  }
  check(!document_sources.empty(),"No signed GIR documents for the requested batch scope");
  auto pins = object(), candidates = object(), witnesses = array();
  json_lines(headers,[&](const J &row) {
    const auto package = row["package"].asString();
    if (document_sources.isMember(package))
      pins[package][row["member"].asString()] = row["sha256"];
  });
  std::map<std::string,std::vector<J>> leads;
  json_lines(declarations,[&](const J &row) {
    const auto package = row["package"].asString();
    if (!document_sources.isMember(package)) return;
    increment(per_source[package]["discovery_sites"],row["disposition"].asString());
    if (row["disposition"] != "pending_eligibility") return;
    check(row["archive_sha256"] == sources[package]["source"]["archive"]["sha256"] &&
          row["header_sha256"] == pins[package][row["member"].asString()],
          "Sealed candidate crosses its signed archive or header: " + row["symbol"].asString());
    leads[package].push_back(row);
  });
  for (const auto &package : document_sources.getMemberNames()) {
    const auto &source = sources[package]["source"];
    check(pins[package].size() == source["public_header_count"].asUInt(),"Incomplete discovery header inventory");
    const auto docs = strings(document_sources[package]);
    const auto materials = extract(source,inputs["keyring"],docs,pins[package]);
    const auto parsed = parse_documents(docs,materials);
    std::map<Path,unsigned> header_basenames;
    for (const auto &member : pins[package].getMemberNames())
      ++header_basenames[Path(member).filename()];
    sources[package]["documents"] = parsed.documents;
    auto &package_counts = per_source[package];
    package_counts["gir_documents"] = parsed.documents.size();
    package_counts["unique_gir_identifiers"] = Json::UInt64(parsed.by_symbol.size());
    package_counts["pending_discovery_candidates"] = Json::UInt64(leads[package].size());
    std::set<std::string> matched;
    for (const auto &lead : leads[package]) {
      const auto symbol = lead["symbol"].asString(), id = lead["candidate_id"].asString();
      check(identifier(symbol) && !id.empty() && !candidates.isMember(id) && lead["language_linkage"] == "C",
            "Unsupported sealed C lead identity");
      const auto views = parsed.by_symbol.find(symbol);
      const bool found = views != parsed.by_symbol.end();
      if (found) {
        matched.insert(symbol);
        increment(package_counts,"raw_c_identifier_joins");
        increment(count,"raw_c_identifier_joins");
      }
      const bool unique_basename = header_basenames.at(Path(lead["member"].asString()).filename()) == 1;
      auto row = join_candidate(lead,symbol,found ? &views->second : nullptr,materials,unique_basename,id,witnesses);
      const auto disposition = row["disposition"].asString();
      increment(package_counts["dispositions"],disposition);
      increment(count["candidate_dispositions"],disposition);
      candidates[id] = std::move(row);
    }
    package_counts["gir_identifiers_without_pending_candidate"] = Json::UInt64(parsed.by_symbol.size()-matched.size());
    auto unmatched = array();
    for (const auto &[symbol,views] : parsed.by_symbol)
      if (!matched.contains(symbol)) unmatched.append(symbol);
    sources[package]["gir_identifiers_without_pending_candidate"] = std::move(unmatched);
  }
  count["candidate_ids"] = candidates.size();
  count["source_grounded_examples"] = witnesses.size();
  count["candidate_executions"] = 0;
  count["qualified"] = 0;
  return object({{"schema",schema},{"state","development_annotation_inventory"},
      {"inputs",object({{"handoff",return_ref},{"batch",batch_ref},{"inventory",receipt["inventory"]},
          {"keyring",inputs["keyring"]},{"headers_sha256",inventory["outputs"]["headers.jsonl"]},
          {"declarations_sha256",inventory["outputs"]["declarations.jsonl"]}})},
      {"policy",object({{"metadata_default_reference",parser_policy},{"abi","lexically equivalent non-variadic C signature; runtime unmeasured"},
          {"usable","signature and header site verified with explicit ownership and no conflicting equivalent-ABI views"},
          {"behavior","explicit literal examples only; data extraction, no execution or semantic scoring"}})},
      {"sources",sources},{"counts",count},{"per_source",per_source},{"candidates",candidates},
      {"documented_witnesses",witnesses}});
}
}
