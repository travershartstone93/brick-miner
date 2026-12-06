#include "portable.hpp"
#include "../evidence.hpp"

#include <dlfcn.h>
#include <sqlite3.h>

namespace original_sql {
struct PortableSql::Impl {
  sqlite3 *db=nullptr;
  ~Impl() { if (db) sqlite3_close(db); }
};
PortableSql::PortableSql():impl_(std::make_unique<Impl>()) {
  check(sqlite3_open_v2(":memory:",&impl_->db,SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE|SQLITE_OPEN_MEMORY,nullptr)==SQLITE_OK,
      "Cannot open in-memory portable SQL checker");
  check(sqlite3_db_config(impl_->db,SQLITE_DBCONFIG_ENABLE_LOAD_EXTENSION,0,nullptr)==SQLITE_OK,
      "Cannot disable portable SQL extension loading");
}
PortableSql::~PortableSql() = default;

J PortableSql::version() const {
  Dl_info info{};
  check(dladdr(reinterpret_cast<void*>(&sqlite3_libversion),&info) && info.dli_fname,
      "Cannot pin SQLite version source");
  return object({{"runtime",relational::pin(fs::canonical(info.dli_fname))},{"version",sqlite3_libversion()},
      {"scope","Separate SQLite engine using only fixed portable numeric CASE/VALUES SQL with bound data."}});
}

std::optional<J> PortableSql::evaluate(const std::string &rule,const J &args) const {
  std::string sql;
  J values;
  if (rule=="absolute_value_by_sign_within_small_typed_domain") {
    if (args.size()!=1) return {};
    values=args;
    sql="SELECT CASE WHEN ?1 < 0 THEN -?1 ELSE ?1 END";
  } else if (rule=="ordered_numeric_minimum" || rule=="ordered_numeric_maximum") {
    if (args.size()!=1 || !args[0].isObject() || !args[0].isMember("series")) return {};
    values=args[0]["series"];
    if (values.empty() || values.size()>16) return {};
    Strings cells(values.size(),"(?)");
    const auto call=rule=="ordered_numeric_minimum"?"MIN":"MAX";
    sql="SELECT "+std::string(call)+"(column1) FROM (VALUES "+join(cells,",")+")";
  } else return {};
  sqlite3_stmt *raw=nullptr;
  check(sqlite3_prepare_v2(impl_->db,sql.c_str(),static_cast<int>(sql.size()),&raw,nullptr)==SQLITE_OK,
      "Invalid fixed portable SQL comparator");
  const std::unique_ptr<sqlite3_stmt,decltype(&sqlite3_finalize)> statement(raw,sqlite3_finalize);
  check(sqlite3_stmt_readonly(raw)!=0 && sqlite3_bind_parameter_count(raw)==static_cast<int>(values.size()),
      "Unexpected portable SQL comparator shape");
  for (unsigned i=0;i<values.size();++i) {
    const auto &value=values[i];
    if (!value.isNumeric() || value.isBool()) return {};
    const auto ok=value.type()==Json::realValue?sqlite3_bind_double(raw,i+1,value.asDouble()):
        sqlite3_bind_int64(raw,i+1,value.asInt64());
    check(ok==SQLITE_OK,"Portable SQL typed input bind failed");
  }
  check(sqlite3_step(raw)==SQLITE_ROW,"Portable SQL comparator returned no row");
  const auto type=sqlite3_column_type(raw,0);
  if (type==SQLITE_FLOAT) return J(sqlite3_column_double(raw,0));
  if (type==SQLITE_INTEGER) return J(Json::Int64(sqlite3_column_int64(raw,0)));
  return {};
}
}
