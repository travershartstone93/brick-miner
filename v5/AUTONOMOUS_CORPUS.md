# Native corpus intake interface

The [Brick Miner quickstart](../README.md#verify-a-catalog-and-run-a-preflight) gives the current build, catalog verification and authenticated public preflight. Use the [program campaign entry point](program/FOLLOWTHROUGH.md#run-a-native-program-campaign) for registry-led acquisition under a matching discovery authority.

`v5-miner mine-corpus PLAN SHA256 --preflight` reads a pinned `unllm.corpus-mining-plan/1` and reports a deterministic roster of eligible and withheld evidence. The preflight may run without execution authority. Invoking the same command without the flag requires a trusted `scored-corpus-batch` registry entry, the corresponding `launch-decision.txt`, the exact preflight digest and the exact worker fingerprint. It uses the ordinary one-reservation bulk queue. `v5-miner resume QUEUE` verifies that reservation and continues within the original limits.

## Groundwork input

The plan contains the predecessor in `qualification_baseline`, all comparison catalogs in `comparison_catalogs`, variant and prepared exclusions in `reserved_evidence`, signed source entries in `sources`, the pinned compiler and keyring in `compiler` and `source_keyring`, and the existing bulk resource limits in `limits`. Set `acceptance.production_activation` to false and `acceptance.minimum_distinct` to the target. File and catalog references have `path` and `sha256`. Executable-profile source entries use the existing `package,version,archive,signature,signer,licenses,notice_members` fields and add one `discovery` reference. Source discovery supplies `unllm.program-source-discovery/1` with `source_archive_sha256`, `sites_scanned`, and a `declarations` array. The importer supplies the census. The operator plan selects sources and budgets.

Each declaration supplies:

- `entry` with `member`, positive source `line`, and the C++ qualified function `symbol`. The first supported ABI is `cxx17_string_view_to_string`, formally `std::string(std::string_view)`.
- `closure`, a list of source archive members and exact SHA-256 digests. Quoted includes resolve from the including member. Include guards and conditional directives retain their source meaning. Angled dependencies are limited to reviewed standard C++ headers. The entry may be an existing extractable header or a separable C++ translation unit.
- `semantics` with a source-derived normalized `operation` identifier, `input_mime`, `input_role`, and `output_role`. Use the same identifier and roles for equivalent variants. `semantic_evidence` lists source members, SHA-256 digests and positive line numbers. The intake generates the consumer contract from these fields.
- `input_domain` with `kind` (`ascii`, `octets` or `finite`), `maximum_bytes` through 4096, and a `source` member, SHA-256 digest and line. A finite domain also carries every allowed `values` entry and a pinned `unllm.program-input-domain/1` proof of completeness.
- `reference` with `origin` (one of `independent_implementation` or `normative_test_corpus`), a `source` pin and `cases`. The pinned `unllm.program-independent-cases/1` artifact must contain the same `origin` and the exact trials under `operations[operation]`. Each case carries lowercase `input_hex` and `output_hex`, plus a source `line`. Intake requires distinct inputs and outputs and rejects constant and identity examples.
- An explicit `pending_reason` may accompany incomplete declarations. The intake preserves the row and reason and does not enroll it.

The first adapter takes one bounded input file and returns a JSON string with the exact result octets as lowercase hexadecimal. It enforces the pinned domain before invoking the operation. Both execution arms use the same independent witnesses and a generated refusal that checks output preservation.

## Passive inputs

Use `kind: program_source_census` to retain a pinned Groundwork `unllm.program-source-evidence/1` source inventory and every pending disposition. Use `kind: gnumeric_boxed_source` with the signed source `opportunity` packet and optional `dependency_archives` entries with `archive`, `signature` and `signer`. The scanner derives callbacks, installed XML registrations, exported descriptor objects and ODF OpenFormula anchors and type tokens from the archives. It reads ELF metadata and searches the package cache for exact signed copies of installed dependencies. The optional `reference_handoff` joins a pinned `unllm.program-openformula-discovery/1` report on callback, descriptor, source and definition bytes and locations, ABI header and standard. These two routes retain source evidence and assign zero qualification credit. Boxed calls require their own ordinary execution profile and exact authority.

## Launch decision

The published `unllm.corpus-mining-preflight/1` envelope exposes `worker_sha256`, `preflight_sha256`, counts, the first blocker and the complete source scope. Once the roster clears the minimum, the operator's `scored-corpus-batch` decision uses `decision: approved`, `proposal` (the exact plan path and digest), `worker_sha256` and `preflight_sha256` from that envelope. The trusted registry must have the plan digest and the signed-off decision digest before launch. The worker rederives eligibility and checks those pins before creating the reservation.

## Main return

The ordinary sealed `unllm.bulk-qualification-return/1` supplies `parent`, `catalog`, `catalog_review`, `members`, `summary`, `net_new_selectable`, and the inherited conditional and typed-reader pointers. `members[].binding` gives the exact identity and contract digest. Each new member carries its scope, standalone, integration and test receipts from the native bulk publisher. `summary.numeric_scope.program_sources` carries the discovery pins, comparison evidence, complete dispositions and importer counts. Per-binding materialization evidence and the original files remain under the binding archive. The worker and preflight hashes are part of the terminal ledger. Program-source extraction is identified as `mined_application` in the ordinary component metadata.

Report the first blocker from preflight and classify fixtures as development controls with zero qualification credit.

## Boxed formulas and JSON program parts

The boxed profile uses the shared Main transport, a typed Gnumeric call expression in an initialized workbook, and a verified descriptor from the exact signed module. The bridge is compiled once into the reviewed capsule. Supplying its immutable `runtime.json` pin as `sources[].runtime` gives preflight enough material to check callable and witness shapes. Runtime ABI, reference identity, required arity and dependency proof all have independent gates. The file programs check every argument before the first callback and use atomic destination publication. Binary64 results use a relative `1e-12 * max(1, |actual|, |expected|)` comparison. Strings, logical values and error codes compare exactly.

The optional jq source uses the original and repeated independently prepared file-service manifests, the signed jq and jaq package identities, the jq packaging recipe, and exact signed runtime and oracle archive members. Both parts have ordinary standalone and emitter arms. Their case envelopes and result comparison differ and remain versioned by profile. The staged formula view is `boxed-formulas.json` keyed to the same logical bindings and contract hashes as qualified SQLite lookup. A consumer mounts `bundle/runtime/boxed-formulas` at `/opt/brick-boxed`. JSON native services and their signed dependencies use content-addressed `bundle/runtime/json-parts` at `/opt/brick-json`.

The approved four-function engineering panel exercised 61 independent rows in each of its two ordinary arms, eight malformed-input refusals and four exact removals. Its receipts have zero qualification credit. A separate scored grant must match the exact multi-source plan and worker preflight before the scheduler can reserve a measured batch.
