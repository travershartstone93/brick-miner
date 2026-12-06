#pragma once
#include <cstddef>
#include <cstdint>
extern "C" {
#include <postgres.h>

#include <fmgr.h>
}
#undef snprintf
#undef vsnprintf
#undef printf
#undef fprintf
const char *v5_pg_input_type(unsigned index);
const char *v5_pg_output_type();
unsigned v5_pg_arity();
unsigned v5_pg_oid();
extern "C" Datum v5_pg_source(FunctionCallInfo fcinfo);
void v5_pg_reset();
void *v5_pg_input(std::size_t bytes);
bool v5_pg_contains(const void *data, std::size_t bytes);
bool v5_pg_invoke(FunctionCallInfo info, Datum *out);
