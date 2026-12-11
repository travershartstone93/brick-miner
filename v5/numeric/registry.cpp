#include "common.hpp"
#include "literal.hpp"
#include <algorithm>
#include <archive.h>
#include <archive_entry.h>
#include <iostream>
#include <regex>
#include <sstream>

using namespace miner;
namespace {
struct Entry {
  std::map<std::string, std::string> fields;
  std::string file, digest;
};
struct Sample {
  std::string name;
  J args;
  std::string expected, member, digest;
  unsigned line;
};
struct Source {
  std::string name, text;
};
std::string trim(const std::string &s) {
  auto a = s.find_first_not_of(" \r\n\t"), b = s.find_last_not_of(" \r\n\t");
  return a == s.npos ? "" : s.substr(a, b - a + 1);
}
Path checked(const J &pin, std::uintmax_t limit) {
  const Path f = pin["path"].asString();
  check(f.is_absolute() && fs::is_regular_file(f) && !fs::is_symlink(f) &&
            fs::file_size(f) <= limit &&
            sha(bytes(f)) == pin["sha256"].asString(),
        "Invalid numeric source pin");
  return f;
}
std::vector<Source> sources(const Path &tar) {
  using Handle = std::unique_ptr<archive, decltype(&archive_read_free)>;
  Handle ar(archive_read_new(), archive_read_free);
  archive_read_support_filter_all(ar.get());
  archive_read_support_format_tar(ar.get());
  check(archive_read_open_filename(ar.get(), tar.c_str(), 65536) == ARCHIVE_OK,
        "Unreadable signed source");
  archive_entry *entry = nullptr;
  std::vector<Source> files;
  size_t total = 0;
  int status;
  while ((status = archive_read_next_header(ar.get(), &entry)) == ARCHIVE_OK) {
    const std::string member = archive_entry_pathname(entry);
    if (archive_entry_filetype(entry) != AE_IFREG ||
        archive_entry_hardlink(entry) || member.find("..") != member.npos ||
        member.starts_with("/"))
      continue;
    const auto prefix = member.find("src/functions/");
    if (prefix == member.npos || (prefix && member[prefix - 1] != '/'))
      continue;
    const auto size = archive_entry_size(entry);
    check(size >= 0 && size <= 1024 * 1024 &&
              (total += size) <= 64 * 1024 * 1024,
          "Numeric descriptor budget exceeded");
    std::string data(size, '\0');
    size_t n = 0;
    while (n < data.size()) {
      const auto read =
          archive_read_data(ar.get(), data.data() + n, data.size() - n);
      check(read > 0, "Truncated descriptor");
      n += size_t(read);
    }
    files.push_back({member, std::move(data)});
  }
  check(status == ARCHIVE_EOF, "Truncated numeric archive");
  std::ranges::sort(files, {}, &Source::name);
  return files;
}
std::optional<Sample> literal_example(const std::string &command,
                                      const std::string &printed,
                                      const std::string &source,
                                      const std::string &pin, unsigned line) {
  const auto comment = command.find("\\\\");
  const auto expr = trim(command.substr(0, comment));
  const auto left = expr.find('(');
  if (left == expr.npos || expr.back() != ')')
    return {};
  const auto name = trim(expr.substr(0, left));
  static const std::regex id("[A-Za-z][A-Za-z0-9_]{0,63}");
  if (!std::regex_match(name, id))
    return {};
  const auto rhs = trim(printed);
  try {
    numeric_parts::LiteralReader(rhs).value();
    const auto raw = expr.substr(left + 1, expr.size() - left - 2);
    J args = array();
    for (const auto &item : numeric_parts::LiteralReader(raw).arguments())
      args.append(item);
    return Sample{name, args, rhs, source, pin, line};
  } catch (const std::invalid_argument &) {
    return {};
  }
}
void scan(const Source &s, std::map<std::string, Entry> &entries,
          std::map<std::string, std::vector<Sample>> &cases) {
  std::map<std::string, std::string> fields;
  std::istringstream lines(s.text);
  std::string prior;
  unsigned line_number = 0;
  const auto digest = sha(s.text);
  for (std::string line; std::getline(lines, line);) {
    ++line_number;
    if (!line.empty() && !std::isspace(static_cast<unsigned char>(line[0]))) {
      const auto colon = line.find(':');
      if (colon != line.npos)
        fields[line.substr(0, colon)] = trim(line.substr(colon + 1));
    }
    const auto here = trim(line);
    if (here.starts_with("? ")) {
      prior = here.substr(2);
      continue;
    }
    if (!prior.empty() && here.starts_with("%")) {
      auto equal = here.find(" = ");
      if (equal != here.npos && equal > 1 &&
          std::all_of(here.begin() + 1, here.begin() + equal, [](char c) {
            return std::isdigit(static_cast<unsigned char>(c));
          })) {
        auto sample = literal_example(prior, here.substr(equal + 3), s.name,
                                      digest, line_number - 1);
        if (sample)
          cases[sample->name].push_back(std::move(*sample));
      }
    }
    prior.clear();
  }
  if (fields.contains("Function")) {
    const auto name = fields["Function"];
    check(
        entries.emplace(name, Entry{std::move(fields), s.name, digest}).second,
        "Duplicate source declaration: " + name);
  }
}
} // namespace
int main(int argc, char **argv) {
  try {
    check(argc == 4,
          "USAGE: v5-numeric-program-parts RESOLVER-PROOF PIN NEW-OUTPUT");
    const auto text = bytes(argv[1]);
    check(sha(text) == argv[2], "Resolver proof differs");
    const auto proof = parse(text);
    const Path out = argv[3];
    check(!fs::exists(out), "Existing numeric destination");
    fs::create_directories(out);
    auto reports = array();
    unsigned docs = 0, with1 = 0, with2 = 0, examples = 0;
    for (const auto &project : proof["projects"]) {
      if (!project.isMember("source"))
        continue;
      const auto &source = project["source"];
      const auto archive =
          checked(source["archive"]["artifact"], 200 * 1024 * 1024);
      const auto files = sources(archive);
      if (files.empty())
        continue;
      std::map<std::string, Entry> declarations;
      std::map<std::string, std::vector<Sample>> cases;
      for (const auto &s : files)
        scan(s, declarations, cases);
      if (declarations.empty())
        continue;
      auto rows = array();
      unsigned a = 0, b = 0, c = 0;
      for (auto &[name, decl] : declarations) {
        auto &fields = decl.fields;
        if (!fields.contains("C-Name") || !fields.contains("Prototype") ||
            !fields.contains("Help"))
          continue;
        J witnesses = array();
        std::set<std::string> inputs;
        for (const auto &s : cases[name])
          if (inputs.insert(dump(s.args)).second)
            witnesses.append(object({{"arguments", s.args},
                                     {"expected", s.expected},
                                     {"origin", s.member},
                                     {"sha256", s.digest},
                                     {"line", s.line}}));
        a += !witnesses.empty();
        b += witnesses.size() >= 2;
        c += witnesses.size();
        ++docs;
        rows.append(object({{"name", name},
                            {"symbol", fields["C-Name"]},
                            {"prototype", fields["Prototype"]},
                            {"section", fields["Section"]},
                            {"meaning", fields["Help"]},
                            {"locator", decl.file},
                            {"sha256", decl.digest},
                            {"examples", witnesses}}));
      }
      with1 += a;
      with2 += b;
      examples += c;
      reports.append(
          object({{"project", project["row"]["package"]},
                  {"archive", source["archive"]["artifact"]},
                  {"declared_names", Json::UInt64(declarations.size())},
                  {"with_literal_output", a},
                  {"with_two_literal_outputs", b},
                  {"literal_examples", c},
                  {"declarations", rows}}));
    }
    write(out / "census.json",
          object({{"schema", "unllm.numeric-source-examples/1"},
                  {"source_proof_sha256", argv[2]},
                  {"projects", reports},
                  {"documented_native", docs},
                  {"with_literal_output", with1},
                  {"with_two_literal_outputs", with2},
                  {"witnesses", examples},
                  {"qualification_credit", 0},
                  {"target_executions", 0}}));
    std::cout << docs << " documented native declarations, " << with1
              << " with direct literal examples, " << with2
              << " with at least two, " << examples << " examples\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
  }
}
