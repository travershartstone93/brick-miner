#pragma once
#include "pg_abi.hpp"
#include <QByteArray>
#include <QDate>
#include <arpa/inet.h>
#include <cmath>
#include <cstring>
#include <json/json.h>
#include <limits>
#include <regex>
#include <stdexcept>
#include <vector>
extern "C" {
#include <datatype/timestamp.h>
#include <utils/geo_decls.h>
#include <utils/inet.h>
#include <utils/uuid.h>
#include <utils/varbit.h>
#include <varatt.h>
}
namespace pgfiles {
using J = Json::Value;
inline void need(bool ok, const char *reason) {
  if (!ok)
    throw std::runtime_error(reason);
}
inline J tag(const std::string &t, const J &v) {
  J j;
  j[t] = v;
  return j;
}
template <typename T> inline T *owned() {
  return static_cast<T *>(v5_pg_input(sizeof(T)));
}
template <typename T> inline T *result_ptr(Datum d) {
  auto *p = reinterpret_cast<T *>(DatumGetPointer(d));
  need(v5_pg_contains(p, sizeof(T)), "unowned fixed-width result");
  return p;
}
inline std::int64_t integral(const J &v, std::int64_t min, std::int64_t max) {
  need(v.isInt64() &&
           (v.type() == Json::intValue || v.type() == Json::uintValue),
       "integer required");
  auto n = v.asInt64();
  need(n >= min && n <= max, "integer bound");
  return n;
}
inline double number(const J &v) {
  need(v.isNumeric() && std::isfinite(v.asDouble()) &&
           std::fabs(v.asDouble()) <= 1000000,
       "bounded finite number required");
  return v.asDouble();
}
inline double finite(double d) {
  need(std::isfinite(d), "nonfinite result");
  return d;
}
inline Point point(const J &v) {
  need(v.isArray() && v.size() == 2, "two coordinates required");
  return Point{number(v[0]), number(v[1])};
}
inline J point_json(const Point &p) {
  J a(Json::arrayValue);
  a.append(finite(p.x));
  a.append(finite(p.y));
  return a;
}
inline const J &field(const J &v, const std::string &t) {
  need(v.isObject() && v.size() == 1 && v.isMember(t), "typed value required");
  return v[t];
}
inline std::int64_t date(const std::string &s) {
  const auto q = QDate::fromString(QString::fromStdString(s), Qt::ISODate);
  need(q.isValid() && s.size() == 10 && q.year() >= 1 && q.year() <= 9999,
       "Gregorian date");
  return QDate(2000, 1, 1).daysTo(q);
}
inline std::string date_text(std::int64_t days) {
  auto q = QDate(2000, 1, 1).addDays(days);
  need(q.isValid() && q.year() >= 1 && q.year() <= 9999, "date output range");
  return q.toString(Qt::ISODate).toStdString();
}
inline std::int64_t time(const std::string &s) {
  static const std::regex pattern(R"((\d\d):(\d\d):(\d\d)(?:\.(\d{1,6}))?)");
  std::smatch m;
  need(s.size() <= 15 && std::regex_match(s, m, pattern), "time format");
  int h = std::stoi(m[1]), min = std::stoi(m[2]), sec = std::stoi(m[3]);
  need(h < 24 && min < 60 && sec < 60, "time range");
  auto micros = m[4].str();
  micros.resize(6, '0');
  return ((h * 60ll + min) * 60 + sec) * 1000000 + std::stoll(micros);
}
inline std::string time_text(std::int64_t us) {
  need(us >= 0 && us < USECS_PER_DAY, "time result outside domain");
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d.%06d", int(us / 3600000000),
                int(us / 60000000 % 60), int(us / 1000000 % 60),
                int(us % 1000000));
  std::string s(buf);
  while (s.back() == '0')
    s.pop_back();
  if (s.back() == '.')
    s.pop_back();
  return s;
}
#include "pg_extended.hpp"
inline Datum datum(const std::string &t, const J &v) {
  if (t == "bool") {
    need(v.isBool(), "boolean required");
    return BoolGetDatum(v.asBool());
  }
  if (t == "int2")
    return Int16GetDatum(integral(v, INT16_MIN, INT16_MAX));
  if (t == "int4")
    return Int32GetDatum(integral(v, -1000000, 1000000));
  if (t == "int8")
    return Int64GetDatum(integral(v, -1000000, 1000000));
  if (t == "float4")
    return Float4GetDatum(number(v));
  if (t == "float8")
    return Float8GetDatum(number(v));
  if (t == "text" || t == "bytea") {
    std::string bytes;
    if (t == "text") {
      need(v.isString(), "ASCII string required");
      bytes = v.asString();
      for (unsigned char c : bytes)
        need(c >= 1 && c < 128, "ASCII text");
    } else {
      const auto &x = field(v, "blob");
      need(x.isString(), "hex bytes");
      auto h = x.asString();
      need(h.size() <= 2048 && h.size() % 2 == 0 &&
               h.find_first_not_of("0123456789ABCDEFabcdef") == h.npos,
           "hex encoding");
      bytes = QByteArray::fromHex(QByteArray::fromStdString(h)).toStdString();
    }
    need(bytes.size() <= 1024, "text size");
    auto *a = static_cast<varlena *>(v5_pg_input(VARHDRSZ + bytes.size()));
    SET_VARSIZE(a, VARHDRSZ + bytes.size());
    std::memcpy(VARDATA(a), bytes.data(), bytes.size());
    return PointerGetDatum(a);
  }
  if (t == "date")
    return Int32GetDatum(date(field(v, t).asString()));
  if (t == "time")
    return Int64GetDatum(time(field(v, t).asString()));
  if (t == "timestamp" || t == "timestamptz") {
    auto x = field(v, t).asString();
    if (t == "timestamptz") {
      need(x.ends_with("Z") || x.ends_with("+00"), "UTC timezone required");
      x.resize(x.size() - (x.ends_with("Z") ? 1 : 3));
    }
    need(x.size() >= 19 && (x[10] == ' ' || x[10] == 'T'), "timestamp format");
    return Int64GetDatum(date(x.substr(0, 10)) * USECS_PER_DAY +
                         time(x.substr(11)));
  }
  if (t == "numeric")
    return decimal_value(field(v, "decimal").asString());
  const auto &a = field(v, t);
  if (t == "inet" || t == "cidr")
    return network_value(t, a.asString());
  if (t == "bit" || t == "varbit")
    return bits_value(a.asString());
  if (t == "point") {
    auto *x = owned<Point>();
    *x = point(a);
    return PointerGetDatum(x);
  }
  if (t == "lseg" || t == "box") {
    need(a.isArray() && a.size() == 2, "pair of points required");
    auto first = point(a[0]), last = point(a[1]);
    if (t == "lseg") {
      auto *x = owned<LSEG>();
      x->p[0] = first;
      x->p[1] = last;
      return PointerGetDatum(x);
    }
    auto *x = owned<BOX>();
    x->high = {std::max(first.x, last.x), std::max(first.y, last.y)};
    x->low = {std::min(first.x, last.x), std::min(first.y, last.y)};
    return PointerGetDatum(x);
  }
  if (t == "circle") {
    need(a.isArray() && a.size() == 2, "center and radius required");
    auto *x = owned<CIRCLE>();
    x->center = point(a[0]);
    x->radius = number(a[1]);
    need(x->radius >= 0, "negative radius");
    return PointerGetDatum(x);
  }
  if (t == "line") {
    need(a.isArray() && a.size() == 3, "three line coefficients required");
    auto *x = owned<LINE>();
    x->A = number(a[0]);
    x->B = number(a[1]);
    x->C = number(a[2]);
    need(x->A != 0 || x->B != 0, "degenerate line");
    return PointerGetDatum(x);
  }
  if (t == "interval") {
    need(a.isObject() && a.size() == 3 && a.isMember("months") &&
             a.isMember("days") && a.isMember("microseconds"),
         "interval fields required");
    auto *x = owned<Interval>();
    x->month = integral(a["months"], -12000, 12000);
    x->day = integral(a["days"], -100000, 100000);
    x->time = integral(a["microseconds"], -86400000000000, 86400000000000);
    return PointerGetDatum(x);
  }
  if (t == "uuid") {
    auto h = a.asString();
    static const std::regex uuid(
        R"([0-9A-Fa-f]{8}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{12})");
    need(std::regex_match(h, uuid), "UUID format");
    h.erase(std::remove(h.begin(), h.end(), '-'), h.end());
    auto *x = owned<pg_uuid_t>();
    auto b = QByteArray::fromHex(QByteArray::fromStdString(h));
    std::memcpy(x->data, b.data(), 16);
    return PointerGetDatum(x);
  }
  throw std::runtime_error("unsupported native argument");
}
inline J result(const std::string &t, Datum d) {
  if (t == "numeric")
    return decimal_output(d);
  if (t == "inet" || t == "cidr")
    return network_output(t, d);
  if (t == "bit" || t == "varbit")
    return bits_output(t, d);
  if (t == "bool")
    return DatumGetBool(d);
  if (t == "int2")
    return DatumGetInt16(d);
  if (t == "int4")
    return DatumGetInt32(d);
  if (t == "int8")
    return Json::Int64(DatumGetInt64(d));
  if (t == "float4")
    return finite(DatumGetFloat4(d));
  if (t == "float8")
    return finite(DatumGetFloat8(d));
  if (t == "date")
    return tag(t, date_text(DatumGetInt32(d)));
  if (t == "time")
    return tag(t, time_text(DatumGetInt64(d)));
  if (t == "timestamp" || t == "timestamptz") {
    auto n = DatumGetInt64(d);
    auto days = n / USECS_PER_DAY;
    auto us = n % USECS_PER_DAY;
    if (us < 0) {
      --days;
      us += USECS_PER_DAY;
    }
    return tag(t, date_text(days) + " " + time_text(us) +
                      (t == "timestamptz" ? "+00" : ""));
  }
  if (t == "text" || t == "bytea") {
    auto *a = reinterpret_cast<varlena *>(DatumGetPointer(d));
    need(v5_pg_contains(a, VARHDRSZ) && VARATT_IS_4B_U(a),
         "unsupported varlena result");
    auto n = VARSIZE(a);
    need(n >= VARHDRSZ && n <= 8192 + VARHDRSZ && v5_pg_contains(a, n),
         "varlena length");
    std::string data(VARDATA(a), n - VARHDRSZ);
    if (t == "bytea")
      return tag("blob", QByteArray::fromStdString(data).toHex().toStdString());
    for (unsigned char c : data)
      need(c >= 1 && c < 128, "non-ASCII result");
    return data;
  }
  if (t == "point")
    return tag(t, point_json(*result_ptr<Point>(d)));
  if (t == "circle") {
    auto *p = result_ptr<CIRCLE>(d);
    J a(Json::arrayValue);
    a.append(point_json(p->center));
    a.append(finite(p->radius));
    return tag(t, a);
  }
  if (t == "box" || t == "lseg") {
    J a(Json::arrayValue);
    if (t == "box") {
      auto *p = result_ptr<BOX>(d);
      a.append(point_json(p->high));
      a.append(point_json(p->low));
    } else {
      auto *p = result_ptr<LSEG>(d);
      a.append(point_json(p->p[0]));
      a.append(point_json(p->p[1]));
    }
    return tag(t, a);
  }
  if (t == "line") {
    auto *p = result_ptr<LINE>(d);
    J a(Json::arrayValue);
    for (double x : {p->A, p->B, p->C})
      a.append(finite(x));
    return tag(t, a);
  }
  if (t == "interval") {
    auto *p = result_ptr<Interval>(d);
    J v;
    v["months"] = p->month;
    v["days"] = p->day;
    v["microseconds"] = Json::Int64(p->time);
    return tag(t, v);
  }
  if (t == "uuid") {
    auto *p = result_ptr<pg_uuid_t>(d);
    auto raw =
        QByteArray(reinterpret_cast<char *>(p->data), 16).toHex().toStdString();
    return tag(t, raw.substr(0, 8) + "-" + raw.substr(8, 4) + "-" +
                      raw.substr(12, 4) + "-" + raw.substr(16, 4) + "-" +
                      raw.substr(20, 12));
  }
  throw std::runtime_error("unsupported native result");
}
} // namespace pgfiles
