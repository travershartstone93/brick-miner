#include "typed_row_trial_v1.hpp"

#include <array>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <sqlite3.h>
#include <stdexcept>
#include <string_view>
#include <type_traits>

namespace unllm_row_trial_v1 {
namespace {
using Database = std::unique_ptr<sqlite3, decltype(&sqlite3_close)>;
using Statement = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;

void require_stable_file(const std::string &path) {
  namespace fs = std::filesystem;
  if (!fs::is_regular_file(fs::symlink_status(path)))
    throw std::invalid_argument("expected a regular SQLite file");
  for (const auto *suffix : {"-wal", "-shm", "-journal"})
    if (fs::exists(fs::symlink_status(path + suffix)))
      throw std::invalid_argument("SQLite sidecars are outside the prepared trial");
  std::array<char, 20> header{};
  std::ifstream input(path, std::ios::binary);
  if (!input.read(header.data(), header.size()) ||
      std::string_view(header.data(),16) != std::string_view("SQLite format 3\0",16) ||
      header[18] != 1 || header[19] != 1)
    throw std::invalid_argument("expected a stable rollback-format SQLite database");
}

std::string identifier(const std::string &name) {
  constexpr std::string_view start = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_";
  constexpr std::string_view rest = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789";
  if (name.empty() || name.size() > 128 || start.find(name.front()) == start.npos ||
      name.find_first_not_of(rest) != name.npos)
    throw std::invalid_argument("expected a bounded SQLite identifier");
  return '"' + name + '"';
}

Statement prepare(sqlite3 *db, const std::string &sql, unsigned flags = 0) {
  sqlite3_stmt *raw = nullptr;
  const auto rc = sqlite3_prepare_v3(db,sql.c_str(),-1,flags,&raw,nullptr);
  Statement stmt(raw,sqlite3_finalize);
  if (rc != SQLITE_OK || !stmt || !sqlite3_stmt_readonly(stmt.get()))
    throw std::runtime_error("SQLite read preparation failed: " + std::string(sqlite3_errmsg(db)));
  return stmt;
}

void require_table(sqlite3 *db, const std::string &table) {
  const auto stmt = prepare(db,"SELECT 1 FROM pragma_table_list "
      "WHERE schema='main' AND type='table' AND name=?1 COLLATE NOCASE");
  if (sqlite3_bind_text(stmt.get(),1,table.c_str(),-1,SQLITE_TRANSIENT) != SQLITE_OK ||
      sqlite3_step(stmt.get()) != SQLITE_ROW || sqlite3_step(stmt.get()) != SQLITE_DONE)
    throw std::invalid_argument("expected one stored table in the main database");
}

Cell read_cell(sqlite3_stmt *stmt, int column) {
  switch (sqlite3_column_type(stmt,column)) {
  case SQLITE_NULL:
    return std::monostate{};
  case SQLITE_INTEGER:
    return static_cast<std::int64_t>(sqlite3_column_int64(stmt,column));
  case SQLITE_TEXT: {
    const auto *text = sqlite3_column_text(stmt,column);
    if (!text)
      throw std::runtime_error("SQLite could not provide text bytes");
    return std::string(reinterpret_cast<const char *>(text),sqlite3_column_bytes(stmt,column));
  }
  default:
    throw std::invalid_argument("trial cells support SQL NULL, text and signed integers");
  }
}
} // namespace

Rows read_projection(const char *path, const std::string &table,
                     const std::vector<std::string> &columns) {
  if (!path || !*path || columns.empty() || columns.size() > 16)
    throw std::invalid_argument("expected a file path and one to sixteen projected columns");
  const auto file = std::filesystem::absolute(path).string();
  const auto target = identifier(table);
  auto sql = std::string("SELECT ");
  for (std::size_t i = 0; i < columns.size(); ++i) {
    if (i)
      sql += ',';
    sql += identifier(columns[i]);
  }
  sql += " FROM main." + target;
  return [file,table,sql,count = columns.size()](const Visitor &visit) {
    require_stable_file(file);
    sqlite3 *raw = nullptr;
    const auto rc = sqlite3_open_v2(file.c_str(),&raw,
        SQLITE_OPEN_READONLY | SQLITE_OPEN_PRIVATECACHE | SQLITE_OPEN_NOFOLLOW,nullptr);
    const Database db(raw,sqlite3_close);
    if (rc != SQLITE_OK || sqlite3_db_readonly(db.get(),"main") != 1 ||
        sqlite3_db_config(db.get(),SQLITE_DBCONFIG_DQS_DML,0,nullptr) != SQLITE_OK ||
        sqlite3_db_config(db.get(),SQLITE_DBCONFIG_TRUSTED_SCHEMA,0,nullptr) != SQLITE_OK)
      throw std::runtime_error("could not establish the read-only SQLite trial connection");
    require_table(db.get(),table);
    const auto stmt = prepare(db.get(),sql,SQLITE_PREPARE_NO_VTAB);
    if (sqlite3_column_count(stmt.get()) != static_cast<int>(count))
      throw std::runtime_error("SQLite projection shape differs from the declared columns");
    Fields row;
    row.reserve(count);
    std::int64_t position = 0;
    int step;
    while ((step = sqlite3_step(stmt.get())) == SQLITE_ROW) {
      row.clear();
      for (std::size_t i = 0; i < count; ++i)
        row.push_back(read_cell(stmt.get(),static_cast<int>(i)));
      if (position == std::numeric_limits<std::int64_t>::max())
        throw std::overflow_error("SQLite visit number overflow");
      visit(++position,row);
    }
    if (step != SQLITE_DONE)
      throw std::runtime_error("SQLite read did not complete: " + std::string(sqlite3_errmsg(db.get())));
  };
}

static_assert(std::is_same_v<decltype(&read_projection),Reader>);
} // namespace unllm_row_trial_v1
