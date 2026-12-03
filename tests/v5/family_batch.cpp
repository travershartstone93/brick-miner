#include "family_batch.hpp"
#include "sqlite_projection.hpp"
#include <iostream>

namespace {
void projection_case_controls() {
  using namespace v5;
  const auto scope = [](const char *job, const J &argv) {
    return object({{"schema","unllm.typed-projection-case-scope/1"},{"job",job},{"argv",argv}});
  };
  const auto plan = [](const J &scope, const J &cases) {
    return object({{"schema","unllm.independent-typed-projection-cases/2"},{"job",scope["job"]},
                   {"scope_sha256",compact_hash(scope)},{"cases",cases}});
  };
  const auto standalone = scope(typed_rows_job,array({"DB","TABLE","COLUMN..."}));
  const auto application = scope(typed_emission_job,array({"DB","OUTPUT"}));
  const auto file = [](const char *path, char pin) {
    return object({{"path",path},{"sha256",std::string(64,pin)}});
  };
  const auto standalone_cases = plan(standalone,array({
      object({{"database",file("metadata-only/one.sqlite",'a')},{"table","nullable_cells"},
          {"columns",array({"label"})},{"rows",array({array({object({{"type","null"}})})})}}),
      object({{"database",file("metadata-only/two.sqlite",'b')},{"table","signed_extremes"},
          {"columns",array({"value"})},{"rows",array({
              array({object({{"type","int64"},{"value","-9223372036854775808"}})})})}}),
      object({{"database",file("metadata-only/three.sqlite",'c')},{"table","empty_table"},
          {"columns",array({"value","label"})},{"rows",array()}})}));
  const auto application_cases = plan(application,array({
      object({{"database",file("metadata-only/alias-a.sqlite",'d')},{"ordinary_report_sha256",std::string(64,'e')}}),
      object({{"database",file("metadata-only/alias-b.sqlite",'f')},{"ordinary_report_sha256",std::string(64,'0')}})}));
  validate_projection_cases(standalone_cases,standalone,3);
  validate_projection_cases(application_cases,application,2);
  const auto refuses = [](const J &data, const J &for_scope, unsigned count) {
    try {
      validate_projection_cases(data,for_scope,count);
    } catch (const std::exception &) {
      return true;
    }
    return false;
  };
  auto relabelled = plan(application,standalone_cases["cases"]);
  auto changed_scope = application;
  changed_scope["argv"] = array({"DB","TABLE"});
  check(refuses(standalone_cases,application,3) &&
        refuses(relabelled,application,3) &&
        refuses(application_cases,changed_scope,2) &&
        refuses(standalone_cases,standalone,2) &&
        refuses(plan(application,array()),application,0),
        "Typed projection case validation accepted an empty, truncated or crossed case set");
  std::cerr << "Typed projection metadata: 3 standalone and 2 application cases, 5 refused controls\n";
}
} // namespace

int main() try {
  using namespace v5;
  projection_case_controls();
  const auto outcome = [](const J &observations, const char *meaning) {
    const auto key = object({{"profile","synthetic-same-protocol"},{"observations",observations}});
    return object({{"key",key},{"fingerprint_sha256",compact_hash(key)},
                   {"runtime_sha256","synthetic-same-runtime"},{"meaning",meaning}});
  };
  const auto rewind = outcome(array({1,2,2,10}),"rewind_preserve_binding");
  const auto clear = outcome(array({1,0}),"rewind_clear_binding");
  const auto keep = outcome(array({1,2,10}),"unchanged_cursor");
  auto prior = array({object({{"origin","model-control"},{"symbol","exposed"},{"behavior",rewind}})});
  const auto baseline = object({{"unresolved_comparisons",array()}});
  check(compare_sqlite_lifecycle(rewind,prior,baseline,false)["disposition"] == "equivalent-provider" &&
        compare_sqlite_lifecycle(clear,prior,baseline,true)["disposition"] == "development-distinct-effect" &&
        compare_sqlite_lifecycle(clear,prior,baseline,false)["disposition"] == "distinct-observed" &&
        compare_sqlite_lifecycle(keep,prior,baseline,false)["disposition"] == "observed-no-distinct-effect",
        "SQLite scorer confused a model distinction, duplicate or no effect");
  auto unsupported = baseline;
  unsupported["unresolved_comparisons"].append("missing comparator evidence");
  check(compare_sqlite_lifecycle(clear,prior,unsupported,false)["disposition"] == "novelty-unresolved",
        "SQLite scorer credited unresolved novelty");
  prior.append(object({{"origin","batch_peer"},{"symbol","another_name"},{"behavior",clear}}));
  check(compare_sqlite_lifecycle(clear,prior,baseline,false)["disposition"] == "equivalent-provider",
        "SQLite scorer counted an equivalent peer twice");
  std::cout << dump(family_reference_controls());
  return 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
