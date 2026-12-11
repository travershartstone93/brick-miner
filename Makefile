CXX = clang++
CXXFLAGS ?= -O1 -g0
BUILD_DIR ?= .build

$(BUILD_DIR)/brick-mine: src/miner.cpp
	mkdir -p "$(BUILD_DIR)"
	$(CXX) $(CXXFLAGS) -DMINER_RESOURCE_DIR='"$(shell clang++ -print-resource-dir)"' -std=c++17 -Wall -Wextra -Wno-unused-parameter $< -o $@ -lclang-cpp -lLLVM

$(BUILD_DIR)/brick-scan: src/project_scan.cpp
	mkdir -p "$(BUILD_DIR)"
	@set -e; binary=$$(mktemp "$@.XXXXXX"); trap 'rm -f "$$binary"' EXIT; \
	$(CXX) $(CXXFLAGS) -DMINER_RESOURCE_DIR='"$(shell clang++ -print-resource-dir)"' -std=c++17 -Wall -Wextra -Wno-unused-parameter "$<" -o "$$binary" -lclang-cpp -lLLVM; \
	chmod +x "$$binary"; mv -f "$$binary" "$@"

HOST_FLAGS := $(shell pkg-config --cflags Qt6Core jsoncpp)
HOST_LIBS := $(shell pkg-config --libs Qt6Core jsoncpp)
$(BUILD_DIR)/v5-jq-program-parts: v5/reference/jq_program_parts.cpp $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -std=c++20 -fPIC -Wall -Wextra $(HOST_FLAGS) -Isrc/host $^ -o "$@" $(HOST_LIBS) $(shell pkg-config --cflags --libs libarchive yaml-cpp)

PROGRAM_CAMPAIGN_TOOLS = v5-miner v5-relational-original v5-program-source-followthrough v5-jq-program-parts v5-relational-program-census v5-build-relational-parts v5-relational-source-evidence v5-pg-program-census v5-build-pg-native-parts v5-pg-source-witnesses
.PHONY: v5-program-miner
v5-program-miner: $(addprefix $(BUILD_DIR)/,$(PROGRAM_CAMPAIGN_TOOLS))

$(BUILD_DIR)/v5/program_campaign.o: v5/standard/program_campaign.cpp v5/standard/program_campaign.hpp v5/relational/cohort_history.hpp
	@mkdir -p "$(dir $@)"
	$(CXX) $(CXXFLAGS) -std=c++20 -Wall -Wextra $(HOST_FLAGS) -Isrc/host -c "$<" -o "$@"

$(BUILD_DIR)/v5-prepare-relational: v5/standard/prepare_relational.cpp $(BUILD_DIR)/v5/program_campaign.o $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -std=c++20 -fPIC -Isrc/host $(HOST_FLAGS) $^ $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/v5-relational-program-census: v5/relational/catalog.cpp v5/program/archive.cpp v5/program/evidence.hpp $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -std=c++20 -fPIC -ffunction-sections -fdata-sections -Wl,--gc-sections -Isrc/host -Iv5/program $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -larchive -o "$@"

$(BUILD_DIR)/v5-build-relational-parts: v5/relational/build_parts.cpp v5/relational/cohort_history.hpp v5/program/archive.cpp v5/program/evidence.hpp $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -std=c++20 -fPIC -ffunction-sections -fdata-sections -Wl,--gc-sections -Isrc/host -Iv5/program $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -larchive -o "$@"

$(BUILD_DIR)/v5-pg-program-census: v5/relational/pg_parts.cpp v5/relational/pg_catalog_records.hpp v5/program/archive.cpp v5/program/evidence.hpp $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -std=c++20 -fPIC -ffunction-sections -fdata-sections -Wl,--gc-sections -Isrc/host -Iv5/program $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -larchive -o "$@"

$(BUILD_DIR)/v5-build-pg-native-parts: v5/relational/pg_build.cpp v5/program/archive.cpp v5/program/evidence.hpp $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -std=c++20 -fPIC -ffunction-sections -fdata-sections -Wl,--gc-sections -Isrc/host -Iv5/program $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -larchive -o "$@"

$(BUILD_DIR)/v5-pg-document-check: v5/relational/pg_document_check.cpp v5/program/archive.cpp v5/program/evidence.hpp $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -std=c++20 -fPIC -ffunction-sections -fdata-sections -Wl,--gc-sections -Isrc/host -Iv5/program $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -larchive -o "$@"

$(BUILD_DIR)/v5-pg-source-witnesses: v5/relational/pg_witness.cpp v5/relational/pg_literals.hpp v5/relational/pg_aligned_witness.hpp v5/relational/pg_catalog_records.hpp v5/program/archive.cpp v5/program/evidence.hpp $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -std=c++20 -fPIC -ffunction-sections -fdata-sections -Wl,--gc-sections -Isrc/host -Iv5/program $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -larchive -o "$@"

$(BUILD_DIR)/v5-standard-native-parts: v5/standard/build_parts.cpp $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -std=c++20 -Wall -Wextra $(HOST_FLAGS) -Isrc/host "$<" "$(BUILD_DIR)/host/common.o" $(HOST_LIBS) -larchive -o "$@"
RELATIONAL_SOURCE = v5/relational/source.cpp v5/relational/literals.cpp v5/relational/factories.cpp v5/relational/sqllogic.cpp v5/relational/produce.cpp
ORIGINAL_TYPES = v5/relational/original/types.cpp
ORIGINAL_PRODUCER = v5/relational/original/main.cpp v5/relational/original/portable.cpp v5/relational/original/inputs.cpp v5/relational/original/grid.cpp $(ORIGINAL_TYPES) v5/relational/source.cpp
$(BUILD_DIR)/v5-relational-original: $(ORIGINAL_PRODUCER) v5/relational/original/types.hpp v5/relational/original/portable.hpp v5/relational/original/inputs.hpp v5/relational/original/profile.hpp v5/relational/evidence.hpp $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -std=c++20 -fPIC -Wall -Wextra -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) $(shell pkg-config --cflags --libs sqlite3) -ldl -larchive -o "$@"

$(BUILD_DIR)/v5-duckdb-original-worker: v5/relational/original/worker.cpp $(ORIGINAL_TYPES) v5/relational/original/types.hpp
	mkdir -p "$(dir $@)"
	$(CXX) $(CXXFLAGS) -std=c++20 -fPIC -Wall -Wextra -Isrc/host -isystem "$(DUCKDB_ORIGINAL_SDK)/usr/include" $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(shell pkg-config --libs jsoncpp) -L"$(DUCKDB_ORIGINAL_SDK)/usr/lib" -lduckdb -o "$@"

$(BUILD_DIR)/v5-relational-source-evidence: $(RELATIONAL_SOURCE) v5/relational/evidence.hpp $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Wall -Wextra -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -larchive -o "$@"

$(BUILD_DIR)/host/%.o: src/host/%.cpp src/host/common.hpp
	mkdir -p "$(dir $@)"
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Wall -Wextra $(HOST_FLAGS) -MMD -MP -c "$(abspath $<)" -o "$@"

-include $(wildcard $(BUILD_DIR)/host/*.d)

HOST_OBJECTS = common link probes project bundle publication
$(BUILD_DIR)/project-miner: $(addprefix $(BUILD_DIR)/host/,$(addsuffix .o,$(HOST_OBJECTS) cli))
	$(CXX) $^ $(HOST_LIBS) -o "$@"

PROGRAM_EVIDENCE = v5/program/main.cpp v5/program/archive.cpp v5/program/import.cpp v5/program/literal.cpp v5/program/table.cpp v5/program/media.cpp v5/program/registry.cpp
$(BUILD_DIR)/v5-numeric-program-parts: v5/numeric/registry.cpp v5/numeric/literal.hpp $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -std=c++20 -fPIC -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -larchive -o "$@"

NUMERIC_SOURCE = v5/numeric/authenticated_source.cpp v5/numeric/source_index.cpp v5/numeric/source_cases.cpp v5/numeric/source_math.cpp v5/numeric/source_main.cpp
$(BUILD_DIR)/v5-numeric-source-evidence: $(NUMERIC_SOURCE) v5/numeric/source_evidence.hpp $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -std=c++20 -fPIC -Wall -Wextra -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) $(shell pkg-config --cflags --libs tree-sitter libarchive) -ldl -o "$@"

$(BUILD_DIR)/v5-numeric-source-lowering: v5/numeric/source_lowering.cpp v5/numeric/closed_formula_native.hpp v5/numeric/closed_formula_standard.hpp v5/fixtures/standard_program_transport.h v5/fixtures/standard_program_service.h $(BUILD_DIR)/host/common.o | $(BUILD_DIR)/v5-numeric-source-evidence
	$(CXX) $(CXXFLAGS) -std=c++20 -fPIC -Wall -Wextra -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/v5-pure-program-runtime: v5/numeric/python_capsule.cpp v5/program/archive.cpp v5/program/followthrough_source.cpp v5/program/followthrough.hpp $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -std=c++20 -fPIC -ffunction-sections -fdata-sections -Wl,--gc-sections -Isrc/host -Iv5/program $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -larchive -o "$@"

$(BUILD_DIR)/v5-program-source-evidence: $(PROGRAM_EVIDENCE) v5/program/evidence.hpp $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Wall -Wextra -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -larchive -o "$@"

FORMULA_INTAKE = v5/program/formula_main.cpp v5/program/formula_standard.cpp v5/program/formula_intake.cpp v5/program/archive.cpp
STANDARD_PROGRAM = v5/program/standard_program.cpp v5/program/standard_lisp.cpp v5/program/standard_oracle.cpp
FOLLOWTHROUGH = v5/program/followthrough_main.cpp v5/program/followthrough_source.cpp v5/program/registry.cpp $(STANDARD_PROGRAM) $(filter-out v5/program/formula_main.cpp,$(FORMULA_INTAKE))
$(BUILD_DIR)/v5-program-source-followthrough: $(FOLLOWTHROUGH) v5/program/followthrough.hpp v5/program/formula.hpp v5/program/evidence.hpp v5/program/standard_program.hpp $(BUILD_DIR)/host/common.o | $(BUILD_DIR)/v5-jq-program-parts
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Wall -Wextra -Isrc/host $(HOST_FLAGS) $(shell pkg-config --cflags libxml-2.0) $(filter %.cpp %.o,$^) $(HOST_LIBS) $(shell pkg-config --libs libxml-2.0) -larchive -o "$@"

$(BUILD_DIR)/v5-openformula-intake: $(FORMULA_INTAKE) v5/program/formula.hpp v5/program/evidence.hpp $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Wall -Wextra -Isrc/host $(HOST_FLAGS) $(shell pkg-config --cflags libxml-2.0) $(filter %.cpp %.o,$^) $(HOST_LIBS) $(shell pkg-config --libs libxml-2.0) -larchive -o "$@"

$(BUILD_DIR)/project-regression: tests/project/regression.cpp $(BUILD_DIR)/host/common.o | $(BUILD_DIR)/project-miner $(BUILD_DIR)/brick-scan
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $^ $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/rsi-score: rsi/score.cpp $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $^ $(HOST_LIBS) -o "$@"

.PHONY: check-project
check-project: $(BUILD_DIR)/project-miner $(BUILD_DIR)/brick-scan $(BUILD_DIR)/project-regression
	"$(BUILD_DIR)/project-regression"

$(BUILD_DIR)/package-pilot: project-input/package.cpp $(addprefix $(BUILD_DIR)/host/,$(addsuffix .o,common probes project link))
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $^ $(HOST_LIBS) -o "$@"

V5_OBJECTS = acquisition integration pilot_api projections retained_import qualified_bindings category_coverage category_discovery database worker queue latch fifo measures xxhash sequences prefix file_qualification binding_identity archive_names decoded_text backfill digest_nomination declaration_rank upstream_documentation gap_admission gap_batch adapter_assessment measurement_discovery exploratory registered_source_pass utc_family family_batch family_preflight sqlite_family_dispatch family_profile family_semantics family_stage reviewed_batch cli
V5_LIBS = $(HOST_LIBS) -lsqlite3 -larchive
V5_OBJECTS += program_campaign
V5_OBJECTS += sqlite_projection sqlite_projection_emission
V5_OBJECTS += digest_qualification typed_reader_import frame_qualification regular_release frame_ordinary png_qualification
V5_OBJECTS += bulk_qualification bulk_gmp bulk_mpfr bulk_eligibility bulk_native
V5_OBJECTS += bulk_stdlib
V5_OBJECTS += bulk_gsl
V5_OBJECTS += corpus_mining boxed_qualification json_program standard_program_reference
V5_OBJECTS += native_file_program relational_enrollment relational_reference
V5_OBJECTS += relational_math
V5_OBJECTS += bulk_discovery

GIR_ANNOTATIONS = v5/reference/gir_annotations.cpp v5/reference/gir_annotations_main.cpp v5/reference/gir_annotations_model.cpp v5/reference/gir_annotations_witness.cpp
$(BUILD_DIR)/v5-gir-annotations: $(GIR_ANNOTATIONS) v5/reference/gir_annotations.hpp src/experiments/gir_document.hpp $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Wall -Wextra -Isrc/host -Isrc/experiments $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -lpugixml -larchive -o "$@"

$(BUILD_DIR)/v5-gir-annotations-check: tests/v5/gir_annotations.cpp v5/reference/gir_annotations_model.cpp v5/reference/gir_annotations_witness.cpp v5/reference/gir_annotations.hpp src/experiments/gir_document.hpp $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Wall -Wextra -Isrc/host -Isrc/experiments -Iv5/reference $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -lpugixml -o "$@"

.PHONY: check-gir-annotations
check-gir-annotations: $(BUILD_DIR)/v5-gir-annotations-check
	"$<"
$(BUILD_DIR)/v5/%.o: v5/native/%.cpp v5/native/pilot.hpp
	mkdir -p "$(dir $@)"
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) -MMD -MP -c "$(abspath $<)" -o "$@"
$(BUILD_DIR)/v5-miner: $(addprefix $(BUILD_DIR)/v5/,$(addsuffix .o,$(V5_OBJECTS))) $(addprefix $(BUILD_DIR)/host/,$(addsuffix .o,$(HOST_OBJECTS))) | $(BUILD_DIR)/brick-mine $(BUILD_DIR)/brick-scan
	$(CXX) $^ $(V5_LIBS) -o "$@"
-include $(wildcard $(BUILD_DIR)/v5/*.d)

$(BUILD_DIR)/replay-gaps: replay-gaps/replay.cpp $(BUILD_DIR)/host/common.o $(BUILD_DIR)/host/bundle.o
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $^ $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/telemetry-replay: replay-gaps/telemetry.cpp $(BUILD_DIR)/host/common.o $(BUILD_DIR)/host/bundle.o
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $^ $(HOST_LIBS) -o "$@"

ROW_REPLAY_INPUTS = replay-gaps/row-trial.cpp replay-gaps/row-trial.hpp $(BUILD_DIR)/host/common.o $(BUILD_DIR)/host/bundle.o
$(BUILD_DIR)/path-replay: replay-gaps/path-metadata.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/row-boundary-replay: replay-gaps/row-boundaries.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/reachability-replay: replay-gaps/reachability.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/sensor-history-replay: replay-gaps/sensor-history.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/booking-state-replay: replay-gaps/booking-state.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/row-order-replay: replay-gaps/row-order.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/stock-state-replay: replay-gaps/stock-state.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/sensor-conflicts-replay: replay-gaps/sensor-conflicts.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/xml-chain-replay: replay-gaps/xml-chains.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/zip-chain-replay: replay-gaps/zip-chains.cpp replay-gaps/zip-fixture.hpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -larchive -o "$@"

$(BUILD_DIR)/directory-count-replay: replay-gaps/directory-count.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/depot-count-replay: replay-gaps/depot-count.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/typed-reconciliation: replay-gaps/typed-reconciliation.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/typed-uri-replay: replay-gaps/typed-uri.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/typed-closure-replay: replay-gaps/typed-closure.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/coverage-audit: replay-gaps/coverage-audit.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/residual-closure-replay: replay-gaps/residual-closure.cpp replay-gaps/xml-fixture.hpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(shell pkg-config --cflags libxml-2.0) $(filter %.cpp %.o,$^) $(HOST_LIBS) $(shell pkg-config --libs libxml-2.0) -o "$@"

$(BUILD_DIR)/residual-uri-replay: replay-gaps/residual-uri.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/residual-zip-replay: replay-gaps/residual-zip.cpp replay-gaps/zip-fixture.hpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -larchive -o "$@"

$(BUILD_DIR)/residual-directory-replay: replay-gaps/residual-directory.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/residual-ranking: replay-gaps/residual-ranking.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/unordered-singletons-replay: replay-gaps/unordered-singletons.cpp replay-gaps/xml-fixture.hpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(shell pkg-config --cflags libxml-2.0) $(filter %.cpp %.o,$^) $(HOST_LIBS) $(shell pkg-config --libs libxml-2.0) -o "$@"

$(BUILD_DIR)/unordered-telemetry-replay: replay-gaps/unordered-telemetry.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/unordered-scheduling-replay: replay-gaps/unordered-scheduling.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/unordered-dispatch-replay: replay-gaps/unordered-dispatch.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/unordered-bookings-replay: replay-gaps/unordered-bookings.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/unordered-finance-replay: replay-gaps/unordered-finance.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/uri-fragment-replay: replay-gaps/uri-fragments.cpp $(ROW_REPLAY_INPUTS)
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/library-pilot: src/experiments/discovery.cpp src/experiments/gir_document.hpp src/experiments/pilot.cpp src/experiments/pilots.hpp src/experiments/original_adapter.hpp $(BUILD_DIR)/host/common.o $(BUILD_DIR)/host/bundle.o
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -lpugixml -o "$@"

$(BUILD_DIR)/shared-review: shared/requests.cpp shared/consumer.cpp shared/review.cpp shared/qualification.hpp $(BUILD_DIR)/host/common.o $(BUILD_DIR)/host/bundle.o
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(HOST_LIBS) -larchive -lsqlite3 -o "$@"

$(BUILD_DIR)/experiments/%.o: src/experiments/%.cpp
	mkdir -p "$(dir $@)"
	$(CXX) $(CXXFLAGS) -Isrc/host -fPIC -std=c++20 -Wall -Wextra $(HOST_FLAGS) -MMD -MP -c "$(abspath $<)" -o "$@"
-include $(wildcard $(BUILD_DIR)/experiments/*.d)

$(BUILD_DIR)/extract-row-kernels: row-ops/mined/source/extract.cpp $(BUILD_DIR)/experiments/duckdb.o $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -std=c++20 -fPIC -Isrc/host -Isrc/experiments $(HOST_FLAGS) $^ $(HOST_LIBS) -o "$@"

QUALIFICATION_OBJECTS = $(addprefix $(BUILD_DIR)/experiments/,$(addsuffix .o,discovery duckdb qualification)) $(BUILD_DIR)/host/common.o $(BUILD_DIR)/host/bundle.o
$(BUILD_DIR)/row-pilot: row-ops/driver.cpp row-ops/qualification.cpp shared/requests.cpp $(QUALIFICATION_OBJECTS)
	$(CXX) $(CXXFLAGS) -std=c++20 -fPIC -Isrc/host -Isrc/experiments $(HOST_FLAGS) $^ $(HOST_LIBS) -lpugixml -o "$@"

$(BUILD_DIR)/shared/%.o: shared/%.cpp
	mkdir -p "$(dir $@)"
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host -Isrc/experiments $(HOST_FLAGS) -MMD -MP -c "$(abspath $<)" -o "$@"
-include $(wildcard $(BUILD_DIR)/shared/*.d)
$(BUILD_DIR)/shared-pilot: $(addprefix $(BUILD_DIR)/shared/,$(addsuffix .o,start build qualify requests consumer)) $(QUALIFICATION_OBJECTS)
	$(CXX) $^ $(HOST_LIBS) -larchive -lsqlite3 -lpugixml -o "$@"

$(BUILD_DIR)/shared-ledger: $(addprefix $(BUILD_DIR)/shared/,$(addsuffix .o,ledger requests)) $(BUILD_DIR)/experiments/discovery.o $(BUILD_DIR)/host/bundle.o $(BUILD_DIR)/host/common.o
	$(CXX) $^ $(HOST_LIBS) -lpugixml -o "$@"

$(BUILD_DIR)/language-check: tests/language.cpp
	mkdir -p "$(BUILD_DIR)"
	$(CXX) $(CXXFLAGS) -std=c++20 -Wall -Wextra $< -o "$@"

.PHONY: check-language check
check-language: $(BUILD_DIR)/language-check
	"$<" .
check: check-language check-project

$(BUILD_DIR)/v5-harness: v5/native/test_harness.cpp $(BUILD_DIR)/host/common.o | $(BUILD_DIR)/language-check $(BUILD_DIR)/project-regression $(BUILD_DIR)/v5-inventory
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $^ $(HOST_LIBS) -o "$@"

$(BUILD_DIR)/v5-harness-check: tests/v5/harness.cpp $(BUILD_DIR)/host/common.o | $(BUILD_DIR)/v5-harness
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $^ $(HOST_LIBS) -o "$@"

.PHONY: check-v5-harness
check-v5-harness: $(BUILD_DIR)/v5-harness-check
	"$<" "$(BUILD_DIR)/v5-harness" v5/test-registry.json

$(BUILD_DIR)/v5-recovery: tests/v5/recovery.cpp $(addprefix $(BUILD_DIR)/v5/,$(addsuffix .o,$(filter-out cli,$(V5_OBJECTS)))) $(addprefix $(BUILD_DIR)/host/,$(addsuffix .o,$(HOST_OBJECTS)))
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host -Iv5/native $(HOST_FLAGS) $^ $(V5_LIBS) -o "$@"

.PHONY: check-v5-queue
check-v5-queue: $(BUILD_DIR)/v5-miner $(BUILD_DIR)/v5-recovery $(BUILD_DIR)/brick-scan
	"$(BUILD_DIR)/v5-recovery"

$(BUILD_DIR)/v5-relational-math-check: tests/v5/relational_math.cpp $(BUILD_DIR)/v5/relational_math.o $(BUILD_DIR)/host/common.o
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host -Iv5/native $(HOST_FLAGS) $^ $(HOST_LIBS) -o "$@"

.PHONY: check-v5-relational-math
check-v5-relational-math: $(BUILD_DIR)/v5-relational-math-check
	"$<" "$(RELATIONAL_MPFR)"

V5_INVENTORY_OBJECTS = inventory_main picker_inventory replay_usage binding_migration pending_discovery file_value_admission file_value_replay numeric_demand writer uri_reader recursive_files json_writer nested_lists schedule file_records parent_paths filter_extension relational_rows column first_items text_column nested_writer xml_reader structured_read_alias reverse_groups
V5_INVENTORY_OBJECTS += run_relation_review
$(BUILD_DIR)/v5-inventory: $(addprefix $(BUILD_DIR)/v5/,$(addsuffix .o,$(V5_INVENTORY_OBJECTS) $(filter-out cli,$(V5_OBJECTS)))) $(addprefix $(BUILD_DIR)/host/,$(addsuffix .o,$(HOST_OBJECTS))) | $(BUILD_DIR)/replay-gaps $(BUILD_DIR)/brick-scan
	$(CXX) $^ $(V5_LIBS) -o "$@"

$(BUILD_DIR)/v5-gap-review: v5/native/gap_review.cpp $(addprefix $(BUILD_DIR)/v5/,$(addsuffix .o,$(filter-out cli,$(V5_OBJECTS)))) $(addprefix $(BUILD_DIR)/host/,$(addsuffix .o,$(HOST_OBJECTS))) | $(BUILD_DIR)/v5-inventory
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host $(HOST_FLAGS) $^ $(V5_LIBS) -o "$@"

$(BUILD_DIR)/v5-gap-check: tests/v5/gap.cpp $(addprefix $(BUILD_DIR)/v5/,$(addsuffix .o,$(filter-out cli,$(V5_OBJECTS)))) $(addprefix $(BUILD_DIR)/host/,$(addsuffix .o,$(HOST_OBJECTS)))
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host -Iv5/native $(HOST_FLAGS) $^ $(V5_LIBS) -o "$@"

.PHONY: check-v5-gap
check-v5-gap: $(BUILD_DIR)/v5-gap-review $(BUILD_DIR)/v5-gap-check
	"$(BUILD_DIR)/v5-gap-check"

$(BUILD_DIR)/v5-input-claim-trial: tests/v5/input-claim-trial.cpp $(addprefix $(BUILD_DIR)/v5/,$(addsuffix .o,$(filter-out cli,$(V5_OBJECTS)))) $(addprefix $(BUILD_DIR)/host/,$(addsuffix .o,$(HOST_OBJECTS)))
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host -Iv5/native $(HOST_FLAGS) $^ $(V5_LIBS) -o "$@"

$(BUILD_DIR)/v5-category-question-evidence: v5/native/category_question_evidence.cpp $(addprefix $(BUILD_DIR)/v5/,$(addsuffix .o,$(filter-out cli,$(V5_OBJECTS)))) $(addprefix $(BUILD_DIR)/host/,$(addsuffix .o,$(HOST_OBJECTS)))
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Wall -Wextra -Isrc/host -Iv5/native $(HOST_FLAGS) $^ $(V5_LIBS) -o "$@"

$(BUILD_DIR)/v5-category-question-links: v5/native/category_question_links.cpp $(addprefix $(BUILD_DIR)/v5/,$(addsuffix .o,$(filter-out cli,$(V5_OBJECTS)))) $(addprefix $(BUILD_DIR)/host/,$(addsuffix .o,$(HOST_OBJECTS)))
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Wall -Wextra -Isrc/host -Iv5/native $(HOST_FLAGS) $^ $(V5_LIBS) -o "$@"

$(BUILD_DIR)/v5-xml-domain: tests/v5/xml-domain.cpp tests/v5/xml-restricted.hpp src/experiments/original_adapter.hpp $(addprefix $(BUILD_DIR)/v5/,$(addsuffix .o,$(filter-out cli,$(V5_OBJECTS)))) $(addprefix $(BUILD_DIR)/host/,$(addsuffix .o,$(HOST_OBJECTS))) | $(BUILD_DIR)/brick-mine
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host -Iv5/native $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(V5_LIBS) -o "$@"

.PHONY: check-v5-xml-domain
check-v5-xml-domain: $(BUILD_DIR)/v5-xml-domain
	"$(BUILD_DIR)/v5-xml-domain"

$(BUILD_DIR)/v5-xpath-input: tests/v5/xpath-input.cpp tests/v5/xpath-input.hpp
	mkdir -p "$(BUILD_DIR)"
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 $(HOST_FLAGS) $< -lQt6Core -lpugixml -o "$@"

$(BUILD_DIR)/v5-xpath-admission: tests/v5/xpath-admission.cpp tests/v5/xpath-input.hpp $(addprefix $(BUILD_DIR)/v5/,$(addsuffix .o,$(filter-out cli,$(V5_OBJECTS)))) $(addprefix $(BUILD_DIR)/host/,$(addsuffix .o,$(HOST_OBJECTS))) | $(BUILD_DIR)/v5-xpath-input
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host -Iv5/native $(HOST_FLAGS) $(filter %.cpp %.o,$^) $(V5_LIBS) -o "$@"

.PHONY: check-v5-family
check-v5-family: $(BUILD_DIR)/v5-family-check
	"$<"

$(BUILD_DIR)/v5-family-check: tests/v5/family_batch.cpp $(addprefix $(BUILD_DIR)/v5/,$(addsuffix .o,$(filter-out cli,$(V5_OBJECTS)))) $(addprefix $(BUILD_DIR)/host/,$(addsuffix .o,$(HOST_OBJECTS)))
	$(CXX) $(CXXFLAGS) -fPIC -std=c++20 -Isrc/host -Iv5/native $(HOST_FLAGS) $^ $(V5_LIBS) -o "$@"
