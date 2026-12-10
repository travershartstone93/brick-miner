#pragma once
#include "common.hpp"
#include <QRegularExpression>
#include <QStringList>
#include <cmath>
#include <optional>

namespace pgdocuments {
using miner::J;
using S = QString;
using RX = QRegularExpression;
inline S clean(S s) {
  s.remove(RX("<[^>]+>"));
  s.replace("&lt;", "<");
  s.replace("&gt;", ">");
  s.replace("&apos;", "'");
  s.replace("&quot;", "\"");
  s.replace("&nbsp;", " ");
  s.replace("&amp;", "&");
  return s.trimmed();
}
inline S typename_of(S t) {
  static const QMap<S, S> names{{"smallint", "int2"},
                                {"integer", "int4"},
                                {"int", "int4"},
                                {"bigint", "int8"},
                                {"real", "float4"},
                                {"double precision", "float8"},
                                {"boolean", "bool"},
                                {"character varying", "text"},
                                {"varchar", "text"},
                                {"bit varying", "varbit"},
                                {"decimal", "numeric"},
                                {"timestamp without time zone", "timestamp"},
                                {"timestamp with time zone", "timestamptz"},
                                {"time without time zone", "time"}};
  t = t.simplified().toLower();
  return names.value(t, t);
}
inline std::optional<J> typed(S v, const S &t, bool expected) {
  const auto tag = [&](const S &name, const J &x) {
    J ret;
    ret[name.toStdString()] = x;
    return ret;
  };
  if ((expected && v == "NULL") ||
      (!expected && v.compare("NULL", Qt::CaseInsensitive) == 0))
    return J{};
  if (t == "bool") {
    if (v == "t" || v.compare("true", Qt::CaseInsensitive) == 0)
      return J(true);
    if (v == "f" || v.compare("false", Qt::CaseInsensitive) == 0)
      return J(false);
    return {};
  }
  if (t == "int2" || t == "int4" || t == "int8") {
    bool ok = false;
    auto n = v.toLongLong(&ok);
    if (!ok)
      return {};
    return J(Json::Int64(n));
  }
  if (t == "float4" || t == "float8") {
    bool ok = false;
    double n = v.toDouble(&ok);
    if (!ok || !std::isfinite(n))
      return {};
    return J(n);
  }
  if (t == "bit" || t == "varbit") {
    static const RX pattern("^[01]{0,512}$");
    if (!pattern.match(v).hasMatch())
      return {};
    return tag(t, v.toStdString());
  }
  if (t == "numeric") {
    static const RX number(R"(^-?[0-9]{1,64}(?:\.[0-9]{1,96})?$)");
    if (!number.match(v).hasMatch())
      return {};
    return tag("decimal", v.toStdString());
  }
  if (t == "inet" || t == "cidr") {
    static const RX address(R"(^[0-9A-Fa-f:.]{1,48}(?:/[0-9]{1,3})?$)");
    if (!address.match(v).hasMatch())
      return {};
    return tag(t, v.toStdString());
  }
  if (t == "text") {
    if (v.size() > 1024 || v.toLatin1() != v.toUtf8() || v.contains(QChar(0)))
      return {};
    return J(v.toStdString());
  }
  if (t == "bytea") {
    static const RX hex(R"(^\\x(?:[0-9a-fA-F]{2})*$)");
    if (!hex.match(v).hasMatch())
      return {};
    return tag("blob", v.mid(2).toLower().toStdString());
  }
  if (t == "uuid" || t == "date" || t == "time" || t == "timestamp" ||
      t == "timestamptz") {
    if (v.size() > 64)
      return {};
    return tag(t, v.toStdString());
  }
  if (t != "point" && t != "box" && t != "lseg" && t != "line" && t != "circle")
    return {};
  static const RX number(
      R"([-+]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][-+]?[0-9]+)?)");
  static const RX punctuation(R"(^[(){}\[\],<>\s]+$)");
  auto rem = v;
  rem.remove(number);
  if (!punctuation.match(rem).hasMatch())
    return {};
  if (t == "line" && !v.startsWith("{"))
    return {};
  std::vector<double> vals;
  auto it = number.globalMatch(v);
  while (it.hasNext()) {
    bool ok;
    double n = it.next().captured().toDouble(&ok);
    if (!ok || !std::isfinite(n))
      return {};
    vals.push_back(n);
  }
  auto ar = [&](size_t a, size_t n) {
    J x(Json::arrayValue);
    for (size_t i = a; i < a + n; ++i)
      x.append(vals.at(i));
    return x;
  };
  if (t == "point" && vals.size() == 2)
    return tag(t, ar(0, 2));
  if (t == "line" && vals.size() == 3)
    return tag(t, ar(0, 3));
  if (t == "circle" && vals.size() == 3)
    return tag(t, miner::array({ar(0, 2), vals[2]}));
  if ((t == "box" || t == "lseg") && vals.size() == 4)
    return tag(t, miner::array({ar(0, 2), ar(2, 2)}));
  return {};
}
struct Atom {
  S type, text;
};
inline std::optional<Atom> atom(S arg) {
  static const RX typedliteral(
      R"(^\s*(?:([a-zA-Z][a-zA-Z0-9 ]{0,25})\s+)?'((?:[^']|'')*)'(?:\s*::\s*([a-zA-Z][a-zA-Z0-9 ]{0,25}))?\s*$)");
  static const RX num(
      R"(^([-+]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][-+]?[0-9]+)?)(?:\s*::\s*([a-zA-Z][a-zA-Z0-9 ]{0,25}))?$)");
  arg = arg.trimmed();
  static const RX bitliteral("^B'([01]{0,512})'$", RX::CaseInsensitiveOption);
  auto bits = bitliteral.match(arg);
  if (bits.hasMatch())
    return Atom{"bit", bits.captured(1)};
  auto m = typedliteral.match(arg);
  if (m.hasMatch()) {
    auto a = typename_of(m.captured(1)), b = typename_of(m.captured(3));
    if (!a.isEmpty() && !b.isEmpty() && a != b)
      return {};
    return Atom{a.isEmpty() ? b : a, m.captured(2).replace("''", "'")};
  }
  m = num.match(arg);
  if (m.hasMatch())
    return Atom{m.captured(2).isEmpty()
                    ? (m.captured(1).contains(RX("[.eE]")) ? "_number" : "_int")
                    : typename_of(m.captured(2)),
                m.captured(1)};
  if (arg.compare("true", Qt::CaseInsensitive) == 0 ||
      arg.compare("false", Qt::CaseInsensitive) == 0)
    return Atom{"bool", arg};
  return {};
}
struct Call {
  S name;
  bool op = false;
  std::vector<Atom> arguments;
};
template<class Resolve>
std::optional<Call> expression(S expr,Resolve resolve) {
  static const RX function(
      R"(^(?:pg_catalog\.)?([a-zA-Z_][a-zA-Z0-9_]*)\s*\((.*)\)$)",
      RX::DotMatchesEverythingOption);
  static const RX oper(R"(^[~!@#%^&|+*/<>=?\-]{1,5}$)");
  if (expr.isEmpty() || expr.size() > 1024)
    return {};
  auto m = function.match(expr);
  Call c;
  if (m.hasMatch()) {
    c.name = m.captured(1).toLower();
    auto args = m.captured(2);
    qsizetype first = 0;
    bool quote = false;
    for (qsizetype i = 0; i <= args.size(); ++i) {
      if (i < args.size() && args[i] == '\'') {
        if (quote && i + 1 < args.size() && args[i + 1] == '\'') {
          ++i;
          continue;
        }
        quote = !quote;
      }
      if (!quote && (i == args.size() || args[i] == ',')) {
        auto a = resolve(args.mid(first, i - first));
        if (!a)
          return {};
        c.arguments.push_back(*a);
        first = i + 1;
      }
    }
    if (quote || c.arguments.empty() || c.arguments.size() > 6)
      return {};
    return c;
  }
  bool quote = false;
  for (qsizetype i = 0; i < expr.size(); ++i) {
    if (expr[i] == '\'') {
      if (quote && i + 1 < expr.size() && expr[i + 1] == '\'') {
        ++i;
        continue;
      }
      quote = !quote;
      continue;
    }
    if (quote || !S("~!@#%^&|+*/<>=?-").contains(expr[i]))
      continue;
    auto first = i;
    while (i + 1 < expr.size() && S("~!@#%^&|+*/<>=?-").contains(expr[i + 1]))
      ++i;
    auto symbol = expr.mid(first, i - first + 1);
    if (!oper.match(symbol).hasMatch())
      continue;
    auto left = resolve(expr.left(first)), right = resolve(expr.mid(i + 1));
    if (!right || (!left && first != 0))
      continue;
    c.name = symbol;
    c.op = true;
    if (left)
      c.arguments.push_back(*left);
    c.arguments.push_back(*right);
    return c;
  }
  return {};
}
inline std::optional<Call> expression(S expr) { return expression(expr,atom); }
inline int compatibility(const Atom &a, const S &t) {
  if (a.type == "bit" && t == "varbit")
    return 4;
  if (a.type == t)
    return 8;
  if (a.type.isEmpty())
    return t == "text"
               ? 3
               : (t == "bytea" || t == "uuid" || t == "date" || t == "time" ||
                          t == "timestamp" || t == "timestamptz" ||
                          t == "point" || t == "box" || t == "circle" ||
                          t == "lseg" || t == "line"
                      ? 1
                      : 0);
  if (a.type == "_int") {
    if (t == "int4")
      return 5;
    if (t == "int8" || t == "int2")
      return 2;
    if (t == "float8" || t == "float4")
      return 1;
  }
  if (a.type == "_number") {
    if (t == "numeric")
      return 5;
    if (t == "float8")
      return 3;
    if (t == "float4")
      return 1;
  }
  return 0;
}
} // namespace pgdocuments
