#include "evidence.hpp"

#include <algorithm>
#include <sstream>
#include <utility>

namespace relational {
namespace {
bool hash_row(std::string_view line) {
  return line.find(" values hashing to ")!=line.npos || line.starts_with("<FILE>:");
}

bool result_columns(const std::vector<std::string> &data,unsigned columns,std::vector<std::vector<std::string>> &out) {
  const bool tabular=std::ranges::any_of(data,[](const auto &line){return line.find('\t')!=line.npos;});
  if (tabular) {
    for (const auto &line:data) {
      auto cells=split(line,'\t');
      if (cells.size()!=columns) return false;
      out.push_back(std::move(cells));
    }
  } else {
    if (data.size()%columns!=0) return false;
    for (std::size_t i=0;i<data.size();i+=columns)
      out.emplace_back(data.begin()+i,data.begin()+i+columns);
  }
  return true;
}

std::string join(const std::vector<std::string> &parts,std::string_view sep) {
  std::string output;
  for (unsigned i=0;i<parts.size();++i) {
    if (i) output+=sep;
    output+=parts[i];
  }
  return output;
}
}

std::vector<SQLRecord> sql_records(const std::string &member,std::string_view contents,J &losses) {
  const auto source=lines(contents);
  const auto digest=sha(std::string(contents));
  unsigned depth=0;
  bool conditional=false, external=false, locally_shadowed=false, unsupported_mode=false;
  std::vector<SQLRecord> out;
  for (unsigned i=0;i<source.size();) {
    const auto header=trim(source[i++]);
    if (header.empty() || header.starts_with('#')) continue;
    std::istringstream tokenizer(header);
    std::string command,argument,sort,label;
    tokenizer>>command>>argument>>sort>>label;
    if (command=="halt") break;
    if (command=="foreach" || command=="loop" || command=="concurrentloop" || command=="concurrentforeach") {
      ++depth;
      continue;
    }
    if (command=="endloop") {
      if (depth) --depth;
      continue;
    }
    if (command=="skipif" || command=="onlyif") { conditional=true; continue; }
    if (command=="require-env" || command=="test-env" || command=="load" || command=="restart" ||
        command=="reconnect" || command=="unzip") { external=true; continue; }
    if (command=="mode") { unsupported_mode=argument!="unskip"; continue; }
    if (command!="query" && command!="statement") continue;
    const auto first=i;
    std::vector<std::string> sql, raw;
    while (i<source.size() && !source[i].empty() && trim(source[i])!="----")
      sql.push_back(source[i++]);
    if (i<source.size() && trim(source[i])=="----") {
      ++i;
      while (i<source.size() && !source[i].empty()) raw.push_back(source[i++]);
    }
    const auto body=join(sql,"\n");
    const auto phrase=lower(trim(body));
    const bool pending_condition=std::exchange(conditional,false);
    if (command=="statement" && argument=="ok" &&
        (phrase.starts_with("create") || phrase.starts_with("attach") || phrase.starts_with("use "))) {
      if (phrase.find("macro ")!=phrase.npos || phrase.find("function ")!=phrase.npos ||
          phrase.starts_with("attach") || phrase.starts_with("use ")) locally_shadowed=true;
    }
    if (command=="statement" && argument=="ok" && phrase.starts_with("set ") &&
        (phrase.find("search_path")!=phrase.npos || phrase.find("timezone")!=phrase.npos ||
         phrase.find("default_collation")!=phrase.npos || phrase.find("calendar")!=phrase.npos))
      locally_shadowed=true;
    if (command=="statement" && argument!="error") continue;
    count(losses,"query_or_refusal_records");
    if (depth || pending_condition || external || unsupported_mode || locally_shadowed) {
      count(losses,depth?"generated_loop_case":pending_condition?"conditional_runner_case":
          external?"external_runner_fixture":unsupported_mode?"nonstandard_runner_mode":"schema_or_callable_may_be_shadowed");
      continue;
    }
    if (sql.empty() || body.size()>32768 || raw.size()>512) {
      count(losses,"empty_or_oversize_record");
      continue;
    }
    SQLRecord row{{member,digest,1U+first},header,body,argument,{}, {},command=="statement"};
    if (row.error) {
      row.failure=join(raw,"\n");
      if (row.failure.empty()) { count(losses,"upstream_refusal_without_discriminator"); continue; }
    } else {
      if (!label.empty() || (!sort.empty() && sort!="nosort" && sort!="rowsort" && sort!="valuesort") ||
          argument.empty() || argument.size()>32 ||
          argument.find_first_not_of("IRT")!=argument.npos ||
          std::ranges::any_of(raw,hash_row) || raw.empty()) {
        count(losses,"unsupported_result_encoding");
        continue;
      }
      if (!result_columns(raw,argument.size(),row.rows)) {
        count(losses,"result_columns_do_not_align");
        continue;
      }
      if ((sort=="rowsort" && row.rows.size()>1) || (sort=="valuesort" && (row.rows.size()>1 || argument.size()>1))) {
        count(losses,"sorted_result_unpaired_inputs");
        continue;
      }
    }
    out.push_back(std::move(row));
  }
  return out;
}
}
