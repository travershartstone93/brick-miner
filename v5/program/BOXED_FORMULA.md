# Boxed OpenFormula source intake

The Gnumeric route extends the source side of the corpus interface. Its
wire type is `unllm.program-openformula-discovery/1`. The Gnumeric ABI
requires a boxed invocation recipe. The current corpus string-view
adapter cannot consume it directly.

Each declaration carries a stable candidate ID and the exact function
descriptor, callback definition, plugin XML registration, and ABI header
locations in the approved upstream archive. The materialization key is
the plugin group, published spreadsheet name and descriptor symbol. A
worker must map that proof to the scoped signed module and its dependency
closure. Individual callbacks can be local symbols. The descriptor and
plugin service are the binding entry path.

A standard join contains the ODF 1.3 section ID, physical source line,
standard SHA-256, syntax and typed parameters. Reference cases contain
JSON arguments and the independent Calc result, with a separate type or
error status. The importer derives requests from the standard and the
registered ABI, without a target name list. Reference-only counts require
distinct non-error results of the same supported type. An exact known
predecessor, shared callback, unsupported ABI, ambiguous semantics or
unproved runtime stays visible with its disposition. A number of
matched standard names is an inventory measure.

The independent oracle fulfills source-side reference generation only.
The Gnumeric provider and its plugins stay unexecuted until Miner has
frozen the ordinary worker, runtime closure, exact scope and controls.

## Reproduce the boxed source evidence

Run from this branch's source tree with the corpus mounted. The packet
pins the candidate source, its signed package and recipe, the norm,
the independent executable, and its separate Calc runtime. The
partition assigns whole plugins before reference evaluation.

```bash
set -euo pipefail
volume=/run/media/whisper/UNLLM_CORPUS
mountpoint -q "$volume"
experiments="$volume/unllm/experiments/brick-miner"
evidence="$experiments/v5-program-evidence-IqB1ksM6/formula"
run=$(mktemp -d "$experiments/v5-formula-replay-XXXXXXXX")
make -j4 BUILD_DIR="$run/build" "$run/build/v5-openformula-intake" check-language
read -r packet_pin _ < <(sha256sum "$evidence/packet-repaired.json")
read -r partition_pin _ < <(sha256sum "$evidence/partition-repaired.json")
read -r full_pin _ < "$evidence/readiness.sha256"
"$run/build/v5-openformula-intake" verify \
  "$evidence/packet-repaired.json" "$packet_pin" \
  "$evidence/partition-repaired.json" "$partition_pin" "$run/observations" \
  "$evidence/readiness.json" "$full_pin"
```

Use `full`, `development` or `holdout` and omit the final two arguments
to construct a new manifest. In all phases, `reference_batches` records
the exact request and result digests. Each run writes the literal
requests and observations into its fresh scratch directory.

After verifying `readiness.json`, derive the proposed boxed worker roster
with `v5-openformula-intake select MANIFEST PIN`. The selector requires
the signed provider synopsis and exact descriptor export. It withholds
expression-node callbacks and operations whose result depends on worksheet
context outside the boxed inputs, such as `ROW`. The output is a worker
proposal with no qualification credit.
