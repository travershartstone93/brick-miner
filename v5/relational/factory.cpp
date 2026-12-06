#include <duckdb/function/function_set.hpp>
#include <duckdb/main/client_context.hpp>
#include <duckdb/parser/parsed_data/create_aggregate_function_info.hpp>
#include <duckdb/parser/parsed_data/create_scalar_function_info.hpp>
#include <stdexcept>

#ifdef UNLLM_SQL_AGGREGATE
using FactorySet = duckdb::AggregateFunctionSet;
using FactoryItem = duckdb::AggregateFunction;
using Registration = duckdb::CreateAggregateFunctionInfo;
constexpr bool aggregate = true;
#else
using FactorySet = duckdb::ScalarFunctionSet;
using FactoryItem = duckdb::ScalarFunction;
using Registration = duckdb::CreateScalarFunctionInfo;
constexpr bool aggregate = false;
#endif

// The materializer rebinds this undefined symbol to the exact signed factory.
#ifdef UNLLM_SQL_OVERLOAD_SET
extern "C" FactorySet unllm_source_factory();
#else
extern "C" FactoryItem unllm_source_factory();
#endif
bool install_v5_factory(duckdb::ClientContext &context,
                        const char *local_name) {
  FactorySet functions(unllm_source_factory());
  if (functions.functions.empty())
    throw std::runtime_error("empty factory");
  functions.SetName(local_name);
  for (auto &f : functions.functions) {
    if (f.stability != duckdb::FunctionStability::CONSISTENT)
      throw std::runtime_error("stateful function");
    f.name = local_name;
  }
  Registration registration(std::move(functions));
  context.RegisterFunction(registration);
  return aggregate;
}
