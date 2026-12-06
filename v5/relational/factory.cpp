#include <duckdb/function/function_set.hpp>

// The signed declaration fixes one of two return ABIs. During materialization,
// objcopy binds this undefined symbol to the exact exported C++ factory.
#ifdef UNLLM_SQL_OVERLOAD_SET
extern "C" duckdb::ScalarFunctionSet unllm_source_factory();
duckdb::ScalarFunctionSet v5_selected_factory() {
  return unllm_source_factory();
}
#else
extern "C" duckdb::ScalarFunction unllm_source_factory();
duckdb::ScalarFunctionSet v5_selected_factory() {
  return duckdb::ScalarFunctionSet(unllm_source_factory());
}
#endif
