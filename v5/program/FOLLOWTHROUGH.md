# Resolve ranked releases to source and parts

`v5-program-source-followthrough PLAN SHA256 CACHE [--offline]` runs the
native release screen on pinned inventories and ranks application descriptions
within bounded family quotas. Supply signed CachyOS indexes in the normal scope.
The same scope can add `arch-core` and `arch-extra` entries with
`authority: unsigned_arch_discovery_hint`, exact index pins, and no signature.
The pinned release screen retains every package decision. A separate selection
receipt retains all promising leads, including quota, duplicate, description
and unsupported registry exclusions. This resolver retrieves official Arch
packages. It preserves CachyOS leads for a later retrieval profile.

The plan pins the source discovery authorization, release scope, Arch keyring,
reference tools and inputs. It has no project list. For a selected release the
resolver checks the package SHA-256, requires a trusted detached package
signature, and compares the signed release identity with the index. The
package's `.BUILDINFO` authenticates the exact Arch recipe. A static reader joins
source entries and available SHA-256, SHA-512 or BLAKE2b checksums by array
position. It supports one primary HTTPS tar archive or one checksummed Git tag
or commit. The signed recipe provides both the locator and independent byte
check. Git HTTP advertisements and single shallow packs have independent
download caps. Local Git verifies the pack, archives the pinned commit, and
checks the result against the signed checksum. A second representation with
export ignores disabled is tried only after a checksum mismatch and must pass
the same check. A recipe is read as data. No package script, installation or
candidate call is part of this command. Recognized packaging patches are
authenticated and retained with their unapplied disposition.

Profile dispatch follows authenticated archive contents. A Gnumeric
function/plugin registration surface runs the OpenFormula importer and emits
the standard worker opportunity and reference handoff. A jq native JSON
registration surface runs the evaluator's file-parts extractor twice from
the authenticated C source. It discovers the independent compatible reference
from registry descriptions and checks its signed package and different Rust
source before using its binary offline. Both clean extractor runs must agree
on dispositions and artifact digests. The source proof records the runtime
and oracle members from their signed packages. Other verified archives get
a member census and an explicit adapter exclusion.

The cache stores verified byte objects and finished release slots. Cache
markers move into place atomically after evidence is written. A restart with
the same plan and producer hashes verifies the output pins and reuses finished
slots. Online failures are eligible for another attempt. Resource limits
apply to the whole cache, including acquisition across attempts. The
persistent ledger records conservative payload reservations. Transfer records
give the saved HTTPS response bytes. The cache lock serializes writers.
An offline replay allows existing objects and the normal local distro package
cache. Decoder, Git, archive and acquisition bounds apply to supported inputs.
Reference generators retain their own probe bounds. A restart that sees a
bad completed receipt fails before reporting it as reusable.

## Replay

Build from this worktree using a new directory on the mounted corpus volume.
Use a fresh cache path for the cold pass and the same path for replay.
The `plan-release.json` receipt in
`v5-program-followthrough-ALWlCLvo` supplies an example pinned plan with family
quotas and independent reference inputs. Full paths and measurements are in
the run receipt beside it.

```bash
set -euo pipefail
volume=/run/media/whisper/UNLLM_CORPUS
mountpoint -q "$volume"
experiments="$volume/unllm/experiments/brick-miner"
evidence="$experiments/v5-program-followthrough-ALWlCLvo"
scratch=$(mktemp -d "$experiments/v5-followthrough-replay-XXXXXXXX")
make -j4 BUILD_DIR="$scratch/build" "$scratch/build/v5-program-source-followthrough" check-language
read -r plan_pin _ < "$evidence/plan-release.sha256"
resolver="$scratch/build/v5-program-source-followthrough"
"$resolver" "$evidence/plan-release.json" "$plan_pin" "$scratch/cache" > "$scratch/cold.json"
"$resolver" "$evidence/plan-release.json" "$plan_pin" "$scratch/cache" --offline > "$scratch/restart.json"
jq -e '.resumed_slots == (.projects|length) and (.transfers|length) == 0' "$scratch/restart.json"
```

Exit 0 means selected releases reached a prepared or explicitly unsupported
state. Exit 2 returns the partial JSON receipt and retryable release failures.
Exit 1 signals an invalid plan, cache, or other invocation-wide error.

The receipt's `mine_corpus_sources` pin names an array of ready-to-join
`sources` entries for the ordinary `v5-miner mine-corpus PLAN SHA256 --preflight`
command. Merge these into a fresh operator plan with the same trusted source
keyring, catalog comparisons, reservations and worker limits. The JSON entry
uses the `jq_program_parts` intake profile with signed provider and oracle
proof and two clean extractor manifests. The boxed entry is reference-only
until a reviewed runtime capsule is available. Keep the worker's preflight
report separate from the followthrough receipt. The resolver records zero
targets executed and zero qualifications. Miner owns qualification, novelty
review and staging.

## Run a native program campaign

Build the miner and the installed source adapters together with `make
v5-program-miner`. Run the ordinary entry with the digest of a batch request.

```bash
v5-miner mine-programs REQUEST.json REQUEST_SHA256 --preflight --offline
```

A request with schema `unllm.program-mining-request/1` takes a signed-source
discovery policy, a qualification policy, a per-source preparation limit, a
sampling seed, and enabled adapter profiles. Both policies are pinned by
absolute path and SHA-256. The qualification policy supplies the parent and
comparison catalogs, reserved evidence and resource limits. Its `sources`
field must be absent. Set `production_activation` to false. The supported
profiles are `registered_sql_factories` (a pinned source-test partition and
optional reserved-member commitment) and `signed_sql_bitcode` (an empty
object). A canonical `cache_root` allows the request to reuse signed releases
already acquired under the source policy. Offline mode uses verified local
objects. The miner records the resolver, tools, source assets and selected
projects in the campaign directory. A restart checks those records.

Inspect the emitted preflight for the number eligible, the comparison
baseline and the first unmet obligation. The qualification plan carries its
own exact digest for one bounded batch decision. Discovery, compilation of
internal parts and generation of reference cases do not increment the
qualified-brick count.
