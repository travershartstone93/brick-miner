#pragma once
#include "pg_catalog_records.hpp"
#include "pg_literals.hpp"
#include <map>
#include <set>

namespace pgdocuments {

inline bool reserved_witness_member(const std::string &member) {
  return member!="doc/src/sgml/func.sgml" && member!="src/test/regress/expected/geometry.out" &&
    std::stoul(miner::sha("postgres-witness-partition-1:"+member).substr(0,8),nullptr,16)%4==0;
}

struct Projection {
  J provider;
  J part;
};

// Resolve exact signatures against the complete signed catalogs. A missing
// or unmaterialized overload cannot make a different overload look unique.
class AlignedWitnesses {
  std::map<S,std::vector<Projection>> candidates_;
  static J signature(const J &proc) {
    auto args=miner::array();
    std::istringstream in(proc["proargtypes"].asString());
    for (std::string t;in>>t;) args.append(t);
    return args;
  }

public:
  AlignedWitnesses(const std::vector<J> &procedures,const std::vector<J> &operators,const J &parts) {
    std::map<std::string,const J *> services;
    std::multimap<J,const J *> functions;
    for (const auto &part : parts) services.emplace(part["oid"].asString(),&part);
    const auto add=[&](const S &key,const J &proc,const J &op) {
      const auto oid=proc["oid"].asString();
      const auto service=services.find(oid);
      const auto args=signature(proc);
      const bool eligible=service!=services.end() && !op.get("descr","").asString().starts_with("deprecated") &&
        proc.get("provolatile","i")=="i" && proc.get("proisstrict","t")=="t" &&
        proc.get("proretset","f")=="f" && proc.get("prokind","f")=="f" &&
        proc.get("prolang","internal")=="internal" && (*service->second)["args"]==args;
      candidates_[key].push_back({miner::object({{"oid",oid},{"args",args},{"result",proc["prorettype"]},
        {"procedure_line",proc["line"]},{"meaning",proc.get("descr",op.get("descr",""))},{"operator",op}}),
        eligible ? *service->second : J{}});
    };
    for (const auto &proc : procedures) {
      functions.emplace(proc["proname"],&proc);
      add("function:"+S::fromStdString(proc["proname"].asString()),proc,J{});
    }
    for (const auto &op : operators) {
      auto args=miner::array();
      for (const auto *role : {"oprleft","oprright"})
        if (op.get(role,"0")!="0") args.append(op[role]);
      const auto [begin,end]=functions.equal_range(op["oprcode"]);
      for (auto pos=begin;pos!=end;++pos) {
        const auto &proc=*pos->second;
        if (signature(proc)==args && proc["prorettype"]==op["oprresult"])
          add("operator:"+S::fromStdString(op["oprname"].asString()),proc,op);
      }
    }
  }

  const Projection *exact(const Call &call) const {
    const auto choices=candidates_.find((call.op ? "operator:" : "function:")+call.name);
    if (choices==candidates_.end()) return nullptr;
    auto types=miner::array();
    for (const auto &arg : call.arguments) {
      // PostgreSQL classifies an in-range uncast integer constant as int4
      // and a plain decimal as numeric. Keep implicit coercions outside.
      if (arg.type=="_int") {
        bool ok=false;
        arg.text.toInt(&ok);
        if (!ok) return nullptr;
        types.append("int4");
      } else if (arg.type=="_number") types.append("numeric");
      else if (!arg.type.isEmpty()) types.append(arg.type.toStdString());
      else return nullptr;
    }
    const Projection *match=nullptr;
    for (const auto &entry : choices->second) {
      if (entry.provider["args"]!=types) continue;
      if (match) return nullptr;
      match=&entry;
    }
    return match && !match->part.isNull() ? match : nullptr;
  }
};

inline QStringList visible_split(QStringView text,QChar separator) {
  QStringList parts;
  qsizetype begin=0;
  int depth=0;
  QChar quote;
  for (qsizetype i=0;i<text.size();++i) {
    const auto c=text[i];
    if (!quote.isNull()) {
      if (c==quote) {
        if (i+1<text.size() && text[i+1]==quote) ++i;
        else quote=QChar{};
      }
    } else if (c=='\'' || c=='"') quote=c;
    else if (c=='(') ++depth;
    else if (c==')' && --depth<0) return {};
    else if (c==separator && depth==0) {
      parts.append(text.mid(begin,i-begin).trimmed().toString());
      begin=i+1;
    }
  }
  if (!quote.isNull() || depth!=0) return {};
  parts.append(text.mid(begin).trimmed().toString());
  return parts;
}

inline std::optional<J> aligned_value(const S &cell,const S &type) {
  // An aligned display loses meaningful edge whitespace and the difference
  // between an empty value and NULL. Accept only unambiguous machine values.
  static const std::set<S> types{"bool","int2","int4","int8","numeric","bit","varbit","inet","cidr"};
  if (cell.isEmpty() || !types.contains(type)) return {};
  if (type=="numeric" && cell.size()>24) return {};
  if (type=="int2" || type=="int4") {
    bool ok=false;
    const auto n=cell.toInt(&ok);
    if (!ok || (type=="int2" && (n<-32768 || n>32767))) return {};
  }
  return typed(cell,type,true);
}

struct AlignedColumn {
  S name,type;
  unsigned declaration_line;
};

inline J aligned_rows(const AlignedWitnesses &index,const S &source,
                      const std::string &member,const std::string &hash) {
  static const RX create(R"(^create table ([a-z_][a-z_0-9]*)\s*\((.*)\)\s*;$)",RX::CaseInsensitiveOption);
  static const RX changed(R"(^(?:alter|drop|create(?: temp(?:orary)?)?)\s+table\s+([a-z_][a-z_0-9]*))",RX::CaseInsensitiveOption);
  static const RX column(R"(^([a-z_][a-z_0-9]*)\s+([a-z_][a-z_0-9 ]*?)(?:\([0-9 ,]+\))?$)",RX::CaseInsensitiveOption);
  static const RX ident(R"(^[a-z_][a-z_0-9]*$)",RX::CaseInsensitiveOption);
  static const RX query(R"(^select (.+?)\s+from\s+([a-z_][a-z_0-9]*)(?:\s+(?:where|order by)\s+[^;]+)?\s*;$)",RX::CaseInsensitiveOption);
  static const RX alias(R"(\s+as\s+(?:[a-z_][a-z_0-9]*|"[^"]{1,80}")$)",RX::CaseInsensitiveOption);
  static const RX divider(R"(^-+(?:\+-+)+$)");
  static const RX end_rows(R"(^\(([0-9]{1,3}) rows?\)$)");
  const auto lines=source.split('\n');
  std::map<S,std::map<S,AlignedColumn>> schema;
  auto result=miner::array();
  for (qsizetype first=0;first<lines.size();++first) {
    auto statement=lines[first].trimmed();
    const auto command=statement.section(' ',0,0).toLower();
    if (command!="create" && command!="drop" && command!="alter" && command!="select") continue;
    auto final=first;
    while (!statement.endsWith(';') && final+1<lines.size() && final<first+8 && statement.size()<=2048)
      statement+=' '+lines[++final].trimmed();
    if (const auto invalid=changed.match(statement);invalid.hasMatch()) schema.erase(invalid.captured(1).toLower());
    if (const auto ddl=create.match(statement);ddl.hasMatch()) {
      std::map<S,AlignedColumn> fields;
      for (const auto &item : visible_split(ddl.capturedView(2),',')) {
        const auto field=column.match(item);
        if (!field.hasMatch()) { fields.clear(); break; }
        const auto name=field.captured(1).toLower();
        if (!fields.emplace(name,AlignedColumn{name,typename_of(field.captured(2)),unsigned(first+1)}).second) {
          fields.clear(); break;
        }
      }
      if (!fields.empty()) schema.emplace(ddl.captured(1).toLower(),std::move(fields));
      continue;
    }
    const auto select=query.match(statement);
    if (!select.hasMatch() || final+4>=lines.size()) continue;
    const auto table=schema.find(select.captured(2).toLower());
    const auto ruler=lines[final+2].trimmed();
    if (table==schema.end() || !divider.match(ruler).hasMatch()) continue;
    auto expressions=visible_split(select.capturedView(1),',');
    for (auto &item : expressions) item.remove(alias);
    if (expressions.size()<2 || expressions.size()>32 || ruler.count('+')+1!=expressions.size()) continue;
    std::vector<qsizetype> cuts{-1};
    for (qsizetype i=0;i<ruler.size();++i) if (ruler[i]=='+') cuts.push_back(i);
    cuts.push_back(ruler.size());
    std::map<S,qsizetype> projected;
    for (qsizetype field=0;field<expressions.size();++field) {
      const auto token=expressions[field].toLower();
      if (ident.match(token).hasMatch() && table->second.contains(token)) projected.try_emplace(token,field);
    }
    if (projected.empty()) continue;
    std::vector<std::pair<qsizetype,QStringList>> rows;
    qsizetype end=final+3;
    for (;end<lines.size() && end<=final+131 && !end_rows.match(lines[end]).hasMatch();++end) {
      const auto line=QStringView(lines[end]);
      QStringList cells;
      bool aligned=line.size()>=cuts[cuts.size()-2]+1 && line.trimmed().size()>0;
      for (std::size_t col=1;aligned && col<cuts.size();++col) {
        if (col+1<cuts.size() && (cuts[col]>=line.size() || line[cuts[col]]!='|')) aligned=false;
        else cells.append(line.mid(cuts[col-1]+1,cuts[col]-cuts[col-1]-1).trimmed().toString());
      }
      if (!aligned) break;
      rows.emplace_back(end+1,cells);
    }
    if (end>=lines.size()) continue;
    const auto row_count=end_rows.match(lines[end]);
    if (!row_count.hasMatch() || rows.size()!=row_count.captured(1).toUInt()) continue;
    for (const auto &[line,cells] : rows) for (qsizetype col=0;col<expressions.size();++col) {
      if (projected.contains(expressions[col].toLower())) continue;
      auto columns=miner::array();
      const auto resolve=[&](S item)->std::optional<Atom> {
        const auto found=projected.find(item.trimmed().toLower());
        if (found==projected.end()) return atom(item);
        const auto &decl=table->second.at(found->first);
        const auto &cell=cells[found->second];
        if (!aligned_value(cell,decl.type)) return {};
        columns.append(miner::object({{"column",unsigned(found->second+1)},{"name",decl.name.toStdString()},
                                     {"type",decl.type.toStdString()},{"declaration_line",decl.declaration_line}}));
        return Atom{decl.type,cell};
      };
      const auto call=expression(expressions[col],resolve);
      if (!call || columns.empty()) continue;
      const auto *match=index.exact(*call);
      if (!match) continue;
      const auto expected=aligned_value(cells[col],S::fromStdString(match->provider["result"].asString()));
      if (!expected || expected->isNull()) continue;
      auto args=miner::array();
      for (std::size_t i=0;i<call->arguments.size();++i) {
        const auto &arg=call->arguments[i];
        const auto value=aligned_value(arg.text,S::fromStdString(match->provider["args"][Json::ArrayIndex(i)].asString()));
        if (!value || value->isNull()) break;
        args.append(*value);
      }
      if (args.size()!=call->arguments.size()) continue;
      result.append(miner::object({{"oid",match->provider["oid"]},{"part",match->part["id"]},
        {"arguments",args},{"expected",*expected},{"provider",match->provider},{"projected_inputs",columns},
        {"origin",miner::object({{"member",member},{"sha256",hash},{"statement_line",unsigned(first+1)},
                                  {"output_line",unsigned(line)},{"output_column",unsigned(col+1)}})}}));
      miner::check(result.size()<=8192,"Aligned witness member exceeds its row budget");
    }
    first=end;
  }
  return result;
}

} // namespace pgdocuments
