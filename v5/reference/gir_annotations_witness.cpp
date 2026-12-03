#include "gir_annotations.hpp"
#include <algorithm>
#include <charconv>
#include <regex>

namespace gir_annotation {
namespace {
const std::string quoted = R"lit("[^"\\\r\n\x00-\x1f]*")lit";
constexpr auto example_format = "explicit_literal_c_arguments_and_counted_string_array";

bool string_value_type(const J &role) {
  return role["gir_type"] == "utf8" ||
      (role["array"]["c_array"] == true && role["array"]["element_gir_type"] == "guint8" &&
       role["array"]["termination"]["value"] == true && role["array"]["length_index"]["status"] != "explicit");
}

bool literal_input_role(const J &role, const J &value) {
  if (role["direction"]["value"] != "in") return false;
  if (value.isString()) return string_value_type(role);
  const auto type = role["gir_type"].asString();
  if (type == "gint" || type == "gint32" || type == "int") return value.isInt();
  if (type == "glong" || type == "gint64" || type == "gssize") return value.isInt64();
  if (type == "guint" || type == "guint32") return value.isUInt();
  if (type == "gulong" || type == "guint64" || type == "gsize") return value.isUInt64();
  return false;
}

J literal_arguments(const std::string &input) {
  static const std::regex token("^(?:" + quoted + "|-?(?:0|[1-9][0-9]{0,17}))");
  auto result = array();
  std::string rest = input;
  while (!rest.empty()) {
    const auto first = rest.find_first_not_of(" \t\r\n");
    if (first == rest.npos) return result;
    rest.erase(0,first);
    std::smatch match;
    if (!std::regex_search(rest,match,token)) return {};
    result.append(parse(match[0].str()));
    rest.erase(0,match[0].length());
    const auto after = rest.find_first_not_of(" \t\r\n");
    if (after == rest.npos) return result;
    if (rest[after] != ',' || rest.find_first_not_of(" \t\r\n",after+1) == rest.npos) return {};
    rest.erase(0,after+1);
  }
  return result;
}

std::size_t count_word(const std::string &word) {
  const Strings words{"zero","one","two","three","four","five","six","seven","eight","nine","ten","eleven","twelve"};
  const auto found = std::find(words.begin(),words.end(),word);
  if (found != words.end()) return found - words.begin();
  unsigned result = 0;
  const auto read = std::from_chars(word.data(),word.data()+word.size(),result);
  return read.ec == std::errc{} && read.ptr == word.data()+word.size() && result <= 16 ? result : 99;
}
}

J extract_witnesses(const J &annotation, const std::string &symbol) {
  auto witnesses = array();
  if (!identifier(symbol) || annotation["throws"]["value"] == true) return witnesses;
  const auto &return_role = annotation["return"];
  if (return_role["array"]["element_gir_type"] != "utf8" ||
      return_role["array"]["termination"]["value"] != true ||
      return_role["ownership"]["value"] != "full" ||
      return_role["array"]["length_index"]["status"] == "explicit")
    return witnesses;
  const auto text = annotation["doc"]["value"].asString();
  if (text.size() > 32768) return witnesses;
  const std::string item = "(?:`" + quoted + "`|" + quoted + ")";
  const std::regex example("(?:(?:As an example, |For example, )the result of |The result of )`(" +
      symbol + ")[[:space:]]*\\(([^\\n`]*)\\)`[[:space:]]+is an array[[:space:]]+containing the[[:space:]]+"
      "([a-z]+|[0-9]{1,2})[[:space:]]+strings?[[:space:]]+(" + item +
      "(?:(?:,[[:space:]]*(?:and[[:space:]]+)?|[[:space:]]+and[[:space:]]+)" + item + "){0,15})\\.");
  const std::regex str(quoted);
  for (std::sregex_iterator it(text.begin(),text.end(),example), end; it != end; ++it) {
    const auto &match = *it;
    const auto arguments = literal_arguments(match[2]);
    if (!arguments.isArray() || arguments.size() != annotation["parameters"].size()) continue;
    bool valid = true;
    for (Json::ArrayIndex i = 0; i < arguments.size(); ++i)
      valid &= literal_input_role(annotation["parameters"][i],arguments[i]);
    if (!valid) continue;
    auto expected = array();
    const auto literal_results = match[4].str();
    for (std::sregex_iterator s(literal_results.begin(),literal_results.end(),str); s != end; ++s)
      expected.append(parse(s->str()));
    if (count_word(match[3]) != expected.size()) continue;
    const auto pos = static_cast<std::size_t>(match.position());
    witnesses.append(object({{"kind",example_format},{"symbol",symbol},{"arguments",arguments},
        {"expected_return",expected},{"supplier_statement",match.str()},
        {"doc_text_line",Json::UInt64(std::count(text.begin(),text.begin()+pos,'\n')+1)},
        {"doc_location",annotation["doc"]["location"]},{"status","documented_unexecuted"}}));
    if (witnesses.size() == 16) break;
  }
  return witnesses;
}
}
