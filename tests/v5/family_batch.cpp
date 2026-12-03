#include "family_batch.hpp"
#include <iostream>

int main() try {
  using namespace v5;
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
