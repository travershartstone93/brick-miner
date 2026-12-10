# Brick Miner

Brick Miner discovers candidate operations in approved upstream libraries and applications. It materializes bounded implementations, checks them against independent evidence, and stages qualified bindings for [UNLLM](https://github.com/travershartstone93/unllm). UNLLM consumes reviewed catalogs through its ordinary planner and emitter. Activation is a separate review decision.

## Build and test

Use Linux with Make, Clang/LLVM development files, pkg-config and jq. The V5 build uses Qt 6 Core, JsonCpp, SQLite, libarchive, libxml2 and yaml-cpp. The GIR checks also use pugixml. Keep the corpus mounted for catalog and qualification work. The standard workspace layout puts `unllm-upgrade` beside this checkout for workflows that use Main's assets. [Source policy and scope](AGENTS.md)

From the repository root, build the native miner, companion tools and focused checks in scratch space on the corpus volume. The GIR target is present in the reviewed integration snapshot.

~~~sh
export CORPUS_ROOT=/run/media/whisper/UNLLM_CORPUS/unllm
mountpoint -q "$(dirname "$CORPUS_ROOT")"
run=$(mktemp -d "$CORPUS_ROOT/experiments/brick-miner/v5-quickstart-XXXXXXXX")
make -j3 BUILD_DIR="$run/build" v5-program-miner check-language check-gir-annotations
miner="$run/build/v5-miner"
"$miner" --help
~~~

## Verify a catalog and run a preflight

Verify the live package against the December 10 manifest pin, then inspect the signed declaration discovery checkpoint. Both commands check existing evidence. Catalog verification uses temporary space on the mounted volume.

~~~sh
live="$CORPUS_ROOT/boilerplate/active"
live_pin=147f1c8f7c119efccdf3c72ffa53525358a251355ea4a5311bf0b7d1e15f6e1c
"$miner" verify "$live" "$live_pin"

batch_pin=21b08d55c52d53e4776c71ed6d199ca0131c2401983bdeee8223581cb3984f4a
"$miner" status "$CORPUS_ROOT/experiments/brick-miner/v5-bulk-discovery-$batch_pin"
~~~

The ordinary qualification entry takes a plan and its SHA-256. Use the authenticated public SQL plan to compare the checked-out worker with the retained enrollment worker. The preflight reports eligible jobs, withheld evidence and the first blocker. [Corpus plan and launch contract](v5/AUTONOMOUS_CORPUS.md)

~~~sh
receipt="$CORPUS_ROOT/experiments/v5-miner-autonomous-200-n9FiROMn/public/miner-sql-enrollment-return.json"
printf '%s  %s\n' 59256803cae30ad363f9bfde9e9441e4c9b57fecab386ef30275d06916d1a970 "$receipt" | sha256sum -c
plan=$(jq -er '.plan.path' "$receipt")
pin=$(jq -er '.plan.sha256' "$receipt")
"$miner" mine-corpus "$plan" "$pin" --preflight > "$run/preflight.json"
jq '{eligible: .counts.eligible, first_blocker, candidate_attempts}' "$run/preflight.json"
~~~

The pending GIR and bulk-discovery integration resolution returns zero eligible SQL jobs on this plan. The worker pinned in the receipt at `7b255c29` returns 60. To reproduce that result, verify the retained worker digest and use its path in the same preflight command.

Use `mine-programs REQUEST SHA256 --preflight --offline` for registry-led source resolution with an authorized resolver and local cache. Launching a scored batch requires the exact approved plan, worker and preflight pins. [Program campaigns](v5/program/FOLLOWTHROUGH.md#run-a-native-program-campaign) · [Bulk discovery and restart](v5/BULK_DISCOVERY.md) · [Signed GIR annotation](v5/reference/GIR_ANNOTATIONS.md)

## V5 checkpoint

**December 10, 2026.** The single-run target is **200 net-new, distinct usable capabilities**. Repeated jobs, aliases, discoveries and prepared test cases carry no addition credit.

| Stage | Measured result |
|---|---|
| Live catalog | Manifest `147f1c8f`. UNLLM passed the ordinary LF SHA-256 and ZIP index workflows on this package. |
| Signed declaration discovery | 26 packages, 863 headers, 37,311 declaration sites and 21,032 candidate identities. The replay reproduced both sealed inventories and executed zero candidates. |
| Scored Gnumeric/jq batch | 213 jobs with zero model calls. Stage `38122b78` contains 95 provisional additions. Of these, 62 cleared both semantic review and independent evaluation. Publication is held. |
| Current SQL preflight | Revision `7b255c29` enrolled 30 DuckDB and 30 PostgreSQL jobs from 3,807 declarations. At least 140 more eligible jobs are needed before execution losses. The run has zero attempts and zero qualified or staged additions. |

The staged Miner resolution (tree `15d8d282ec`) passed the native build, language audit, GIR tests and full discovery replay. Using it for the SQL campaign still requires the enrollment code and matching source-policy authorization for the rebuilt resolver.

On the corpus volume, the public receipts for the staged and SQL results are under `experiments/v5-miner-autonomous-200-n9FiROMn/public/`. The byte-for-byte discovery replay and integration verdict are under `experiments/brick-miner/v5-miner-merge-checkpoint-z7T7dN1M/`. [V5 reconciliation and historical qualification results](v5/RECONCILIATION.md)
