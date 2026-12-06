#include <QCryptographicHash>
#include <QFile>
#include <QSaveFile>
#include <QString>
#undef SLOT
#include <dlfcn.h>
#include <ecl/ecl.h>
#include <json/json.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>

extern "C" cl_object unllm_standard_callable();
extern "C" int unllm_standard_arity();
extern "C" const char *unllm_standard_runtime_sha();

namespace {
using J = Json::Value;
constexpr unsigned max_nodes = 512, max_depth = 14;
constexpr int max_input = 262144, max_output = 1048576;

void require(bool ok, const char *message) {
  if (!ok)
    throw std::runtime_error(message);
}
struct Budget {
  unsigned nodes = 0;
  void visit(unsigned depth) {
    require(++nodes <= max_nodes && depth <= max_depth,
            "Value outside bounded tree");
  }
};
J tagged(const char *tag, J value) {
  J result(Json::objectValue);
  result[tag] = std::move(value);
  return result;
}
bool valid_codepoint(uint32_t c) {
  return c <= 0x10ffff && !(c >= 0xd800 && c <= 0xdfff);
}
cl_object from_string(const std::string &s) {
  const auto decoded = QString::fromUtf8(s);
  require(s.size() <= 1024 && decoded.toUtf8().toStdString() == s,
          "Invalid UTF-8");
  const auto points = decoded.toUcs4();
  auto result = ecl_alloc_simple_vector(points.size(), ecl_aet_ch);
  for (qsizetype i = 0; i < points.size(); ++i)
    ecl_char_set(result, i, points[i]);
  return result;
}
std::string to_string(cl_object value) {
  const auto n = ecl_length(value);
  require(n >= 0 && n <= 4096, "Oversize text result");
  QList<char32_t> points;
  points.reserve(n);
  for (cl_fixnum i = 0; i < n; ++i) {
    const auto point = static_cast<uint32_t>(ecl_char(value, i));
    require(valid_codepoint(point), "Non-scalar result character");
    points.push_back(point);
  }
  return QString::fromUcs4(points.constData(), points.size())
      .toUtf8()
      .toStdString();
}
cl_object inert_package() {
  const char *name = "UNLLM-STANDARD-DATA";
  auto package = ecl_find_package(name);
  if (package == ECL_NIL)
    package =
        cl_make_package(3, from_string(name), ecl_make_keyword("USE"), ECL_NIL);
  return package;
}
bool data_name(const std::string &s) {
  return !s.empty() && s.size() <= 48 &&
         std::all_of(s.begin(), s.end(), [](unsigned char c) {
           return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                  c == '-' || c == '_';
         });
}
cl_object decode(const J &v, Budget &budget, unsigned depth) {
  budget.visit(depth);
  if (v.isNull())
    return ECL_NIL;
  if (v.isBool()) {
    require(v.asBool(), "Use null for NIL");
    return ECL_T;
  }
  if (v.type() == Json::intValue || v.type() == Json::uintValue) {
    require(v.isInt64() && v.asInt64() >= -4096 && v.asInt64() <= 4096,
            "Integer exceeds input bound");
    return ecl_make_integer(v.asInt64());
  }
  if (v.type() == Json::realValue) {
    require(std::isfinite(v.asDouble()) && std::abs(v.asDouble()) <= 4096,
            "Float exceeds input bound");
    return ecl_make_double_float(v.asDouble());
  }
  if (v.isString())
    return from_string(v.asString());
  require(v.isObject() && v.size() == 1, "Missing value tag");
  const auto tag = v.getMemberNames().front();
  const auto &x = v[tag];
  if (tag == "char") {
    require(x.isUInt() && valid_codepoint(x.asUInt()), "Invalid character");
    return ECL_CODE_CHAR(x.asUInt());
  }
  if (tag == "function" || tag == "type") {
    static const std::set<std::string> functions{"IDENTITY",
                                                 "1+",
                                                 "1-",
                                                 "ABS",
                                                 "LENGTH",
                                                 "ODDP",
                                                 "EVENP",
                                                 "PLUSP",
                                                 "MINUSP",
                                                 "ZEROP",
                                                 "CONSP",
                                                 "ATOM",
                                                 "NUMBERP",
                                                 "SYMBOLP",
                                                 "STRINGP",
                                                 "CHARACTERP",
                                                 "LISTP",
                                                 "VECTORP",
                                                 "CAR",
                                                 "CDR",
                                                 "CAAR",
                                                 "CADR",
                                                 "FIRST",
                                                 "SECOND",
                                                 "NOT",
                                                 "NULL",
                                                 "EQL",
                                                 "EQUAL",
                                                 "EQUALP",
                                                 "=",
                                                 "/=",
                                                 "<",
                                                 ">",
                                                 "<=",
                                                 ">=",
                                                 "CHAR=",
                                                 "CHAR<",
                                                 "STRING=",
                                                 "STRING<",
                                                 "+",
                                                 "-",
                                                 "*",
                                                 "MAX",
                                                 "MIN",
                                                 "CONS",
                                                 "LIST",
                                                 "CHAR-DOWNCASE",
                                                 "CHAR-UPCASE",
                                                 "CHAR-CODE",
                                                 "SYMBOL-NAME"};
    static const std::set<std::string> types{"T",
                                             "LIST",
                                             "CONS",
                                             "VECTOR",
                                             "SIMPLE-VECTOR",
                                             "STRING",
                                             "SIMPLE-STRING",
                                             "BIT-VECTOR",
                                             "SIMPLE-BIT-VECTOR",
                                             "INTEGER",
                                             "FIXNUM",
                                             "RATIONAL",
                                             "REAL",
                                             "NUMBER",
                                             "CHARACTER",
                                             "BASE-CHAR",
                                             "BIT",
                                             "SINGLE-FLOAT",
                                             "DOUBLE-FLOAT",
                                             "COMPLEX",
                                             "SYMBOL",
                                             "NULL"};
    require(x.isString() &&
                (tag == "function" ? functions : types).contains(x.asString()),
            "Unregistered data type or function designator");
    return _ecl_intern(x.asCString(), ecl_find_package("COMMON-LISP"));
  }
  if (tag == "symbol" || tag == "keyword") {
    require(x.isString() && data_name(x.asString()), "Invalid data symbol");
    return cl_intern(2, from_string(x.asString()),
                     tag == "symbol" ? inert_package()
                                     : ecl_find_package("KEYWORD"));
  }
  if (tag == "bits") {
    require(x.isString(), "Expected bit string");
    const auto bits = x.asString();
    require(bits.size() <= 128 &&
                bits.find_first_not_of("01") == std::string::npos,
            "Invalid bit vector");
    auto bv = ecl_alloc_simple_vector(bits.size(), ecl_aet_bit);
    for (size_t i = 0; i < bits.size(); ++i)
      ecl_aset_bv(bv, i, bits[i] - '0');
    return bv;
  }
  require(x.isArray() && x.size() <= 128, "Expected bounded component array");
  if (tag == "list") {
    auto result = ECL_NIL;
    for (unsigned i = x.size(); i; --i)
      result = ecl_cons(decode(x[i - 1], budget, depth + 1), result);
    return result;
  }
  if (tag == "vector") {
    auto result = ecl_alloc_simple_vector(x.size(), ecl_aet_object);
    for (unsigned i = 0; i < x.size(); ++i)
      ecl_aset(result, i, decode(x[i], budget, depth + 1));
    return result;
  }
  require(x.size() == 2, "Invalid binary value");
  if (tag == "pair") {
    const auto car = decode(x[0], budget, depth + 1);
    return ecl_cons(car, decode(x[1], budget, depth + 1));
  }
  if (tag == "ratio") {
    require(x[0].isInt() && x[1].isInt() && x[1].asInt() > 0,
            "Invalid rational");
    return ecl_make_ratio(decode(x[0], budget, depth + 1),
                          decode(x[1], budget, depth + 1));
  }
  if (tag == "complex") {
    require(x[0].isNumeric() && x[1].isNumeric(), "Invalid real components");
    return ecl_make_complex(decode(x[0], budget, depth + 1),
                            decode(x[1], budget, depth + 1));
  }
  throw std::runtime_error("Unsupported input type");
}

J encode(cl_object v, Budget &budget, unsigned depth) {
  budget.visit(depth);
  if (v == ECL_NIL)
    return J();
  if (v == ECL_T)
    return true;
  if (ECL_FIXNUMP(v)) {
    auto i = ecl_fixnum(v);
    if (i < -9007199254740991LL || i > 9007199254740991LL)
      return tagged("integer", std::to_string(i));
    return J(Json::Int64(i));
  }
  if (ECL_CHARACTERP(v))
    return tagged("char", ECL_CHAR_CODE(v));
  if (ECL_STRINGP(v))
    return to_string(v);
  if (ECL_SYMBOLP(v))
    return tagged(cl_keywordp(v) == ECL_NIL ? "symbol" : "keyword",
                  to_string(cl_symbol_name(v)));
  if (ECL_CONSP(v)) {
    J heads(Json::arrayValue);
    auto tail = v;
    while (ECL_CONSP(tail)) {
      require(heads.size() < 128, "Oversize or cyclic list");
      heads.append(encode(ECL_CONS_CAR(tail), budget, depth + 1));
      tail = ECL_CONS_CDR(tail);
    }
    if (tail == ECL_NIL)
      return tagged("list", std::move(heads));
    auto result = encode(tail, budget, depth + 1);
    for (unsigned i = heads.size(); i; --i) {
      J pair(Json::arrayValue);
      pair.append(heads[i - 1]);
      pair.append(std::move(result));
      result = tagged("pair", std::move(pair));
    }
    return result;
  }
  if (ECL_BIT_VECTOR_P(v)) {
    const auto n = ecl_length(v);
    require(n >= 0 && n <= 128, "Oversize bit vector");
    std::string bits;
    for (cl_fixnum i = 0; i < n; ++i)
      bits += ecl_fixnum(ecl_aref(v, i)) ? '1' : '0';
    return tagged("bits", bits);
  }
  if (ECL_VECTORP(v)) {
    J elements(Json::arrayValue);
    const auto n = ecl_length(v);
    require(n >= 0 && n <= 128, "Oversize vector");
    for (cl_fixnum i = 0; i < n; ++i)
      elements.append(encode(ecl_aref(v, i), budget, depth + 1));
    return tagged("vector", std::move(elements));
  }
  switch (ecl_t_of(v)) {
  case t_bignum:
    return tagged("integer", to_string(cl_princ_to_string(v)));
  case t_ratio:
  case t_complex: {
    bool ratio = ecl_t_of(v) == t_ratio;
    J args(Json::arrayValue);
    args.append(
        encode(ratio ? cl_numerator(v) : cl_realpart(v), budget, depth + 1));
    args.append(
        encode(ratio ? cl_denominator(v) : cl_imagpart(v), budget, depth + 1));
    return tagged(ratio ? "ratio" : "complex", std::move(args));
  }
  case t_singlefloat:
  case t_doublefloat:
  case t_longfloat: {
    const auto number = ecl_to_double(v);
    require(std::isfinite(number), "Non-finite result");
    return number;
  }
  default:
    throw std::runtime_error("Result outside transport");
  }
}
J apply(cl_object callable, cl_object handler, const J &arguments) {
  const auto arity = unllm_standard_arity();
  require(arguments.isArray() && arguments.size() <= 12 &&
              (arity >= 0 ? int(arguments.size()) == arity
                          : int(arguments.size()) >= -arity - 1),
          "Arity refused");
  Budget input;
  auto data = ECL_NIL;
  for (unsigned i = arguments.size(); i; --i)
    data = ecl_cons(decode(arguments[i - 1], input, 0), data);
  const auto result = cl_funcall(3, handler, callable, data);
  require(result == ECL_NIL || ECL_CONSP(result),
          "Native operation rejected arguments");
  J values(Json::arrayValue);
  Budget output;
  auto cursor = result;
  while (ECL_CONSP(cursor)) {
    require(values.size() < 128, "Too many values");
    values.append(encode(ECL_CONS_CAR(cursor), output, 0));
    cursor = ECL_CONS_CDR(cursor);
  }
  require(cursor == ECL_NIL, "Invalid multiple-value envelope");
  return values;
}
} // namespace
extern "C" __attribute__((visibility("default"))) int
unllm_standard_file_1(const char *input, const char *output) {
  try {
    QFile in(QString::fromLocal8Bit(input));
    if (!in.open(QIODevice::ReadOnly))
      return 1;
    const auto bytes = in.read(max_input + 1);
    require(bytes.size() <= max_input && in.atEnd() &&
                in.error() == QFileDevice::NoError,
            "Input size/read failure");
    Json::CharReaderBuilder reader;
    Json::CharReaderBuilder::strictMode(&reader.settings_);
    reader["stackLimit"] = 40;
    reader["skipBom"] = false;
    J doc;
    std::string errors;
    std::unique_ptr<Json::CharReader> parser(reader.newCharReader());
    require(parser->parse(bytes.constData(), bytes.constData() + bytes.size(),
                          &doc, &errors),
            "Malformed JSON");
    require(doc.isObject() && doc.size() == 2 &&
                doc["schema"] == "unllm.standard-arguments/1" &&
                doc["rows"].isArray() && doc["rows"].size() <= 256,
            "Unsupported input envelope");
    std::error_code ec;
    if (std::filesystem::equivalent(input, output, ec))
      return 2;
    Dl_info owner{};
    require(dladdr(reinterpret_cast<const void *>(cl_boot), &owner) &&
                owner.dli_fname,
            "Missing ECL runtime");
    QFile library(QString::fromLocal8Bit(owner.dli_fname));
    require(library.open(QIODevice::ReadOnly) &&
                library.size() <= 32 * 1024 * 1024,
            "Invalid ECL runtime");
    QCryptographicHash digest(QCryptographicHash::Sha256);
    require(digest.addData(&library) &&
                digest.result().toHex() == unllm_standard_runtime_sha(),
            "ECL runtime pin differs");
    static char process_name[] = "v5-standard-data";
    static char *argv[] = {process_name, nullptr};
    require(cl_boot(1, argv) != 0, "Runtime startup failed");
    const auto callable = unllm_standard_callable();
    // This closed handler is the only evaluated expression. Caller data and
    // the specific linked function enter as values after it has been compiled.
    const auto handler = cl_safe_eval(
        ecl_read_from_cstring(
            "#'(lambda (f a) (handler-case (multiple-value-list (apply f a)) "
            "(error (condition) (declare (ignore condition)) :rejected)))"),
        ECL_NIL, ECL_NIL);
    require(handler != ECL_NIL,
            "Runtime could not build its condition handler");

    J rows(Json::arrayValue);
    for (const auto &row : doc["rows"]) {
      require(row.isObject() && row.size() == 2 && row["id"].isString() &&
                  row["id"].asString().size() <= 96,
              "Invalid row");
      J result(Json::objectValue);
      result["id"] = row["id"];
      result["values"] = apply(callable, handler, row["arguments"]);
      rows.append(std::move(result));
    }
    J result(Json::objectValue);
    result["schema"] = "unllm.standard-results/1";
    result["rows"] = std::move(rows);
    Json::StreamWriterBuilder writer;
    writer["indentation"] = "";
    writer["emitUTF8"] = true;
    const auto data = Json::writeString(writer, result) + "\n";
    require(data.size() <= max_output, "Output too large");
    QSaveFile out(QString::fromLocal8Bit(output));
    out.setDirectWriteFallback(false);
    if (!out.open(QIODevice::WriteOnly) ||
        out.write(data.data(), data.size()) != qint64(data.size()) ||
        !out.commit())
      return 1;
    return 0;
  } catch (const std::exception &error) {
    std::fprintf(stderr, "standard part: %s\n", error.what());
    return 2;
  }
}
