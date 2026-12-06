# Program source evidence

`v5-program-source-evidence` takes a pinned local source registry and a
separately pinned whole-project split. It reads ordinary project scan
evidence, rechecks source archives against detached signatures or signed
distribution recipes, and ties extracted closures to the signed member
bytes. It also inventories program entry points and registered media modules.
These are separate forms of evidence. An entry point or FFmpeg filter
descriptor does not supply a callable dependency closure.

The expected observations come from bounded C++ rules. The text importer
follows literal input and output construction in GNU shell tests and
literal `@Tests` rows in upstream Perl files. Those source files are data.
The importer never evaluates a shell or Perl expression from a donor. It
requires exact corroboration from the signed literal output before keeping
a discriminating case. The media importer derives bounded numerical cases
from the signed manual and records FATE outputs as upstream regressions of
unestablished independence. The ordinary scanner remains the authority
for exact function ABI, source slices and supported closures.

The shared output schema is `program-source-evidence.schema.json`. Read
`disposition` before constructing a worker input. A raw entry, alias,
unproved closure or witness-only row supplies no qualifying credit.
`inventory_group` normalizes known provider variants in the lead count.
`operation_group` identifies the actual bounded behavior when a reference
rule establishes one. Explicit overlap entries keep predecessor operations
out of the fresh candidate pool.

## Build and replay

```bash
set -euo pipefail
volume=/run/media/whisper/UNLLM_CORPUS
mountpoint -q "$volume"
experiments="$volume/unllm/experiments/brick-miner"
evidence="$experiments/v5-program-evidence-IqB1ksM6"
scratch=$(mktemp -d "$experiments/v5-program-replay-XXXXXXXX")
make -j4 BUILD_DIR="$scratch/build" "$scratch/build/v5-program-source-evidence" check-language
eval_ref="$scratch/build/v5-program-source-evidence"
read -r registry_pin _ < <(sha256sum "$evidence/registry-final.json")
read -r partition_pin _ < <(sha256sum "$evidence/partition-final.json")
read -r manifest_pin _ < "$evidence/final-manifest.sha256"
"$eval_ref" verify "$evidence/registry-final.json" "$registry_pin" \
  "$evidence/partition-final.json" "$partition_pin" "$evidence/final-manifest.json" "$manifest_pin"
```

Use `development`, `holdout`, or `full` with the same registry and
partition arguments to obtain a new manifest. Phase boundaries are whole
source projects. The registry records the discovery gateway and source
rights separately from future execution scope. Its `archive` and
`provenance` fields name pinned local files. An ordinary scan can be
registered by adding its pinned inventory and report to `scan`.

To capture a scan with a real compilation database, build both ordinary
tools into the scratch directory. Program inputs retain their original
build configuration. The scan-only option copies supported closures and
produces the normal inventory. It leaves qualification and publication
out of that invocation.

```bash
make -j4 BUILD_DIR="$scratch/build" "$scratch/build/project-miner" "$scratch/build/brick-scan"
"$scratch/build/project-miner" --scan-only --scanner "$scratch/build/brick-scan" \
  --source "$source_tree" --database "$original_build" --provenance "$source_provenance" \
  --output "$scratch/scan"
```
