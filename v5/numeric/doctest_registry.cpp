#include "py_literals.hpp"
#include <algorithm>
#include <archive.h>
#include <archive_entry.h>
#include <iostream>
#include <sstream>
using namespace miner;
namespace py = numeric_parts::py;
namespace {
std::string trim(const std::string &s) {
  const auto a = s.find_first_not_of(" \t\r\n"),
             b = s.find_last_not_of(" \t\r\n");
  return a == s.npos ? "" : s.substr(a, b - a + 1);
}
struct Unit {
  std::string path, src, digest;
};
struct Decl {
  std::string name, module, summary, member, digest, kind, definition;
  unsigned line, last;
};
struct Sample {
  std::string file, digest, name, origin;
  unsigned line;
  J args, result;
  std::string expected_text;
};
std::vector<Unit> modules(const J &record) {
  const Path path = record["path"].asString();
  check(path.is_absolute() && fs::is_regular_file(path) &&
            !fs::is_symlink(path) && fs::file_size(path) <= 200 * 1024 * 1024 &&
            sha(bytes(path)) == record["sha256"].asString(),
        "Invalid signed module archive");
  using Handle = std::unique_ptr<archive, decltype(&archive_read_free)>;
  Handle ar(archive_read_new(), archive_read_free);
  archive_read_support_filter_all(ar.get());
  archive_read_support_format_tar(ar.get());
  check(archive_read_open_filename(ar.get(), path.c_str(), 65536) == ARCHIVE_OK,
        "Unreadable archive");
  std::vector<Unit> all;
  std::size_t bytes_total = 0;
  archive_entry *entry = nullptr;
  int status;
  while ((status = archive_read_next_header(ar.get(), &entry)) == ARCHIVE_OK) {
    const std::string file = archive_entry_pathname(entry);
    if (archive_entry_filetype(entry) != AE_IFREG ||
        archive_entry_hardlink(entry) || !file.ends_with(".py") ||
        file.starts_with("/") || file.find("..") != file.npos)
      continue;
    const auto n = archive_entry_size(entry);
    if (n < 0 || n > 2 * 1024 * 1024)
      continue;
    check((bytes_total += n) <= 128 * 1024 * 1024 && all.size() < 16000,
          "Source module budget");
    std::string data(n, '\0');
    std::size_t start = 0;
    while (start < data.size()) {
      const auto got =
          archive_read_data(ar.get(), data.data() + start, data.size() - start);
      check(got > 0, "Truncated Python source");
      start += got;
    }
    auto digest = sha(data);
    all.push_back({file, std::move(data), digest});
  }
  check(status == ARCHIVE_EOF, "Truncated registered archive");
  std::ranges::sort(all, {}, &Unit::path);
  return all;
}
std::optional<std::string>
package_module(std::string path, const std::set<std::string> &packages) {
  auto dir = path.substr(0, path.rfind('/'));
  if (!packages.contains(dir))
    return {};
  std::string root = dir;
  while (root.find('/') != root.npos) {
    const auto parent = root.substr(0, root.rfind('/'));
    if (!packages.contains(parent))
      break;
    root = parent;
  }
  const auto prefix = root.rfind('/');
  if (prefix != root.npos)
    path = path.substr(prefix + 1);
  path.resize(path.size() - 3);
  std::replace(path.begin(), path.end(), '/', '.');
  if (path.ends_with(".__init__"))
    path.resize(path.size() - 9);
  return path;
}
void add_sample(const Unit &u, PyObject *call, PyObject *expected,
                const std::string &kind, const std::string &printed,
                unsigned line, std::vector<Sample> &samples) {
  const auto name = py::callable_name(call);
  if (name.empty() || name.starts_with('_'))
    return;
  auto args = py::arguments(call);
  unsigned nodes = 0;
  auto val = py::value(expected, 0, nodes);
  if (!args || !val)
    return;
  samples.push_back({u.path, u.digest, name, kind, line, *args, *val, printed});
}
void examples(const Unit &u, std::vector<Sample> &samples) {
  std::istringstream in(u.src);
  unsigned index = 0;
  std::string prior;
  for (std::string l; std::getline(in, l);) {
    ++index;
    auto s = trim(l);
    if (!prior.empty() && !s.empty() && s.size() <= 768 &&
        !s.starts_with(">>>") && !s.starts_with("...")) {
      auto a = py::ast(prior, true), b = py::ast(s, true);
      if (a && b)
        add_sample(u, a.get(), b.get(), "documented_printed_value", s,
                   index - 1, samples);
    }
    prior = s.starts_with(">>> ") && s.size() < 768 ? s.substr(4) : "";
  }
}
void test_nodes(const Unit &u, PyObject *node, std::vector<Sample> &samples,
                unsigned depth = 0) {
  if (!node || depth > 40)
    return;
  if (py::kind(node) == "Assert") {
    auto test = py::field(node, "test");
    if (py::kind(test.get()) != "Compare")
      return;
    auto ops = py::field(test.get(), "ops"),
         rhs = py::field(test.get(), "comparators");
    if (py::size(ops.get()) != 1 || py::kind(py::at(ops.get(), 0)) != "Eq")
      return;
    auto lhs = py::field(test.get(), "left");
    add_sample(u, lhs.get(), py::at(rhs.get(), 0), "upstream_test_equality", "",
               py::lineno(node), samples);
    return;
  }
  // Descend through statement bodies without evaluating a test fixture.
  for (auto k : {"body", "orelse", "finalbody", "handlers"}) {
    if (!PyObject_HasAttrString(node, k))
      continue;
    auto list = py::field(node, k);
    for (unsigned i = 0; i < py::size(list.get()); ++i)
      test_nodes(u, py::at(list.get(), i), samples, depth + 1);
  }
}
std::string description(PyObject *node) {
  auto body = py::field(node, "body");
  if (!py::size(body.get()))
    return {};
  auto first = py::at(body.get(), 0);
  if (py::kind(first) != "Expr")
    return {};
  auto literal = py::field(first, "value");
  if (py::kind(literal.get()) != "Constant")
    return {};
  auto doc = trim(py::text(py::field(literal.get(), "value").get()));
  auto end = doc.find("\n\n");
  return trim(doc.substr(0, std::min<std::size_t>(end, 500)));
}
J scan(const std::vector<Unit> &units, const Path &parts) {
  std::set<std::string> roots;
  for (const auto &u : units)
    if (u.path.ends_with("/__init__.py"))
      roots.insert(u.path.substr(0, u.path.rfind('/')));
  std::vector<Sample> all;
  std::map<std::string, std::vector<Decl>> declarations;
  unsigned test_files = 0, parsed = 0, unparsed = 0;
  for (const auto &u : units) {
    auto mod = package_module(u.path, roots);
    const bool test = u.path.find("/tests/") != u.path.npos ||
                      Path(u.path).filename().string().starts_with("test_");
    if (!mod && !test)
      continue;
    auto tree = py::ast(u.src, false);
    if (!tree) {
      ++unparsed;
      continue;
    }
    ++parsed;
    examples(u, all);
    if (test) {
      ++test_files;
      test_nodes(u, tree.get(), all);
      continue;
    }
    auto body = py::field(tree.get(), "body");
    for (unsigned i = 0; i < py::size(body.get()); ++i) {
      auto d = py::at(body.get(), i);
      const auto tag = py::kind(d);
      if (tag != "ClassDef" && tag != "FunctionDef")
        continue;
      const auto name = py::attr(d, "name");
      if (name.empty() || name.starts_with('_'))
        continue;
      const auto doc = description(d);
      if (doc.empty())
        continue;
      unsigned first = py::lineno(d);
      auto decorators = py::field(d, "decorator_list");
      for (unsigned j = 0; j < py::size(decorators.get()); ++j)
        first = std::min(first, py::lineno(py::at(decorators.get(), j)));
      const auto end = static_cast<unsigned>(
          PyLong_AsUnsignedLong(py::field(d, "end_lineno").get()));
      if (!first || end < first)
        continue;
      std::istringstream input(u.src);
      std::string definition, source_line;
      for (unsigned j = 1; j <= end && std::getline(input, source_line); ++j)
        if (j >= first)
          definition += source_line + "\n";
      if (definition.size() > 1048576)
        continue;
      declarations[name].push_back(
          {name, *mod, doc, u.path, u.digest, tag, definition, first, end});
    }
  }
  auto by_name = std::map<std::string, std::vector<Sample>>{};
  for (auto &sample : all)
    by_name[sample.name].push_back(std::move(sample));
  J entries = array();
  unsigned unique = 0, multiple = 0, both = 0;
  unsigned ambiguities = 0;
  for (const auto &[name, group] : declarations) {
    if (group.size() != 1) {
      ++ambiguities;
      continue;
    }
    const auto &d = group[0];
    J witnesses = array();
    std::set<std::string> seen, doc, test;
    std::map<std::string, std::string> reference;
    bool conflict = false;
    for (const auto &s : by_name[name]) {
      const auto args = dump(s.args);
      const auto val = dump(s.result);
      if (reference.contains(args) && reference[args] != val)
        conflict = true;
      reference[args] = val;
      auto &orig = s.origin == "documented_printed_value" ? doc : test;
      orig.insert(args);
      if (!seen.insert(s.origin + args + val).second)
        continue;
      witnesses.append(object({{"arguments", s.args},
                               {"expected", s.result},
                               {"origin", s.origin},
                               {"printed", s.expected_text},
                               {"file", s.file},
                               {"sha256", s.digest},
                               {"line", s.line}}));
    }
    if (reference.empty())
      continue;
    const auto extracted = sha(d.definition);
    const auto member = parts / (extracted + ".py");
    if (!fs::exists(member))
      save(member, d.definition);
    check(sha(bytes(member)) == extracted, "Extracted definition changed");
    ++unique;
    multiple += reference.size() >= 2;
    both += !doc.empty() && !test.empty();
    entries.append(object(
        {{"name", name},
         {"module", d.module},
         {"kind", d.kind},
         {"description", d.summary},
         {"file", d.member},
         {"sha256", d.digest},
         {"line", d.line},
         {"end_line", d.last},
         {"part", object({{"path", member.string()}, {"sha256", extracted}})},
         {"different_arguments", Json::UInt64(reference.size())},
         {"doc_arguments", Json::UInt64(doc.size())},
         {"test_arguments", Json::UInt64(test.size())},
         {"printed_representation_conflict", conflict},
         {"samples", witnesses}}));
  }
  return object({{"parsed", parsed},
                 {"refused_source", unparsed},
                 {"test_files", test_files},
                 {"ambiguous_declaration_names", ambiguities},
                 {"candidate_names_with_cases", unique},
                 {"with_multiple_arguments", multiple},
                 {"with_both_doc_and_test", both},
                 {"declarations", entries}});
}
} // namespace
int main(int argc, char **argv) {
  try {
    check(argc == 4,
          "v5-source-doctest-census RESOLVER-RETURN PIN NEW-DIRECTORY");
    const auto raw = bytes(argv[1]);
    check(sha(raw) == argv[2], "Registry proof pin mismatch");
    const auto root = parse(raw);
    const Path out = argv[3];
    check(!fs::exists(out), "Existing output");
    fs::create_directories(out);
    PyConfig cfg;
    PyConfig_InitIsolatedConfig(&cfg);
    cfg.site_import = 0;
    cfg.write_bytecode = 0;
    cfg.use_environment = 0;
    const auto state = Py_InitializeFromConfig(&cfg);
    PyConfig_Clear(&cfg);
    check(!PyStatus_Exception(state), "Python parser unavailable");
    auto reports = array();
    for (const auto &p : root["projects"])
      if (p.isMember("source")) {
        const auto &archive = p["source"]["archive"]["artifact"];
        auto units = modules(archive);
        if (units.empty())
          continue;
        const auto parts = out / "parts";
        fs::create_directories(parts);
        auto report = scan(units, parts);
        report["project"] = p["row"]["package"];
        report["source"] = archive;
        std::cout << report["project"].asString() << " "
                  << report["candidate_names_with_cases"]
                  << " with raw literal support, "
                  << report["with_both_doc_and_test"]
                  << " with two evidence channels\n";
        reports.append(report);
      }
    write(
        out / "census.json",
        object({{"schema", "unllm.signed-doctest-census/1"},
                {"registry_sha256", argv[2]},
                {"projects", reports},
                {"scope", "passive name census; exact imports, effects, "
                          "transport and behavior still require verification"},
                {"target_executions", 0},
                {"qualified", 0}}));
    Py_Finalize();
  } catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
  }
}
