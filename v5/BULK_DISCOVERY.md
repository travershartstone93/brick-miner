# Bulk signed declaration discovery

The native unattended queue can enumerate an authorized signed package batch. Use the batch pin registered in `family-launch-authorities.json`. The batch and its registered decision bind both comparison catalog manifests, every archive and detached signature, exact signers, the verification keyring and the resource limits. The adjacent public summary records the expected header and archive-byte totals and operator exclusions. Discovery uses local archives and syntax-only Clang scans.

```bash
batch=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-corpus-throughput-XBYBkcka/public/batch.json
pin=21b08d55c52d53e4776c71ed6d199ca0131c2401983bdeee8223581cb3984f4a
run=$(mktemp -d /run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-bulk-replay-XXXXXXXX)
make -j4 BUILD_DIR="$run/build" "$run/build/v5-miner"
mapfile -t catalogs < <(jq -r '.qualification_baseline, .comparison_catalogs[] | .path,.sha256' "$batch")
"$run/build/v5-miner" unattended "${catalogs[@]}" --bulk-discovery "$batch" "$pin" --steps 18
```

The first output line gives the queue directory. Use `status DIR` to inspect it or `resume DIR [--steps N]` to advance it. A step means at most 16 signed headers from one package. Omit `--steps` to continue to the end. The first launch with `--steps 0` admits the batch and writes the empty scan checkpoint. Launching again with the same pins returns the same reservation. Use the original binaries to resume that reservation. The checkout path can be embedded in a rebuilt binary. `cancel DIR` stops dispatch after a committed page and an explicit `resume DIR` clears that stop. Deadline and storage limits still apply.

The SQLite checkpoint orders pages by the proposal's package order and member path. It commits the page, its header dispositions, every declaration site and observed transitive header pins in one transaction. A failed or interrupted transaction can be scanned again. Completed pages are retained. A resume revalidates the request and tool pins and checks compiler dependencies recorded for committed scans. Per-header C/C++ alternatives are syntax-only compiler contexts. Known umbrella headers provide context before scanning some guarded package headers.

## Inventory for qualification intake

- `bulk-inventory.json` uses `unllm.bulk-declaration-inventory/1`. It includes the batch, sources, catalog and compiler inputs, stage counts, per-package header/site/candidate counts, exclusions, transitive compiler header pins and the digests of both JSONL payloads.
- `headers.jsonl` includes a terminal disposition for every signed `usr/include` member in the `.h`, `.hpp` and `.hxx` scope. A parsed header can contain no supported declarations. An unparsed header preserves the attempted contexts, compiler disposition and bounded diagnostics. Other files under the include root appear in the source's excluded member list.
- `declarations.jsonl` contains discovered public function, type, enum and variable declaration sites. `site_id` binds the archive, header path, coordinates, symbol, kind and signature. The callable `candidate_id` incorporates source archive, symbol, owning scope, language linkage and canonical type. Internal linkage also binds the header. Duplicate sites point to one representative site for the candidate. Conflicting C signatures under the same source and callable are marked ambiguous. A comparison-catalog name match identifies a review lead by exact registered callable spelling. Source-level aliases, wrapped behavior and semantic equivalence still require a qualification comparison.
- `pending_eligibility` is the discovery disposition of an external, fixed-arity C callable without a recorded ambiguity or comparison name hit. It makes no claim about runtime ABI, approved domain, effects, semantic novelty, or qualified behavior. Other rows record the concrete discovery disposition. A consumer should join by `candidate_id` and dispatch only after its own eligibility check.

The scan uses one worker and runs no package programs, build scripts, candidate probes or model calls. It inventories declarations under the recorded compiler contexts. Preprocessor-only APIs, disabled build configurations, unavailable declarations in unparsed headers, runtime exports and licenses for redistribution require separate review. Keep discovery counts and stage credit separate. Miner owns eligibility, qualification and export. Main owns ordinary consumer replay.
