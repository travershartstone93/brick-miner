#include "upstream_documentation.hpp"
#include "pilot.hpp"
#include <archive.h>
#include <archive_entry.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <memory>
#include <regex>
#include <sstream>

namespace v5 {
using namespace miner;
namespace {
constexpr auto man_dir = "usr/share/man/man3/";
constexpr std::size_t max_member_bytes = 1024 * 1024;
constexpr std::size_t max_page_bytes = 128 * 1024;
using Reader = std::unique_ptr<archive, decltype(&archive_read_free)>;

Reader package_reader(const Path &path) {
  Reader reader(archive_read_new(), archive_read_free);
  check(reader && archive_read_support_filter_zstd(reader.get()) == ARCHIVE_OK &&
            archive_read_support_format_tar(reader.get()) == ARCHIVE_OK &&
            archive_read_open_filename(reader.get(), path.c_str(), 65536) == ARCHIVE_OK,
        "Cannot read pinned package documentation archive");
  return reader;
}

std::string payload(archive *reader, std::size_t limit) {
  std::array<char, 8192> buffer{};
  std::string bytes;
  for (auto n = archive_read_data(reader, buffer.data(), buffer.size()); n != 0;
       n = archive_read_data(reader, buffer.data(), buffer.size())) {
    check(n > 0 && bytes.size() + n <= limit, "Package documentation member exceeds its read bound");
    bytes.append(buffer.data(), n);
  }
  return bytes;
}

bool safe_manual(const std::string &path) {
  static const std::regex name("[A-Za-z0-9_+.-]+\\.3[a-z0-9]*(\\.gz)?");
  return path.starts_with(man_dir) && std::regex_match(path.substr(std::string_view(man_dir).size()), name);
}

struct Member {
  bool regular;
  std::string link, target;
};
struct ManualIndex {
  std::map<std::string, Member> members;
  std::map<std::string, Strings> names;
};

ManualIndex manual_index(const Path &archive_path) {
  auto reader = package_reader(archive_path);
  ManualIndex result;
  archive_entry *entry = nullptr;
  int status;
  while ((status = archive_read_next_header(reader.get(), &entry)) == ARCHIVE_OK) {
    const std::string member = archive_entry_pathname(entry);
    if (!safe_manual(member))
      continue;
    const auto *target = archive_entry_symlink(entry);
    std::string alias;
    if (target)
      alias = (Path(member).parent_path() / target).lexically_normal().generic_string();
    const bool regular = archive_entry_filetype(entry) == AE_IFREG && !archive_entry_hardlink(entry);
    check(result.members.emplace(member, Member{regular, target ? target : "", alias}).second &&
              result.members.size() <= 8192,
          "Duplicate or oversized packaged manual index");
    const auto basename = Path(member).filename().string();
    result.names[basename.substr(0, basename.find(".3"))].push_back(member);
  }
  check(status == ARCHIVE_EOF, "Incomplete packaged manual index");
  return result;
}

std::string resolve_manual(const ManualIndex &index, const std::string &symbol, J &record) {
  const auto match = index.names.find(symbol);
  if (match == index.names.end()) {
    record["state"] = "no_named_manual";
    return {};
  }
  if (match->second.size() != 1) {
    record["state"] = "ambiguous_manual";
    return {};
  }
  auto member = match->second.front();
  std::set<std::string> visited;
  for (unsigned depth = 0; depth < 8; ++depth) {
    const auto item = index.members.find(member);
    if (!safe_manual(member) || item == index.members.end() || !visited.insert(member).second)
      break;
    if (item->second.regular)
      return member;
    if (item->second.target.empty())
      break;
    record["aliases"].append(object({{"member",member},{"link_target",item->second.link},{"target",item->second.target}}));
    member = item->second.target;
  }
  record["state"] = "unsafe_or_unresolved_alias";
  return {};
}

std::map<std::string, std::string> load_members(const Path &archive_path, const std::set<std::string> &wanted) {
  auto reader = package_reader(archive_path);
  std::map<std::string, std::string> members;
  std::size_t total = 0;
  archive_entry *entry = nullptr;
  int status;
  while ((status = archive_read_next_header(reader.get(), &entry)) == ARCHIVE_OK) {
    const std::string name = archive_entry_pathname(entry);
    if (!wanted.contains(name))
      continue;
    check(archive_entry_filetype(entry) == AE_IFREG && !archive_entry_hardlink(entry),
          "Crossed documentation member type");
    auto bytes = payload(reader.get(), max_member_bytes);
    total += bytes.size();
    check(total <= 8 * max_member_bytes && members.emplace(name, std::move(bytes)).second,
          "Duplicate or oversized documentation evidence");
  }
  check(status == ARCHIVE_EOF && members.size() == wanted.size(), "Incomplete packaged documentation evidence");
  return members;
}

std::string decode_page(const std::string &name, const std::string &bytes) {
  if (!name.ends_with(".gz")) {
    check(bytes.size() <= max_page_bytes, "Manual page exceeds decoded bound");
    return bytes;
  }
  Reader reader(archive_read_new(), archive_read_free);
  archive_entry *entry = nullptr;
  check(reader && archive_read_support_filter_gzip(reader.get()) == ARCHIVE_OK &&
            archive_read_support_format_raw(reader.get()) == ARCHIVE_OK &&
            archive_read_open_memory(reader.get(), bytes.data(), bytes.size()) == ARCHIVE_OK &&
            archive_read_next_header(reader.get(), &entry) == ARCHIVE_OK &&
            archive_filter_code(reader.get(), 0) == ARCHIVE_FILTER_GZIP,
        "Cannot decode pinned gzip manual");
  return payload(reader.get(), max_page_bytes);
}

struct Paragraph { std::string section, text; unsigned first = 0, last = 0; };
struct Page { Strings lines; std::vector<Paragraph> paragraphs; J pin; };

std::string plain(std::string text) {
  static const std::regex font(R"(\\f(\(..|[A-Za-z]))");
  text = std::regex_replace(text, font, "");
  for (const auto &[from,to] : {std::pair{"\\&",""}, {"\\-","-"}, {"\\(aq","'"}})
    text = replace(text, from, to);
  return text;
}

Page parse_page(const std::string &name, const std::string &bytes) {
  const auto decoded = decode_page(name, bytes);
  Page page{{},{},object({{"member",name},{"member_sha256",sha(bytes)},{"decoded_sha256",sha(decoded)}})};
  std::istringstream input(decoded);
  Paragraph part;
  auto flush = [&] {
    if (part.first)
      page.paragraphs.push_back(part);
    part.text.clear();
    part.first = part.last = 0;
  };
  for (std::string line; std::getline(input, line);) {
    page.lines.push_back(line);
    if (line.starts_with(".SH ")) {
      flush();
      part.section = line.substr(4);
      std::erase(part.section, '"');
    } else if (part.section.empty() || line.starts_with(".IX") || line.starts_with(".\\\"")) {
      continue;
    } else if (line.empty() || line == "\\&" || line == ".PP" || line == ".Sp" || line == ".TP" ||
               line.starts_with(".Vb") || line == ".Ve") {
      flush();
    } else if (!line.starts_with('.') || line.starts_with(".IP ")) {
      if (line.starts_with(".IP "))
        flush();
      part.last = page.lines.size();
      if (part.first)
        part.text += ' ';
      else
        part.first = part.last;
      part.text += plain(line);
    }
  }
  flush();
  return page;
}

bool identifier_char(unsigned char c) { return std::isalnum(c) || c == '_'; }
bool mentions(const std::string &text, const std::string &key) {
  for (auto pos = text.find(key); pos != text.npos; pos = text.find(key, pos + 1))
    if ((pos == 0 || !identifier_char(text[pos - 1])) &&
        (!identifier_char(key.back()) || pos + key.size() == text.size() || !identifier_char(text[pos + key.size()])))
      return true;
  return false;
}

std::string cite(J &record, const Page &page, const Paragraph &p) {
  const auto key = std::to_string(p.first) + "-" + std::to_string(p.last);
  if (!record["passages"].isMember(key)) {
    std::string raw;
    for (auto n = p.first; n <= p.last; ++n)
      raw += page.lines[n - 1] + '\n';
    record["passages"][key] = object({{"section",p.section},{"first_line",p.first},{"last_line",p.last},
                                    {"lines_sha256",sha(raw)},{"text",p.text}});
  }
  return key;
}

J macro_witness(const J &decl, const std::string &header, const std::string &macro) {
  std::istringstream input(header);
  const std::regex define("#[ \t]*define[ \t]+" + macro + "[ \t]+([0-9]{1,5})[ \t]*");
  unsigned line = 0;
  J witness;
  for (std::string text; std::getline(input, text);) {
    ++line;
    std::smatch match;
    if (!std::regex_match(text, match, define))
      continue;
    if (!witness.isNull())
      return {};
    witness = object({{"member",decl["member"]},{"member_sha256",decl["member_sha256"]},{"line",line},
        {"line_sha256",sha(text)},{"source_line",text},{"value",std::stoi(match[1].str())}});
  }
  return witness;
}

void document_claims(J &record, const Page &page, const J &decl, const std::string &header) {
  const auto symbol = decl["symbol"].asString(), type = decl["signature"].asString();
  const auto separator = symbol.find('_');
  const auto family = symbol.substr(0, separator);
  const auto operation = separator == symbol.npos ? std::string() : symbol.substr(separator);
  const Paragraph *equivalence = nullptr;
  std::string reference_family;
  static const std::regex families(R"(([A-Za-z0-9_, ]+) families of functions operate in the same way as for the ([A-Za-z0-9_]+) functions)");
  for (const auto &p : page.paragraphs) {
    std::smatch match;
    if (p.section == "DESCRIPTION" && std::regex_search(p.text, match, families) && mentions(match[1].str(), family)) {
      equivalence = &p;
      reference_family = match[2].str();
      break;
    }
  }
  const auto reference = reference_family + operation + "()";
  auto claim = [&](const char *category, const char *property, const J &value, const Paragraph &p,
                   const Paragraph *other = nullptr, const J &header_ref = J()) {
    auto refs = array({cite(record,page,p)});
    if (other && other != &p)
      refs.append(cite(record,page,*other));
    auto item = object({{"property",property},{"value",value},{"passages",refs}});
    if (!header_ref.isNull())
      item["header_evidence"] = header_ref;
    record["claims"][category].append(std::move(item));
  };
  for (const auto &p : page.paragraphs) {
    const auto &text = p.text;
    const auto contains = [&](std::string_view phrase) { return text.find(phrase) != text.npos; };
    const bool direct = mentions(text, symbol + "()");
    const bool inherited = equivalence && mentions(text, reference);
    if (direct && (p.section == "DESCRIPTION" || p.section == "RETURN VALUES"))
      cite(record,page,p);
    const bool direct_subject = text.starts_with(symbol + "()");
    const bool inherited_subject = inherited && text.starts_with(reference);
    if (p.section == "DESCRIPTION" && (direct_subject || inherited_subject)) {
      const auto *basis = direct_subject ? nullptr : equivalence;
      if (contains("computes") && contains("bytes at") && contains("places it in"))
        claim("buffer","one_shot_input_and_output","Consumes the input memory span and writes the digest to the output buffer.",p,basis);
      if (contains("initializes a") && contains("structure"))
        claim("interaction","initialize_context","Initializes the streaming context.",p,basis);
      if (contains("can be called repeatedly with chunks"))
        claim("buffer","streaming_input","Accepts successive memory chunks and their lengths.",p,basis);
      if (contains("places the message digest in") && contains("erases"))
        claim("interaction","finalize_and_erase_context","Writes the digest and erases the context.",p,basis);
    }
    if (p.section == "DESCRIPTION" && direct && type.starts_with("unsigned char *") &&
        contains("not thread safe if") && contains("md is NULL"))
      claim("interaction","null_output_thread_safety","The null output argument is documented as thread-unsafe.",p);
    if (p.section != "RETURN VALUES")
      continue;
    if (direct && type.starts_with("unsigned char *") && contains("return a pointer to the hash value"))
      claim("return","digest_pointer","Returns a pointer to the digest.",p);
    if (type.starts_with("int (") && contains("return 1 for success, 0 otherwise") &&
        (direct || (inherited && contains("and equivalent") && mentions(text,family))))
      claim("return","success_codes",object({{"success",1},{"otherwise",0}}),p,direct ? nullptr : equivalence);
    if (type.starts_with("const EVP_MD *") && contains("These functions return") &&
        contains("structure that contains the implementation of the message digest"))
      claim("return","digest_descriptor","Returns a descriptor of the digest implementation.",p);
  }
  if (equivalence && (operation.empty() || operation == "_Final")) {
    const auto macro = family + "_DIGEST_LENGTH";
    if (mentions(equivalence->text, macro) && equivalence->text.find("buffer md must have space") != std::string::npos) {
      const auto witness = macro_witness(decl, header, macro);
      if (!witness.isNull())
        claim("buffer","minimum_output_capacity_bytes",witness["value"],*equivalence,nullptr,witness);
    }
  }
}
} // namespace

std::map<std::string, std::string> packaged_evidence_members(const Path &archive,
                                                           const std::set<std::string> &members) {
  return load_members(archive, members);
}

J packaged_callable_documentation(const Path &archive, const J &archive_pin, const J &ranked) {
  check(archive_pin.isString() && ranked.isArray() && ranked.size() <= 20,
        "Invalid packaged callable documentation input");
  const auto index = manual_index(archive);
  auto records = array();
  std::vector<std::string> pages;
  std::set<std::string> wanted;
  for (const auto &decl : ranked) {
    auto row = object({{"symbol",decl["symbol"]},{"declaration_sha256",compact_hash(decl)},
        {"state","outside_c_function_scope"},{"aliases",array()},{"passages",object()},
        {"claims",object({{"buffer",array()},{"return",array()},{"ownership",array()},{"interaction",array()}})}});
    static const std::regex identifier("[A-Za-z_][A-Za-z0-9_]*");
    auto page = decl["kind"] == "Function" && std::regex_match(decl["symbol"].asString(), identifier)
        ? resolve_manual(index, decl["symbol"].asString(), row) : std::string();
    if (!page.empty()) {
      const auto member = decl["member"].asString();
      check(member.starts_with("usr/include/") && member.ends_with(".h"), "Manual evidence requires a packaged declaration header");
      wanted.insert(page);
      wanted.insert(member);
    }
    pages.push_back(std::move(page));
    records.append(std::move(row));
  }
  const auto members = load_members(archive, wanted);
  std::map<std::string, Page> parsed;
  for (Json::ArrayIndex i = 0; i < records.size(); ++i) {
    if (pages[i].empty())
      continue;
    auto &row = records[i];
    auto page_it = parsed.find(pages[i]);
    if (page_it == parsed.end())
      page_it = parsed.emplace(pages[i], parse_page(pages[i], members.at(pages[i]))).first;
    const auto &page = page_it->second;
    const auto symbol = row["symbol"].asString();
    row["page"] = page.pin;
    const auto scope = [&](const char *section, const std::string &token) {
      const auto found = std::find_if(page.paragraphs.begin(), page.paragraphs.end(), [&](const auto &p) {
        return p.section == section && mentions(p.text, token);
      });
      return found == page.paragraphs.end() ? std::string() : cite(row,page,*found);
    };
    const auto name = scope("NAME",symbol), synopsis = scope("SYNOPSIS",symbol + "(");
    if (name.empty() || synopsis.empty()) {
      row["state"] = "no_exact_callable_scope";
      continue;
    }
    row["state"] = "documented_for_review";
    row["scope"] = object({{"name",name},{"synopsis",synopsis}});
    const auto &decl = ranked[i];
    const auto &header = members.at(decl["member"].asString());
    check(decl["member_sha256"] == sha(header), "Crossed declaration header for manual evidence");
    document_claims(row,page,decl,header);
  }
  return object({{"schema","unllm.packaged-callable-documentation/1"},{"archive_sha256",archive_pin},
                 {"scope","packaged man3 text and conservative claim extraction"},{"callables",records}});
}

bool one_shot_digest_shape(const J &decl) {
  static const std::regex name("[A-Za-z_][A-Za-z0-9_]*");
  static const std::regex signature(
      R"(unsigned char \*\(const (unsigned char|void) \*, size_t, unsigned char \*\))");
  return decl["kind"] == "Function" && decl["owner"] == "" &&
      std::regex_match(decl["symbol"].asString(),name) &&
      std::regex_match(decl["signature"].asString(),signature);
}

J documented_digest_shape(const J &decl, const J &manual, const std::string &header) {
  if (manual["state"] != "documented_for_review" || manual["symbol"] != decl["symbol"] ||
      manual["declaration_sha256"] != compact_hash(decl))
    return {};
  const auto symbol = decl["symbol"].asString(), macro = symbol + "_DIGEST_LENGTH";
  const auto width = macro_witness(decl,header,macro);
  if (width.isNull() || width["value"].asUInt() == 0 || width["value"].asUInt() > 128)
    return {};

  const auto &citations = manual["passages"];
  const auto &synopsis = citations[manual["scope"]["synopsis"].asString()];
  const auto signature = synopsis["text"].asString();
  const std::regex prototype("unsigned char\\s*\\*\\s*" + symbol +
      "\\(const\\s+(unsigned char|void)\\s*\\*\\s*(\\w+),\\s*(size_t|unsigned long)\\s+(\\w+),"
      "\\s*unsigned char\\s*\\*\\s*(\\w+)\\);");
  std::smatch slots;
  if (!std::regex_search(signature,slots,prototype) ||
      !decl["signature"].asString().starts_with("unsigned char *(const " + slots[1].str() + " *,"))
    return {};
  const auto input = slots[2].str(), length = slots[4].str(), output = slots[5].str();
  const std::regex description("^(.+?) computes? the (.+?) message digest of the " + length +
      " bytes at " + input + " and places? it in " + output + " "
      "\\(which must have space for ([^)]*)\\)\\..*$");
  const std::regex documented_width("\\b" + macro +
      R"(\s*(?:==\s*[A-Za-z_][A-Za-z_0-9]*\s*)*==\s*([0-9]{1,4})\s+bytes of output$)");
  const auto split = [](const std::string &text) {
    auto list = replace(replace(text,", and ",",")," and ",",");
    std::istringstream input(list);
    Strings result;
    for (std::string part; std::getline(input,part,',');) {
      const auto first = part.find_first_not_of(" \t");
      if (first == part.npos)
        return Strings{};
      result.push_back(part.substr(first,part.find_last_not_of(" \t") - first + 1));
    }
    return result;
  };
  static const std::regex algorithm_name("[A-Za-z][A-Za-z0-9_-]*");
  static const std::regex callable_name(R"([A-Za-z_][A-Za-z0-9_]*\(\))");
  for (const auto &p : citations) {
    if (p["section"] != "DESCRIPTION")
      continue;
    const auto text = p["text"].asString();
    std::smatch phrase, octets;
    if (!std::regex_match(text,phrase,description))
      continue;
    const auto bounds = phrase[3].str();
    if (!std::regex_search(bounds,octets,documented_width) ||
        std::stoul(octets[1].str()) != width["value"].asUInt())
      continue;
    const auto calls = split(phrase[1].str()), algorithms = split(phrase[2].str());
    if (calls.size() != algorithms.size() ||
        !std::all_of(calls.begin(),calls.end(),[](const auto &s) { return std::regex_match(s,callable_name); }) ||
        !std::all_of(algorithms.begin(),algorithms.end(),[](const auto &s) { return std::regex_match(s,algorithm_name); }) ||
        std::count(calls.begin(),calls.end(),symbol + "()") != 1)
      continue;
    const auto pos = std::find(calls.begin(),calls.end(),symbol + "()") - calls.begin();
    return object({{"documented_algorithm",algorithms[pos]},{"digest_octets",width["value"]},
        {"page",manual["page"]},{"aliases",manual["aliases"]},{"description",p},{"synopsis",synopsis},
        {"header_width",width},{"signed_length_type","size_t"},{"manual_length_type",slots[3].str()},
        {"length_type_spelling_differs",slots[3].str() != "size_t"}});
  }
  return {};
}

J documented_digest_variant(const J &decl, const J &manual) {
  if (!one_shot_digest_shape(decl) || manual["state"] != "documented_for_review" ||
      manual["symbol"] != decl["symbol"] || manual["declaration_sha256"] != compact_hash(decl))
    return {};
  const auto evidence = [&](const std::string &category, const std::string &property) {
    J match;
    for (const auto &row : manual["claims"][category]) {
      if (row["property"] != property)
        continue;
      if (!match.isNull())
        return J();
      match = row;
    }
    return match;
  };
  const auto span = evidence("buffer","one_shot_input_and_output");
  const auto width = evidence("buffer","minimum_output_capacity_bytes");
  const auto returned = evidence("return","digest_pointer");
  const auto null_output = evidence("interaction","null_output_thread_safety");
  if (span["passages"].size() != 2 || width["passages"].size() != 1 ||
      width["header_evidence"]["member_sha256"] != decl["member_sha256"] ||
      returned["passages"].size() != 1 || null_output["passages"].size() != 1 ||
      !width["value"].isUInt() || width["value"].asUInt() == 0 || width["value"].asUInt() > 128)
    return {};
  // The manual binds the named variant to the shared memory-span protocol.
  // The variant's own macro supplies its width. Never infer another member's algorithm.
  auto references = object();
  for (const auto &claim : {span,width,returned,null_output})
    for (const auto &ref : claim["passages"])
      references[ref.asString()] = manual["passages"][ref.asString()];
  return object({{"documented_algorithm",decl["symbol"]},{"digest_octets",width["value"]},
      {"page",manual["page"]},{"aliases",manual["aliases"]},{"passages",references},
      {"header_width",width["header_evidence"]},{"buffer_scope","caller_owned_nonnull_output"},
      {"input_scope","contiguous_readable_byte_span"},{"returned_pointer","digest_pointer"},
      {"null_output","excluded_thread_unsafe"}});
}
} // namespace v5
