#pragma once
#include <sqlite3.h>

/*
** CAPI3REF: Restart the fixture reader
** METHOD: sqlite3_stmt
** lab_cursor_restart may be called on a read-only statement after sqlite3_step returns SQLITE_ROW.
** lab_cursor_restart borrows the statement and does not close or finalize it.
** lab_cursor_restart may change only the supplied statement's cursor and bindings.
** After lab_cursor_restart, both read statements remain valid for sqlite3_step.
*/
SQLITE_API int lab_cursor_restart(sqlite3_stmt *p);

/*
** CAPI3REF: Observe the fixture reader
** METHOD: sqlite3_stmt
** lab_cursor_keep accepts a read-only prepared statement positioned on SQLITE_ROW.
** lab_cursor_keep retains caller ownership of the statement and does not finalize it.
** The effects of lab_cursor_keep are limited to the supplied statement's cursor and bindings.
** After lab_cursor_keep, both read statements remain valid for sqlite3_step.
*/
SQLITE_API int lab_cursor_keep(sqlite3_stmt *p);

/*
** CAPI3REF: Restart a reader before it has started
** METHOD: sqlite3_stmt
** lab_cursor_ready may be called on a read-only statement before its first sqlite3_step.
** lab_cursor_ready borrows the statement and does not close or finalize it.
** lab_cursor_ready may change only the supplied statement's cursor and bindings.
** After lab_cursor_ready, both read statements remain valid for sqlite3_step.
*/
SQLITE_API int lab_cursor_ready(sqlite3_stmt *p);

inline int lab_cursor_restart(sqlite3_stmt *p) { return sqlite3_reset(p); }
inline int lab_cursor_keep(sqlite3_stmt *) { return SQLITE_OK; }
inline int lab_cursor_ready(sqlite3_stmt *) { return SQLITE_MISUSE; }
