#include "pg_abi.hpp"
#include <array>
#include <csetjmp>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
extern "C" {
#include <utils/float.h>
#include <varatt.h>
}
namespace {
struct Slot {
  void *p = nullptr;
  std::size_t size = 0;
};
struct Context {
  std::array<Slot, 512> blocks{};
  std::size_t bytes = 0;
  bool running = false;
  std::jmp_buf fail;
};
thread_local Context state;
[[noreturn]] void refused() {
  if (state.running)
    std::longjmp(state.fail, 1);
  throw std::runtime_error("native value is outside the restricted ABI");
}
Slot *find_ptr(const void *p) {
  for (auto &s : state.blocks)
    if (s.p == p && p)
      return &s;
  return nullptr;
}
void *fresh(std::size_t n, bool clear) {
  if (n > 4u * 1024u * 1024u || n > 8u * 1024u * 1024u - state.bytes)
    refused();
  for (auto &b : state.blocks)
    if (!b.p) {
      b.p = clear ? std::calloc(1, n ? n : 1) : std::malloc(n ? n : 1);
      if (!b.p)
        refused();
      b.size = n;
      state.bytes += n;
      return b.p;
    }
  refused();
}
} // namespace
void v5_pg_reset() {
  for (auto &b : state.blocks)
    if (b.p) {
      std::free(b.p);
      b = {};
    }
  state.bytes = 0;
  state.running = false;
}
void *v5_pg_input(std::size_t n) { return fresh(n, true); }
bool v5_pg_contains(const void *p, std::size_t n) {
  auto *b = find_ptr(p);
  return b && b->size >= n;
}
bool v5_pg_invoke(FunctionCallInfo info, Datum *out) {
  if (state.running)
    return false;
  if (setjmp(state.fail)) {
    state.running = false;
    return false;
  }
  state.running = true;
  *out = v5_pg_source(info);
  state.running = false;
  return true;
}
extern "C" {
void *palloc(Size n) { return fresh(n, false); }
void *palloc0(Size n) { return fresh(n, true); }
void pfree(void *p) {
  auto *s = find_ptr(p);
  if (!s)
    refused();
  std::free(s->p);
  state.bytes -= s->size;
  *s = {};
}
void *repalloc(void *p, Size n) {
  auto *s = find_ptr(p);
  if (!s)
    refused();
  const auto size = s->size;
  auto *dst = fresh(n, false);
  std::memcpy(dst, p, std::min(n, size));
  pfree(p);
  return dst;
}
Size v5_checked_size(Size n, Size w) {
  if (w && n > (4u * 1024u * 1024u) / w)
    refused();
  return n * w;
}
void *palloc_mul(Size n, Size w) { return palloc(v5_checked_size(n, w)); }
void *palloc0_mul(Size n, Size w) { return palloc0(v5_checked_size(n, w)); }
void *repalloc_mul(void *p, Size n, Size w) {
  return repalloc(p, v5_checked_size(n, w));
}
struct varlena *pg_detoast_datum(struct varlena *p) {
  if (!v5_pg_contains(p, VARHDRSZ) || !VARATT_IS_4B_U(p) ||
      VARSIZE(p) < VARHDRSZ || !v5_pg_contains(p, VARSIZE(p)))
    refused();
  return p;
}
struct varlena *pg_detoast_datum_packed(struct varlena *p) {
  return pg_detoast_datum(p);
}
struct varlena *pg_detoast_datum_copy(struct varlena *p) {
  p = pg_detoast_datum(p);
  auto n = VARSIZE(p);
  auto *d = static_cast<varlena *>(palloc(n));
  std::memcpy(d, p, n);
  return d;
}
// Error-path entry is terminal for this status-only, atomic-output file
// interface.
bool errstart(int, const char *) { refused(); }
bool errstart_cold(int, const char *) { refused(); }
void errfinish(const char *, int, const char *) { refused(); }
int errcode(int) { refused(); }
int errmsg(const char *, ...) { refused(); }
int errmsg_internal(const char *, ...) { refused(); }
int errhint(const char *, ...) { refused(); }
int errdetail(const char *, ...) { refused(); }
void float_overflow_error() { refused(); }
void float_underflow_error() { refused(); }
void float_zero_divide_error() { refused(); }
}
