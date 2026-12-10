#include "../program/evidence.hpp"
#include "pg_aligned_witness.hpp"
#include "pg_catalog_records.hpp"
#include "pg_literals.hpp"
#include <archive.h>
#include <archive_entry.h>
#include <iostream>
#include <map>
#include <set>
namespace {
using namespace miner;
using namespace pgdocuments;
using Index = std::map<S, std::vector<const J *>>;
constexpr auto operator_member = "src/include/catalog/pg_operator.dat";
struct Tally {
  const Index &index;
  J rows = array(), dispositions = object();
  std::set<std::string> identities;
  void miss(const std::string &reason) {
    dispositions[reason] = dispositions[reason].asUInt() + 1;
  }
  void record(const S &expr, const S &answer, const std::string &member,
              const std::string &hash, int line, const S &doc) {
    auto c = expression(expr);
    if (!c) {
      miss("outside_literal_expression");
      return;
    }
    auto hit = index.find((c->op ? "operator:" : "function:") + c->name);
    if (hit == index.end()) {
      miss("missing_implementation");
      return;
    }
    const J *best = nullptr;
    J chosen;
    int best_score = 0;
    bool tie = false;
    for (auto d : hit->second) {
      if ((*d)["args"].size() != c->arguments.size())
        continue;
      int score = 1;
      J args = array();
      for (unsigned i = 0; i < c->arguments.size(); ++i) {
        const auto t = S::fromStdString((*d)["args"][i].asString());
        auto v = typed(c->arguments[i].text, t, false);
        int add = compatibility(c->arguments[i], t);
        if (!v || !add) {
          score = 0;
          break;
        }
        score += add;
        args.append(*v);
      }
      if (!score)
        continue;
      if (score == best_score && best && (*best)["id"] != (*d)["id"]) {
        tie = true;
      }
      if (score > best_score) {
        best = d;
        chosen = args;
        best_score = score;
        tie = false;
      }
    }
    if (!best || tie) {
      miss("ambiguous_or_unsupported_type");
      return;
    }
    const auto t = S::fromStdString((*best)["prorettype"].asString());
    auto result = typed(answer, t, true);
    if (!result || result->isNull()) {
      miss("no_nonnull_normalized_expected");
      return;
    }
    const auto key = sha(dump(array({(*best)["id"], chosen, *result}), false));
    if (!identities.insert(key).second) {
      miss("repeated_witness");
      return;
    }
    rows.append(object(
        {{"id", (*best)["id"]},
         {"oid", (*best)["oid"]},
         {"dispatch", c->op ? "operator" : "function"},
         {"call", c->name.toStdString()},
         {"input_types", (*best)["args"]},
         {"output_type", (*best)["prorettype"]},
         {"arguments", chosen},
         {"expected", *result},
         {"raw_expression", expr.toStdString()},
         {"raw_expected", answer.toStdString()},
         {"documentation", doc.toStdString()},
         {"origin",
          object({{"member", member}, {"sha256", hash}, {"line", line}})}}));
    miss("signed_literal_witness");
  }
};
struct Relation {
  const J *part;
  J op;
};
J derive_relations(const J &material, const Tally &tally,
                   const std::string &operator_source) {
  std::map<std::string, J> signed_operators;
  for (auto &record : postgres::catalog_records(operator_source)) {
    auto oid = record["oid"].asString();
    check(signed_operators.emplace(std::move(oid), std::move(record)).second,
          "Repeated signed PostgreSQL operator OID");
  }
  check(!signed_operators.empty(), "Empty signed PostgreSQL operator catalog");

  std::map<std::string, std::vector<Relation>> meanings;
  std::map<std::string, const J *> ids;
  auto key = [](const J &op) {
    auto left = op["oprleft"].asString(), right = op["oprright"].asString();
    return op["oprname"].asString() + "(" + left + "," + right + ")";
  };
  for (const auto &part : material["parts"]) {
    check(ids.emplace(part["id"].asString(), &part).second,
          "Repeated materialized PostgreSQL service ID");
    for (const auto &op : part["ops"]) {
      if (part["args"].size() != 2 || part["args"][0] != op["oprleft"] ||
          part["args"][1] != op["oprright"] ||
          part["prorettype"] != op["oprresult"])
        continue;
      auto declared = signed_operators.find(op["oid"].asString());
      check(declared != signed_operators.end() &&
                dump(declared->second, false) == dump(op, false) &&
                declared->second["oprcode"] == part["proname"],
            "Materialized PostgreSQL operator differs from signed declaration");
      meanings[key(op)].push_back({&part, declared->second});
    }
  }

  auto candidates = tally.rows;
  auto identities = tally.identities;
  auto relations = array();
  unsigned begin = 0;
  for (unsigned depth = 0; depth < 2; ++depth) {
    const auto end = candidates.size();
    for (unsigned i = begin; i < end; ++i) {
      const auto src = candidates[i];
      const auto &part = *ids.at(src["id"].asString());
      for (const auto &op : part["ops"]) {
        if (part["args"].size() != 2 || part["args"][0] != op["oprleft"] ||
            part["args"][1] != op["oprright"] ||
            part["prorettype"] != op["oprresult"])
          continue;
        for (const auto &field : {"oprcom", "oprnegate"}) {
          const auto family = std::string(field);
          const auto complement = family == "oprnegate";
          auto it = meanings.find(op[field].asString());
          if (!op[field].isString() || it == meanings.end() ||
              it->second.size() != 1)
            continue;
          const auto &dst = it->second.front();
          if (dst.op[field].asString() != key(op) ||
              part["prorettype"] != (*dst.part)["prorettype"])
            continue;
          J args = src["arguments"], result = src["expected"];
          if (complement) {
            if (!result.isBool() || part["args"] != (*dst.part)["args"])
              continue;
            result = !result.asBool();
          } else {
            if (part["args"][0] != (*dst.part)["args"][1] ||
                part["args"][1] != (*dst.part)["args"][0])
              continue;
            args = array({src["arguments"][1], src["arguments"][0]});
          }
          const auto identity =
              sha(dump(array({(*dst.part)["id"], args, result}), false));
          if (!identities.insert(identity).second)
            continue;
          auto item = src;
          item["id"] = (*dst.part)["id"];
          item["oid"] = (*dst.part)["oid"];
          item["arguments"] = args;
          item["expected"] = result;
          item["call"] = dst.op["oprname"];
          item["dispatch"] = "operator_relation";
          item["input_types"] = (*dst.part)["args"];
          item["derivation"].append(
              object({{"rule", family},
                      {"member", operator_member},
                      {"from", op},
                      {"to", dst.op},
                      {"parent_id", src["id"]},
                      {"parent_witness_sha256", sha(dump(src, false))}}));
          candidates.append(item);
          relations.append(object({{"witness_sha256", sha(dump(item, false))},
                                   {"witness", item}}));
        }
      }
    }
    begin = end;
  }
  return relations;
}
void docs(Tally &t, const S &s, const std::string &name,
          const std::string &hash) {
  static const RX row(R"(<entry\s+role="func_table_entry"[^>]*>(.*?)</entry>)",
                      RX::DotMatchesEverythingOption);
  static const RX sample(
      R"(<literal>([^<>]{1,1200})</literal>\s*<returnvalue>([^<>]{1,1200})</returnvalue>)",
      RX::DotMatchesEverythingOption);
  static const RX desc(R"(</para>\s*<para>(.*?)</para>)",
                       RX::DotMatchesEverythingOption);
  auto it = row.globalMatch(s);
  qsizetype last = 0;
  int line = 1;
  while (it.hasNext()) {
    auto block = it.next();
    line += QStringView(s).mid(last, block.capturedStart() - last).count('\n');
    last = block.capturedStart();
    auto body = block.captured(1);
    auto meaning = clean(desc.match(body).captured(1)).simplified().left(1500);
    auto pairs = sample.globalMatch(body);
    while (pairs.hasNext()) {
      auto m = pairs.next();
      t.record(clean(m.captured(1)), clean(m.captured(2)), name, hash,
               line + QStringView(body).left(m.capturedStart()).count('\n'),
               meaning);
    }
  }
}
void regress(Tally &t, const S &s, const std::string &name,
             const std::string &hash) {
  static const RX single(R"(^\s*select\s+(.*?)\s*;\s*$)",
                         RX::CaseInsensitiveOption |
                             RX::DotMatchesEverythingOption);
  static const RX alias(R"(\s+as\s+(?:"[^"]{1,80}"|[a-zA-Z_][a-zA-Z_0-9]*)$)",
                        RX::CaseInsensitiveOption);
  static const RX sep(R"(^[-]{1,200}$)");
  static const RX forbidden(
      R"(\b(?:from|where|group\s+by|order\s+by|select)\b)",
      RX::CaseInsensitiveOption);
  auto lines = s.split('\n');
  for (qsizetype i = 0; i + 4 < lines.size(); ++i) {
    if (!lines[i].trimmed().startsWith("select ", Qt::CaseInsensitive))
      continue;
    auto end = i;
    auto q = lines[i].trimmed();
    while (!q.endsWith(';') && end + 1 < lines.size() && end - i < 5 &&
           q.size() < 1200) {
      q += ' ';
      q += lines[++end].trimmed();
    }
    auto m = single.match(q);
    if (!m.hasMatch() || end + 4 >= lines.size() ||
        !sep.match(lines[end + 2].trimmed()).hasMatch() ||
        lines[end + 4].trimmed() != "(1 row)")
      continue;
    auto expr = m.captured(1).trimmed();
    expr.remove(alias);
    if (expr.size() > 1024 || forbidden.match(expr).hasMatch())
      continue;
    t.record(expr, lines[end + 3].trimmed(), name, hash, i + 1, {});
  }
}
J pin(const Path &p) {
  return object(
      {{"path", fs::absolute(p).string()}, {"sha256", sha(bytes(p))}});
}
} // namespace
int main(int argc, char **argv) {
  using namespace miner;
  try {
    const bool verify = argc == 5 && std::string_view(argv[1]) == "--verify";
    check(argc == 4 || verify,
          "v5-pg-source-witnesses [--verify] PLAN SHA DIRECTORY");
    const int first = verify ? 2 : 1;
    const Path plan_path = fs::absolute(argv[first]);
    check(fs::is_regular_file(plan_path) &&
              fs::file_size(plan_path) < 4 * 1024 * 1024,
          "Invalid signed-witness plan size");
    const auto plan_text = bytes(plan_path);
    auto pp = object({{"path", plan_path.string()}, {"sha256", sha(plan_text)}});
    check(pp["sha256"] == argv[first + 1], "Changed signed-witness plan");
    const auto plan = parse(plan_text);
    check(plan["schema"] == "unllm.pg-source-witness-plan/1",
          "Unexpected policy");
    const auto phase = plan["phase"].asString();
    check(phase == "public" || phase == "reserved", "Unknown partition");
    const auto file = program::verify_pin(plan["materialization"], 64);
    auto report = load(file);
    check(report["schema"] == "unllm.native-postgres-materialization/1",
          "Unsupported provider inventory");
    const auto archivefile =
        program::verify_pin(report["source"]["archive"]["artifact"], 256);
    auto srcroot = report["source"]["archive_root"].asString() + "/";
    Index idx;
    for (const auto &part : report["parts"]) {
      idx["function:" + S::fromStdString(part["proname"].asString())].push_back(
          &part);
      std::set<std::string> seen;
      for (const auto &op : part["ops"]) {
        auto sym = op["oprname"].asString();
        if (seen.insert(sym).second)
          idx["operator:" + S::fromStdString(sym)].push_back(&part);
      }
    }
    Tally tally{idx};
    J members = array();
    std::optional<std::string> operator_source,procedure_source;
    const auto procedure_member="src/include/catalog/pg_proc.dat";
    const auto &aligned_selection=plan["aligned_members"];
    check(aligned_selection.isNull() || (phase=="public" && aligned_selection.isArray() &&
          aligned_selection.size()<=196),"Invalid public aligned witness selection");
    std::set<std::string> selected;
    for (const auto &name : aligned_selection)
      check(name.isString() && name.asString().starts_with("src/test/regress/expected/") &&
            name.asString().ends_with(".out") && !reserved_witness_member(name.asString()) &&
            selected.insert(name.asString()).second,"Aligned witness selection crosses the public partition");
    std::map<std::string,std::string> tables;
    std::size_t table_bytes=0;
    using A = std::unique_ptr<archive, decltype(&archive_read_free)>;
    A a(archive_read_new(), archive_read_free);
    archive_read_support_filter_all(a.get());
    archive_read_support_format_tar(a.get());
    check(archive_read_open_filename(a.get(), archivefile.c_str(), 65536) ==
              ARCHIVE_OK,
          "Invalid signed source");
    archive_entry *entry = nullptr;
    std::uint64_t total = 0;
    int status = 0;
    while ((status = archive_read_next_header(a.get(), &entry)) == ARCHIVE_OK) {
      std::string n = archive_entry_pathname(entry);
      if (!n.starts_with(srcroot) ||
          archive_entry_filetype(entry) != AE_IFREG ||
          archive_entry_hardlink(entry))
        continue;
      n.erase(0, srcroot.size());
      bool doc = n == "doc/src/sgml/func.sgml";
      bool expected =
          n.starts_with("src/test/regress/expected/") && n.ends_with(".out");
      const bool operators = n == operator_member;
      const bool procedures = n == procedure_member;
      if (!doc && !expected && !operators && !procedures)
        continue;
      const bool reserved=reserved_witness_member(n);
      if (!operators && !procedures && (phase == "reserved") != reserved)
        continue;
      auto size = archive_entry_size(entry);
      check(size >= 0 && size < 12 * 1024 * 1024 &&
                (total += size) < 192 * 1024 * 1024,
            "Source case budget");
      std::string raw(size, '\0');
      size_t pos = 0;
      while (pos < raw.size()) {
        auto m = archive_read_data(a.get(), raw.data() + pos, raw.size() - pos);
        check(m > 0, "Truncated case file");
        pos += m;
      }
      if (operators) {
        check(!operator_source, "Repeated signed PostgreSQL operator catalog");
        operator_source = std::move(raw);
        continue;
      }
      if (procedures) {
        check(!procedure_source,"Repeated signed PostgreSQL procedure catalog");
        procedure_source=std::move(raw);
        continue;
      }
      auto h = sha(raw);
      members.append(object({{"member", n}, {"sha256", h}}));
      auto text = S::fromUtf8(raw);
      if (doc)
        docs(tally, text, n, h);
      else {
        regress(tally, text, n, h);
        if (phase=="public" && (aligned_selection.isNull() || selected.contains(n))) {
          check((table_bytes+=raw.size())<=32*1024*1024 &&
                tables.emplace(n,std::move(raw)).second,"Public aligned witness input exceeds its budget");
        }
      }
    }
    check(status == ARCHIVE_EOF, "Unfinished source read");
    check(operator_source.has_value(), "Missing signed PostgreSQL operator catalog");
    check(procedure_source && (aligned_selection.isNull() || tables.size()==selected.size()),
          "Aligned witness source or selection is incomplete");
    J aligned=array(),aligned_members=array();
    if (phase=="public") {
      const AlignedWitnesses index(miner::postgres::catalog_records(*procedure_source),
                                   miner::postgres::catalog_records(*operator_source),report["parts"]);
      for (const auto &[member,content] : tables) {
        const auto hash=sha(content);
        const auto rows=aligned_rows(index,S::fromUtf8(content),member,hash);
        for (const auto &row : rows) aligned.append(row);
        if (!rows.empty()) aligned_members.append(object({{"member",member},{"sha256",hash},{"rows",rows.size()}}));
        check(aligned.size()<=8192,"Aligned witness set exceeds its row budget");
      }
    }
    const auto source = report["source"]["archive"]["artifact"];
    const auto literals =
        object({{"schema", "unllm.pg-signed-literal-witnesses/1"},
                {"plan", pp},
                {"source", source},
                {"materialization", plan["materialization"]},
                {"partition", phase},
                {"members", members},
                {"witnesses", tally.rows},
                {"dispositions", tally.dispositions},
                {"aligned", object({{"members",aligned_members},{"scanned_members",static_cast<unsigned>(tables.size())},
                                    {"rows",aligned}})},
                {"candidate_executions", 0}});
    const auto relations = derive_relations(report, tally, *operator_source);
    const auto out = fs::absolute(argv[first + 2]);
    const auto literal_path = out / "witnesses.json";
    const auto relation_path = out / "operator-relations.json";
    const auto verify_envelope = [](const Path &path, const J &expected) {
      check(fs::is_regular_file(path) && fs::file_size(path) < 64 * 1024 * 1024,
            "Missing or oversized witness envelope: " + path.string());
      const auto text = bytes(path);
      check(dump(parse(text), false) == dump(expected, false),
            "Witness envelope differs from signed source replay: " +
                path.string());
      return object({{"path", path.string()}, {"sha256", sha(text)}});
    };
    J literal_pin;
    if (verify) {
      literal_pin = verify_envelope(literal_path, literals);
    } else {
      check(fs::create_directory(out), "Fresh output required");
      write(literal_path, literals);
      literal_pin = pin(literal_path);
    }
    const auto relation_envelope =
        object({{"schema", "unllm.pg-signed-operator-relations/1"},
                {"literal_witnesses", literal_pin},
                {"source", source},
                {"materialization", plan["materialization"]},
                {"operator_catalog",
                 object({{"member", operator_member},
                         {"sha256", sha(*operator_source)}})},
                {"relations", relations},
                {"candidate_executions", 0}});
    if (verify) {
      verify_envelope(relation_path, relation_envelope);
      std::cout << dump(object({{"literal_witnesses", tally.rows.size()},
                               {"operator_relations", relations.size()},
                               {"candidate_executions", 0}}));
    } else {
      write(relation_path, relation_envelope);
    }
  } catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
  }
}
