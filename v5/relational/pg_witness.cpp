#include "../program/evidence.hpp"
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
void derive_relations(const J &material, Tally &tally) {
  std::map<std::string, std::vector<Relation>> meanings;
  std::map<std::string, const J *> ids;
  auto key = [](const J &op) {
    auto left = op["oprleft"].asString(), right = op["oprright"].asString();
    return op["oprname"].asString() + "(" + left + "," + right + ")";
  };
  for (const auto &part : material["parts"]) {
    ids.emplace(part["id"].asString(), &part);
    for (const auto &op : part["ops"]) {
      if (part["args"].size() != 2 || part["args"][0] != op["oprleft"] ||
          part["args"][1] != op["oprright"] ||
          part["prorettype"] != op["oprresult"])
        continue;
      meanings[key(op)].push_back({&part, op});
    }
  }
  unsigned begin = 0;
  for (unsigned depth = 0; depth < 2; ++depth) {
    const auto end = tally.rows.size();
    for (unsigned i = begin; i < end; ++i) {
      const auto src = tally.rows[i];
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
          if (!tally.identities.insert(identity).second)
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
                      {"member", "src/include/catalog/pg_operator.dat"},
                      {"from", op},
                      {"to", dst.op},
                      {"parent_id", src["id"]}}));
          tally.rows.append(item);
          tally.miss("verified_signed_operator_relation");
        }
      }
    }
    begin = end;
  }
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
    check(argc == 4, "v5-pg-source-witnesses PLAN SHA NEW-DIRECTORY");
    auto pp = pin(argv[1]);
    check(pp["sha256"] == argv[2], "Changed signed-witness plan");
    auto plan = load(argv[1]);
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
      if (!doc && !expected)
        continue;
      bool reserved =
          !doc && n != "src/test/regress/expected/geometry.out" &&
          std::stoul(sha("postgres-witness-partition-1:" + n).substr(0, 8),
                     nullptr, 16) %
                  4 ==
              0;
      if ((phase == "reserved") != reserved)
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
      auto h = sha(raw);
      members.append(object({{"member", n}, {"sha256", h}}));
      auto text = S::fromUtf8(raw);
      if (doc)
        docs(tally, text, n, h);
      else
        regress(tally, text, n, h);
    }
    check(status == ARCHIVE_EOF, "Unfinished source read");
    derive_relations(report, tally);
    auto out = fs::absolute(argv[3]);
    check(fs::create_directory(out), "Fresh output required");
    write(out / "witnesses.json",
          object({{"schema", "unllm.pg-signed-literal-witnesses/1"},
                  {"plan", pp},
                  {"source", report["source"]["archive"]["artifact"]},
                  {"materialization", plan["materialization"]},
                  {"partition", phase},
                  {"members", members},
                  {"witnesses", tally.rows},
                  {"dispositions", tally.dispositions},
                  {"candidate_executions", 0}}));
  } catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
  }
}
