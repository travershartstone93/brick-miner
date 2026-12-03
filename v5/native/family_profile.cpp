#include "family_batch.hpp"
#include "sqlite_projection.hpp"
#include "bundle.hpp"
#include "migration_reports.hpp"
#include <algorithm>
#include <regex>
#include <sstream>
#include <cstdio>
#include <tuple>

namespace v5 {
namespace {
J profile(std::string id, const char *description, const char *kind,
          const char *shape, const char *family) {
  return object({{"id",id},{"description",description},{"reference",kind},
      {"output",shape},{"category",family}});
}

J date_profile(const std::string &name) {
  // Infer quantities from the words of the declaration, without a callable allow-list.
  const std::regex relation(R"(^dayOf([A-Z][a-z]+)$)"), extent(R"(^daysIn([A-Z][a-z]+)$)");
  std::smatch match;
  if (std::regex_match(name,match,relation)) {
    if (match[1] == "Week")
      return profile("gregorian_iso_weekday","Return the ISO weekday number for each strict Gregorian YYYY-MM-DD record, with Monday equal to 1.","weekday","integers","mathematics_science");
    if (match[1] == "Year")
      return profile("gregorian_ordinal_day","Return the one-based day of the Gregorian year for each strict YYYY-MM-DD record.","ordinal","integers","mathematics_science");
  }
  if (std::regex_match(name,match,extent)) {
    if (match[1] == "Month")
      return profile("gregorian_month_day_count","Return the number of days in the Gregorian month for each strict YYYY-MM-DD record.","month-days","integers","mathematics_science");
    if (match[1] == "Year")
      return profile("gregorian_year_day_count","Return the number of days in the Gregorian year for each strict YYYY-MM-DD record.","year-days","integers","mathematics_science");
  }
  return {};
}


std::string encoded(const std::string &raw) {
  constexpr char hex[] = "0123456789abcdef";
  std::string result;
  result.reserve(raw.size() * 2);
  for (const unsigned char c : raw) {
    result += hex[c >> 4];
    result += hex[c & 15];
  }
  return result;
}

std::string decoded(const std::string &hex) {
  check(hex.size() % 2 == 0,"Invalid hex observation length");
  const auto digit = [](char c) {
    if (c >= '0' && c <= '9')
      return c - '0';
    check(c >= 'a' && c <= 'f',"Unexpected hex observation digit");
    return c - 'a' + 10;
  };
  std::string result;
  result.reserve(hex.size() / 2);
  for (size_t i=0; i<hex.size(); i+=2)
    result += static_cast<char>(16 * digit(hex[i]) + digit(hex[i+1]));
  return result;
}



J probe(const J &in, const J &out, bool rejected = false) {
  std::string file;
  for (const auto &s : in)
    file += s.asString() + "\n";
  return object({{"records",in},{"input",encoded(file)},{"json",out},
      {"reject",rejected}});
}

bool leap(int year) { return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0); }

int month_length(int year, int month) {
  static constexpr int lengths[] = {31,28,31,30,31,30,31,31,30,31,30,31};
  return lengths[month-1] + (month == 2 && leap(year));
}

int measure_date(const std::string &kind, int year, int month, int day) {
  auto ordinal = day;
  for (int m = 1; m < month; ++m)
    ordinal += month_length(year,m);
  if (kind == "ordinal")
    return ordinal;
  if (kind == "year-days")
    return 365 + leap(year);
  if (kind == "month-days")
    return month_length(year,month);
  check(kind == "weekday", "Unknown Gregorian reference");
  const auto before = year - 1;
  // Proleptic Gregorian 0001-01-01 is Monday. The leap-day count is independent of Qt.
  return (365 * before + before/4 - before/100 + before/400 + ordinal - 1)%7 + 1;
}

J date_cases(const std::string &kind) {
  J result = array();
  auto one = [&](const std::vector<std::tuple<int,int,int>> &points) {
    auto input = array(), expected = array();
    for (const auto &[y,m,d] : points) {
      char iso[16]{};
      std::snprintf(iso,sizeof(iso),"%04d-%02d-%02d",y,m,d);
      input.append(iso);
      expected.append(measure_date(kind,y,m,d));
    }
    result.append(probe(input,expected));
  };
  one({});
  one({{1,1,1}});
  for (const auto year : {1582,1899,1900,1999,2000,2004,2100,2400,9999})
    one({{year,1,1},{year,2,28},{year,2,month_length(year,2)},
         {year,3,1},{year,7,17},{year,12,31}});
  for (const auto *bad : {"0000-01-01","1900-02-29","2020-13-01","2020-02-30",
                          "2020-1-01","2020-01-00"," 2020-01-01","2020-01-01Z"})
    result.append(probe(array({"2020-01-01",bad}),J(),true));
  return result;
}

void permutations(std::vector<std::string> &work, size_t begin,
                  std::set<std::vector<std::string>> &out) {
  if (begin == work.size()) {
    out.insert(work);
    return;
  }
  for (auto i = begin; i < work.size(); ++i) {
    std::swap(work[i],work[begin]);
    permutations(work,begin+1,out);
    std::swap(work[i],work[begin]);
  }
}

J iterator_cases(const std::string &kind) {
  auto result = array();
  for (auto input : {Strings{},Strings{"a"},Strings{"a","b","a"},Strings{"a","b","c"},
                     Strings{"b","a","c"},Strings{"c","b","a"},Strings{"z","z","z"},
                     Strings{"abc","ab","a","abc"},Strings{"k","k","m","a"},
                     Strings{"a", "Z", "B", "b"}, Strings{"0","A","9","AA","a"}}) {
    auto expected = array();
    if (kind == "ascending") {
      bool ok = true;
      for (size_t i = 1; i < input.size(); ++i)
        ok = ok && !(input[i] < input[i-1]);
      expected.append(ok ? 1 : 0);
    } else {
      auto copy = input;
      std::set<Strings> ordered;
      permutations(copy,0,ordered);
      const auto at = ordered.find(input);
      if (kind == "next")
        expected = string_array(std::next(at) == ordered.end() ? *ordered.begin() : *std::next(at));
      else
        expected = string_array(at == ordered.begin() ? *ordered.rbegin() : *std::prev(at));
    }
    result.append(probe(string_array(input),expected));
  }
  return result;
}

Strings lexical_inputs() {
  Strings values{"","a","A","0"," aA "," a\t A ","  x  y  ", "aba","ABC","zZA",
                 std::string("n\0N",3),std::string("p\x01" "Q",3),"!~","\t"};
  const std::string alphabet = "aB0 \t!";
  for (char first : alphabet)
    for (char second : alphabet)
      values.push_back(std::string{first,second});
  return values;
}

std::string byte_model(const std::string &input, const std::string &kind) {
  if (kind == "identity")
    return input;
  if (kind == "hex")
    return encoded(input);
  if (kind == "reverse")
    return std::string(input.rbegin(),input.rend());
  auto blank = [](char c) { return c == ' ' || (c >= '\t' && c <= '\r'); };
  if (kind == "trim" || kind == "collapse") {
    auto begin = std::find_if_not(input.begin(),input.end(),blank);
    auto end = std::find_if_not(input.rbegin(),input.rend(),blank).base();
    if (begin >= end)
      return {};
    std::string text;
    for (; begin != end; ++begin)
      if (kind == "trim" || !blank(*begin))
        text += *begin;
      else if (text.back() != ' ')
        text += ' ';
    return text;
  }
  std::string text = input;
  for (auto &c : text)
    if (kind == "lower" && c >= 'A' && c <= 'Z')
      c += 'a' - 'A';
    else if (kind == "upper" && c >= 'a' && c <= 'z')
      c -= 'a' - 'A';
  return text;
}

Json::UInt64 position_model(const Strings &input, const std::string &kind) {
  if (input.empty())
    return 0;
  if (kind == "minimum" || kind == "maximum") {
    std::size_t at = 0;
    for (std::size_t i=1; i<input.size(); ++i)
      if (kind == "minimum" ? input[i] < input[at] : input[i] > input[at])
        at = i;
    return at;
  }
  for (std::size_t i=1; i<input.size(); ++i) {
    if (kind == "ascending-prefix" && input[i] < input[i-1])
      return i;
    if (kind == "heap-prefix" && input[i] > input[(i-1)/2])
      return i;
    if (kind == "equal-neighbors" && input[i] == input[i-1])
      return i-1;
  }
  return input.size();
}

J hypotheses(const std::string &form) {
  if (form == "bytearray-transform")
    return array({
        profile("identity_text_records","Identity on stored text records.","identity","strings","algorithms"),
        profile("ascii_lowercase_records","Map ASCII uppercase letters to lowercase independently in each byte record.","lower","strings","algorithms"),
        profile("ascii_uppercase_records","Map ASCII lowercase letters to uppercase independently in each byte record.","upper","strings","algorithms"),
        profile("reverse_record_bytes","Reverse the bytes in each text record independently.","reverse","strings","algorithms"),
        profile("trim_ascii_edge_whitespace","Remove leading and trailing ASCII whitespace independently in each record.","trim","strings","algorithms"),
        profile("collapse_ascii_whitespace_records","Trim ASCII whitespace at both ends of each record and replace each internal run with one space.","collapse","strings","algorithms"),
        profile("hex_encode_byte_records","Emit two lowercase hexadecimal digits for each stored ASCII byte in each record.","hex","strings","algorithms")});
  check(form == "two-iterator-position","Unknown generic reference family");
  return array({
      profile("sequence_first_minimum_index","Return the zero-based first minimum record index under lexicographic byte order, or zero for empty input.","minimum","integers","algorithms"),
      profile("sequence_first_maximum_index","Return the zero-based first maximum record index under lexicographic byte order, or zero for empty input.","maximum","integers","algorithms"),
      profile("sequence_nondecreasing_prefix_length","Return the length of the longest nondecreasing prefix of the ordered text sequence.","ascending-prefix","integers","algorithms"),
      profile("sequence_max_heap_prefix_length","Return the length of the longest lexicographic max-heap prefix of the ordered text sequence.","heap-prefix","integers","algorithms"),
      profile("sequence_first_equal_neighbors_index","Return the zero-based start of the first adjacent pair of equal records, or the sequence length if absent.","equal-neighbors","integers","algorithms")});
}

J neutral_cases(const std::string &form, const J &meaning = {}) {
  const auto kind = meaning["reference"].asString();
  auto result = array();
  if (form == "bytearray-transform") {
    auto input = lexical_inputs();
    for (const auto &group : {Strings{},Strings{"", "Z","\t"},input}) {
      auto expected = array();
      for (const auto &s : group)
        expected.append(byte_model(s,kind));
      result.append(probe(string_array(group),meaning.isNull() ? J() : expected));
    }
  } else {
    for (const auto &c : iterator_cases("ascending")) {
      const auto &input = c["records"];
      auto expected = array({Json::Int64(position_model(strings(input),kind))});
      result.append(probe(input,meaning.isNull() ? J() : expected));
    }
    for (const auto &input : {Strings{"a","a","z","z"}, Strings{"z","b","z","a","c"},
                             Strings{"z","b","d","a","c"}, Strings{"z","z","a"},
                             Strings{"c","b","d","e","f"}, Strings{"b","a","c","a","a"}})
      result.append(probe(string_array(input),meaning.isNull() ? J() :
                           array({Json::Int64(position_model(input,kind))})));
  }
  return result;
}

J match_hypotheses(const std::string &form, const J &observation) {
  auto matches = array();
  for (const auto &model : hypotheses(form)) {
    const auto predicted = neutral_cases(form,model);
    if (predicted.size() != observation.size())
      continue;
    bool equal = true;
    for (Json::ArrayIndex i=0; i<predicted.size(); ++i)
      equal = equal && observation[i] == predicted[i]["json"];
    if (equal)
      matches.append(model);
  }
  return matches;
}

std::string adapter(const J &candidate) {
  const auto &p = candidate["profile"];
  const auto id = p["id"].asString(), symbol = candidate["symbol"].asString();
  check(std::regex_match(symbol,std::regex("[a-z][a-zA-Z0-9_]*")) &&
        std::regex_match(id,std::regex("[a-z][a-z0-9_]*")), "Unsafe adapter identity");
  if (candidate["form"] == sqlite_lifecycle_form)
    return bytes(v5_root() / "fixtures/sqlite-lifecycle-adapter.hpp") +
        (candidate["fixture"] == true ? "\n" + bytes(v5_root() / sqlite_fixture_member) : "") +
        "\nnamespace brick_miner {\ninline std::vector<std::int64_t> " + id +
        "(const std::vector<std::string>& input) {\n  return sqlite_lifecycle::observe<&" + symbol + ">(input);\n}\n}\n";
  auto start = std::string("#pragma once\n#include <cstdint>\n#include <vector>\n#include <string>\n");
  if (candidate["form"] == "two-iterator-position")
    return start + "#include <algorithm>\n#include <iterator>\nnamespace brick_miner {\n"
        "inline std::vector<std::int64_t> " + id + "(const std::vector<std::string>& input) {\n"
        "  const auto at = std::" + symbol + "(input.cbegin(), input.cend());\n"
        "  return {static_cast<std::int64_t>(std::distance(input.cbegin(),at))};\n}\n}\n";
  if (candidate["form"] == "bytearray-transform")
    return start + "#include <QtCore/qbytearray.h>\n#include <stdexcept>\nnamespace brick_miner {\n"
        "inline std::vector<std::string> " + id + R"cpp((const std::vector<std::string>& input) {
  std::vector<std::string> out;
  out.reserve(input.size());
  for (const auto& record : input) {
    for (const unsigned char c : record)
      if (c > 127) throw std::invalid_argument("expected ASCII bytes");
    const QByteArray value(record.data(),static_cast<qsizetype>(record.size()));
    const auto result = value.)cpp" + symbol + R"cpp(();
    out.emplace_back(result.constData(),static_cast<std::size_t>(result.size()));
  }
  return out;
}
}
)cpp";
  if (candidate["form"] == "two-iterator-bool") {
    start += "#include <algorithm>\nnamespace brick_miner {\n";
    if (p["output"] == "integers")
      return start + "inline std::vector<std::int64_t> " + id +
          "(const std::vector<std::string>& input) {\n  return {std::" + symbol +
          "(input.begin(), input.end()) ? 1 : 0};\n}\n}\n";
    return start + "inline std::vector<std::string> " + id +
        "(std::vector<std::string> input) {\n  std::" + symbol +
        "(input.begin(), input.end());\n  return input;\n}\n}\n";
  }
  check(candidate["form"] == "gregorian-int-getter","Unknown finite family adapter");
  start += "#include <QtCore/qdatetime.h>\n#include <stdexcept>\nnamespace brick_miner {\n";
  return start + "inline std::vector<std::int64_t> " + id +
    R"cpp((const std::vector<std::string>& records) {
  std::vector<std::int64_t> out;
  out.reserve(records.size());
  for (const auto& record : records) {
    if (record.size() != 10 || record[4] != '-' || record[7] != '-')
      throw std::invalid_argument("expected Gregorian YYYY-MM-DD");
    const auto number = [&](std::size_t start, std::size_t length) {
      int value = 0;
      for (auto i = start; i < start + length; ++i) {
        if (record[i] < '0' || record[i] > '9')
          throw std::invalid_argument("expected ASCII date digits");
        value = 10 * value + record[i] - '0';
      }
      return value;
    };
    const int year = number(0, 4);
    const QDate date(year, number(5, 2), number(8, 2));
    if (!year || !date.isValid())
      throw std::invalid_argument("invalid Gregorian date");
    out.push_back(date.)cpp" + symbol + R"cpp(());
  }
  return out;
}
}
)cpp";
}

std::string string_literal(const std::string &value) {
  static constexpr char digits[] = "0123456789abcdef";
  std::string escaped;
  for (const unsigned char c : value) {
    escaped += "\\x";
    escaped += digits[c >> 4];
    escaped += digits[c & 15];
  }
  return "std::string(\"" + escaped + "\"," + std::to_string(value.size()) + ")";
}

Strings family_sandbox(const Path &exe, const Path &writable, const Path &runtime) {
  auto argv = sandbox(exe,writable);
  if (!runtime.empty())
    argv.insert(argv.end()-1,{"--ro-bind",(runtime / "lib").string(),"/opt/brick-sqlite"});
  return argv;
}

J build_context(const Path &exe, Strings preprocessing, const J &declaration, const J &source,
                const Path &private_runtime = {}) {
  const auto dependencies = run(preprocessing,{.seconds=20,.max_output_bytes=1024*1024});
  const auto member = private_runtime.empty() ? "/" + declaration["member"].asString() :
      (private_runtime / "include/sqlite3.h").string();
  check(dependencies.find(member) != dependencies.npos &&
        digest(member) == (private_runtime.empty() ? declaration["header_sha256"] :
            source["isolated_runtime"]["exact_header_sha256"]).asString(),
        "Compiled program did not use the signed family declaration header");
  auto headers = object();
  std::istringstream contents(dependencies);
  for (std::string token; contents >> token;)
    if ((token.starts_with("/usr/") || token == member) && fs::is_regular_file(token))
      headers[token] = digest(token);
  const Path loader_path = "/lib64/ld-linux-x86-64.so.2";
  Strings loader_cmd{loader_path};
  if (!private_runtime.empty())
    append(loader_cmd,{"--library-path",private_runtime / "lib"});
  append(loader_cmd,{"--list",exe});
  const auto loader = run(loader_cmd,{.seconds=8,.probe_limits=true,.max_output_bytes=65536});
  std::istringstream rows(loader);
  const std::regex library(R"(^\s*(\S+)\s+=>\s+(/\S+)\s+\(.*$)");
  auto runtime = object();
  for (std::string row; std::getline(rows,row);) {
    std::smatch match;
    check(row.find("not found") == row.npos,"Unresolved qualification runtime dependency");
    if (!std::regex_match(row,match,library))
      continue;
    const auto path = fs::canonical(match[2].str());
    check(path.string().starts_with("/usr/lib/") ||
          (!private_runtime.empty() && path.parent_path() == private_runtime / "lib"),
          "Qualification runtime is outside pinned system packages");
    runtime[match[1].str()] = object({{"path",path.string()},{"sha256",digest(path)}});
  }
  for (const auto &p : source["runtime"]) {
    const auto path = private_runtime.empty() ? "/" + p.asString() :
        (private_runtime / "lib" / source["isolated_runtime"]["soname"].asString()).string();
    bool found = false;
    for (const auto &record : runtime)
      found = found || (record["path"] == path &&
                        record["sha256"] == source["member_sha256"][p.asString()]);
    check(found,"Program resolved a different family runtime");
  }
  auto result = object({{"system_headers",headers},{"resolved_libraries",runtime},
                 {"compiler_sha256",digest("/usr/bin/g++-15")}});
  if (!private_runtime.empty()) {
    const auto soname = source["isolated_runtime"]["soname"].asString();
    const auto alternate = run({loader_path,"--list",exe},{.seconds=8,.probe_limits=true,.max_output_bytes=65536});
    std::istringstream alternate_rows(alternate);
    Path host_library;
    for (std::string line; std::getline(alternate_rows,line);) {
      std::smatch match;
      if (std::regex_match(line,match,library) && match[1].str() == soname)
        host_library = fs::canonical(match[2].str());
    }
    check(!host_library.empty() && digest(host_library) != runtime[soname]["sha256"].asString(),
          "Host substitution control did not produce a different SQLite runtime");
    result["loader_sha256"] = digest(loader_path);
    result["host_substitution"] = object({{"verdict","rejected-different-runtime-digest"},
        {"path",host_library.string()},{"sha256",digest(host_library)}});
  }
  return result;
}

J run_direct(const Path &out, const J &p, const J &cases, const Strings &pkg,
             const J &declaration, const J &upstream, bool compare = true,
             const Path &runtime = {}) {
  const auto id = p["id"].asString();
  std::string source = R"cpp(#include "adapter.hpp"
#include <iostream>
#include <stdexcept>
#include <type_traits>
int main() {
  const auto observe = [](const std::vector<std::string>& input) {
    try {
      const auto result = brick_miner::)cpp" + id + R"cpp((input);
      std::cout << '[';
      bool first = true;
      for (const auto& v : result) {
        if (!first) std::cout << ',';
        first = false;
        const auto print_value = []<class T>(const T& value) {
          if constexpr (std::is_convertible_v<T,std::string>) {
            constexpr char hex[] = "0123456789abcdef";
            std::cout << '"';
            for (const unsigned char c : value)
              std::cout << hex[c >> 4] << hex[c & 15];
            std::cout << '"';
          } else std::cout << value;
        };
        print_value(v);
      }
      std::cout << "]\n";
)cpp";
  if (!runtime.empty())
    source += R"cpp(    } catch (const brick_miner::sqlite_lifecycle::UnsupportedCallState& refusal) {
      std::cout << "{\"state\":\"unsupported\",\"invocations\":" << refusal.invocations << "}\n";
)cpp";
  source += R"cpp(    } catch (const std::invalid_argument&) { std::cout << "null\n"; }
  };
)cpp";
  for (const auto &c : cases) {
    Strings args;
    for (const auto &input : c["records"])
      args.push_back(string_literal(input.asString()));
    source += "  observe({" + join(args,",") + "});\n";
  }
  source += "}\n";
  save(out / "client.cpp",source);
  const auto exe = probe_program(out / "direct");
  Strings argv{"g++-15","-std=c++20","-O1","-fPIC",out / "client.cpp","-o",exe};
  append(argv,flags(pkg,runtime));
  run(argv,{.seconds=80,.max_output_bytes=256*1024});
  Strings preprocess{"g++-15","-std=c++20","-fPIC","-M",out / "client.cpp"};
  append(preprocess,flags(pkg,runtime));
  auto context = build_context(exe,preprocess,declaration,upstream,runtime);
  const auto observed = run(family_sandbox(exe,{},runtime),{.seconds=8,.probe_limits=true,.max_output_bytes=128*1024});
  auto results = array();
  std::istringstream lines(observed);
  std::string line;
  while (std::getline(lines,line)) {
    auto row = parse(line);
    if (row.isArray() && p["output"] == "strings")
      for (auto &field : row)
        field = decoded(field.asString());
    results.append(row);
  }
  check(results.size() == cases.size(),"Unexpected direct observation count");
  if (compare)
    for (Json::ArrayIndex i = 0; i < results.size(); ++i)
      check(results[i] == cases[i]["json"],"Independent oracle mismatch at case " + std::to_string(i));
  return object({{"observations",results},{"binary_sha256",digest(exe)},
      {"client_sha256",sha(source)},{"cases",cases.size()},{"build",context}});
}

J ordinary(const Path &out, const Path &parent, const J &p, const J &cases,
           const J &task, const std::string &header, const J &origin,
           const J &declaration, const J &upstream, const Path &runtime = {}) {
  const auto id = p["id"].asString();
  const auto spec = spec_for("text/plain","application/json",
      object({{"outcome",id},{"parameters",object()},{"uncovered",array()}}));
  write(out / "typed-goal.json",spec);
  auto files = register_tasks(read_tree(parent),array({task}),{{id,header}},object({{id,origin}}),out);
  const auto draft = out / ".bundle";
  const auto definitions = parse(files.at("providers/contracts.json"));
  const auto row = select_binding(definitions["providers"],id,"miner_" + id,"strings",p["output"].asString());
  auto result = object();
  for (const auto *label : {"baseline","staged","removed"}) {
    const auto trial = out / label;
    const auto use_candidate = std::string_view(label) == "staged";
    if (use_candidate)
      write_tree(draft,files);
    else if (std::string_view(label) == "removed")
      write_tree(draft,remove_binding(files,row));
    auto emission = plan(std::string_view(label) == "baseline" ? parent : draft,spec,trial);
    if (std::string_view(label) != "baseline")
      fs::remove_all(draft);
    auto plans = array();
    for (const auto &option : emission["providers"])
      if (option["status"] == "complete" && option["uncovered"].empty())
        plans.append(option);
    result[label] = object({{"plans",plans.size()},{"gaps",emission["gaps"]}});
    check(emission["interpretation_errors"].empty() && emission["clarifications"].empty(),
          "Fixed typed goal rejected");
    if (!use_candidate) {
      check(plans.empty(), "Parent or exact removal unexpectedly delivers requested operation");
      continue;
    }
    check(plans.size() == 1 && plans[0u]["source"].asString().find(row["call"].asString()+"(") != std::string::npos,
          "Ordinary emitter did not select the exact binding");
    auto chain = array();
    for (const auto &step : plans[0u]["plan"]["steps"])
      chain.append(step["provider"]);
    check(chain == array({"read_lines",id,p["output"] == "integers" ? "write_numbers" : "write_texts"}),
          "Ordinary path did not use the expected readers and writer");
    const auto exe = probe_program(trial / "program");
    build_emission(plans[0u],trial,exe,"g++-15",runtime);
    Strings preprocess{"g++-15","-std=c++17","-fPIC","-M","-I",trial / "bricks",trial / "main.cpp"};
    std::set<std::string> packages;
    for (const auto &helper : load(trial / "components/helpers.json"))
      for (const auto &pkg : helper["packages"])
        packages.insert(pkg.asString());
    append(preprocess,flags({packages.begin(),packages.end()},runtime));
    result[label]["build"] = build_context(exe,preprocess,declaration,upstream,runtime);
    auto observations = array();
    for (Json::ArrayIndex i=0; i<cases.size(); ++i) {
      const auto dir = trial / ("case-" + std::to_string(i));
      const auto &c = cases[i];
      save(dir / "input",decoded(c["input"].asString()));
      if (c["reject"].asBool())
        save(dir / "output","sentinel");
      auto args = family_sandbox(exe,dir,runtime);
      append(args,{"input","output"});
      auto proc = execute(args,{.seconds=8,.probe_limits=true});
      if (c["reject"].asBool()) {
        check(proc.status == 1 && bytes(dir / "output") == "sentinel","Malformed input reached output");
        observations.append("rejected before output");
      } else {
        check(proc.status == 0 && load(dir / "output") == c["json"],
              "Independent ordinary result mismatch at case " + std::to_string(i));
        observations.append(sha(bytes(dir / "output")));
      }
    }
    result[label]["chain"] = chain;
    result[label]["binary_sha256"] = digest(exe);
    result[label]["source_sha256"] = sha(plans[0u]["source"].asString());
    result[label]["observations"] = observations;
  }
  return object({{"row",row},{"arms",result}});
}

J sqlite_trace(const J &reference, const J &prediction) {
  const auto &initial = reference["initial"];
  auto expected = array({1,initial["a_bound"],initial["b_bound"]});
  for (const auto *field : {"a_remaining","b_remaining"}) {
    const auto &rows = prediction[field];
    expected.append(Json::Int64(rows.size()));
    for (const auto &row : rows)
      expected.append(row);
  }
  return expected;
}

void qualify_sqlite_lifecycle(const J &batch, const J &candidate, const J &source,
                              const J &material, const Path &out) {
  const bool documented = batch["dispatch_schema"] == sqlite_dispatch_schema;
  const bool development = batch["development_controls"].asBool();
  const bool compare_behavior = batch["freeze"].isMember("sqlite_behavior_baseline");
  check(documented ? candidate["safety"].isObject() && candidate["fixture"] == development :
        development && batch["freeze"].isMember("sqlite_lifecycle_control") && candidate["symbol"] == "sqlite3_reset",
        "SQLite lifecycle execution requires a documented call or the authorized prepared control");
  check(development || compare_behavior,"Scored SQLite qualification requires a frozen behavior baseline");
  const auto runtime = bind_sqlite_family_runtime(source,material,out);
  auto p = candidate["profile"];
  auto header = adapter(candidate);
  const auto reference = sqlite_lifecycle_reference(load(v5_root() / "fixtures/sqlite-records.json"));
  Strings rows;
  for (const auto &value : reference["rows"])
    rows.push_back(value.asString());
  const auto forward = string_array(rows);
  std::reverse(rows.begin(),rows.end());
  const auto reversed = string_array(rows);
  auto exhausted = array();
  for (const auto &value : reference["rows"])
    if (value.asInt64() < reference["initial"]["a_bound"].asInt64())
      exhausted.append(value.asString());
  const auto refused = object({{"state","unsupported"},{"invocations",0}});
  const auto neutral = array({probe(forward,{}),probe(reversed,{}),probe(exhausted,{},true)});
  save(out / "adapter.hpp",header);
  write(out / "reference.json",reference);
  const auto observations = run_direct(out,p,neutral,{"sqlite3"},candidate,source,false,runtime);
  write(out / "standalone.json",observations);
  const auto &actual = observations["observations"];
  auto predictions = object(), matched = array();
  const auto &models = reference["predictions"];
  for (const auto &name : models.getMemberNames()) {
    const auto trace = sqlite_trace(reference,models[name]);
    predictions[name] = trace;
    if (dump(trace) == dump(actual[0u]) && dump(trace) == dump(actual[1u]))
      matched.append(name);
  }
  write(out / "inference.json",object({{"model",reference["model"]},{"predictions",predictions},
      {"observed",actual},{"matching",matched},{"reference_sha256",digest(out / "reference.json")}}));
  check(matched.size() == 1 && matched[0u] != "incorrect_shared_reset" &&
        dump(actual[2u]) == dump(refused),"SQLite traces were ambiguous, faulty or did not establish state refusal");
  check(documented || matched[0u] == "rewind_preserve_binding","Prepared SQLite control did not preserve its binding");
  const auto kind = matched[0u].asString();
  const auto expected = predictions[kind];
  const auto cases = array({probe(forward,expected),probe(reversed,expected),probe(exhausted,{},true)});
  write(out / "cases.json",cases);
  if (compare_behavior) {
    const auto capability = "sqlite_statement_" + kind;
    // Documented development declarations have their own test-only IDs.
    // Their identities must never decide novelty or collide in a replay.
    p["id"] = development ? "sqlite_statement_development_" + candidate["symbol"].asString() :
        capability;
    p["description"] = kind == "unchanged_cursor" ?
        "Observe unchanged read cursors and bindings in a private in-memory database." :
        kind == "rewind_preserve_binding" ?
        "Observe a read-statement rewind with its binding retained and a second cursor unaffected in a private in-memory database." :
        "Observe a read-statement rewind with its binding cleared and a second cursor unaffected in a private in-memory database.";
    auto resolved = candidate;
    resolved["profile"] = p;
    header = adapter(resolved);
    save(out / "adapter.hpp",header);
    const auto repeated = run_direct(out,p,neutral,{"sqlite3"},candidate,source,false,runtime);
    check(dump(repeated["observations"]) == dump(actual),"Named SQLite adapter changed the observed behavior");
    write(out / "standalone.json",repeated);
  }
  const auto id = p["id"].asString();
  const auto task = object({{"id",id},{"meaning",p["description"]},{"from","strings"},{"to",p["output"]},
      {"packages",array({"sqlite3"})},{"args",object()}});
  const auto origin = object({{"source_id",source["id"]},{"archive_sha256",source["sha256"]},
      {"revision",source["version"]},{"declaration_sha256",compact_hash(candidate)},
      {"implementation_sha256",sha(header)}});
  write(out / "provenance.json",origin);
  write(out / "integration.json",ordinary(out,Path(batch["parent"].asString()) / "bundle",p,cases,task,
                                           header,origin,candidate,source,runtime));
  auto result = object({{"disposition",compare_behavior ? "ordinary-lifecycle-observed" :
      kind == "unchanged_cursor" ? "development-observed-no-effect" : "prepared-control-passed"},
      {"profile",p},{"source",source},{"task",task},{"capability",id},
      {"declaration",candidate},{"observed_meaning",kind},
      {"ordinary_case_count",cases.size()},{"direct_case_count",neutral.size()},{"state_refusal",refused},
      {"new_distinct_capabilities",0},{"qualification_credit",0}});
  if (compare_behavior)
    result["behavior"] = sqlite_observed_behavior(out,result,development);
  write(out / "result.json",result);
}
} // namespace

J family_profile(const J &declaration) {
  const auto form = declaration["form"].asString(), doc = declaration["upstream"].asString();
  if (form == sqlite_projection_form)
    return object({{"id",sqlite_projection_profile},{"mode","prepared-read-only-trial"},
        {"jobs",array({typed_rows_job,typed_emission_job})},{"publication",false}});
  if (form == sqlite_lifecycle_form) {
    auto prepared = profile("sqlite_statement_development_trace",
        "Observe one scoped read-statement transition and the untouched cursor in an in-memory database.",
        "ordered-bound-integer-statement/1","integers","files_storage");
    prepared["mode"] = "sqlite-statement-observation";
    prepared["preparation_control"] = !declaration.isMember("safety") || declaration["fixture"] == true;
    return prepared;
  }
  if (form == "bytearray-transform" || form == "two-iterator-position")
    return object({{"mode","blind-observation"},{"id","family_observation"},
        {"output",form == "bytearray-transform" ? "strings" : "integers"}});
  if (form == "gregorian-int-getter") {
    auto control = date_profile(declaration["symbol"].asString());
    if (!control.isNull())
      control["preparation_control"] = true;
    return control;
  }
  if (form != "two-iterator-bool")
    return {};
  const auto has = [&](const std::string &term) { return doc.find(term) != doc.npos; };
  const bool ordering = has("dictionary") && has("permutation") && has("ordering");
  J control;
  if (ordering && has("next") && has("wrapped to first"))
    control = profile("next_lexicographic_permutation","Return the next lexicographic permutation of the complete text sequence, wrapping to the first.","next","strings","algorithms");
  else if (ordering && has("previous") && has("wrapped to last"))
    control = profile("previous_lexicographic_permutation","Return the previous lexicographic permutation of the complete text sequence, wrapping to the last.","previous","strings","algorithms");
  else if (has("sequence") && has("elements are sorted") && has("false otherwise") && !has("functor"))
    control = profile("is_nondecreasing_sequence","Return one integer flag for whether the complete text sequence is in nondecreasing lexicographic order.","ascending","integers","algorithms");
  if (!control.isNull())
    control["preparation_control"] = true;
  return control;
}

void qualify_family_declaration(const J &batch, const std::string &name, const Path &out) {
  const auto &candidate = batch["candidates"][name];
  auto p = candidate["profile"];
  const auto family_id = candidate["family"].asString(), form = candidate["form"].asString();
  const auto &inventory = batch["inventory"];
  const auto found = std::find_if(inventory.begin(),inventory.end(),[&](const J &item) {
    return item["source"]["id"] == family_id;
  });
  const bool sqlite_control = form == sqlite_lifecycle_form && (batch["dispatch_schema"] == sqlite_dispatch_schema ||
      (batch["development_controls"] == true && batch["freeze"].isMember("sqlite_lifecycle_control")));
  check(found != inventory.end() && ((*found)["source"]["runtime_state"] == "matched" || sqlite_control) &&
        std::count((*found)["declarations"].begin(),(*found)["declarations"].end(),candidate) == 1 &&
        p == family_profile(candidate) && !p.isNull(),"Invalid family candidate in worker");
  const auto &source = (*found)["source"];
  check(digest(source["archive"].asString()) == source["sha256"].asString(),"Unapproved family worker archive");
  auto material = family_member_bytes(source,out / "notices");
  if (batch["dispatch_schema"] == sqlite_dispatch_schema) {
    const bool fixture = batch["development_controls"].asBool();
    if (fixture)
      material[sqlite_fixture_member] = bytes(v5_root() / sqlite_fixture_member);
    const auto rows = sqlite_dispatch_declarations(source,material,fixture);
    auto recorded = candidate;
    recorded.removeMember("job");
    check(std::count_if(rows.begin(),rows.end(),[&](const J &row) { return dump(row) == dump(recorded); }) == 1 &&
          recorded["disposition"] == "scheduled","Documented SQLite call did not rebind to the exact approved declaration");
  } else
    check_scoped_declaration(source,material,candidate,batch["development_controls"].asBool());
  const auto member = candidate["member"].asString(), content = material[member].asString();
  const auto line = candidate["line"].asUInt();
  auto at = std::size_t{0};
  for (auto i=1u; i<line && at!=content.npos; ++i) {
    at = content.find('\n',at);
    if (at!=content.npos) ++at;
  }
  if (at != content.npos)
    at += candidate["column"].asUInt();
  check(line && at!=content.npos && sha(content) == candidate["header_sha256"].asString() &&
        content.compare(at,candidate["signature"].asString().size(),candidate["signature"].asString()) == 0 &&
        (candidate["upstream"].asString().empty() ||
         content.rfind(candidate["upstream"].asString(),at) != content.npos),
        "Declaration or documentation crossed its pinned archive");
  if (sqlite_control) {
    qualify_sqlite_lifecycle(batch,candidate,source,material,out);
    return;
  }
  const auto pkg = family_id == "qtcore" ? Strings{"Qt6Core"} : Strings{};
  auto code = adapter(candidate);
  J cases;
  if (p["mode"] == "blind-observation") {
    const auto pure = out / "observation";
    save(pure / "adapter.hpp",code);
    const auto probe_set = neutral_cases(form);
    auto observed = run_direct(pure,p,probe_set,pkg,candidate,source,false);
    const auto which = match_hypotheses(form,observed["observations"]);
    write(out / "inference.json",object({{"signature_family",form},{"inputs",probe_set},
        {"observed",observed},{"hypotheses",hypotheses(form)},{"matching",which}}));
    check(which.size() == 1,"Neutral independent observations do not distinguish one supported meaning");
    p = which[0u];
    const auto key = p["id"].asString();
    check(key != "identity_text_records","Identity is a composition primitive already supplied by the ordinary route");
    check(p["reference"] != "ascending-prefix","Inferred boundary is a variant of the prepared sortedness control");
    const auto raw = load(Path(batch["parent"].asString()) / "bundle/providers/contracts.json");
    const auto archived = load(runs / family_detached_review);
    std::set<std::string> aliases{key};
    if (p["reference"] == "trim")
      aliases.insert("trim_lines");
    const auto known = [&](const J &name) { return aliases.contains(name.asString()); };
    check(std::none_of(raw["providers"].begin(),raw["providers"].end(),
                       [&](const J &row) { return known(row["id"]); }) &&
          std::none_of(archived["active_bindings"].begin(),archived["active_bindings"].end(),
                       [&](const J &row) {
                         return (row["disposition"] == "detached-current-parent" || row["disposition"] == "isolated-stage") &&
                             known(row["binding"]["key"]["binding_id"]);
                       }),
          "Inferred semantic meaning is already present in the live or prior detached inventory");
    auto resolved = candidate;
    resolved["profile"] = p;
    code = adapter(resolved);
    cases = neutral_cases(form,p);
  } else {
    check(batch["development_controls"] == true && p["preparation_control"] == true,
          "Prepared meanings are development controls only");
    cases = form == "gregorian-int-getter" ? date_cases(p["reference"].asString()) : iterator_cases(p["reference"].asString());
  }
  const auto id = p["id"].asString();
  auto task = object({{"id",id},{"meaning",p["description"]},{"from","strings"},{"to",p["output"]},
      {"packages",string_array(pkg)},{"args",object()}});
  auto provenance = object({{"source_id",family_id},{"archive_sha256",source["sha256"]},
      {"revision",source["version"]},{"declaration_sha256",compact_hash(candidate)},
      {"implementation_sha256",sha(code)}});
  save(out / "adapter.hpp",code);
  write(out / "cases.json",cases);
  write(out / "provenance.json",provenance);
  write(out / "standalone.json",run_direct(out,p,cases,pkg,candidate,source));
  write(out / "integration.json",ordinary(out,Path(batch["parent"].asString()) / "bundle",p,cases,task,code,
                                           provenance,candidate,source));
  write(out / "result.json",object({{"disposition","ordinary-qualified"},
      {"capability",id},{"task",task},{"declaration",candidate},{"source",source},{"profile",p},
      {"scope","Local bounded public family trial; independent downstream acceptance pending"}}));
}

J family_reference_controls() {
  const auto sample = std::string("Ab\0\x7f",4);
  check(encoded(sample) == "4162007f" && decoded("4162007f") == sample,
        "Independent byte encoding or decoding changed");
  auto verified = object();
  for (const auto *form : {"bytearray-transform","two-iterator-position"}) {
    auto controls = array();
    const auto profiles = hypotheses(form);
    for (const auto &meaning : profiles) {
      auto observations = array();
      for (const auto &c : neutral_cases(form,meaning))
        observations.append(c["json"]);
      check(match_hypotheses(form,observations) == array({meaning}),"Reference cases alias different hypotheses");
      observations[0u] = array({"wrong input correspondence"});
      check(match_hypotheses(form,observations).empty(),"Changed reference evidence matched a hypothesis");
      controls.append(meaning["reference"]);
    }
    const auto x = family_profile(object({{"form",form},{"symbol","neutral_synthetic_one"}}));
    const auto y = family_profile(object({{"form",form},{"symbol","neutral_synthetic_two"}}));
    check(x == y && x["mode"] == "blind-observation","Signature eligibility depends on the source symbol");
    verified[form] = controls;
  }
  check(family_profile(object({{"form","unknown-type-scope"}})).isNull(),
        "An unrecognized signature qualified");
  return verified;
}

void verify_family_observation(const J &receipt, const J &p) {
  const auto form = receipt["signature_family"].asString();
  check(form == "bytearray-transform" || form == "two-iterator-position",
        "Unexpected recorded independent signature family");
  const auto matched = match_hypotheses(form,receipt["observed"]["observations"]);
  check(receipt["inputs"] == neutral_cases(form) && receipt["hypotheses"] == hypotheses(form) &&
        receipt["matching"] == matched && matched == array({p}) &&
        p["reference"] != "ascending-prefix" && p["reference"] != "identity",
        "Stage meaning differs from the independent generic reference");
}

void verify_family_adapter(const J &result, const std::string &implementation) {
  auto declaration = result["declaration"];
  declaration["profile"] = result["profile"];
  check(adapter(declaration) == implementation,
        "Adapter and its declared input scope differ from the frozen call shape");
}

J sqlite_observed_behavior(const Path &evidence, const J &result, bool development) {
  const auto reference = sqlite_lifecycle_reference(load(v5_root() / "fixtures/sqlite-records.json"));
  const auto inference = load(evidence / "inference.json"), direct = load(evidence / "standalone.json");
  const auto ordinary = load(evidence / "integration.json"), cases = load(evidence / "cases.json");
  const auto &actual = direct["observations"], &recorded = inference["matching"];
  const auto &declaration = result["declaration"], &source = result["source"];
  auto matches = array();
  auto predictions = object();
  for (const auto &name : reference["predictions"].getMemberNames()) {
    const auto trace = sqlite_trace(reference,reference["predictions"][name]);
    predictions[name] = trace;
    if (actual.size() == 3 && dump(trace) == dump(actual[0u]) && dump(trace) == dump(actual[1u]))
      matches.append(name);
  }
  const auto &emitted = ordinary["arms"]["staged"]["observations"];
  const auto &runtime = source["isolated_runtime"];
  const auto soname = runtime["soname"].asString();
  const auto &arms = ordinary["arms"];
  const auto &safe = declaration["safety"];
  const bool prepared = development && result["disposition"] == "prepared-control-passed" && safe.isNull();
  const bool documented = safe.isObject() && safe.size() == 4 && safe["admissible_state"].isString() &&
        safe["ownership"].isString() && safe["effects"].isString() &&
        safe["continued_observation"].isString() && declaration["archive_sha256"] == source["sha256"] &&
        declaration["fixture"] == development;
  check(matches.size() == 1 && matches == recorded && matches[0u] == result["observed_meaning"] &&
        matches[0u] != "incorrect_shared_reset" &&
        digest(evidence / "reference.json") == sha(dump(reference)) &&
        inference["reference_sha256"] == sha(dump(reference)) &&
        dump(predictions) == dump(inference["predictions"]) && dump(inference["observed"]) == dump(actual) &&
        actual[2u] == object({{"state","unsupported"},{"invocations",0}}) &&
        (prepared || documented) &&
        arms["baseline"]["plans"] == 0 && arms["removed"]["plans"] == 0 && arms["staged"]["plans"] == 1 &&
        direct["build"]["resolved_libraries"][soname]["sha256"] == runtime["exact_runtime_sha256"] &&
        ordinary["arms"]["staged"]["build"]["resolved_libraries"][soname]["sha256"] == runtime["exact_runtime_sha256"] &&
        emitted.size() == 3 && emitted[2u] == "rejected before output" && cases.size() == 3 && cases[2u]["reject"] == true,
        "SQLite lifecycle stage lacks pinned safety, runtime or independent behavior evidence");
  for (Json::ArrayIndex i=0; i<2; ++i)
    check(dump(cases[i]["json"]) == dump(actual[i]) && emitted[i] == compact_hash(actual[i]),
          "SQLite ordinary file observation disagrees with its direct trace");
  verify_family_adapter(result,bytes(evidence / "adapter.hpp"));
  const auto profile = object({{"protocol",reference["model"]},
      {"initial",reference["initial"]},{"cases",array({cases[0u]["records"],cases[1u]["records"],cases[2u]["records"]})},
      {"valid_state","two_owned_distinct_read_only_statements_positioned_on_rows"},
      {"ownership","private_database_and_statements_owned_for_one_invocation"},
      {"effects","supplied_statement_cursor_and_bindings_only"},
      {"unsupported_state","zero_invocations_and_ordinary_output_preserved"},
      {"qualification_scope","fixed_joint_trace_and_runtime_only"}});
  // Neither upstream symbols nor capability IDs enter the fingerprint.
  // The joint traces and profile remain available for the exact comparison.
  const auto key = object({{"profile",profile},{"observations",actual}});
  return object({{"key",key},{"fingerprint_sha256",compact_hash(key)},{"meaning",matches[0u]},
      {"runtime_sha256",runtime["exact_runtime_sha256"]}});
}

void verify_sqlite_lifecycle_evidence(const Path &evidence, const J &result) {
  const auto behavior = sqlite_observed_behavior(evidence,result,false);
  check(behavior["meaning"] != "unchanged_cursor" &&
        (!result.isMember("behavior") || result["behavior"] == behavior),
        "SQLite stage requires an exact observed effect");
}
} // namespace v5
