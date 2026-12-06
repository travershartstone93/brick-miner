#include "standard_program.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <numeric>
#include <sstream>

namespace miner::program::followthrough::standard {
namespace {
constexpr std::int64_t exact_limit = 9007199254740991LL;

std::string upper(std::string text) {
  std::ranges::transform(text, text.begin(), [](unsigned char ch) { return std::toupper(ch); });
  return text;
}
bool digit_token(const std::string &text) {
  const auto start = text.starts_with('-') || text.starts_with('+') ? 1U : 0U;
  return text.size() > start && text.substr(start).find_first_not_of("0123456789") == text.npos;
}

struct Reader {
  const std::string &source;
  std::size_t offset = 0, count = 0;
  unsigned line = 1;

  char peek() const { return offset == source.size() ? '\0' : source[offset]; }
  char take() {
    check(offset < source.size(), "Truncated suite form");
    const auto ch = source[offset++];
    if (ch == '\n') ++line;
    return ch;
  }
  bool starts(const std::string &s) const { return source.compare(offset, s.size(), s) == 0; }

  void trivia() {
    while (offset < source.size()) {
      if (std::isspace(static_cast<unsigned char>(peek()))) take();
      else if (peek() == ';') {
        while (offset < source.size() && take() != '\n') {}
      } else if (starts("#|")) {
        take();
        take();
        unsigned nesting = 1;
        while (nesting) {
          if (starts("#|")) {
            take();
            take();
            ++nesting;
          } else if (starts("|#")) {
            take();
            take();
            --nesting;
          } else take();
        }
      } else break;
    }
  }
  bool token_end() const {
    const auto ch = peek();
    return !ch || std::isspace(static_cast<unsigned char>(ch)) ||
        ch == '(' || ch == ')' || ch == '\'' || ch == '`' || ch == ',' || ch == '"' || ch == ';';
  }
  std::string token() {
    std::string value;
    while (!token_end()) {
      check(value.size() < 4096, "Oversized suite token");
      value += take();
    }
    return value;
  }

  Form sequence(Form::Kind kind, unsigned start, unsigned depth) {
    Form node{kind, {}, {}, start};
    trivia();
    while (peek() != ')') {
      node.arguments.push_back(read(depth + 1));
      trivia();
    }
    take();
    return node;
  }

  Form read(unsigned depth = 0) {
    trivia();
    check(depth < 100 && ++count <= 120000 && offset < source.size(), "Suite syntax exceeds reader bounds");
    const auto start = line;
    const auto ch = peek();
    if (ch == '(') {
      take();
      return sequence(Form::list, start, depth);
    }
    if (ch == '"') {
      take();
      std::string value;
      for (auto piece = take(); piece != '"'; piece = take()) {
        if (piece == '\\') piece = take();
        check(value.size() < 8192, "Oversized suite string");
        value += piece;
      }
      return {Form::text, value, {}, start};
    }
    if (ch == '\'' || ch == '`' || ch == ',') {
      take();
      if (ch == ',' && (peek() == '@' || peek() == '.')) take();
      return {ch == '\'' ? Form::quote : Form::opaque, {}, {read(depth + 1)}, start};
    }
    if (ch == '|') {
      take();
      std::string value;
      for (auto piece = take(); piece != '|'; piece = take()) {
        if (piece == '\\') piece = take();
        value += piece;
      }
      return {Form::opaque, value, {}, start};
    }
    if (ch == '#') {
      take();
      const auto dispatch = take();
      if (dispatch == '(') return sequence(Form::vector, start, depth);
      if (dispatch == '*') return {Form::bits, token(), {}, start};
      if (dispatch == '\\') {
        auto value = std::string(1, take());
        value += token();
        return {Form::character, value, {}, start};
      }
      if (dispatch == ':' || dispatch == '=') return {Form::opaque, token(), {}, start};
      if (dispatch == '.' || dispatch == '\'') return {Form::opaque, {}, {read(depth + 1)}, start};
      if (dispatch == '+' || dispatch == '-') return {Form::opaque, {}, {read(depth + 1), read(depth + 1)}, start};
      if ((dispatch == 'c' || dispatch == 'C') && peek() == '(') {
        take();
        return sequence(Form::complex, start, depth);
      }
      if (dispatch == 'b' || dispatch == 'B' || dispatch == 'o' || dispatch == 'O' ||
          dispatch == 'x' || dispatch == 'X') {
        const auto number = token();
        const bool negative = number.starts_with('-');
        const auto digits = number.substr(negative || number.starts_with('+'));
        std::uint64_t value = 0;
        const auto radix = (dispatch == 'b' || dispatch == 'B') ? 2 : (dispatch == 'o' || dispatch == 'O') ? 8 : 16;
        const auto converted = std::from_chars(digits.data(), digits.data() + digits.size(), value, radix);
        if (converted.ec == std::errc() && converted.ptr == digits.data() + digits.size())
          return {Form::atom, (negative ? "-" : "") + std::to_string(value), {}, start};
        return {Form::opaque, {}, {}, start};
      }
      auto tail = token();
      if (peek() == '(') {
        take();
        auto node = sequence(Form::opaque, start, depth);
        return node;
      }
      return {Form::opaque, tail, {}, start};
    }
    const auto value = token();
    check(!value.empty(), "Unexpected delimiter in suite");
    return {Form::atom, upper(value), {}, start};
  }
};

std::optional<J> integer_value(std::string token) {
  if (!digit_token(token) || token.size() > 48) return {};
  if (token.starts_with('+')) token.erase(0, 1);
  const auto negative = token.starts_with('-');
  const auto start = token.find_first_not_of('0', negative);
  if (start == token.npos) return J(0);
  token = (negative ? "-" : "") + token.substr(start);
  std::int64_t value = 0;
  const auto result = std::from_chars(token.data(), token.data() + token.size(), value);
  if (result.ec == std::errc() && value >= -exact_limit && value <= exact_limit) return J(Json::Int64(value));
  return object({{"integer", token}});
}

bool data_name(const std::string &name) {
  return !name.empty() && name.size() <= 48 &&
      name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") == name.npos &&
      name != "." && !digit_token(name);
}

J cons_value(const J &first, const J &second) {
  if (second.isNull() || (second.isObject() && second.isMember("list"))) {
    auto items = array({first});
    if (!second.isNull()) for (const auto &value : second["list"]) items.append(value);
    return object({{"list", items}});
  }
  return object({{"pair", array({first, second})}});
}

bool integer(const J &value) {
  return value.isIntegral() || (value.isObject() && value.isMember("integer"));
}
bool real(const J &value) {
  return integer(value) || (value.isObject() && value.isMember("ratio"));
}
std::string character_list(const std::string &value) {
  std::string out;
  for (const unsigned char ch : value) out += " (code-char " + std::to_string(ch) + ")";
  return "(coerce (list" + out + ") 'string)";
}

std::string quote_symbol(const J &value, bool keyword) {
  const auto name = value.asString();
  check(data_name(name), "Non-transport symbol");
  return "(intern " + character_list(name) + (keyword ? " :keyword)" : " :groundwork-data)");
}
}

std::vector<Form> read_forms(const std::string &source) {
  Reader reader{source};
  std::vector<Form> forms;
  reader.trivia();
  while (reader.offset < source.size()) {
    forms.push_back(reader.read());
    reader.trivia();
  }
  return forms;
}

std::optional<J> literal(const Form &form, bool quoted) {
  if (form.kind == Form::opaque) return {};
  if (form.kind == Form::quote)
    return quoted ? std::optional<J>() : literal(form.arguments.front(), true);
  if (form.kind == Form::text) {
    if (form.token.size() <= 160 && std::ranges::all_of(form.token, [](unsigned char c) { return c > 0 && c < 128; }))
      return J(form.token);
    return {};
  }
  if (form.kind == Form::bits) {
    if (form.token.size() <= 64 && form.token.find_first_not_of("01") == form.token.npos)
      return object({{"bits", form.token}});
    return {};
  }
  if (form.kind == Form::character) {
    static const std::map<std::string,int> names{{"SPACE",32},{"NEWLINE",10},{"LINEFEED",10},
        {"TAB",9},{"PAGE",12},{"RETURN",13},{"RUBOUT",127},{"BACKSPACE",8}};
    if (form.token.size() == 1 && static_cast<unsigned char>(form.token[0]) < 128)
      return object({{"char", static_cast<unsigned char>(form.token[0])}});
    const auto key = upper(form.token);
    if (names.contains(key)) return object({{"char", names.at(key)}});
    return {};
  }
  if (form.kind == Form::atom) {
    const auto &name = form.token;
    if (name == "NIL") return J();
    if (name == "T") return J(true);
    if (const auto number = integer_value(name)) return number;
    if (const auto slash = name.find('/'); slash != name.npos && digit_token(name.substr(0, slash)) &&
        digit_token(name.substr(slash + 1))) {
      const auto &num = integer_value(name.substr(0, slash));
      const auto &den = integer_value(name.substr(slash + 1));
      if (!num || !den || !num->isIntegral() || !den->isIntegral() || den->asInt64() <= 0) return {};
      const auto divisor = std::gcd(num->asInt64(), den->asInt64());
      const auto p = num->asInt64() / divisor, q = den->asInt64() / divisor;
      return q == 1 ? J(Json::Int64(p)) : object({{"ratio", array({J(Json::Int64(p)), J(Json::Int64(q))})}});
    }
    if (name.starts_with(':') && data_name(name.substr(1))) return object({{"keyword", name.substr(1)}});
    if (quoted && data_name(name) && name.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ") != name.npos &&
        (name.front() < '0' || name.front() > '9') &&
        !(name.size() > 1 && (name.front() == '-' || name.front() == '+') && std::isdigit(name[1])))
      return object({{"symbol", name}});
    return {};
  }
  if (form.arguments.size() > 32 || (form.kind == Form::list && !quoted)) return {};
  auto items = array();
  for (std::size_t i = 0; i < form.arguments.size(); ++i) {
    const auto &item = form.arguments[i];
    if (form.kind == Form::list && item.kind == Form::atom && item.token == ".") {
      if (!i || i + 2 != form.arguments.size()) return {};
      auto tail = literal(form.arguments.back(), true);
      if (!tail) return {};
      for (auto index = items.size(); index > 0;) *tail = cons_value(items[--index], *tail);
      return tail;
    }
    const auto val = literal(item, true);
    if (!val) return {};
    items.append(*val);
  }
  if (form.kind == Form::vector) return object({{"vector", items}});
  if (form.kind == Form::complex) {
    if (items.size() != 2 || !real(items[0]) || !real(items[1])) return {};
    if (items[1] == 0) return items[0];
    return object({{"complex",items}});
  }
  return items.empty() ? J() : object({{"list", items}});
}

std::optional<J> static_value(const Form &form, const Bindings &bindings) {
  if (form.kind == Form::atom && bindings.contains(form.token)) return bindings.at(form.token);
  if (form.kind != Form::list) return literal(form);
  const auto &children = form.arguments;
  if (children.empty()) return J();
  const auto &op = children.front();
  if (op.kind != Form::atom || children.size() > 33) return {};
  if (op.token == "QUOTE" && children.size() == 2) return literal(children[1], true);
  if (op.token != "LIST" && op.token != "VECTOR" && op.token != "CONS" &&
      op.token != "LIST*" && op.token != "MAKE-ARRAY") return {};
  auto args = array();
  for (std::size_t i = 1; i < children.size(); ++i) {
    const auto value = static_value(children[i], bindings);
    if (!value) return {};
    args.append(*value);
  }
  if (op.token == "LIST") return args.empty() ? J() : object({{"list", args}});
  if (op.token == "VECTOR") return object({{"vector", args}});
  if (op.token == "CONS" && args.size() == 2) return cons_value(args[0], args[1]);
  if (op.token == "LIST*" && !args.empty()) {
    auto index = args.size();
    auto tail = args[--index];
    while (index) tail = cons_value(args[--index], tail);
    return tail;
  }
  if (op.token == "MAKE-ARRAY" && (args.size() == 3 || args.size() == 5) &&
      args[0].isUInt() && args[0].asUInt() <= 32) {
    auto options = object();
    for (unsigned i = 1; i < args.size(); i += 2) {
      if (!args[i].isObject() || !args[i].isMember("keyword")) return {};
      const auto key = args[i]["keyword"].asString();
      if (options.isMember(key)) return {};
      options[key] = args[i+1];
    }
    const auto &initial = static_cast<const J &>(options)["INITIAL-CONTENTS"];
    const auto &type = static_cast<const J &>(options)["ELEMENT-TYPE"];
    if (!initial.isObject() || !initial.isMember("list") || initial["list"].size() != args[0].asUInt()) return {};
    if (options.size() == 1) return object({{"vector", initial["list"]}});
    const auto &items = initial["list"];
    if (type == object({{"symbol","BIT"}}) &&
        std::ranges::all_of(items, [](const J &v) { return v.isInt() && (v.asInt() == 0 || v.asInt() == 1); })) {
      std::string bits;
      for (const auto &item : items) bits += item.asInt() ? '1' : '0';
      return object({{"bits",bits}});
    }
    if ((type == object({{"symbol","CHARACTER"}}) || type == object({{"symbol","STANDARD-CHAR"}})) &&
        std::ranges::all_of(items, [](const J &v) { return v.isObject() && v.isMember("char"); })) {
      std::string text;
      for (const auto &item : items) text += static_cast<char>(item["char"].asUInt());
      return J(text);
    }
  }
  return {};
}

std::string lisp_value(const J &value) {
  if (value.isNull()) return "nil";
  if (value.isBool() && value.asBool()) return "t";
  if (value.isIntegral()) return value.asString();
  if (value.isString()) return character_list(value.asString());
  check(value.isObject() && value.size() == 1, "Unsupported generated oracle value");
  const auto tag = value.getMemberNames().front();
  const auto &body = value[tag];
  if (tag == "integer" && digit_token(body.asString())) return body.asString();
  if (tag == "char") return "(code-char " + body.asString() + ")";
  if (tag == "symbol") return quote_symbol(body, false);
  if (tag == "keyword") return quote_symbol(body, true);
  if (tag == "bits" && body.asString().find_first_not_of("01") == std::string::npos) return "#*" + body.asString();
  const std::map<std::string,std::string> constructors{{"list","list"},{"vector","vector"},
      {"pair","cons"},{"ratio","/"},{"complex","complex"}};
  check(constructors.contains(tag) && body.isArray(), "Unsupported generated Lisp tag");
  std::string code = "(" + constructors.at(tag);
  for (const auto &entry : body) code += " " + lisp_value(entry);
  return code + ")";
}

std::string shape(const J &value) {
  if (value.isNull()) return "nil";
  if (value.isBool()) return "boolean";
  if (value.isString()) return "string";
  if (value.isIntegral()) return "integer";
  if (value.isObject() && value.size() == 1) return value.getMemberNames().front();
  return "unsupported";
}
}
