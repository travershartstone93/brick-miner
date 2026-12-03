#pragma once
#include <sqlite3.h>
#include <charconv>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace brick_miner::sqlite_lifecycle {
using Statement = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;

struct UnsupportedCallState : std::invalid_argument {
  explicit UnsupportedCallState(unsigned observed_invocations)
      : std::invalid_argument("expected two active, owned read statements"),
        invocations(observed_invocations) {}
  unsigned invocations;
};

inline void require_ok(int status) {
  if (status != SQLITE_OK)
    throw std::runtime_error("SQLite fixture or transition failed: " + std::to_string(status));
}

inline Statement prepare(sqlite3 *db, const char *sql) {
  sqlite3_stmt *raw = nullptr;
  const auto status = sqlite3_prepare_v2(db,sql,-1,&raw,nullptr);
  Statement stmt(raw,sqlite3_finalize);
  require_ok(status);
  if (!stmt)
    throw std::runtime_error("missing fixture statement");
  return stmt;
}

inline std::optional<std::int64_t> advance_read(sqlite3_stmt *stmt) {
  const auto status = sqlite3_step(stmt);
  if (status == SQLITE_DONE)
    return std::nullopt;
  if (status != SQLITE_ROW || sqlite3_column_type(stmt,0) != SQLITE_INTEGER)
    throw std::runtime_error("expected a signed integer read row");
  return sqlite3_column_int64(stmt,0);
}

template <int (*Transition)(sqlite3_stmt *)>
std::vector<std::int64_t> observe(const std::vector<std::string> &records) {
  if (sqlite3_libversion_number() != SQLITE_VERSION_NUMBER)
    throw std::runtime_error("SQLite runtime differs from archived header");
  if (records.size() > 64)
    throw std::invalid_argument("SQLite control accepts at most 64 rows");
  sqlite3 *raw = nullptr;
  const auto opened = sqlite3_open_v2(":memory:",&raw,
      SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_PRIVATECACHE | SQLITE_OPEN_NOMUTEX,
      nullptr);
  const std::unique_ptr<sqlite3, decltype(&sqlite3_close)> db(raw,sqlite3_close);
  require_ok(opened);
  {
    const auto create = prepare(db.get(),"CREATE TABLE records(value INTEGER NOT NULL)");
    if (sqlite3_step(create.get()) != SQLITE_DONE)
      throw std::runtime_error("could not create in-memory rows");
  }
  for (const auto &record : records) {
    std::int64_t value{};
    const auto parsed = std::from_chars(record.data(),record.data()+record.size(),value);
    if (parsed.ec != std::errc{} || parsed.ptr != record.data()+record.size())
      throw std::invalid_argument("expected signed decimal rows");
    const auto insert = prepare(db.get(),"INSERT INTO records VALUES(?)");
    require_ok(sqlite3_bind_int64(insert.get(),1,value));
    if (sqlite3_step(insert.get()) != SQLITE_DONE)
      throw std::runtime_error("could not load in-memory rows");
  }
  constexpr auto query = "SELECT value FROM records WHERE value >= ? ORDER BY value";
  const auto a = prepare(db.get(),query), b = prepare(db.get(),query);
  require_ok(sqlite3_bind_int64(a.get(),1,2));
  require_ok(sqlite3_bind_int64(b.get(),1,-1));
  const auto first_a = advance_read(a.get()), first_b = advance_read(b.get());
  unsigned invocations = 0;
  if (!first_a || !first_b || a.get() == b.get() ||
      sqlite3_db_handle(a.get()) != db.get() || sqlite3_db_handle(b.get()) != db.get() ||
      !sqlite3_stmt_readonly(a.get()) || !sqlite3_stmt_readonly(b.get()) ||
      !sqlite3_stmt_busy(a.get()) || !sqlite3_stmt_busy(b.get()))
    throw UnsupportedCallState(invocations);
  ++invocations;
  require_ok(Transition(a.get()));
  std::vector<std::int64_t> trace{invocations,*first_a,*first_b};
  for (auto *stmt : {a.get(),b.get()}) {
    const auto length = trace.size();
    trace.push_back(0);
    while (auto value = advance_read(stmt))
      trace.push_back(*value);
    trace[length] = static_cast<std::int64_t>(trace.size()-length-1);
  }
  return trace;
}
} // namespace brick_miner::sqlite_lifecycle
