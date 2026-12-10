# Bulk signed declaration discovery

The native unattended queue can enumerate an authorized signed package batch. Use the batch pin registered in `family-launch-authorities.json`. The batch and its registered decision bind both comparison catalog manifests, every archive and detached signature, exact signers, the verification keyring and the resource limits. The adjacent public summary records the expected header and archive-byte totals and operator exclusions. Discovery uses local archives and syntax-only Clang scans. [Build the V5 miner](../README.md#build-and-test)

Inspect the completed 26-package checkpoint with the `miner` and `CORPUS_ROOT` variables from the quickstart.

```bash
pin=21b08d55c52d53e4776c71ed6d199ca0131c2401983bdeee8223581cb3984f4a
"$miner" status "$CORPUS_ROOT/experiments/brick-miner/v5-bulk-discovery-$pin"
```

For a new approved reservation, set `batch` to the exact authorized proposal and `pin` to its recorded SHA-256. Start with zero pages to record the reservation, then advance with the same worker.

```bash
mapfile -t catalogs < <(jq -r '.qualification_baseline, .comparison_catalogs[] | .path,.sha256' "$batch")
"$miner" unattended "${catalogs[@]}" --bulk-discovery "$batch" "$pin" --steps 0 > "$run/discovery-start.log"
IFS= read -r queue < "$run/discovery-start.log"
"$miner" resume "$queue" --steps 1
```

Use `status DIR` to inspect the reservation. Each step advances up to 16 signed headers from one package. Omitting `--steps` on resume continues to the end. A repeated launch with the same inputs and tool digests returns the same reservation. Resume with the original worker and scanner binaries. Their digests can depend on the checkout path. `cancel DIR` stops dispatch after a committed page and an explicit `resume DIR` clears that stop. Deadline and storage limits still apply.

The December 10 verification replay used a separate output directory exposed at the reservation path inside a read-only, offline sandbox. Its scripts and exact source snapshot are in `$CORPUS_ROOT/experiments/brick-miner/v5-miner-merge-checkpoint-z7T7dN1M/`. This replay preserved the existing reservation and reproduced both sealed payloads byte for byte.

The SQLite checkpoint orders pages by the proposal's package order and member path. It commits the page, its header dispositions, every declaration site and observed transitive header pins in one transaction. A failed or interrupted transaction can be scanned again. Completed pages are retained. A resume revalidates the request and tool pins and checks compiler dependencies recorded for committed scans. Per-header C/C++ alternatives are syntax-only compiler contexts. Known umbrella headers provide context before scanning some guarded package headers.

## Inventory for qualification intake

- `bulk-inventory.json` uses `unllm.bulk-declaration-inventory/1`. It includes the batch, sources, catalog and compiler inputs, stage counts, per-package header/site/candidate counts, exclusions, transitive compiler header pins and the digests of both JSONL payloads.
- `headers.jsonl` includes a terminal disposition for every signed `usr/include` member in the `.h`, `.hpp` and `.hxx` scope. A parsed header can contain no supported declarations. An unparsed header preserves the attempted contexts, compiler disposition and bounded diagnostics. Other files under the include root appear in the source's excluded member list.
- `declarations.jsonl` contains discovered public function, type, enum and variable declaration sites. `site_id` binds the archive, header path, coordinates, symbol, kind and signature. The callable `candidate_id` incorporates source archive, symbol, owning scope, language linkage and canonical type. Internal linkage also binds the header. Duplicate sites point to one representative site for the candidate. Conflicting C signatures under the same source and callable are marked ambiguous. A comparison-catalog name match identifies a review lead by exact registered callable spelling. Source-level aliases, wrapped behavior and semantic equivalence still require a qualification comparison.
- `pending_eligibility` is the discovery disposition of an external, fixed-arity C callable without a recorded ambiguity or comparison name hit. It makes no claim about runtime ABI, approved domain, effects, semantic novelty, or qualified behavior. Other rows record the concrete discovery disposition. A consumer should join by `candidate_id` and dispatch only after its own eligibility check.

The scan uses one worker and runs no package programs, build scripts, candidate probes or model calls. It inventories declarations under the recorded compiler contexts. Preprocessor-only APIs, disabled build configurations, unavailable declarations in unparsed headers, runtime exports and licenses for redistribution require separate review. Keep discovery counts and stage credit separate. Miner owns eligibility, qualification and export. Main owns ordinary consumer replay.
