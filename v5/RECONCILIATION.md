# V5 reconciliation and handoff

The [project quickstart](../README.md#build-and-test) covers the current native tools. The [December 10 checkpoint](../README.md#v5-checkpoint) records the live catalog and the status of the single-run target. Earlier experiments below retain their original catalog pins.

The November 27 testing harness supplement is active during V5. It calls for an inventory of existing native tests and then a shared runner and receipt slice. The November 27 research directions are deferred until after V5 evaluation. [Harness adoption](#testing-harness-adoption)

The H1b worker qualified `first_matching_field` at four supplied requests. Six ordinary TSV-input variants passed 26 executions per catalog arm, and exact removal blocked every plan. [First-match qualification](#h1b-first-matching-field)

The H1b worker qualified `filter_membership` at four supplied requests. Six ordinary TSV-input variants passed 22 executions per catalog arm, and exact removal blocked every plan. [Membership qualification](#h1b-exact-row-membership)

The H1b worker qualified `first_items` at five supplied requests. Five ordinary count variants passed 18 executions per catalog arm, and exact removal blocked every plan. [Prefix selection qualification](#h1b-ordered-prefix-selection)

The H1b worker qualified `running_total` at 6 supplied requests. Both ordinary TSV programs passed 32 executions per catalog arm, including signed bounds and overflow with later cancellation. [Running-total qualification](#h1b-checked-running-totals)

The H1b worker qualified `uri_records` at 8 supplied requests. All seven reviewed field projections passed ordinary emission and exact removal blocked delivery. [URI record qualification](#h1b-ordered-uri-record-projections)

The H1b worker qualified `previous_field` at 9 supplied requests. Both ordinary TSV programs distinguished a first row from an empty previous value, preserved row positions and passed 18 executions per catalog arm. The ranked check reconciled the existing ZIP projection. [Previous-field qualification](#h1b-per-key-previous-field)

The H1b worker qualified `xml_records` at 10 supplied requests. The emitted XPath projection passed 16 executions per catalog arm and exact removal blocked delivery. [XML reader qualification](#h1b-article-xpath-projection)

The H1b worker qualified `sqlite_records` at 10 supplied requests. The emitted scan projection passed 18 executions per catalog arm on read-only fixtures, and exact removal blocked delivery. The ranked check then reconciled the existing `tree_file_records` scope. [SQLite reader qualification](#h1b-read-only-ordered-sqlite-projection)

The H1b worker qualified both header modes of `read_csv_records` at 10 supplied requests. The emitted programs passed all 44 executions per catalog arm and exact removal blocked both. [CSV reader qualification](#h1b-csv-header-modes)

The H1b worker qualified `rank_records` at 10 supplied requests. All three ordinary TSV programs appended one-based row numbers while preserving source positions and visit order. Exact removal blocked all three. [Partition row numbering](#h1b-partition-row-numbering)

The H1b worker qualified `order_records` at 12 supplied requests. Three ordinary TSV programs preserved original row positions and passed on both catalog arms. Exact removal blocked all three. [Row ordering qualification](#h1b-stable-row-ordering)

The H1b worker reconciled the bounded `write_texts` scope at 13 supplied requests and qualified `derive_integer` at 12. All four integer operations passed ordinary TSV execution and exact removal blocked delivery. [Writer and integer arithmetic qualification](#h1b-json-writer-and-checked-integer-derivation)

The H1b worker qualified `annotate_group_measure` at 13 supplied requests. Four ordinary TSV programs passed with the same outputs and binaries on both catalog arms. Exact removal blocked every program. [Group-measure annotation](#h1b-group-measure-annotation)

The H1b worker qualified `aggregate_groups` at 19 supplied requests. Count, byte-distinct count and checked signed sum passed ordinary TSV execution. Exact removal blocked all three programs while retaining `group_rows`. [Group aggregation qualification](#h1b-checked-group-aggregation)

The H1b worker reconciled the existing H035 `read_json_records` scope and qualified `tab_records`, each used in 20 supplied requests. Removing the TSV reader left one typed input conversion open in each ordinary plan while preserving the downstream bindings. [Ranked reader qualification](#h1b-ranked-json-and-tsv-readers)

The H1b worker qualified `select_group_row` at 32 supplied requests. Two ordinary TSV programs preserved the selected rows and their source positions. [Group selection qualification](#h1b-positioned-group-selection)

The H1b worker reconciled the existing `write_lines` scope at 42 supplied requests and qualified retained t80 `column` at 36. Two ordinary TSV projection programs passed on both catalog arms, and exact removal blocked both. [Column and writer reconciliation](#h1b-ordered-column-projection)

`group_rows` passed scoped qualification at 51 supplied requests. The retained row kernels matched the signed and historical source evidence. Full positioned member sequences and composite-key counts passed through the ordinary emitter. [Grouping qualification](#h1b-exact-row-grouping)

`report_fields` passed detached qualification at rank 58 after the worker rechecked all 23 file pins in the higher-ranked filter evidence. Both supplied requests passed on the legacy arm, regular stage and detached TSV registration. The next pending binding is `group_rows` at 51 requests. [Ordered row-report qualification](#h1b-ordered-row-reports)

The migration join ranks `filter_records` first at 72 requests. Its detached scope verifies four operand modes, six comparisons, and the ordinary integer-field and text-literal paths. The next pending binding is `report_fields` at 58 requests. [Typed row-filter qualification](#h1b-typed-row-filter)

The joined audit covers all 100 archived requests, retaining each saved blocker, exact supplied plan, row-map residual and available fresh-English result. Its frequency ranking starts with `filter_records` at 72 requests, `report_fields` at 58 and `group_rows` at 51. Join these exact staged binding hashes to the migration ledger before choosing the highest-frequency binding still due for V5 qualification. [Joined audit and reproduction](../replay-gaps/RESULTS.md#joined-audit-of-all-100-requests)

The H016 and H065 replays close all 15 archived typed-conversion cases on supplied operations, with 20 output roles and 75 saved fixture passes. Fresh tests distinguish aggregate bank totals from any negative bank entry and exact lowercase `build` components from similarly named paths. Prepare a joined per-request audit across all five archived blocker cohorts before following up remaining capability needs. [Typed-conversion closure and evidence](../replay-gaps/RESULTS.md#csv-and-directory-constructions-close-the-typed-conversion-cohort)

The typed URI-list replay verifies H073, H075, H077 and H079 across five output roles and 20 saved fixtures. Exact writer removal blocks all five roles. Fresh controls distinguish URI identity, scheme matching, second-occurrence order and duplicate counting. H016 and H065 remain queued for scoped execution. [Typed URI-list replay and reproduction](../replay-gaps/RESULTS.md#typed-uri-list-constructions)

The typed-conversion reconciliation verifies prior executions for nine of the 15 requests and complete supplied plans for all 20 roles. The staged writer clears ten archived occurrences. H016 also needs the CSV input type. Six requests await scoped execution, with four URI-list cases forming the largest group. [Typed-conversion reconciliation and reproduction](../replay-gaps/RESULTS.md#typed-conversion-requests-and-retained-execution-evidence)

The final inventory and publishing replays close the 19-request prose-obligation cohort with 22 verified supplied roles, 95 saved fixture passes and 110 role outputs. H041's archived XPath also succeeds with the addition of stable exact deduplication. The next reconciliation covers the 15 archived requests with typed conversion gaps. [Cohort replay and evidence](../replay-gaps/RESULTS.md#inventory-and-publishing-close-the-prose-obligation-cohort)

The four URI-list replays exercise reversal, first-three distinct HTTPS selection, adjacent deduplication and last-occurrence order on the retained scalar and correlated readers. The fresh mixed-ending witness preserves URI spelling and distinguishes the archived comment and duplicate-order errors. [URI-list replay and evidence](../replay-gaps/RESULTS.md#uri-list-requests-with-uncovered-prose)

The four archive replays exercise five supplied roles on the retained ZIP readers and writers. Exact saved archives reproduce 25 output artifacts. The fresh ZIP distinguishes stable basename order, distinct folders, empty regular files and both H057 destinations. [ZIP replay and evidence](../replay-gaps/RESULTS.md#zip-requests-with-uncovered-prose)

The six directory replays exercise seven supplied roles on the retained reader and writers. Their fresh oracle covers exact byte identity, filename case and suffixes, hidden directory membership, shallow exclusions and all maximum-depth ties. The earlier H070 evidence already covers the seventh directory request in the prose-obligation cohort. [Directory replay and evidence](../replay-gaps/RESULTS.md#directory-requests-with-uncovered-prose)

The 19-request prose-obligation ranking reproduces 21 partial roles and one complete role. The retained catalog supplies all operations in the 22 manually supplied roles. The report credits H058 and H070's earlier fixture passes and ranks the six remaining directory requests first for scoped execution. [Prose-obligation ranking and reproduction](../replay-gaps/RESULTS.md#replies-with-uncovered-prose-and-no-typed-gap)

The H009 and H042 replays complete the zero-operation cohort with 32 verified supplied constructions and 160 saved fixture passes. The two final routes use retained inventory-history and XML group counts with the detached TSV writer. The cohort verifies construction after supplying operations. The next archived cohort has 19 replies with prose obligations and no typed conversion gap. [Cohort replay and evidence](../replay-gaps/RESULTS.md#inventory-and-publishing-close-the-zero-operation-cohort)

The four telemetry zero-operation replies use the retained qualified JSON projection in their supplied constructions. H034 and H036 use the detached TSV registration. Independent state and ordering controls distinguish inclusive latch reset, warm-streak boundaries, per-sensor room history and array-order selection. The H034 filter-before-reset variant passed the saved suite and diverged on fresh input. [Telemetry replay and evidence](../replay-gaps/RESULTS.md#archived-telemetry-with-no-ordered-operations)

The five build-scheduling zero-operation replies use the retained TSV reader, graph and membership operations and plain-text writer in their supplied constructions. Four new routes passed 20 fixtures and the pinned H086 transfer contributes five. The independent oracle distinguishes cycle members, path-length requirements, repeated modules and absent direct edges. [Build-scheduling replay and evidence](../replay-gaps/RESULTS.md#archived-build-scheduling-with-no-ordered-operations)

The five SQLite parcel-dispatch replies reproduce the zero-operation stop on the pinned V5 parent. Their supplied constructions use retained correlated reads and keyed history. The saved fixtures alias scan ID to SQLite row ID. A fresh two-database comparison isolates insertion order from scan order and checks both against independent SQL. [Parcel-dispatch replay and evidence](../replay-gaps/RESULTS.md#archived-parcel-dispatch-with-no-ordered-operations)

The seven room-booking replies with zero ordered operations reproduce their archived stop on the pinned V5 parent. The supplied constructions reuse the existing JSON reader, interval matcher and endpoint stream. Five routes use the detached TSV binding. Independent per-minute and pairwise checks cover half-open bounds and expose the archived H099 instruction to merge overlapping cancellations. [Room-booking replay and evidence](../replay-gaps/RESULTS.md#archived-room-bookings-with-no-ordered-operations)

The replay follow-up ranks the 32 replies that supplied zero ordered operations. Finance has nine requests, and room bookings are next with seven. The finance audit verified 45 original fixture results after correcting the MIME and supplying operations. The detached TSV writer covers eight saved outputs. H011's direct FIFO route still has an integer-to-text sink gap, while the supplied row-position route passes. Signed numeric key corrections also pass on fresh input and all corresponding original fixtures. [Finance diagnosis and reproduction](../replay-gaps/RESULTS.md#archived-replies-with-no-ordered-operations-and-the-finance-cohort)

H080 closes the audit of the 13 archived no-chain requests. The retained URI projection and existing string operations produced the expected original URI array on the archived and mixed-case inputs. The fresh controls distinguish folded scheme matching, fragment presence, exact spelling, deduplication and bytewise order. [H080 replay and controls](../replay-gaps/RESULTS.md#disconnected-uri-fragment-export-h080)

The H030 SQLite-chain audit reuses the retained depot and state projection with both counts computed per depot. It verifies five exact saved databases, the staged TSV writer and a fresh scan-order and count witness. [H030 diagnostics and controls](../replay-gaps/RESULTS.md#disconnected-sqlite-depot-counts-h030)

The H063 directory-chain audit covers the retained `top` projection. The ordinary recipe counts every regular file under the corresponding immediate child, excludes root files and uses the staged TSV writer. It passed five archived fixtures and exact-tree comparisons. [H063 diagnostics and fresh tree](../replay-gaps/RESULTS.md#disconnected-directory-count-h063)

The disconnected ZIP audit covers `top,size`, `ext,size` and `parent,path,size` on the retained input kernel. All 15 fixed fixtures pass. H059 and H060 use the existing TSV registration. The two scalar name and size views differ in length when the name view includes directory entries. [ZIP chain diagnostics and controls](../replay-gaps/RESULTS.md#disconnected-zip-size-chains-h054-h059-h060)

The seven XML chain failures replayed through the retained article projection and appropriate row operations. The fixed recipes passed all 35 fixtures, with the staged TSV binding for four reports. Three single-XPath alternatives also passed. [XML chain diagnostics and controls](../replay-gaps/RESULTS.md#disconnected-xml-article-chains-seven-requests)

H039 closes the audit of the 21 archived first-error argument-validation cases. Its fixed route reuses the exact qualified telemetry projection, separate extrema and the detached TSV writer. A numeric-minute variant corrects a signed-zero grouping failure witnessed on legal JSON integer input. [H039 replay evidence](../replay-gaps/RESULTS.md#conflicting-readings-and-numeric-minute-keys-h039)

The H1b threshold-output audit reproduced both archived scalar-enum errors. H002 uses the retained keyed alert. H007 needs per-SKU previous values and source positions and passes through those retained row operations. [Stock-history fixtures and controls](../replay-gaps/RESULTS.md#threshold-output-validation-and-stock-histories)

The H1b group-order audit covers eight later validation stops and 40 passing fixed fixtures. H004's single aggregate rejects `min`. The retained minimum annotation and distinct-count operations cover the two-measure report, including a fresh repeated-SKU witness. [Group order and H004 controls](../replay-gaps/RESULTS.md#group-order-validation-and-the-h004-minimum)

The H1b validation replay covers all ten archived `select_group_row.order_by` failures. Correcting the selector still leaves every saved construction incomplete. The fixed paths pass all 50 fixtures with retained operations and the scoped TSV registration where required. [Grouped row validation and controls](../replay-gaps/RESULTS.md#grouped-row-selection-validation-ten-requests)

The H1b booking replay resolved H096's archived graph-to-text stop with retained JSON rows, grouped state counts and the text writer. Both fixed field projections passed all archived cases. Evidence covers the two supplied constructions on this generation. [Booking-state replay and controls](../replay-gaps/RESULTS.md#prerequisite-graphs-and-booking-states-h096)

The H1b sensor-history replay reused the qualified H035 reader projection for H037. Both fixed text routes passed on the existing bundle. Reader and aggregate removal isolated the two dependencies, and new boundary observations distinguished four predicate errors. [Sensor-history replay and controls](../replay-gaps/RESULTS.md#named-lists-and-sensor-histories-h037)

The H1b reachability replay reproduced H085's archived scheduling input gap, then passed the fixed downstream request through the retained TSV and reachability bindings. H086 transferred that route to upstream prerequisites by reversing the edge columns. [Reachability and schedule controls](../replay-gaps/RESULTS.md#a-scheduling-input-gap-in-a-reachability-request-h085-h086)

The H1b row-boundary controls replay H076 and H088. Both fixed constructions passed on retained operations, with the previously staged TSV writer for H076. [Row-boundary controls](../replay-gaps/RESULTS.md#two-strings-to-rows-stops-h076-h088)

The latest detached backfill qualifies the historical TSV sink registration on the V5 parent. [TSV writer and paired replay](#h1b-tsv-sink-registration)

The latest detached backfill qualifies the JSON object reader for the exact four-field telemetry selector used by H035. [Telemetry reader qualification](#h1b-telemetry-json-scalar-projection)

The latest detached backfill covers the correlated directory reader's `parent,ext` projection and its H070 construction. It shares the ZIP reader's checked source and runtime. [Current directory stage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tree-records-XXXI7mfp/stage/manifest.json) · [Directory qualification and reproduction](#h1b-correlated-directory-parent-and-extension-projection)

The latest detached backfill covers the correlated ZIP reader's `ext,parent` projection on the signed libarchive 3.8.9 runtime. [Scoped contract and reproduction](#h1b-correlated-zip-extension-and-parent-projection)

The latest detached backfill covers x25, the exact filename extension filter. Its contract retains case sensitivity and the leading dot. The H058 and H070 replays also exercise existing correlated metadata readers for case-folding and dot-root output. [Filter evidence and reproduction](#h1b-exact-filename-extension-filter) · [Correlated file metadata controls](../replay-gaps/RESULTS.md#correlated-file-metadata-and-dot-root-controls-h058-h070)

The H1b replay of three telemetry requests traces reader selection, omitted row operations and the TSV output binding to separate causes. [Telemetry results and rerun command](../replay-gaps/RESULTS.md#telemetry-reader-and-output-format-controls-h033-h035-h038)

The current regular H1b stage contains twelve qualified row providers and one class. Its latest backfill is x16, the literal prefix filter. The preceding stage and its detached reader and writer qualifications retain their original pins. [Current handoff and commands](#h1b-literal-prefix-filter) · [Previous regular stage](#h1b-nonempty-record-filter) · [Detached recursive directory reader](#h1b-recursive-directory-reader) · [URI-list reader](#h1b-retained-uri-list-reader) · [Writer qualification](#h1b-qualification-of-the-existing-plain-text-writer)

Two detached qualifications on the x16 parent cover the ZIP regular-member reader and lexical parent paths. An independent composition exposed a filename spelling change in the reader. [ZIP spelling evidence](#h1b-zip-filename-spelling) · [Parent-path handoff](#h1b-lexical-parent-paths) · [Original ZIP handoff](#h1b-zip-regular-member-names)

The JSON string writer has a separate evidence package for its UTF-8, length and destination requirements. [Scoped writer evidence](#h1b-scoped-json-string-writer)

V5 §8 supplies the milestone schedule. Track A owns the miner, with Track E supplying separately specified oracles. The main repository owns B/C/D and production activation.

| Gate | Evidence before transition | Work in the V5 pilot |
|---|---|---|
| H0 | The Clang scanner follows cross-file C++ closures under actual compile commands, rejects inaccessible state, and reproduced 63 independent regression outputs. Batches previously qualified API and direct providers with external clients, fixed typed tasks, provider removal, source notices and clean hashes. The 100 manually specified programs are development controls. | Pin the live generation, snapshot the inventory, rerun protected controls, separate prior evidence from new claims. |
| H1 | Cards, components, provider ports, package locks, planner and emitter already work. Tantivy pack indexing, SQLite shards and Soufflé are installed in the sibling checkout. Their general availability supplies no brick-specific semantic evidence. | Add a compact versioned package view, approved-source jobs, field-level evidence and synchronized projections. Exercise one ordinary emitted program and a discriminatory wrong implementation. |
| H1a | Several historical candidates have expected outputs and instrumented provider execution. Little independently tested lifecycle or usage knowledge exists. Direct authoring and setup costs were often combined. | Extract an actual caller relationship, preserve its source range, compare routes and report independent trial denominators and cost. Keep transfer, state protocols and unsupported proofs pending until tested. |
| H1b | Published and staged snapshots include duplicate versions, aliases, distractors and evidence of varying scope. The latest TSV experiment added one binding and no C++ implementation. | Inventory active, archived and staged packages by content and occurrence. Normalize legacy metadata, record unknowns and quarantine unresolved providers from new inference. Test clean projection rebuild and digest mismatch detection before reviewed migration. |
| H2–H6 | Existing planner composes supported CLI operations. Reports expose missing operations, invalid parameters, missing chains and residual obligations. General application composition has different evidence requirements. | Main owns binding/assembly and protected report behavior. Report actual missing providers separately from parser, planner, emitter or verification failures. Advance the nested catalog sizes only after the corresponding acceptance gate. |

The prior Arch-first discovery order, 5,000-brick target and standalone pilot schedule are superseded. Preserve the Arch/AUR infrastructure and original experiments. The main bottlenecks are reliable source rights and dependency closure, justified semantic annotations, independent behavioral oracles, and ordinary-path verification at controlled cost. A passing fixed recipe measures a different outcome from planner-discovered composition or fresh-English delivery.

## Transition checkpoint

Local commit `9c5de39` preserves the previously uncommitted replay implementation, results and English-construction ledger. No active miner or publication process was found at inspection. Both saved writer bundles and the current active payload manifest passed checksum verification. The writer scored 7/7 and its JSON control 1/7. The cross-file regression passed including relocation and renaming. The sibling has ongoing uncommitted report work and retains ownership of that checkout. The historical 101-card default has since been replaced by the reviewed 127-card bundle at `shared-needs-ot7p54bf/run-1/decisions/bundle`, payload manifest `e4564e3079f0b32b3379a411b170ce9af61ec80ab7938b6a974e724abd538328`, verification hash `08ba00ba1f8e9bb81928357c39ef14161e8c882e9011eb4791097b676271ee0a`. The separate writer staging manifest is `88eff82d2bba78d6049a50be4d625e7bac5b21dda8019c52bca1c6e25ec7d7bc`. Earlier outcomes and defects remain itemized in the [replay results](../replay-gaps/RESULTS.md).

The main-project owner confirmed an optional versioned view over the existing provider format and no existing shared V5 brick schema to duplicate at inspection. Main owns the B63/B64 isolation and the protected report, Lzip and reader baselines in its H0 work. The miner will hand off staged bytes, a reader fixture and digests. Activation requires main-project review.

## Native tooling checkpoint

The conversion uses the sibling's C++ format indexer and protected planner binaries. The complete Lzip pilot ran twice from the local package cache against the reviewed 127-card base. Its two manifests matched at `c686f5095419cdfc5aa0c354afdf8bdad4cef2a87600755cd547db6fbc213f87`. The separate one-brick reproduction retained header `44f3fb45a148317346af936b53539288560f278c0343a38b54d27262cd372a57` and passed five emitted-program checks with both controls losing the plan. See [the clean pair](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/project-mining-XXmxUFOb/run-1/mined/report.json).

The first H1 package has two local staged bindings, one observed caller sketch and zero production activations. Each fixed typed task passed six program probes. Standalone checks include an identity mutant for byte reversal and the prior independent Lzip client. The sketch has one authored transfer probe. Canonical contracts, caller observation, standalone results, emitted-program receipts and the synchronized projection check matched the earlier prototype byte for byte. Two lexical queries used the Rust Tantivy C API, and the Soufflé relations matched SQL. The per-file manifest includes the physical search index, which can have different segment names across clean builds.

Run the native package reader from the miner checkout.

```sh
make .build/v5-miner
.build/v5-miner verify /run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-native-XXPmNh3A/stage/package 337370db2fdc2635a11d7b0b1439e63c1031e4cd0a9c6e1e656fd1f9de03bf5c
```

The original source snapshot is preserved on the corpus disk at `cpp-migration-h1HS2F9w/before.tar.gz`, SHA-256 `89a0f27fb1abace789d9f4934172633b135c40aff1936a0b9eab487f59a2e3e5`. Historical hashes continue to identify their original bytes. The H1 pilot breadth, persistent acquisition scheduler, full migration ledger and H1a experiments remain open.

### C++ migration evidence

The original tree had Python implementations of mining commands, qualification and experiment replay, including extensionless launchers. The first V5 draft repeated that choice. These were first-party host tools. The C++ tool policy applies to their implementation, their tests and the ordinary paths that invoke them.

The native host tools now call the sibling's `brick-index-formats`, `brick-provider-plan`, `brick-row-replay` and `brick-end-user-check`. The saved recipes are declarative inputs. The review replans, compiles and runs each program against the independent fixtures. `make check` runs the working-tree language audit and the cross-file regression. Original manifests in the evidence directories retain the old tool names and hashes.

| Reproduction | Result |
|---|---|
| 100 supplied recipes, staged and baseline | Both receipt files matched the archived bytes, including all 500 staged fixture verdicts. The separate comparison ran 156 packaged-library client checks across eight batches. [Native review](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/shared-review-XXlixZPb/review.json) |
| Replay of English interpretations | Ranking, affected request scores and the two staged manifests matched the original experiment. The most frequent typed gap was the TSV writer in eight requests. [Native replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/ranked-gaps-XXUArbPQ/report.json) |
| Signed library and application pilots | Both clean pairs reproduced their staged manifests. The five provider headers matched their archived counterparts. The older library package files were mounted in a read-only build sandbox. [First pilot](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/trial-XXU0DDbq/run-1/report.json) · [Second pilot](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/batch2-XXvb2P0H/run-1/report.json) |
| Authored row operations | Both clean runs agreed. The eight program receipts, four independent benchmark clients, provenance and coverage matched the original report. The three component origin labels now record authored adapters as specified by the later frozen harness. [Native row report](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/row-ops-XXJ1tvZr/run-1/report.json) |
| Rows mined from DuckDB | Two builds from signed inputs produced identical payload manifests, including the native extraction recipe. The saved-bundle client resolved both shared libraries from that bundle, and the differential oracle retained its original hash. [Native extraction and program results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/mined-rows-XXqAfqM8/run-1/report.json) |
| Shared CSV and JSON readers | Both signed-source builds agreed, with matching case receipts against the historical run. The host compiler changed from Clang 23.1.1 to 23.1.5. New binaries and their manifests have new hashes. [Reader repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/shared-needs-XXJLwnc4/reproduction.json) |
| Shared format libraries | Two fresh runs resumed from verified predecessor manifests. Both qualified five providers and produced matching staged manifests. All 26 stage-request receipts matched their archived bytes. [Format-library repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/shared-needs-XXUWgUjY/reproduction.json) |

The full 100-request review used the saved final generation. Its result establishes parity on the supplied recipes. The per-request English replay records the separate interpretation and construction failures. [English-construction ledger](../row-ops/english-construction.tsv)

## H1 persistent acquisition pilot

`v5/sources.json` configures reviewed selectors, stream weights and resource limits. Each run uses a private SQLite job ledger on the verified corpus device. Start with `make .build/v5-miner && .build/v5-miner pilot --steps 1`. Use the printed directory with `.build/v5-miner status DIR`, `resume DIR [--steps N]`, or `cancel DIR`. A cancellation closes queued jobs at the next job boundary. A deterministic qualification failure requires a reviewed new run. An interrupted attempt can run again within the configured retry ceiling. The host grants one worker lease, with one CPU, a per-process address-space limit, a wall deadline, a disk reservation and a network-isolated worker for each step.

The November 25 recovery trial finished ten checkpoints in eleven attempts. Killing the first worker retained its committed inventory. A separate injected failure after filesystem rename recovered the artifact without rerunning its job. Changing comparator bytes, modifying a committed artifact, exhausting the retry budget, cancelling before execution, requesting unavailable disk capacity and attempting a system-drive resume all produced rejections. A second worker was excluded. The stage retained two ordinary-path qualifications and one caller sketch. The first run exposed a missing MIME-defaults file in the isolated environment. The scheduler now mounts and pins the same MIME inputs used by the native indexer. [Recovery and package digest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXYHFfWu/recovery.json)

Run `make check-v5-queue` to repeat the controls. Local comparator builds may set `UNLLM_TANTIVY_REFERENCE_DIR` to the release directory containing `unllm_index` and `libunllm_search.a`. Both hashes enter the job identity and projection receipt. A shared fixture resolves two same-effect alternatives by component and structural ports, rejects missing ports and requires a unique result. [Binding fixture](fixtures/alternative-providers.json)

## H1 and H1a retained stateful binding

The November 25 stage qualified the existing key-output specialization of `threshold_entries`. The planner row is `threshold_keys`, component `k42`, with structural ports `rows → strings`. Its six callable parameter types come from the legacy outcome. The planner selects the specialization with `emit=key`. The first attempt stopped at the v1 schema check when the outcome's enum entered the callable parameter map. The stage now checks fixed dispatch values against their declared choices and keeps them on the original planner row. The same component also serves `threshold_rows`, which remains pending.

The reviewed source is the sibling's local Git revision `6ba6c9245392545fd6f685538ebece88e96ee28c`. Extraction compared all three source headers with their active packaged bytes and retained the MIT notice. The component, adapter and calls already existed. The source selection, expected traces, probes and mutation controls were authored for this experiment. The scheduler reproduced extraction, testing and projections in C++. The source archive can be reproduced from the sibling checkout with the following read-only command. Its SHA-256 is `efcee54212bd28fbc3aee2befca5518fd26626724dbaa2741836e57613a3a54c`.

```sh
git -C ../unllm-upgrade archive --format=tar 6ba6c9245392545fd6f685538ebece88e96ee28c \
  LICENSE experiments/boilerplate/stress/cross-domain/candidate/keyed_latch.hpp \
  experiments/boilerplate/component-trial/providers/threshold_provider.hpp \
  experiments/boilerplate/component-trial/providers/provider_types.hpp \
  experiments/boilerplate/stress/cross-domain/README.md \
  experiments/boilerplate/stress/cross-domain/candidate/check-consumers.cpp | sha256sum
```

| Check | Measured result |
|---|---|
| Component lifecycle | 33 named steps agreed on two fresh executions per trace. All 1,296 length-four sequences over two keys and three events agreed with a two-Boolean reference. Suppressing rearm and merging keys each failed the frozen oracle. |
| Adapter lifetime | Two calls in one process both emitted A, B, A. The adapter constructs a fresh latch for each call. Within one call each key rearms independently. A trigger takes precedence where both comparisons match. Concurrency and thread affinity remain unknown. |
| Ordinary program | Baseline and staged programs passed the same six fixed checks, including invalid input and destination failure. Removing only the key-output row blocked the task with the integer-output row still present. This backfill added zero new executable capabilities or passing baseline tasks. |
| Compact lookup | Actual Tantivy ranked the intended capability first for each of three fixed terms. SQLite and Soufflé agree on the ordered observation inputs and derived component responses. Harness open/close commands remain in raw traces. Retrieval requiring observed concurrency yielded zero candidates. |
| Independent consumer | Main selected only `threshold_keys` and passed all 13 prefixes of its independently frozen trace twice per process. The emitted binary matched its legacy reference. [Consumer receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-h1-fingerprints-4PgG6aKZ/latch-projected/summary.json) |

The final stage contains three qualified pilot bindings and one separately counted caller sketch. It pins 1,196 files, including the acquisition receipt, lifecycle evidence, client sources and projections. The clean and interrupted runs produced identical contracts, SQLite bytes, facts, deductions, retrieval verdicts, behavioral evidence and executable bundle manifest. The package manifests also cover run-specific job receipts and physical Tantivy segments. The interrupted run finished 12 jobs in 13 attempts and passed all 12 scheduler controls. In the clean run the workers used 16.23 CPU seconds, 17.26 summed wall seconds, 287,104 KiB maximum single-process RSS, 142,098,517 peak sampled disk bytes and zero download bytes. Human development time was unmetered. [Clean acquisition](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXN8JKxd/stage/package/evidence/acquisition.json) · [Recovery receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXLnz0oS/recovery.json)

```sh
make .build/v5-miner .build/v5-inventory
pkg=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXN8JKxd/stage/package
pin=f63448e9085e98a6aaf5a076a97e44a69b2bad41fa791e0b28b11816b4d49f22
.build/v5-miner verify "$pkg" "$pin"
../unllm-upgrade/build/native/v5-contract-lookup "$pkg" "$pin" rows strings postconditions invariants state_protocol
.build/v5-miner pilot
make check-v5-queue
```

## H1b migration inventory

`.build/v5-inventory "$pkg" "$pin"` reads the unpacked catalog, component, provider-row and class-library registries on the configured corpus volume and in the sibling's boilerplate experiments. Each private snapshot retains the raw metadata documents by hash and an itemized SQLite ledger. Its inventory view joins each occurrence to its source document, legacy version, row and header revision, disposition, reason, new contract hash, classification, qualification and claim statuses. Identical metadata at a different location stays pending until its context is checked.

The November 25 snapshot covers 838 documents at 224 locations, with 54,680 occurrences including historical trials and controls. The active generation has 127 cards, 84 components, 105 row bindings and a separate library descriptor for one class. Of the 105 bindings, one has matching retained-source and ordinary-program evidence in this stage. The other 104 await V5 qualification. The scan found 261 distinct row-and-header versions across the scanned locations and quarantined 234 historical binding occurrences with unresolved headers. These are inventory counts. Compressed archives, other metadata formats, semantic assessment of pending entries, activation and rollback remain open. [Snapshot summary](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XX9ukYid/snapshot/summary.json) · [Itemized ledger](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XX9ukYid/snapshot/ledger.sqlite)

The next H1 class-interface pilot is `u84`, the existing `unllm::UniqueFifo` in `providers/library.json`. Its cancellable queue has three named methods and an object lifetime visible to a client. The pinned class header and library descriptor match the local MIT-licensed revision above. A class trial must use its existing class and operation identities, qualify two live objects and check the ordinary header emitter. The row projection supplies no class qualification.

## H1 class qualification and consumer handoff

The successor stage qualified `u84` through the existing library-class route. The source registry pins the unchanged `UniqueFifo` header, its class descriptor, upstream test and MIT notice to the same local Git revision as the latch. The selected Git archive has SHA-256 `21b3744a5fd0bff4ea3f374c3ff7d9392c05b6225a02f0f157ec97033f339aa1`. The source selector, test cases, semantic descriptions and LIFO substitution were authored for this pilot. The native worker verified the archive members, compiled the independent client, invoked the existing header emitter and generated the staged contracts and projections.

The class retains unique pending values, admits a cancelled value again, and pops the oldest remaining value. On each tested specialization the caller operated two live queues and destroyed and reconstructed one while the other retained pending work. For both integer and string values all 16 observations passed twice against the source and twice against each of the baseline and staged emitted public headers. The LIFO substitution failed the oldest-value check. Removing the only eligible class stopped header emission despite a positive picker preference. Main's separate integer client matched all 26 observations twice through class lookup and ordinary emission. The projected and reference public header and executable matched byte for byte. Main also replayed all 13 latch prefixes twice per process on this stage. Requiring observed concurrency or thread affinity excluded both providers. [FIFO transfer](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-h1-object-final-mO62mRGy/fifo/summary.json) · [Latch transfer](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-h1-object-final-mO62mRGy/latch/summary.json)

The manifest advertises `interfaces.library_class` and pins the canonical `class-contracts.json`, generated schema and additive vocabulary. Common claim, facet, source and evidence fields reuse the row schema. The class interface preserves the class type, header, three existing operation identities, method names, parameter and result specifications, and supported value types from `providers/library.json`. SQLite's `class_binding`, `class_method` and `class_value_type` tables and the common property table support compact intake. Soufflé and SQLite agreed on all six tested method/type pairs. The actual Tantivy reader retrieved the queue first for “oldest”. Both older row-only stages still verify, and an earlier stage yields zero eligible classes. [Class contract](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XX9hlImk/stage/package/class-contracts.json) · [Projection checks](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XX9hlImk/stage/package/cross-check.json)

The clean run used 21.28 CPU seconds and 22.56 summed worker wall seconds. Maximum single-process RSS was 287,448 KiB and peak sampled run storage was 142,119,838 bytes. Source downloads were zero. Extraction and standalone checks for the class used 1.68 CPU seconds, with emission and projection costs shared across the run. Human development time was unmetered. A fresh run with a worker interruption completed 14 jobs in 15 attempts and passed all 12 recovery controls. Contracts, SQLite, facts, deduced relations, search results, observations and the executable bundle manifest matched the clean run. [Recovery trial](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XX4V2Gap/recovery.json)

The final H1b snapshot recorded 874 unpacked metadata documents in 242 locations, including archived versions, controls and work copies. It accounted for all 56,630 occurrences, including a separate class registry. The active generation has one backfilled row binding and one backfilled class. The other 104 active row bindings await V5 qualification. The ledger quarantined 234 historical binding occurrences and 13 class occurrences with unresolved headers. Its SQLite integrity and foreign-key checks passed. Full archival reconciliation, qualification of pending providers, incremental projection rebuilds, the wider H1 pilot and H1a tool comparisons remain open. [Migration snapshot](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXgmRHlK/snapshot/summary.json) · [Itemized ledger](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXgmRHlK/snapshot/ledger.sqlite)

Run the following commands from this checkout with the configured corpus mounted. The current package has three qualified row providers, one qualified class and one separate usage sketch. These two stateful backfills added zero new executable capabilities to the active generation. Source rows outside the four reviewed local entries remain discovery-only. Main owns activation.

```sh
make .build/v5-miner .build/v5-inventory
pkg=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XX9hlImk/stage/package
pin=b26709e391a033fe4a472b6aa94d37177848f73cc210fce73e258f54c08fe960
.build/v5-miner verify "$pkg" "$pin"
../unllm-upgrade/build/native/v5-class-lookup "$pkg" "$pin" \
  /run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XX9hlImk/integration/fifo/integer.json state_protocol
.build/v5-inventory "$pkg" "$pin"
.build/v5-miner pilot
make check check-v5-queue
```

## H1 semantic roles, units and cardinality

The November 25 successor qualifies two retained functions with the same compiled signature, `const vector<string>& → vector<int64_t>`. Both live in the same archived project header. The source, original operation descriptions and provider ABI were pinned at local MIT-licensed revision `6ba6c9245392545fd6f685538ebece88e96ee28c`. The archive SHA-256 is `5732484bb1e453a06a1a77f9498f24840e08fde96d90e577ed724e0affd5e94f`. Selection, vocabulary and expected measurements were authored for this pilot. The C++ worker compiled the original functions and checked the outputs and ordinary programs without a model.

| Provider | Output role | Unit | Cardinality |
|---|---|---|---|
| `x19` / `byte_lengths` | `record_byte_length` | `byte` | `per_input_item` |
| `x20` / `item_count` | `sequence_item_count` | `unitless` | `singleton` |

The two functions agreed on a single one-byte record. Substituting one for the other failed six of seven frozen cases per direction, including empty input, embedded NUL, and multibyte UTF-8. All seven observations repeated in fresh processes. Baseline and staged emitted programs each passed nine checks per provider. Removing only the selected binding blocked its task while the same-signature alternative stayed available. Main's independent development comparison used six fresh inputs per program and eleven semantic controls. Both outputs and compiled executables matched their ordinary legacy references on the first semantic stage. [Frozen component oracle](fixtures/measure-probes.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXkyvO7O/stage/package/evidence/standalone.json) · [Independent transfer](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-h1-semantic-fVfGorYZ/projected/summary.json)

The versioned `interfaces.semantic_ports` view covers both directions of all five row contracts. Each entry references the exact provider, binding, parent-contract hash, evidence and vocabulary. The shared string input has a known role and sequence cardinality. Its unit is inapplicable. A prior port with no assessment has unknown fields. Both statuses have a null unit identifier in SQL. The item count has the positive identifier `unitless`. The native verifier compares observations with both reference columns and rejects swapped annotations even when all identifiers and source hashes are valid. Two SQLite rows matched the Soufflé measured-output relation. Tantivy returned `byte_lengths` first for “octet” and `item_count` first for “dimensionless”. The compact class view remains separate. [Port contracts](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXkyvO7O/stage/package/semantic-ports.json)

The stage has five qualified row providers, one qualified class and one separate usage sketch. These two semantic backfills add zero executable capabilities to the active catalog. The clean and interrupted runs matched contracts, port metadata, SQLite, facts, deductions, probe receipts, search verdicts and executable bundle manifests. The recovery run completed 16 jobs in 17 attempts and passed twelve queue controls and nine semantic control groups. The clean workers used 33.87 CPU seconds and 36.12 summed wall seconds, with peak single-process RSS of 292,624 KiB, 142,958,347 peak sampled disk bytes and zero download bytes. Shared extraction and standalone checks for the pair used 2.41 CPU seconds. Human time was unmetered. [Recovery receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXay4iDs/recovery.json)

The H1b ledger now links an exact admitted contract and direction to its assessed role, unit and cardinality statuses. Among 105 active row bindings, two have observed output units, one qualified binding has an explicitly unknown unit, and 102 await qualification. The snapshot reconciled 901 unpacked metadata documents at 251 locations. Sealed evaluation directories are excluded from discovery. [Migration counts](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXG8fd3d/snapshot/summary.json)

```sh
make .build/v5-miner .build/v5-inventory
pkg=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXkyvO7O/stage/package
pin=4f87953e1e215409febd74393e3f319c7732b78cbd3f628d2412c05d2e2d3bd4
.build/v5-miner verify "$pkg" "$pin"
.build/v5-inventory "$pkg" "$pin"
.build/v5-miner pilot
make check check-v5-queue
```

### H1b replay of frozen migration inputs

The inventory tool accepts `--frozen SNAPSHOT LEDGER_SHA256` after the staged package and its pin. It checks the prior ledger and replays its frozen metadata and ordered row/header identities. It rechecks the actual active and selected staged headers and recomputes all qualification dispositions against the named package. Pointing it at a successor adds only that reviewed stage to the frozen location set. Newly discovered historical directories require another live inventory.

Replaying the semantic snapshot reused 57,931 historical row observations and yielded a byte-identical SQLite ledger, SHA-256 `92de8e19b5e47cfed46dd3c3b4ec8dde274265d58f5c4f12a0c3ea3407ff5367`. Advancing the earlier FIFO snapshot to the semantic stage reused 56,313 observations, identified the two newly assessed active output units and left every historical occurrence outside staged admission. A wrong ledger pin and changed frozen document both stopped replay. [Replay controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-frozen-controls-yjXxkoQC/controls.json)

Main independently repeated both six-input measurement programs and all eleven semantic controls on the final semantic package. Both stateful consumer regressions also passed on that pin. [Final consumer receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-h1-semantic-fVfGorYZ/sealed/summary.json)

## H1 construction-gap feedback (§3.2)

Main supplied three pinned development diagnostics. The miner checked both catalog generations, reconstructed each admitted task and reviewed all 107 planner bindings. Its separate acquisition receipts carry the original gap identity, obligation IDs, environment, catalog pins and scope. Each returned zero scheduled jobs.

| Admitted task | Miner review | Independent main result |
|---|---|---|
| Count items in a JSON integer array | The reviewed catalog had no direct integers-to-integers binding or direct JSON-to-integers reader. The existing item counter takes strings. | Inventory agreed. The request remains open. [Catalog receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-review-XX3hExYc/receipt.json) |
| Measure bytes per text record | The newer stage qualifies the existing x19 binding. Its source, selection and semantic ports match the same admitted task. | Six checks passed with the reference binary. [Qualification receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-review-XXEIV9L9/receipt.json) |
| Build with an unknown reader | The ordinary build reported a planning failure. The miner returned the diagnostic to construction. | The reader case remains open. [Construction receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-review-XXdXw1Vh/receipt.json) |

Run `make check-v5-gap` with the corpus mounted to reproduce all three receipts and eight negative controls. The public invocation is `.build/v5-gap-review GAP GAP_SHA256 ORIGIN_PACKAGE REVIEW_PACKAGE REVIEW_SHA256 [MAIN_DECISION DECISION_SHA256]`. A qualified proposal requires the main decision for the same admitted task. The catalog review covers direct bindings. General composition coverage and demand-job authorization require separate evidence. Main checked all three returned receipts independently and rejected four mutations affecting the obligation, mining authority, inventory and contract. [Miner controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXvcQEZi/controls.json) · [Main proposal intake](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-h1-semantic-fVfGorYZ/proposal-return.json)

## H1 documented XXH32 API and H1b historical requalification

The miner requalified the original `line_xxh32` adapter from the cached, signed Arch xxhash 0.8.4-1 package. The header, linked library, pkg-config descriptor and BSD library notice each matched the signed archive. The package digest identifies the exact input. Its upstream Git revision remains unknown. The existing Clang matcher selected the documented single-shot API and reproduced the original adapter byte for byte, SHA-256 `bfe53a5c41407c918c2403d96c0fd2ad35afa830fc227e76eab4f99d0242c4fd`. The API selector, seed, adapter template and frozen examples were authored for the historical pilot. [Upstream API](https://xxhash.com/doc/v0.8.4/group___x_x_h32__family.html) · [Arch package](https://archlinux.org/packages/extra/x86_64/xxhash/) · [Historical rendering check for both original adapters](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-adapter-regression-EdOE5NvB/verified.txt)

The standalone client passed twice. Changing the seed or truncating a record at its first NUL failed the frozen vector. The active baseline produced no program. The private stage linked `libxxhash` and passed all seven file cases. Removing the provider blocked the same typed task. Main independently selected the hash by its requested meaning among three integer-output alternatives, reproduced the historical binary, passed five fresh file fixtures and retained both earlier measurement results (12/12). Its eleven three-candidate controls passed. This recovers one previously demonstrated construction for the current staged bundle. General English coverage and application-level acceptance remain unmeasured. [Ordinary build evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XX0JbR2o/stage/package/evidence/integration.json) · [Main transfer evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-h1-semantic-fVfGorYZ/api-evidence.json)

The canonical output role is `record_xxh32_seed_zero`. Each accepted input item produces one checksum. The unit field is explicitly inapplicable. SQLite and the raw Soufflé semantic-port relation preserve that status. Soufflé's `MeasuredOutput` relation still requires a positive observed unit. Actual Tantivy lookup returned the hash first for “checksum”. The stage contains six qualified row providers, one qualified class and one separate usage sketch. The active generation has 127 cards and 105 row bindings, with three active row bindings qualified in isolation and 102 awaiting qualification. The deployed generation has received zero activations. [Port evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XX0JbR2o/stage/package/semantic-ports.json) · [Migration evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXNflzqX/snapshot/summary.json)

The first accepted stage was `8f2a0a69687ba19c9a076f6e33847dd1081257a4e16bc059e0657409d1c070a6`. Its successor below has the same row contracts, class contracts, semantic ports, SQLite and executable bundle. The bundle manifest SHA-256 is `436db92629463daee559de2cbbc1c81519e12306d5bf01cc6d2883f3140e779c`. The package has 1,221 file pins.

Successful workers now record and sync program digests, input checkpoint pins, the environment digest and test verdicts before releasing their disposable executables. The interrupted run completed 18 jobs in 19 attempts. It released 29 binaries totalling 18,115,856 bytes. Fourteen scheduler controls and eleven semantic control groups passed. The scheduler rechecks input pins before sealing a stage. The changed-pin control kept the failed candidate and executable in the private attempt directory. An earlier development run (`v5-queue-XXHwvcxT`) encountered a worker rebuild between phases and was cancelled before staging. Its evidence was preserved. [Recovery and storage controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXWFaYZe/recovery.json)

```sh
make .build/v5-miner
pkg=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XX0JbR2o/stage/package
pin=83f1bc1008b1883463749144fd3beabb4d3b1016d4575014a62febbf164a1aa3
.build/v5-miner verify "$pkg" "$pin"
.build/v5-miner pilot
make check check-v5-queue check-v5-gap
```

A clean repeat reproduced all 29 program hashes, both contract files, the semantic-port view and facts, SQLite, standalone and integration verdicts, and the executable bundle manifest. Run-specific job receipts and search-index files have separate pins. Clean worker cost was 48.49 CPU seconds, 52.34 summed wall seconds, 292,944 KiB peak process RSS and 142,542,090 peak sampled disk bytes, with zero source download bytes. XXH32 extraction and standalone qualification used 1.75 CPU seconds. Human time was unmetered. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXK3sa8r/stage/package/manifest.json) · [Successor migration ledger](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXxUwqAc/snapshot/summary.json)

## H1a restricted XML adapter

The historical `line_xml_escape` adapter requires every record to contain no NUL and to fit within `INT_MAX` bytes. The target compiler has a 32-bit `int`. Both restrictions come from the adapter's authored guard. The pinned upstream implementation accepts a NUL-terminated C string and uses a signed integer cursor. Clang replayed the original compilation commands, found the same two-function closure and rejected a separate candidate that reads mutable debugger state. The paired header, implementation and GPL notice matched the installed CUDA-GDB source archive. [Source and Clang receipts](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-inventory-HtBkG7y6/input-and-result.sha256)

| Evidence | Result |
|---|---|
| Actual component client | Valid inputs passed. A NUL-containing record threw `std::invalid_argument`. Removing the NUL check failed the client. |
| Extracted guard expression | Twelve synthetic size/NUL combinations passed. Changing the inclusive upper bound rejected a valid witness at exactly `INT_MAX`. No multi-gigabyte record was allocated. |
| Ordinary historical emitted CLI | All eight frozen file cases passed. A late NUL left a new destination absent and preserved the sentinel in a pre-existing destination. A successful write replaced the sentinel. Allocation failure and partial device writes remain unknown. |
| Proposed admission | Seven development examples pair per-record facts with expected eligibility. Main owns admission and any future versioned interface. The verified seven-provider stage remains the control. |

Run `make check-v5-xml-domain` to verify the archive, source and build context, rebuild the intact adapter and mutants, and replay the historical emitter. Clean runs produced receipt SHA-256 `a342dee546ab34e3e1a5456b239ccefdc57e392abf4c137c569dbe1eaa83a462`. Each successful run pins and releases five private test binaries. The compiled size predicate, observed exceptions and file effects carry separate evidence. This study adds zero admitted or published capabilities. [Development fixture](../tests/v5/xml-domain.json) · [Qualification receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-domain-XXa309Fp/receipt.json)

The main project independently tested the XML input facts with cvc5 and direct C++ implication. Both agreed on the seven proposed cases and five additional single-predicate controls. Six malformed inputs were rejected. This covers predicate discharge for the tested target. [Consumer fact experiment](../../unllm-upgrade/docs/evidence/v5-h1a/input-domain.json)

For the opt-in interchange experiment, run `make .build/v5-xml-domain && .build/v5-xml-domain --restricted-fixture`. Its detached manifest pins a payload, the qualification receipt and a compiled ABI witness for the exact callable and target. The payload binds argument 0 of the historical adapter, quantifies over every input record, and requires both predicates together. The producer rejected ten changes to the interface major, external pin, provider, ABI, port, quantifier, predicates, bound and implementation. The fixture contains no executable provider and is outside all regular staged indexes. It references the seven-provider control. A future consumer must negotiate the supported version and bind the complete contract to the implementation before this restricted capability can be considered for selection. [Fixture manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-domain-XXBGX5Vr/restricted-fixture/manifest.json) · [Producer controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-domain-XXBGX5Vr/interchange-controls.json)

## H1b retained sequence operations

Four active string-sequence bindings share the already-pinned MIT project header and its documented operation table. The miner qualified the exact string specialization of each binding. The implementation bytes, 127-card active generation and executable stage bundle stayed the same. The verified stage now has ten row providers and one class, within the H1 pilot's 10–20-provider range. The held interpretation already succeeded on the active generation for all four, so these backfills add four qualified contracts and zero newly passing constructions.

| Binding | Observed behavior | Bounded reapplication check |
|---|---|---|
| x09 / sort_lines | Kept the input multiset and produced ascending order | Idempotent |
| x10 / reverse_order | Reversed the outer collection, including duplicates | Two applications restored the input |
| x11 / unique_lines | Kept the first occurrence of each distinct record | Idempotent |
| x12 / adjacent_unique | Kept one record per consecutive run | Idempotent |

Each original callable ran twice on every sequence of length zero through four over the alphabet consisting of the empty string, “a” and “z” (121 inputs). The client checked each output against an independent reference and checked reapplication. Every ordered substitution among the four callables disagreed on 48 to 117 of the 121 inputs. Six additional frozen cases exercised byte strings including NUL and UTF-8. Each ordinary baseline and staged file program passed eight cases. Removing only its selected binding blocked the task. These are bounded observations. General proofs and concurrency remain unknown. [Independent C++ client](fixtures/sequence-client.cpp) · [Fixed examples](fixtures/sequence-probes.json)

Each binding matched the earlier consumer profile's six inputs and binding digest, for 24 matched observations. That profile's SHA-256 is `502a2131baf38808460599cb8a41d2e83bd67e9f150137847cb3625b5a6e8a08`. Its earlier binary and context hashes accompany the comparisons. New qualification comes from the successor's compiled standalone and ordinary-path trials. The sibling layer specialization `reverse_groups` and the `read_lines` usage of x09 both remain pending in the migration ledger. Seven of the active 105 row bindings are now qualified in staging, with 98 pending. [Earlier consumer profile](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-h1-fingerprints-4PgG6aKZ/accepted/observations.json) · [H1b ledger](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXurOVli/snapshot/summary.json)

The first sealed batch has manifest SHA-256 `19f4fb21077ad3fc9c3696b807afdb3b36e35f3aadf01bb7581ee94a18e7a786` with 1,223 pinned files. An earlier attempt stopped during private verification because its JSON checker distinguished signed and unsigned encodings of the same nonnegative witness count. Comparing the canonical JSON fixed readback. The failed attempt produced no sealed stage. [First sealed batch](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXnKdnvL/stage/package/manifest.json)

The final clean stage checked actual Tantivy retrieval for all four operations. Queries “ascending”, “outer”, “occurrence” and “maximal” returned the corresponding providers first. Its row and class contracts, SQLite, semantic ports, emitted integration verdicts and executable bundle were byte-identical to the first sealed sequence batch. All four acquisitions are retained-provider requalifications. Source selection, reference cases and bounded property checks were authored for this pilot. The native workers used 88.17 CPU seconds and 98.19 summed wall seconds, with peak process RSS of 315,584 KiB, 143,576,745 peak sampled bytes on disk and zero source downloads. Shared extraction and standalone qualification for the six operations in this header took 9.77 CPU seconds. Human time was unmetered. [Final stage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXtVEvtF/stage/package/manifest.json) · [Index checks](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXtVEvtF/stage/package/cross-check.json)

```sh
make .build/v5-miner .build/v5-inventory
pkg=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXtVEvtF/stage/package
pin=d352c5d8330ba8db3a4331093009fb0225880921444f100d40620e71773e7d8e
.build/v5-miner verify "$pkg" "$pin"
.build/v5-miner pilot
make check check-v5-queue check-v5-gap
```

The final interrupted run completed 18 jobs in 19 attempts. Its 14 queue controls, 11 semantic controls and two sequence-specific controls passed. The clean and recovered runs matched all 38 disposable executable digests, contract and semantic views, SQLite, standalone and ordinary-program verdicts, and the executable bundle manifest. Each recovered worker retained its receipt before releasing the programs, totalling 18,442,480 bytes. The final migration snapshot reused 59,232 historical row observations and retained the seven qualified and 98 pending active bindings. Its SQLite ledger SHA-256 is `321c4d69a950e29b554712f67c26adcb1f15c7e6bf7bd9f8c7ba7b4054a7021e`. [Recovery controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXeeokBq/recovery.json) · [Final migration snapshot](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXieNCL8/snapshot/summary.json)

Main independently verified the 1,223 final file pins. The four backfilled bindings matched their historical program digests and 24 prior observations. Among twelve same-signature candidates, the example-driven ordinary path selected twelve programs that passed fresh transfers and rejected all 132 ordered wrong-provider substitutions. Both earlier typed transfers still passed with five eligible string-sequence providers. On the separate XML fixture, main verified the historical binding and ABI, passed twelve input-domain discharge checks and rejected twelve changes to the interchange metadata. XML remains detached. [Ordinary transfers and controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/h1-sequence-transfer-VDvPoU0i/final/verify/summary.json) · [Binding and binary joins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/h1-sequence-transfer-VDvPoU0i/joins.json) · [XML receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/h1-sequence-transfer-VDvPoU0i/detached-final.json) · [XML controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/h1-sequence-transfer-VDvPoU0i/xml-controls/results.tsv)

A fresh live inventory found 1,013 unpacked catalog documents at 288 locations and recorded 66,569 occurrences. The frozen-input repeat reproduced the live SQLite ledger byte-for-byte at SHA-256 `fdbeab3b897b41c1591b75e415557ce7e63781a4c46f07cfde0e9beec4837a0c`. The active legacy generation contributes 105 bindings, 127 cards, 84 components and one class. Seven active bindings have matching staged qualification and 98 await it. The inventory scope excludes compressed archives, nonstandard metadata, symlinked directory trees and sealed evaluation inputs. [Live inventory](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXHHZETs/snapshot/summary.json) · [Frozen repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XX0pB1jz/snapshot/summary.json)

## H1b migration priority from actual replay use

The 100 saved interpretations selected 130 existing binding steps across 34 requests. The 42 output roles containing steps included 41 partial roles and one complete role. There were 22 unfilled steps. Of the 31 distinct bindings used, 26 await V5 qualification. For each request the native report checks the frozen provider rows, operation positions, structural ports, emitted component and header, and the callable in the corresponding generated statement. Repeated selections in one request count once. The report includes all 105 legacy bindings, including unused ones. It reads saved development interpretations and emission evidence without consulting reference recipes or scoring held outputs. [Full ranking and per-request evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-replay-usage-XXioFH0V/usage.json)

| Pending legacy binding | Distinct requests selecting it | Requests with a complete role using it |
|---|---:|---|
| write_lines | 13 | H057 |
| gir_g_uri_list_extract_uris | 9 | None |
| nonempty_lines | 9 | None |
| recursive_files | 8 | None |
| prefixed_lines | 7 | None |
| write_texts | 7 | None |

This makes `write_lines` the first retained binding to review by observed use in this experiment. A separate replay measurement ranked missing conversions. Its leading gap was the TSV writer in eight requests. Registering that conversion closed ten typed holes, improved eleven fixture verdicts and added zero fully passing requests. Integer-to-plain-text occurred zero times in that replay. [Missing-conversion experiment](../replay-gaps/RESULTS.md)

`write_lines` and `sort_lines` share component x09 and identical header bytes. The existing V1 structured provider and port tables each permit one row per component ID. The miner and main agreed to exercise a detached binding identity before changing a shared projection. Each fixture key has `component_id`, raw `binding_id`, `from` and `to`. Its logical ID hashes the sorted compact UTF-8 JSON of that key without a final newline. A separate digest uses the same encoding on the complete raw binding row. Consumers can check the declared effect (JSON null when absent), header digest, callable, exact contract digest and qualification independently. The two bindings are present together in the fixture's SQLite table. Only sorting has a V5 contract. [Binding records](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-binding-identity-XXJztW7w/fixture/payload.json)

Removing either binding from a private lookup transaction left its sibling retrievable. Thirteen mismatched lookups returned zero rows. The ordinary legacy program selected `read_lines → sort_lines → write_lines` and passed three independent byte-level cases covering empty input, duplicates, an empty record, embedded NUL and replacement of a pre-existing destination. Its executable digest, specification, compiler pin, inputs and verdict were retained before releasing the scratch program. These checks establish binding identity and successful use for the named cases. The writer's standalone failure behavior, dependency qualification and admission for a future shared projection remain open. The fixture adds zero V5-qualified providers and zero activations. [Identity fixture manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-binding-identity-XXJztW7w/fixture/manifest.json) · [Ordinary program evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-binding-identity-XXJztW7w/fixture/ordinary.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
.build/v5-inventory --replay-usage "$r/v5-migration-XXHHZETs/snapshot" fdbeab3b897b41c1591b75e415557ce7e63781a4c46f07cfde0e9beec4837a0c
.build/v5-inventory --binding-identity-fixture "$r/v5-queue-XXtVEvtF/stage/package" d352c5d8330ba8db3a4331093009fb0225880921444f100d40620e71773e7d8e
```

Repeating the analysis against the frozen ledger produced the same usage report SHA-256 `51bd29a4de730f198d6043176fc329c932c67604be166927916b4668201ec102`. A fresh fixture build reproduced all four files and manifest SHA-256 `11403a9371776a6977db964f5bc4f5976327ad19e78dece9063f908b0d04dfcf`, including ordinary executable digest `d84237dfbc49a683d0f3dea5eafb828156c18ae81f7f25cd4c5827f7fac70aaf`. Both commands rejected a wrong input pin. [Ranking repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-replay-usage-XXdfOK2w/usage.json) · [Identity repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-binding-identity-XXAAFMau/fixture/manifest.json)

## H1b qualification of the existing plain-text writer

The miner tested the original `bricks::save_lines` on the existing `strings → out:text/plain` binding. It re-extracted the two retained project headers and MIT notice from reviewed archive `5732484b…e94f`, checked their bytes against the active and staged bundles, and compiled against the installed Qt6Core 6.12.0. The source registry, header, callable, raw binding and linked Qt library each have a recorded pin. No source download, new adapter or edit to the provider implementation was needed. Manual work comprised the byte contract, independent expectations, fault cases and qualification harness. [Source and rights](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-writer-XXxoVORS/stage/source.json) · [Frozen contract and cases](fixtures/write-lines.json)

| Check | Observed result |
|---|---|
| Standalone C++ client with a compile-time signature check | 9/9. Zero records wrote zero bytes. One empty record wrote one LF. Duplicate records and embedded LF, CR, NUL, invalid UTF-8 and multibyte UTF-8 produced the expected bytes. |
| Failure effects | A missing parent and a directory destination raised `std::runtime_error("Cannot open output")`. With an eight-byte process file-size limit, both attempts raised `std::runtime_error("Commit failed")`. The original file remained byte-identical and a previously absent destination stayed absent. |
| Distinguishing controls | The frozen oracle rejected a CR terminator, a NUL-truncating write and a silent return on open failure. |
| Ordinary program | The same fixed task bound `read_lines → sort_lines → write_lines` on the active and staged executable bundles. Each passed 8/8 file cases. Both produced binary SHA-256 `d84237dfbc49a683d0f3dea5eafb828156c18ae81f7f25cd4c5827f7fac70aaf`. |
| Exact removal | Removing the full writer row left one unfilled conversion from `strings` to `out:text/plain`. The reader and sorter were still selected. A second ordinary program in the removal bundle sorted to JSON and produced `["a","z","z"]`. |

The staging manifest pins 15 files, including the candidate contract, both binding identities, their SQLite projection, the original headers and qualification receipts. Its parent is `d352c5d8330ba8db3a4331093009fb0225880921444f100d40620e71773e7d8e`. The opt-in view links logical writer ID `9b9d0aaebaab9f73c568f8e2893768ee118a5b42524f8bec49d213c084acc694` to contract SHA-256 `2b37076a7be7827eb66ef90e332321cd8ec62b7b50289f1ac21ce3d80f278318`. The writer's raw effect remains absent. Sort retains its separate contract. All 15 identity controls passed, and the earlier legacy-only fixture independently reproduced its original manifest. [Writer contract](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-writer-XXxoVORS/stage/contract.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-writer-XXxoVORS/stage/standalone.json) · [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-writer-XXxoVORS/stage/integration.json)

Two clean runs produced identical stage bytes, including manifest SHA-256 `118a3bbd629fef2b437500aa8c2ce5aeeba0b1de72375639ec66311b7d352689`. The repeat used 17.16 user and 0.78 system CPU seconds in 18.56 seconds elapsed. Each run released seven disposable executables after syncing their inputs, digests and verdicts. The ordinary task already passed on the baseline. This backfill adds one opt-in writer contract, zero newly passing constructions and zero production activations. The evidence covers the observed Linux/ext4 failure modes. Crash durability, concurrent access and arbitrary device failures remain unknown. Main separately reports that this pre-existing binding was required by five H2 compositions that passed 175 held fixtures on the parent. [First sealed stage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-writer-XXxoVORS/stage/manifest.json) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-writer-XXgkacdd/stage/manifest.json) · [Main H2 ablations](../../unllm-upgrade/docs/evidence/v5-h2/fixed-sequences.json) · [Main H2 score](../../unllm-upgrade/docs/evidence/v5-h2/independent-score.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
.build/v5-inventory --qualify-writer "$r/v5-queue-XXtVEvtF/stage/package" d352c5d8330ba8db3a4331093009fb0225880921444f100d40620e71773e7d8e
```

Main independently verified all 15 writer-stage file pins, both x09 binding identities, the writer's absent effect and the exact contract hash. It joined the writer to all five frozen H2 program chains and passed a fresh sandbox overwrite check containing an empty record. The check exercised the ordinary executable with the detached metadata. Production activation remains with main. [Independent writer receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-h2-composition-0Zri4Epn/writer-review/receipt.json)

`make check`, `make check-v5-queue` and `make check-v5-gap` passed after the exact-row removal change. The first-party language audit found zero violations in 777 files. [Queue recovery and qualification controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XX1QV3Ps/recovery.json) · [Gap controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXjTiyZk/controls.json)

## H1b nonempty record filter

After the writer, the URI-list reader and `nonempty_lines` tied at nine requests, H071 through H079. All nine contained partial plans. The miner selected `nonempty_lines` because the reviewed local archive, documented callable, build environment, earlier consumer profile and sequence qualification harness were already available. This backfill established zero additional fully passing archived requests. The URI-list reader was the next qualification. [Updated per-request ranking](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-replay-usage-XX8dwD09/usage.json)

The archived MIT source maps x14 to `bricks::nonempty` in `text_ops.hpp`. The original implementation drops zero-length strings and preserves the order, bytes and multiplicity of the remaining records. The independent C++ reference checked all 121 sequences of up to four records over the empty string, “a” and “z”, including idempotence, in two processes. The provider also matched seven fixed cases and six earlier consumer observations for the same raw binding. A distinguishing case contained empty, NUL-only, whitespace-only and repeated records. Both dropping ASCII-blank records and testing emptiness as a C string produced different outputs. Substituting each of the four other qualified sequence operations disagreed on 106–116 of the 121 inputs. Selection of the candidate, its claim annotations and the new expectations were manual. [Frozen inputs and outputs](fixtures/sequence-probes.json) · [Compiled observations and counterexamples](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXAzBQty/stage/package/evidence/standalone.json)

The ordinary text-input/JSON-output program passed nine cases on each of the baseline and staged bundles. Its binary SHA-256 was `7a2c78cc5db109768defc35b166a998d04b8ed6b79e1eecc32900ee71d294b8f` on both. Removing only the x14 binding blocked the same fixed outcome. Actual Tantivy returned `nonempty_lines` first for “whitespace”. SQLite joined x14 to contract SHA-256 `7635df0cfb0181e9a57d24b92e67832246a6cf4730f383c5bd88461f38b6c53f`, and Soufflé emitted the tested `strings → strings` transform. The structured port role, unit and cardinality fields remain unknown. [Ordinary and removal receipts](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXAzBQty/stage/package/evidence/integration.json) · [Cross-index checks](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXAzBQty/stage/package/cross-check.json)

The regular candidate stage pins 1,223 files at manifest SHA-256 `162704a6d532a566f4c9bef717a1700399bb25ec2db86b4e83f2cb4c05999cdf`. It contains eleven row providers and one class. The frozen inventory now joins eight of the 105 active row bindings to staged qualifications, with 97 pending. The plain-text writer passed its separate qualification again on this exact parent, producing opt-in manifest `bab4c94c7abcecb91cfc97c85260d56d80a0a270e6450daf7d67b3d05b54ee75`. The regular executable bundle still hashes to `436db92629463daee559de2cbbc1c81519e12306d5bf01cc6d2883f3140e779c`. There were zero activations. The clean workers recorded 63.44 CPU seconds, 67.33 summed wall seconds, 317,412 KiB peak process RSS, 143,646,747 peak sampled disk bytes and zero downloads. Shared extraction and standalone testing of the seven operations in this family used 4.92 CPU seconds. [Staged manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXAzBQty/stage/package/manifest.json) · [Migration ledger](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXge9kLF/snapshot/summary.json) · [Writer on this parent](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-writer-XXFW5NkW/stage/manifest.json)

```sh
make .build/v5-miner .build/v5-inventory
pkg=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXAzBQty/stage/package
pin=162704a6d532a566f4c9bef717a1700399bb25ec2db86b4e83f2cb4c05999cdf
.build/v5-miner verify "$pkg" "$pin"
.build/v5-miner pilot
.build/v5-inventory --qualify-writer "$pkg" "$pin"
```

The current verifier also accepted the previous eleven-provider stage at `d352c5d8…7d8e`. Requalifying the writer on that older parent reproduced its original `118a3bbd…2689` stage byte-for-byte. The writer checks the currently approved source revision, archive, members and rights against the named parent. Changes to the family's list of other symbols leave the earlier writer reproducible. [Historical writer repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-writer-XX7hYYor/stage/manifest.json)

The initial recovery regression expected seven unknown output units. With x14 there are eight. The corrected check compares the identity and null unit of each unknown output in the frozen contract view against SQLite, including x14 explicitly. The interrupted repeat completed eighteen jobs in nineteen attempts and matched the clean run's 40 executable hashes, contracts, SQLite, semantic ports, standalone and ordinary verdicts, and executable bundle manifest. All fourteen queue controls, eleven semantic controls and two pre-existing sequence controls passed. The gap and cross-file regressions also passed. [Recovery receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXhMsy2G/recovery.json) · [Gap controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXF2myqG/controls.json)

Main independently verified all 1,223 stage file pins and compared the same transfer goal on both generations. The previous qualified stage missed it. The successor emitted `nonempty_lines` and passed three examples. This establishes one additional example-tested transfer through main's qualified route. The executable legacy baseline already provided the operation.

## H1b retained URI-list reader

The existing `gir_g_uri_list_extract_uris` binding appeared in the same nine partial plans as the filter. This qualification reuses the native B31 GIR generator, the previously reviewed project adapter and independent historical client, and the already installed GLib runtime. In per-line mode the generator reproduced the original 1,086-byte header exactly, SHA-256 `c1cae328e204dcf402a6e8cd8fd0d3e9ecef5dea3d07046d9764a0197db9a5c7`. Its input was the installed GLib introspection document at `c3a72413f743c0a3487c3d6aee62471719356315090deb131ae2c1d0b7b77268`. The selector, new oracle and claim annotations were reviewed manually. Generation, compilation, signature checks, byte comparisons and verdicts ran locally in C++. [Source registry](sources.json) · [Exact source and generator receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-reader-XXLemjgN/stage/source.json)

The retained project archive is pinned to Git revision `6ba6c9245392545fd6f685538ebece88e96ee28c` and includes its MIT notice. GLib 2.90.1 came from the cached CachyOS `glib2-2.90.1-1.1-x86_64_v3` package. The worker verified its signature against the installed vendor keyring, checked the GIR file, public declaration header and loaded shared library against signed package members, and checked the LGPL-2.1-or-later notice. The package was used to verify an existing runtime. Source downloads and installations were zero. [Build and runtime pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-reader-XXLemjgN/stage/environment.json)

Both the historical client and the new direct client passed. Seven new cases covered empty input, comments after blank lines, CRLF, order and duplicates, percent escapes, a fragment, UTF-8, an unvalidated string containing spaces, late NUL, malformed UTF-8 and a missing file. The compiled whole-file variant returned two comment lines on the blank-line case. The per-line adapter discarded them. The reader raises a runtime error for invalid byte input and missing files. Limits on file size, memory use and concurrent modification remain unknown. [Frozen cases](fixtures/uri-reader.json) · [Standalone and counterexample results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-reader-XXLemjgN/stage/standalone.json)

The fixed URI-input program used the reader, reversed the records and wrote JSON. Baseline and staged programs each passed seven cases, including preservation of a pre-existing destination on all three failure cases. Both compiled to SHA-256 `c80f565f51da568cca47ed65021e8ecbbd11ea765ed2da7850025d734fec0ddf`. Removing only the reader made the planner try the layer specialization of reversal. Its saved partial plan lacked `in:text/uri-list → layers` and could not deliver a program. The qualification adds one opt-in reader contract, zero additional fully passing archived requests established and zero production activations. [Ordinary trials and removal steps](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-reader-XXLemjgN/stage/integration.json)

The reader stage has 16 file pins at SHA-256 `d12d288ae54c51a2efbd301b4903b11565dd4052de6e4a18068d5261e42ff0ae`. It targets parent `162704a6d532a566f4c9bef717a1700399bb25ec2db86b4e83f2cb4c05999cdf`. Logical binding `307e92588e02cdf752a9233cd539415188325e04f5f84920ef30cd34e097bc79` joins to contract `ee820d1597a62d336ba3cf081b4f7f7d179805a37c623722845d05e6bcc5138e` in the same detached JSON and SQLite format as the writer. The raw planner effect is absent. Five mismatched lookups returned zero rows. [Reader manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-reader-XXLemjgN/stage/manifest.json)

```sh
make .build/v5-inventory
pkg=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXAzBQty/stage/package
uri_registry=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-reader-XXLemjgN/stage/sources.json
.build/v5-inventory --qualify-uri-reader "$pkg" 162704a6d532a566f4c9bef717a1700399bb25ec2db86b4e83f2cb4c05999cdf --source-registry "$uri_registry" bae0fb794ce27c88d5f72437c3d46c84ef7c7465626843d2e7415f43ec549435
```

A fresh run reproduced all stage files byte-for-byte. After sharing the file-contract packager, the preceding writer on this parent and the older two-binding identity fixture also reproduced their original manifests. Cross-file regression and gap controls passed. The language check inspected 781 files with zero violations. Interrupted recovery completed eighteen jobs in nineteen attempts and passed fourteen scheduler, eleven semantic and two sequence controls. [Reader repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-reader-XXVOJq56/stage/manifest.json) · [Writer repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-writer-XXIvVdw4/stage/manifest.json) · [Recovery receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXVcOqR7/recovery.json)

Main independently checked the reader's parent, raw binding and SQLite identity. Its ordinary URI-list → stable deduplication → JSON program passed sixteen runs across eight fixtures, including missing files, late NUL and malformed UTF-8 with an existing or absent destination. Substituting reversal failed six runs. Removing the reader left the input open while the deduplication and writer steps remained. Main recorded the receipt at commit `29f7194` with SHA-256 `b8519da3bfe6d70285d007419d1a1066afca3e40af4544e3cb13b326327dd4dd`. [Independent transfer receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-uri-transfer-A9Hzx63B/receipt.json)

## H1b recursive directory reader

After the two nine-request bindings, `recursive_files` ranked next. Eight archived interpretations selected it, H061, H062, H064, H065 and H067–H070. All eight had partial plans. The miner reused the implementation already present in x23. A local 81,920-byte Git archive at main revision `a13caea53e2db128e4a2b62ffd1d38c3ae3a709a` contains the original header, project MIT license, operation declarations and historical example. Source archive SHA-256 is `3d29a0d1fb631b652e41bdf1bcc13c260394e41c98a78576a9d21b46c3f1f234`. Header SHA-256 `2e094684f4a73d1f97e8fe6f98ebe82037107ededc32bca91f17f6420cdffee6` matched the archive, active generation and staged parent. The fixture choices and annotations were manual. The native qualifier checks source bytes, binding identity, documentation and example pins, compiles the original function and runs fixed expectations in isolated processes. [Per-request usage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-replay-usage-XX8dwD09/usage.json) · [Source and declaration](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recursive-files-XXwzVWGh/stage/source.json)

The eight direct cases establish distinct behavior for the root and its descendants. A directory symlink supplied as the root was traversed. Symlinks encountered inside the tree, including an outward link, a cycle and a dangling link, contributed zero entries. The output included both names of a hard-linked file, a hidden file and names containing a newline and UTF-8. It excluded a FIFO and directories. Two creation orders produced the same sorted relative names. Missing, dangling and regular-file roots raised the expected filesystem errors. Changing the reader to its shallow sibling reduced five results to two. Concurrent modifications, unreadable descendants and JSON round-trip of arbitrary POSIX filename bytes are unqualified. [Frozen fixtures](fixtures/recursive-files.json) · [Direct observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recursive-files-XXwzVWGh/stage/standalone.json)

The ordinary planner emitted `recursive_files → write_texts`. Baseline and stage produced the same program SHA-256 `d990371e7c6ed82b2e3c42e1a3c60174f4dbe429c9bfdc952d5296014fd633f0`. Each passed sixteen runs covering all eight cases with the destination initially present and absent. In the three error cases the destination retained its prior state. Removing only the recursive binding left no provider chain for the requested outcome. On the same removal bundle the shallow reader and JSON writer still compiled and produced just the two top-level files in both destination states. Five mismatched binding lookups returned no rows. This adds one opt-in qualification. A gain in fully passing archived requests has not been established. [Ordinary programs and removal control](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recursive-files-XXwzVWGh/stage/integration.json)

Both clean stages produced fifteen identical files and manifest SHA-256 `76469d0a0b233b2f02ffb1923bc87b92b635e3d03e7083fe347d8cac14b2e680`. The manifest pins parent `162704a6d532a566f4c9bef717a1700399bb25ec2db86b4e83f2cb4c05999cdf`. Logical binding `506f0dd2b3caa0dbd445593974da8155670f843262d4af98d2dba12512b05ed2` names x23, recursive_files and both ports. The exact raw binding is `3410d998908644a4fb8c325105ed7ef8af8963bc160c545610e47b0015f81939`, and its contract is `bc0472c75f207acb16ad1d98f0da2de2a4049f3972e41b290ec46ab2cd5e1907`. The run took 8.26 seconds wall time and 7.72 seconds process CPU on this host, excluding the shared miner build. It used existing installed tools and libraries with zero downloads. The receipt retains four executable digests after releasing the scratch programs. [Staged manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recursive-files-XXwzVWGh/stage/manifest.json) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recursive-files-XXvQ225h/stage/manifest.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXAzBQty/stage/package"
.build/v5-inventory --qualify-recursive-files "$pkg" 162704a6d532a566f4c9bef717a1700399bb25ec2db86b4e83f2cb4c05999cdf --source-registry "$r/v5-recursive-files-XXwzVWGh/stage/sources.json" 4237aa418252c5a1f10ccf1dd1fcf364108c1a2cf42d6e60fe0ad0cdc67460c2
```

The first development assertion expected a partial plan after removal. The planner returned zero providers and identified the missing outcome. The corrected check records that result and exercises the surviving shallow sibling. One concurrent recovery run stopped when the directory annotation changed after its inputs were pinned. A fresh recovery on the final inputs completed eighteen jobs in nineteen attempts, with all fourteen queue, eleven semantic and two sequence controls passing. Cross-file and gap regressions passed, and the C++ language audit found zero violations across 785 files. [Development failure](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recursive-files-XX9FIkn9/development-failure.json) · [Fresh recovery](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXodGh67/recovery.json) · [Gap controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XX1uPZgm/controls.json)

The frozen-registry command reproduced the directory manifest again. The URI and writer stages also reproduced their original bytes after the source registry grew. Supplying an incorrect registry hash, a registry missing the selected source, or a correctly hashed record with changed approval all stopped qualification. [Registry controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-registry-replay-controls-kA14s5Lb) · [URI repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-reader-XXggQp3W/stage/manifest.json) · [Writer repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-writer-XXiVW0TE/stage/manifest.json)

Main verified all fifteen stage pins and the raw binding, SQLite row and contract identity. Its ordinary program recursively enumerated files, extracted extensions, deduplicated and sorted them, and wrote JSON. It passed twelve of twelve executions. Replacing the recursive reader with the top-level reader failed six executions on mixed, nested-only and symlink-root trees. Removing the recursive reader yielded zero programs. The independent receipt SHA-256 is `3ad631cbe88f6c1a3d407523382e54415587ab55e6124a4f04610361a0cc6c14`. The scope is typed goals and local path text. The next pending bindings by distinct request usage are `prefixed_lines` and `write_texts`, tied at seven. [Independent transfer](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-directory-transfer-GcHwUSBp/receipt.json)

## H1b scoped JSON string writer

`write_texts` and `prefixed_lines` each appeared in seven partial replay requests. The miner selected the writer because the independently checked record filter, URI reader and directory reader programs all ended in that binding. Its seven requests were H041, H051, H055, H062, H071, H072 and H078. The current unit supplies evidence for a retained implementation. It establishes no additional fully passing archived request. [Request-level replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-replay-usage-XX8dwD09/usage.json)

The original 20,480-byte project archive pins the MIT header, registry row, usage example and notice at revision `a13caea53e2db128e4a2b62ffd1d38c3ae3a709a`. Its SHA-256 is `7a7b946e679f35de5001340ec965fe60d95815eb417a1a1a60ab0289df0a886c`. The tool checked the retained header against the active and staged bytes. The string and integer writers share j85, the header and the template callable. Their binding IDs and input types differ. A cached signed CachyOS json-c 0.19-1.1 archive supplied the check on the installed headers, shared object and MIT notice. The direct client linked the verified library. Candidate selection, the annotations and frozen expected bytes were manual. C++ performed extraction, source and ABI checks, compilation, behavioral comparisons and sealing. Downloads and installations were zero. [Registry](sources.json) · [Implementation and sibling identities](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-writer-XX81pPpv/stage/source.json)

The direct client matched all sixteen expected outcomes across nine cases. It tested the project example, ordering, duplicates, empty strings, UTF-8, internal newline and escapes, including a NUL followed by additional bytes. An isolated out-of-domain case supplied byte `80`. Both the direct writer and the emitted program exited successfully and wrote `5b2280225d`, which fails UTF-8 validation. The implementation narrows each string length to an `int`. The compiled ABI check measured `INT_MAX = 2147483647`. That bound expresses representability. No boundary-sized allocation was tested. Aggregate resource limits and concurrent output remain unknown. [Fixtures](fixtures/write-texts.json) · [Direct observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-writer-XX81pPpv/stage/standalone.json)

The ordinary program used `read_lines → reverse_order → write_texts`. Baseline and stage produced the same executable, SHA-256 `060696015ab99ff06c23051403549f10818b209778f3aee4523c068a7e9f3091`, and matched fourteen expected outcomes apiece. A missing destination parent and a directory destination caused errors. An eight-byte file-size limit caused an error after writing the prefix `["012345`. Both an initially absent file and a pre-existing file ended with those same eight bytes. Removing the exact string binding left one `strings → out:application/json` hole. The integer sibling still compiled and wrote `[2,0,1]`. [Ordinary and removal trials](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-writer-XX81pPpv/stage/integration.json)

The independently addressable evidence package uses the agreed `unllm.scoped-file-evidence/1` discriminant. Its fifteen file pins include a canonical contract and a domain record for argument 1, quantified over each record. The domain requires valid UTF-8 and a length representable by the tested ABI. It binds the raw row, implementation, contract and environment hashes. The regular verifier rejected this manifest with `unknown package schema`. The package supplies zero default selections, zero new published capabilities and zero activations. It contains no eligible SQLite binding or selection payload. The experiment retained four executable digests before releasing the binaries. Wall time was 11.36 seconds and process CPU was 10.73 seconds, excluding the shared miner build. [Manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-writer-XX81pPpv/stage/manifest.json) · [Scoped input obligations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-writer-XX81pPpv/stage/domain.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXAzBQty/stage/package"
.build/v5-inventory --qualify-json-writer "$pkg" 162704a6d532a566f4c9bef717a1700399bb25ec2db86b4e83f2cb4c05999cdf --source-registry "$r/v5-json-writer-XX81pPpv/stage/sources.json" e0adf4ab51ce056a01e2efb2d84d42968fdfa1ff522821d0941be65831e8fd99
```

The clean repeat from the pinned registry reproduced all fifteen files and the same manifest SHA-256, `3795e98d16721f91b07d2c22a605d804d1296cd69c4e57eceddcd7593f9813ba`. The canonical contract is `bc2c3b5431f83b792b081f59538eabd2c6df6013f271f5912ab1222b7903510d` and the domain record is `d3b65af3c04e1ba3400033d0a02376308c2977ae5eda2db58d6d8936a85c0966`. The earlier URI and plain-text writer stages likewise reproduced their original bytes after sharing the signed-package and ordinary-program checks. Cross-file regression and gap controls passed. Recovery completed eighteen jobs in nineteen attempts and passed fourteen scheduler, eleven semantic and two sequence controls. The first-party language scan inspected 789 files with zero violations. `prefixed_lines` remains the next pending retained binding at seven requests. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-writer-XX0I3M7g/stage/manifest.json) · [Recovery](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXirH5r1/recovery.json) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XX41rfsH/controls.json)

Main independently checked all fifteen writer pins, the raw binding and per-record domain. Its generated H2a program wrote the expected ASCII JSON. It also returned success for malformed UTF-8 and left eight bytes after a limited write for either initial destination state. Main retained the evidence-only disposition. Receipt SHA-256 is `0e0a36934a3afb3c57c9e648e66880933568065fb97ca32dac2679fbab60ae9a`. [Independent H2a writer receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-h2a-sequences-f7l7Ka8e/miner-writer/receipt.json)

## H1b literal prefix filter

The next pending retained operation was `prefixed_lines`. Seven archived interpretations selected it, all in partial plans. H071, H072, H074, H076, H077 and H079 supplied `#`. H075 supplied `file:` and `https:` for separate outputs. These are use counts. H071 records an uncovered obligation to *exclude* comments, while the selected filter *keeps* matches. H075 requires case-insensitive scheme matching, while the retained filter uses a case-sensitive comparison. Neither discrepancy calls for another implementation of the positive filter. This qualification establishes zero additional fully passing archived requests. [Replay ranking](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-replay-usage-XX8dwD09/usage.json) · [H071 saved plan](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/english-audit-bcsgf8pi/replay-staged/H071/run/components/emission.json) · [H075 saved plan](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/english-audit-bcsgf8pi/replay-staged/H075/run/components/emission.json)

The reviewed MIT text-operations archive already contained `bricks::prefix` and its declaration. The miner selected x16 and the exact `strings → strings` binding, checked its one named `prefix:text` argument against the archived operation table, and compiled the original header with its retained companion. The archive SHA-256 is `5732484bb1e453a06a1a77f9498f24840e08fde96d90e577ed724e0affd5e94f`. The header is `aa4f5de8ed2779d6ec3592f3178fe0a6a4926fc0c455f03c32436a547bcc5ccc`. Test choices and claim annotations were manual. Source validation, adapter-free invocation, independent comparisons, ordinary compilation and projection were performed by the native miner. [Source registry](sources.json) · [Frozen parameter cases](fixtures/prefix-probes.json)

Two independent processes checked the seven fixed parameter cases and 510 enumerated prefix/sequence combinations each. On the finite domain, the result agreed with an independent byte comparison and a second application left the result unchanged. Substituting the retained substring matcher changed 45 of the 510 outputs. The fixed cases covered exact matches, later-position occurrences, case differences, duplicates, empty records, composed and decomposed text, a quoted backslash and an embedded NUL. The empty prefix selected the entire sequence. The evidence supports the tested comparisons and finite idempotence. General formal proof and concurrent operation remain unknown. [Direct C++ client](fixtures/prefix-client.cpp)

For each of the seven parameter values, the ordinary planner and emitter selected `read_lines → prefixed_lines → write_lines`. Each program ran against the distinguishing input, empty input, missing input and a directory destination. The legacy and staged arms each matched all 28 outcomes and produced identical binaries for each parameter. Removing x16 blocked all seven goals. The embedded-NUL goal passed exactly three prefix bytes to the callable and preserved the matching record bytes on disk. An absent prefix and a numeric prefix each returned zero providers with a named interpretation error. [Ordinary evidence and parameter controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXH5XMi9/stage/package/evidence/integration.json) · [Direct observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXH5XMi9/stage/package/evidence/standalone.json)

The regular stage pins 1,225 files at manifest SHA-256 `d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63`. Actual Tantivy ranked `prefixed_lines` first for “beginning”. SQLite joins x16 to contract `6f05a44149b0aad859a4d066f1dcedae08861893fa558a223f3796580fa13333`, and Soufflé produced the tested strings-to-strings relation. The canonical contract and raw binding specify the required text parameter. The staged executable bundle hash is `436db92629463daee559de2cbbc1c81519e12306d5bf01cc6d2883f3140e779c`. The active legacy manifest hash is `e4564e3079f0b32b3379a411b170ce9af61ec80ab7938b6a974e724abd538328`. There were zero activations. The clean workers recorded 98.01 CPU seconds, 104.12 summed worker wall seconds, 317,100 KiB peak process RSS, 145,440,199 peak sampled disk bytes and zero downloads. Shared standalone qualification of the text family, including x16, used 6.64 CPU seconds. [Staged manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXH5XMi9/stage/package/manifest.json) · [Cross-index results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXH5XMi9/stage/package/cross-check.json)

The frozen migration ledger joins nine of 105 active row bindings to this regular stage and leaves 96 pending. The stage contains twelve qualified row providers and one qualified class. Detached qualifications are scoped to their recorded parent. [Migration snapshot](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXZ54mW8/snapshot/summary.json)

```sh
make .build/v5-miner .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
.build/v5-miner verify "$pkg" "$pin"
.build/v5-miner pilot
.build/v5-inventory "$pkg" "$pin" --frozen "$r/v5-migration-XXHHZETs/snapshot" fdbeab3b897b41c1591b75e415557ce7e63781a4c46f07cfde0e9beec4837a0c
```

The new ranking joins x16 to its qualified status at the same seven replay requests. After accounting separately for the reviewed file bindings, the next unreviewed operation by usage is `archive_files_zip`, at H051, H055, H057 and H058. The plain-text writer used in every prefix program also passed its detached qualification on this exact parent. Its fifteen-file manifest is `6021168ca42799de8800223cf012fb87b2a02248c6ccc703999c881b0c7f8913`. [Updated usage ranking](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-replay-usage-XXhxnKda/usage.json) · [Plain-text writer on this parent](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-writer-XXUuKESV/stage/manifest.json)

Recovery completed eighteen jobs in nineteen attempts. All 55 tested-program hashes matched the clean run, as did the canonical contracts, SQLite, semantic ports, standalone observations, integration report and executable bundle. The acquisition receipt records run-specific attempts and measurements, and Tantivy produced separate segment files. These were the only differences in the two file inventories. Four additional mutation controls rejected a missing parameter, a changed type, an incorrect callable argument and an unsupported proof claim. The fourteen scheduler, eleven semantic and two prior sequence controls passed. An initial concurrent recovery invocation hit the single-worker lease before starting any job. Its unused queue was cancelled and the run above took place after the clean pilot released the lease. The previous regular package still passed verification. Cross-file regression and the capability-gap controls passed. The first-party language scan found zero violations in 794 files. [Recovery and mutation controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXAMTbT1/recovery.json) · [Recovered generation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXvA2E1X/stage/package/manifest.json) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXNikBPf/controls.json)

Main independently verified the final manifest and all 1,225 file pins. Seven independently authored positive prefix → stable deduplication → reversal → JSON programs passed with identical source and binaries on the parent and successor, including empty, NUL, UTF-8 and escaped prefixes. Removing the exact binding blocked delivery. A substring substitution changed the answer and three malformed parameter controls blocked. H071's exclusion obligation remained unresolved. Independent receipt SHA-256 is `a1d11a200b5ba3bb6d3338e7f67847ab1b37dbd1742774975e4a7d22ac0f7406`. [Main transfer receipt](../../unllm-upgrade/docs/evidence/v5-h1/prefix-consumer.json)

## H1b ZIP regular-member names

`archive_files_zip` was the next unreviewed binding by replay use. It appeared in four requests, H051, H055, H057 and H058. H057 had one complete output role and another partial role. The selected read provides ordered regular-file names. H051 still required basename conversion and deduplication, H055 required selection by member size, and H058 required further path filtering and transformations. A name list does not contain member sizes. This unit qualifies a retained binding and makes no claim of additional archived requests passing. [Ranked usage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-replay-usage-XXhxnKda/usage.json)

The ZIP and TAR rows share x42, the effect `archive_files`, the header and the C++ callable `bricks::archives::names<AE_IFREG>`. Their raw IDs and input MIME types distinguish them. The project registers the ZIP alias by copying the TAR row and changing its ID and input type. The worker checked both live rows, the archived operation declaration, the registration source and the implementation bytes. It retained the original project MIT notice and checked the installed libarchive 3.8.11 shared object, headers and both dependency notices against the signed cached CachyOS package. Fixtures and claim annotations were manually designed. [Reviewed registry](sources.json) · [Archive fixtures](fixtures/archive-names.json)

The direct C++ client passed all seven cases. On the mixed ZIP it returned `["z","d/a.txt","empty","z"]`. The all-entry specialization also returned the directory and the symlink. Info-ZIP independently checked the nonempty ZIP fixtures. The ZIP row accepted a valid TAR, consistent with the implementation's format autodetection. The tested member names were ASCII. The evidence covers listing names and does not establish payload integrity or resource bounds. [Direct observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-names-XXwPb8PS/stage/standalone.json)

The ordinary ZIP-to-JSON program passed 14/14 runs on each of the active and staged bundles. Both produced the same binary, SHA-256 `ab426dbdd697c078bb44a0cd6f1b00859c431526229f23d49aaf5f011e9bf560`. Missing and unrecognized inputs failed before writing either an absent or pre-existing destination. Removing only the ZIP row prevented emission. The retained TAR sibling still listed `["z","d/a.txt"]` through the ordinary emitter. [Integration and removal trials](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-names-XXwPb8PS/stage/integration.json)

The opt-in SQLite projection contains one qualified binding, keyed by x42, `archive_files_zip`, `in:application/zip` and `strings`. Its logical ID is `941507e376cd46cf3bba8b4169a2be4050d4e450b7240dd0087ffdb7607955f8` and its canonical contract SHA-256 is `1fccf1241dd5b469acd362d4f90b6ffff2b5d0e51dfe4c38fccf2dedb9a3faf9`. The contract uses the shared capability ID `archive_files`. The detached stage added zero published capabilities. The first run took 12.49 seconds wall time and 11.24 seconds process CPU, excluding the shared tool build. Each successful run saved four executable digests and released its scratch binaries. [Candidate manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-names-XXwPb8PS/stage/manifest.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
.build/v5-inventory --qualify-archive-names "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 --source-registry "$r/v5-zip-names-XXwPb8PS/stage/sources.json" 3ede1a635f5047ed31d14281bbe7168be6f1d30f731ac5606aadcd2155ed4263
```

The clean repeat reproduced the generated fixture trees, all seventeen pinned files and manifest SHA-256 `11f2a41c685f544bc51456a0dde1ed8eaa2fb33d0d1ac70a30fc071e07bb09fc`. The earlier plain-text writer and recursive reader also reproduced their original manifests after the shared capability-ID change. The cross-file and gap tests passed. Queue recovery finished eighteen jobs in nineteen attempts and passed all 31 controls. The language audit inspected 798 files with zero violations. The next three retained bindings by replay usage are `filter_extension`, `nested_lists` and `parent_paths`, tied at three requests each. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-names-XXBUIejp/stage/manifest.json) · [Queue recovery](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXpDTu9j/recovery.json) · [Gap controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXYUjX1T/controls.json)

Main independently verified all seventeen pins and joined the ZIP row to the exact raw and SQLite identities. Its regular-member listing → literal prefix → sort → JSON program passed 8/8 runs. Removing only the ZIP row blocked the goal while the TAR sibling remained available. A TAR input again succeeded on the ZIP route. A malformed input failed and preserved either initial destination state. Main receipt SHA-256 is `6788df32f4fe64fe1fdadd8773be344d1566f6206a0e64f0c44cf78b07742636`. [Independent consumer receipt](../../unllm-upgrade/docs/evidence/v5-h1/zip-reader-consumer.json)

## H1b lexical parent paths

Three pending operations tied at three requests each. The miner chose `parent_paths` because all three English requests explicitly require parent folders. H052 needs basename collisions across distinct parents. H058 selects CSV files before computing unique parents and displaying a root-level result as dot. H070 needs both an extensionless file and a TXT file in the same parent and also asks for dot at the root. The three saved plans used x29 and recorded residual obligations. None reported a missing typed conversion. This backfill measures an existing operation used inside partial constructions. [Replay frequency](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-replay-usage-XXhxnKda/usage.json) · [Request-level English and residuals](../row-ops/english-construction.tsv)

The parent projection uses the same 81,920-byte MIT source archive as the earlier recursive directory reader. A reviewed registry job selects the x29 `strings → strings` binding and `bricks::parent` from the retained header. The implementation applies `std::filesystem::path::parent_path` and converts each result to its generic spelling. The original project example, declaration, header and license are pinned. Manual work consisted of choosing the binding, writing the fixtures and client and annotating claims. Acquisition and checks run in C++ using the local archive and installed toolchain. [Source registry](sources.json) · [Fixtures](fixtures/parent-paths.json)

The direct client passed seven fixed sequences and 35 constructed triples in each of two sandboxed processes. It compared the retained callable to parent strings known when constructing the inputs. Duplicates and encounter order survived. Bare `root.csv` yielded the empty string, `./u` yielded dot and `/file` yielded slash. Earlier dot-dot components survived. The fixtures also cover trailing separators, UTF-8 and an embedded NUL in a stored path string. These are lexical observations on Linux. The later H058 and H070 replay addresses the dot-root obligation through correlated readers. [Observed outputs](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-parent-paths-XX6aGTvz/stage/standalone.json) · [Dot-root replay](../replay-gaps/RESULTS.md#correlated-file-metadata-and-dot-root-controls-h058-h070)

The ordinary `read_lines → parent_paths → write_texts` program passed all nine cases on each bundle, including missing input and a directory destination. The programs and JSON outputs matched across both arms. Executable SHA-256 is `65dde4f9a2be0bd1b012d79bb582fce420120311d27d2464bc3b17607a3a7c93`. Removing the exact x29 row prevented emission. The basename sibling still emitted and returned `["a.tar.gz","f","b.log"]` on the archived input, whose parent sequence was `["dir/../log","","dir"]`. This unit established zero additional fully passing archived requests and zero production activations. [Ordinary, removal and sibling trials](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-parent-paths-XX6aGTvz/stage/integration.json)

The isolated stage pins fifteen files and one SQLite binding. Its manifest SHA-256 is `0d5cb7d509b3f76eb4886a6a36e743b027746fc4e8ae0e50e2e9536f98b569d2`, its binding logical ID is `c7cfed4723fcb315885676dcf2f4cc0a5cfd4e59b897eb3bb6c62c1e56e8883b` and its canonical contract SHA-256 is `142797262914fdef4bd8125516fcfe392385e1a0c213add83f5c2e86dc31ced9`. The first run took 16.34 seconds wall and 15.05 seconds CPU, excluding shared build time. The frozen-registry repeat took 9.55 seconds wall and 9.23 seconds CPU and reproduced all bytes. Each run recorded four program digests and released the scratch executables. The earlier recursive directory reader reproduced its original fifteen-file manifest with the shared runtime checks. [Manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-parent-paths-XX6aGTvz/stage/manifest.json) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-parent-paths-XXtBc7nD/stage/manifest.json) · [Recursive reader repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recursive-files-XX1WSLM2/stage/manifest.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
.build/v5-inventory --qualify-parent-paths "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 --source-registry "$r/v5-parent-paths-XX6aGTvz/stage/sources.json" 4cef0e2408b7eccc4a97c024ab0978fab90fe2e4c6123f78bc397f78a630083a
```

Three registry controls rejected a missing job, a different callable and a stale digest. The first-party language audit found zero violations in 802 files. Cross-file and capability-gap regressions passed. Recovery completed eighteen jobs in nineteen attempts, released 55 test executables and passed all 31 controls. [Registry controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-parent-controls-4Yx41kFR/controls.json) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXhjIo9u/controls.json) · [Queue recovery](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXbasGE1/recovery.json)

Main then combined the two detached rows on their common executable parent. Eight of ten runs matched its frozen expectations for ZIP listing → lexical parent → stable deduplication → JSON. Both failures came from the same archive in the two destination states. The archive-only program returned a slash in a name stored with a literal backslash. Passing the original text directly to the parent program produced the expected empty parent. A separate ZIP with just `report.csv` also produced an empty parent. Removing either exact binding blocked the composed goal. Independent receipt SHA-256 is `3e71680ce3ccafa7e38b9e4a417b880d59105f9064594b9e0e4806f8e8e52637`. [Independent composition and diagnosis](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-parent-transfer-QCn3p5ZQ/receipt.json)

## H1b ZIP filename spelling

The source witness is main's 494-byte `bare-only.zip`, SHA-256 `2cafad584390bedbccdd6f95bb44cd2ba7901a75e94014564b4421e4231474cd`. Its last regular member has the three bytes `61 5c 62` in both the local filename field and the central-directory filename field. The central record identifies Unix as the creator OS. The miner retained the exact fixture bytes and constructed a comparison ZIP by replacing that single separator byte in both fields with `2f`. All other bytes, member types and positions are identical. [Pinned spelling fixtures](fixtures/archive-spelling.json) · [Original input](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-parent-transfer-QCn3p5ZQ/bare-only.zip)

Info-ZIP passed its archive integrity check for both inputs and printed the two distinct stored spellings. In both cases bsdtar, the standalone x42 client and the ordinary ZIP-to-JSON program returned `["x",".hidden","x","a/b"]`. The successor contract identifies its output as regular-member pathnames **as reported by libarchive**. A caller requiring exact filename bytes cannot recover the difference from that output. This observation covers the two pinned ZIPs on the installed libarchive 3.8.11. Main’s original 8/10 composition score stands. H058 and H070 specify forward slashes and separately require dot for the root. [Raw and library observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-names-XXYhs4Th/stage/spelling-observations.json) · [Revised contract](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-names-XXYhs4Th/stage/contract.json)

The successor passed nine direct cases and eighteen ordinary executions apiece on the active and staged bundles, including both destination states for each spelling. Exact removal again blocked delivery. The TAR sibling still executed. The nineteen-file manifest SHA-256 is `f5a17e08c1a2cfe38da2446786bf0d6785ebebe3375a215662de2ad238b6af16` and its amended contract SHA-256 is `f06ec6df7dde1154f9059626372f352100df864754d2beea344b5018bd5a587d`. It addresses the same x42 binding and produced the same program as the preceding ZIP stage. The first run took 21.34 seconds wall and 20.54 seconds CPU, excluding the shared build. Both qualifications are detached from the regular stage. [Successor manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-names-XXYhs4Th/stage/manifest.json) · [Ordinary results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-names-XXYhs4Th/stage/integration.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
.build/v5-inventory --qualify-archive-names "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 --source-registry "$r/v5-zip-names-XXYhs4Th/stage/sources.json" 31561581c19e233498d4c8e680304a6e13c972b4e8458a5e655d92412629e26c
```

A clean repeat reproduced the nineteen files and manifest in 12.63 seconds wall and 12.05 seconds CPU. The two earlier pinned registries still reproduce the previously reported ZIP and parent-path packages byte for byte. A new registry with the spelling job removed and a registry with a changed spelling-suite hash both failed before publication. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-names-XX4ocQhd/stage/manifest.json) · [Historical ZIP repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-names-XXE6ANkX/stage/manifest.json) · [Parent-path repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-parent-paths-XXd926kk/stage/manifest.json) · [Registry controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-spelling-controls-OZUgU72j/controls.json)

The C++ language audit inspected 803 files with zero violations. Cross-file and capability-gap regressions passed. Queue recovery completed eighteen jobs in nineteen attempts, released 55 scratch programs and passed 31 controls. Its executable-bundle manifest and ordinary integration report matched the regular x16 stage byte for byte. The rebuilt row and class contracts changed only in the source-registry digest. [Queue recovery](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXa15Fp1/recovery.json) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXZ4XNuM/controls.json)

## H1b exact filename extension filter

The replay ledger placed x25 `filter_extension` at three distinct partial requests, tied with the nested-list and parent-path bindings. All three selections were attempts to process CSV records or URIs. The miner selected x25 for backfill because its immutable project source and license were already available and its real pathname behavior can be distinguished from case-folded matching and raw text suffix matching. This is evidence of use and misselection in the archived plans. [Replay use counts](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-replay-usage-XXhxnKda/usage.json)

The worker reuses the approved MIT path-operations archive. It verifies the original operation declaration and project example, the exact x25 binding and its required `extension:text` argument, and the header bytes on the active and staged bundles. Nine frozen direct cases passed in each of two processes. Seven parameter values compiled through the ordinary planner and emitter and passed ten file checks on each bundle. All seven pairs of emitted source and executable digests matched. Removing the exact row blocked the fixed `.csv` goal. The fixture expectations rejected an ASCII case-folded alternative in two cases and a raw text-suffix alternative in five. An empty selector selects paths with an empty lexical extension, and a lone leading dot does not introduce an extension. The standalone test additionally exercised NUL in stored pathname text. [Frozen cases](fixtures/filter-extension.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-extension-XX4YCR3j/stage/standalone.json) · [Ordinary and removal receipts](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-extension-XX4YCR3j/stage/integration.json)

The detached evidence stage has fifteen file pins and a SQLite row for x25, `filter_extension`, `strings → strings`. The logical binding ID is `fce7bf2306cd75b473419642c9d8ca0b073336e537e7659b12946b7fa65ab826`. The raw row SHA-256 is `f8d89136533e6c5ffaa4d0e41cdc262119973c893899edf24a19a23d526d9f26`, and the contract SHA-256 is `6a938db62aaf6ca6d99cc0d32708f3a53c9dfa104d3c18c09567069ebd8fb204`. The manifest SHA-256 is `2112f0c0853bbcccb0cfb2fd991d8757c491532f16980a47c45bcba3d77c46fa`. The run took 54.84 wall seconds and 50.29 process CPU seconds while the regression suite also ran. Candidate selection, claims and fixtures were authored. Native execution downloaded zero bytes, retained the existing implementation and recorded fifteen executable digests before releasing scratch. There were zero activations and zero new executable capabilities. [Stage manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-extension-XX4YCR3j/stage/manifest.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-filter-extension-XX4YCR3j/stage/sources.json"
.build/v5-inventory --qualify-filter-extension "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 --source-registry "$registry" 55ab66f975817cc518d5164c4569bca7efb7855276edf3582749e58db90e8ceb
```

The second clean run reproduced all fifteen files and the manifest in 44.86 seconds. Queue recovery completed eighteen jobs in nineteen attempts and passed all 31 controls. Cross-file and capability-gap controls passed. The C++ language audit inspected 811 files with zero violations. [Same-manifest repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-extension-XXXsmBya/stage/manifest.json) · [Queue recovery](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXFlE0Gr/recovery.json) · [Gap controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XX71K4m8/controls.json)

The final validator also binds the archived example's exact parameter and the provider vocabulary's parameter type. It reproduced the same fifteen files and manifest. A registry with the same approved archive but no x25 job was rejected before publication. [Final validator stage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-extension-XXU55qGU/stage/manifest.json) · [Registry rejection](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-registry-controls-7UzV5wIB/no-job.log)

The following H1b replay establishes ordinary typed coverage for the exact correlated ZIP and directory reader bindings on H058 and H070. Their legacy shared-needs recipes exercise those readers on nine ZIP requests and ten directory requests respectively. That use supports prioritizing a scoped projection qualification over interpreting the three x25 or nested-list replay selections as unmet demand. The current evidence covers the case-folded extension and root-labelled parent fields. Other fields, including raw ZIP filename spelling, need their own domain and observations. [Path replay](../replay-gaps/RESULTS.md#correlated-file-metadata-and-dot-root-controls-h058-h070) · [Existing reader evidence and applicability](../SHARED-NEEDS.md)

## H1b correlated ZIP extension and parent projection

The fixed H058 replay identified `zip_file_records` as the reader that supplies both the ASCII-folded extension and the dot-labelled parent from the same member. The miner chose the exact `fields="ext,parent"` argument for this qualification. Nine reference recipes use the broader ZIP reader. This experiment measures one projection and one ordinary recipe, with additional standalone checks for selector handling. [Replay](../replay-gaps/RESULTS.md#correlated-file-metadata-and-dot-root-controls-h058-h070) · [Reviewed registry](sources.json)

The worker verified the cached official Arch libarchive 3.8.9-1 archive signature and the PKGBUILD hash attested in its build metadata. The loaded library matched the signed package bytes. The unchanged adapter matched the retained source and its miner Git revision. The stage pins the shared kernel, callable header, provider ABI, runtime files and actual resolved dependencies. It carries the two packaged libarchive notices, the MIT notices for the provider ABI and bundled pugixml, and the Arch licensing metadata. The reviewed PKGBUILD records incomplete upstream notice extraction. The miner recorded local review scope and an unspecified separate redistribution grant for the authored adapter. This run used zero downloads and rebuilt zero implementation libraries. [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-records-XXkiGzWl/stage/source.json) · [Runtime receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-records-XXkiGzWl/stage/environment.json)

Seven direct cases and two selector controls passed in two processes. Info-ZIP independently checked the authored mixed fixture's member order and integrity. The visitor reported one-based positions for regular members in archive order and retained duplicate entries. Directory and symlink entries produced no row. The final suffix lost its leading dot and folded ASCII case. Bare names gave parent dot, and a stored backslash in the retained fixture affected the observed parent as a separator. Leading-only and trailing-dot cases both produced an empty extension. The reordered selector swapped the two columns, and an unknown field failed before visiting. Missing, unrecognized and TAR files failed during traversal, with no row observed. These are finite observations under the bundled libarchive 3.8.9. [Frozen suite](fixtures/zip-records.json) · [Direct evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-records-XXkiGzWl/stage/standalone.json)

The fixed ordinary H058 plan read the scoped projection, kept CSV rows, projected parents, deduplicated, sorted and wrote plain text. The baseline and staged bundles produced the same program, SHA-256 `a17647adbbe00ef56b1525a9c3f25a7292743b7b7c5a7a867b61de56d9f6138f`. Each passed all 14 trials, using absent and existing destinations. The tested bad inputs preserved the destination state. Exact binding removal left no provider chain. The captured runtime cases provide evidence for this composition and the exact selector. Other projections, payload validation, resource bounds and fresh interpretation remain unmeasured. [Ordinary execution and removal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-records-XXkiGzWl/stage/integration.json)

The detached package uses the existing `unllm.scoped-file-evidence/1` envelope. Its 29-file manifest is `dc343f7f0c112b59f310b73d27900a19aec69f5a5e84d4a7673f36b5c3c85473`, the contract is `7ff59fa9f2fe0736999000012c1d2b7658022473e65500c1910b19a0e142032e`, and the domain record is `529c1327618914a65e1cfe15fc932e8088bb601d88cf3ead8b5b5734e2b0eb7f`. The exact binding is `miner_zip_file_records / zip_file_records / in:application/zip → rows`, with logical ID `72f1eae47376ddddd1e51e43bf5ea32836d02ece9a0964d912652dd23b1e7266`. The domain binds the exact argument text for evidence review. The ordinary verifier rejected the detached envelope. A rehashed registry with the opposite field order was rejected. There were zero new executable capabilities and zero activations. [Staged manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-records-XXkiGzWl/stage/manifest.json) · [Domain](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-records-XXkiGzWl/stage/domain.json) · [Registry control](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-records-controls-2kxM9qpl/swapped.log)

Two successful runs took 9.26 and 12.94 wall seconds, with 7.95 and 11.20 process CPU seconds excluding compiler setup for the miner itself. They reproduced all 29 files and the manifest. Authoring time was unmetered. Three executable digests were retained before scratch was released. During development the tar generator encoded a duplicate as a hard link, and the first integration harness read fixture data through a temporary JSON value. The successful runs used explicit repeated regular members and a recipe value with a stable lifetime. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-records-XXceyG8Y/stage/manifest.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-zip-records-XXkiGzWl/stage/sources.json"
.build/v5-inventory --qualify-zip-records "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 --source-registry "$registry" ca960abd18f783c9c7584c40310bb8a0bc9318b05e42af5448bdc7fb86166187
```

Queue recovery completed 18 jobs in 19 attempts and passed all 31 controls. Cross-file and capability-gap regressions passed. The language audit inspected 840 files with zero violations. [Queue receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXLfNeEL/recovery.json) · [Gap controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXZVparm/controls.json)
The earlier ZIP name-only qualification also reproduced its pinned nineteen-file manifest through the rebuilt inventory command. [Historical ZIP repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-names-XXVZDNNi/stage/manifest.json)

## H1b correlated directory parent and extension projection

The fixed H070 replay supplied `tree_file_records` with `fields="parent,ext"`. This reader keeps the immediate relative parent and folded extension associated with the same regular file before H070 counts extensionless and TXT entries per parent. Ten reference recipes use the broader directory reader. The reviewed H1b job qualifies the H070 projection and reuses the already approved signed Arch libarchive 3.8.9-1 package. The same worker checks the ZIP and directory reader's original adapter, ABI declaration, shared-library bytes and source notices. The new job records the directory scope in the frozen registry. [H070 replay](../replay-gaps/RESULTS.md#correlated-file-metadata-and-dot-root-controls-h058-h070) · [Registry](sources.json) · [Retained source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tree-records-XXSIq5vi/stage/source.json)

The C++ client passed seven cases and two selector controls in two processes. Twelve regular files in the mixed tree produced twelve expected rows sorted by relative path. The fixture includes symlinked directories and files, a broken link, a symlink loop, a FIFO, empty directories and multiple nesting levels. Only regular entries contributed rows. Bare files received parent dot. When a single dot was leading or trailing, the observed final extension was empty. Successful cases repeated through the same producer with identical one-based positions. Swapping the selector swapped the fields. An unknown field failed before visitation. Missing, regular-file and symlink roots failed on visiting. The receipt pins node types, link targets and regular file bytes before and after the observed calls. [Specification](fixtures/tree-records.json) · [Direct observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tree-records-XXSIq5vi/stage/standalone.json)

The ordinary H070 program kept only immediate parents with both extension conditions, deduplicated, sorted and wrote plain text. The baseline and staged bundles produced the same program at SHA-256 `7d678ba26f042b0c9e9c4e9f85b39c96559e1f9ea53421eb76000fe80ccf65f1` and passed all 14 executions each. The mixed tree yielded dot and `notes`. The program excluded parents whose apparent match came from a symlink, a FIFO, or a regular file in a different parent. The tested bad roots preserved either destination state. Exact binding removal blocked the provider chain. Other projections, concurrent traversal and large-tree resource bounds remain unmeasured. [Ordinary results and removal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tree-records-XXSIq5vi/stage/integration.json)

The detached `unllm.scoped-file-evidence/1` package pins 23 files at manifest SHA-256 `f2dfabae343d2ac936d715d47919fb2d76810bace7657769d39230ada75aa2e5`. The scoped contract SHA-256 is `317ab568125a2ca8dae3875376dfd2fb383057d151417ef2270081ca35eced14` and the domain is `d6c98d93bdd3da6303c4da7804bd816aefa009bd5fc770d36914608fa6f817a9`. The exact binding `miner_tree_file_records / tree_file_records / in:inode/directory → rows` has logical ID `5cffdf79446ad3716a13d163dac07bd125fb00c60b3459217eab6d16123404e6`. The ordinary verifier rejected the detached envelope. A correctly rehashed registry with reversed selector text failed the reviewed job check. Zero production activations and zero new executable capabilities resulted. [Manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tree-records-XXSIq5vi/stage/manifest.json) · [Exact domain](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tree-records-XXSIq5vi/stage/domain.json) · [Registry control](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tree-records-controls-vWriTlJZ/swapped.log)

The two clean runs took 10.50 and 9.94 wall seconds, with 8.51 and 7.89 process CPU seconds, excluding the shared tool build. The worker recorded three executable digests per run before releasing scratch. All source archives were already present. Authoring time was unmetered. The rebuilt shared worker also reproduced the exact prior 29-file ZIP stage using its frozen registry. [Directory repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tree-records-XXfI9Xrc/stage/manifest.json) · [Historical ZIP repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-records-XX0y0vaf/stage/manifest.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-tree-records-XXSIq5vi/stage/sources.json"
.build/v5-inventory --qualify-tree-records "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 --source-registry "$registry" b3577eaca1e33ed32c47f419fa04091b645415c56960e2903509436147ef7cc8
```

The sibling planner was rebuilt during queue recovery. The publication check rejected that run before staging because the planner digest changed from `933fbdea…3923` to `9a2c0dc2…b3d4`. A separate directory run with the rebuilt planner reproduced the standalone and integration receipts, emitted program, source receipt and contract byte for byte. It pins the new environment at manifest `62bf61357417072b41731ed753efb21957d1c6a115e92c4a13e638e972a2962b` and domain `6a3a67314a5ead746ae04c6ca174dff251facb5b10881d56c6dc8b07f48bec37`. All 23 current file pins passed verification. [Original queue record](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXszF844/queue.sqlite) · [Current environment stage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tree-records-XXXI7mfp/stage/manifest.json)

The clean queue retry on the rebuilt planner completed 18 jobs in 19 attempts and passed all 31 controls. Cross-file and capability-gap checks passed. The C++ language audit inspected 845 files with zero violations. [Queue retry](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXSSMwlh/recovery.json) · [Gap checks](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXsCMFc0/controls.json)

## H1b telemetry JSON scalar projection

The earlier telemetry replay attributed the three saved request failures to reader selection, omitted row operations and, for two requests, the TSV destination binding. This qualification isolates the retained `read_json_records` reader at the exact H035 selector `["sensor", "room", "minute", "temp"]`. It uses the same staged catalog and fixed H035 recipe with the original plain-text output requirement. The earlier comparison against an independent JsonCpp parse covered 26 input records. The new direct suite freezes expected text explicitly so numeric lexemes can be compared before any numeric conversion. [Telemetry replay](../replay-gaps/RESULTS.md#telemetry-reader-and-output-format-controls-h033-h035-h038) · [Frozen fixtures](fixtures/json-records.json)

The shared qualification worker verified the cached official Arch DuckDB 1.5.6-1 binary and debug package signatures. Both attest the pinned PKGBUILD. The retained DuckDB shared object matched the signed binary package byte for byte, and the retained yyjson source and header matched the signed debug package. The reader kernel exports the pinned `yyjson_read_file` definition. The authored adapter and provider ABI matched their original Git bytes, and the stage retains the DuckDB, vendored yyjson and provider-ABI MIT notices. The environment record verifies that the compiled client resolved the retained reader and DuckDB libraries. The source is approved for local review. This run used zero downloads and rebuilt zero implementation libraries. [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-records-XXptaI1o/stage/source.json) · [Execution environment](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-records-XXptaI1o/stage/environment.json)

Twelve direct cases and three selector controls passed in each of two processes. Successful cases could visit the same producer twice with positions restarting at one. The reader preserved number tokens `-0`, `1.2300E+02`, `9007199254740993` and `-10.000e-2` as text. It decoded Unicode and NUL escapes, copied booleans as text, retained duplicate rows and ignored unselected repeated keys in the recorded fixtures. An escaped spelling of a selected key was rejected as a duplicate after decoding. Missing, null and nested selected values were rejected. A malformed document produced zero callbacks. A syntactically valid array containing a late non-object delivered a good row before reporting the error. The distinction applies to the reader's visitor. [Direct results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-records-XXptaI1o/stage/standalone.json)

The ordinary H035 program used the scoped reader, derived a day index, calculated minimum and maximum temperature per room/day, selected one row per group, and reported sorted ranges. The program passed all 22 executions per bundle across both destination states, with identical binary SHA-256 `c618c473216c88393cd96fa10cb2c25a9c2248e69da1d93d15351903d17fec42`. The tested input failures, including the late record error, preserved an existing destination and left an absent one absent. Exact reader removal blocked the chain. Exponent, decimal and boolean spelling were direct-reader checks. H035 arithmetic was exercised on integer readings. Fresh English selection, larger inputs, concurrency and other selectors remain unmeasured. [Ordinary execution and removal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-records-XXptaI1o/stage/integration.json)

The detached `unllm.scoped-file-evidence/1` envelope pins 33 files at manifest SHA-256 `c97ffce350f2eb6f582702d1dd6a9b803463ed0d35ae8a4668bd7d01d195b7cb`. The scoped contract is `d36e0ff10fa20fe4cd45d8109c3eda24a6dc1a71371d91ae290400603950329e`, and the domain is `e586d7c58aa285558638b3c6ec2d57f3f261608ad9845dd4072c1d75979f9a96`. The exact binding `miner_read_json_records / read_json_records / in:application/json → rows` has logical ID `02181f4f8ad82a1baafbd22bdec21d42f7f11d4d91fcdbf504f909b5aff33efa`. The ordinary verifier rejected the detached envelope. A rehashed registry with a different field order also failed the job check. The first clean run recorded three executable digests before releasing scratch. It took 23.08 wall seconds and 19.46 process CPU seconds excluding the shared tool build. Authoring time was unmetered. Zero new capabilities or production activations resulted. [Manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-records-XXptaI1o/stage/manifest.json) · [Exact selector domain](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-records-XXptaI1o/stage/domain.json) · [Registry control](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-records-controls-ZC3ED49E/swapped.log)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-json-records-XXptaI1o/stage/sources.json"
.build/v5-inventory --qualify-json-records "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 --source-registry "$registry" 643f9f6398f1571167b2b343209b97fc052a56575a95e59c44b2fe5111c8e6b4
```

A repeat at the same registry pin took 22.63 wall seconds and 19.22 process CPU seconds and reproduced all 33 files. The shared worker reproduced the directory stage at its existing manifest. It also reproduced the ZIP standalone, integration, program, contract and source bytes on the rebuilt sibling planner. The ZIP environment and its dependent pins record the new planner digest. [Clean JSON repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-records-XXycDNU5/stage/manifest.json) · [Directory repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tree-records-XXV3u4Bc/stage/manifest.json) · [ZIP rerun](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-records-XXR01WIB/stage/manifest.json)

Queue recovery completed 18 jobs in 19 attempts and passed 31 controls. The C++ language audit inspected 849 files with zero violations. Cross-file and capability-gap regressions passed. [Queue recovery](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXPELbsf/recovery.json) · [Gap regressions](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XX2r51Hq/controls.json)

## H1b TSV sink registration

The archived ranking found a missing `strings → out:text/tab-separated-values` conversion in eight distinct requests and ten output roles. This backfill reuses the exact historical `write_tsv_lines` registration and the approved MIT x09 header. The worker verified the historical bundle and joined the raw registration to its existing `write_lines` sibling by destination MIME, component, argument layout and callable. The only row added to the V5 parent's provider table is the historical TSV sink. Removing precisely that row reproduced the parent bundle manifest byte for byte. [Replay ranking and original tests](../replay-gaps/RESULTS.md) · [Binding and source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tsv-writer-XXAf0x0y/stage/source.json)

The direct client passed eleven cases and rejected three compiled mutations. It preserved record order, duplicate lines, UTF-8 punctuation and leading, trailing and consecutive tabs. Zero records produced a zero-byte file and a single empty record produced one LF. The raw byte probes also observed NUL and embedded line breaks pass through unchanged. The detached text domain covers caller-formatted UTF-8 records without CR, LF or NUL. Delimiters and field contents are supplied by upstream operations. The emitted sort-and-write program passed eight cases, including the eight-byte process file-size limit in both destination states. The exact writer removal left a single TSV sink gap. The surviving plain-text route passed all eight byte cases. [Frozen cases](fixtures/write-tsv-lines.json) · [Standalone evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tsv-writer-XXAf0x0y/stage/standalone.json) · [Ordinary fixtures and removal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tsv-writer-XXAf0x0y/stage/integration.json)

On the V5 parent the eight unchanged archived answers again went from 0/40 to 11/40 passing fixtures. The writer filled ten output roles and no full archived request passed across all five fixtures. The separate corrected H029 control held its author-supplied operations fixed and went from 0/5 after removal to 5/5 with the writer. Remaining row obligations, typed gaps and per-fixture results are in the scorecard. The workers used the exact supplied interpretation bytes, the bundle's pinned runtime and the disabled editor. All eighteen raw run receipts were independently rehashed. Reruns preserved their emitted sources and recorded executable digests before releasing scratch programs. [Paired scorecard](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tsv-writer-XXAf0x0y/stage/replay.json) · [Raw receipt index](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tsv-writer-XXAf0x0y/replay/tested-programs.json)

The detached envelope pins 1,169 files at SHA-256 `0047b47009df08f7ee228729eb46b4438ec9d59eadd7c44647ec6761eeabb994`. Its executable candidate bundle hash is `b2f8a40d44b1589779fc82fcfa23995df5cb2b2432167e9383f6f22e9c828d54`. The logical binding ID is `45d3de08e47c8f9bfe1657545543b631ee5b77929006e53380bba7bb0b21aea4`, the raw row SHA-256 is `f7642be622fe5e4af8ac8adbf788472f58017b444a0db3f24fcceff0bae13bf8`, and the scoped domain is `52704c7f484fa332704185b6e0837ce39bafed9c440a3869e9440ef21831a753`. The ordinary V5 verifier rejected the detached envelope. This run measured zero new implementations and zero production activations. The first run took 87.35 wall seconds and 16.00 process CPU seconds, excluding the shared miner build. [Manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tsv-writer-XXAf0x0y/stage/manifest.json) · [Domain](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tsv-writer-XXAf0x0y/stage/domain.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-tsv-writer-XXAf0x0y/stage/sources.json"
.build/v5-inventory --qualify-tsv-writer "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 --source-registry "$registry" abea8459e4cff12eb49241bbe547e0dd9e5caa0f26ddea20cd519d3acf15fa37
```

The ordinary plain-text writer rerun reproduced its previous source, standalone and integration receipts, contract and SQLite projection. Its environment records the current sibling planner hash. A rehashed TSV registry with a changed historical bundle pin was rejected before staging. The C++ language audit inspected 850 files with zero violations. Cross-file and capability-gap regressions passed. Queue recovery completed 18 jobs in 19 attempts and passed 31 controls. [Plain writer regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-writer-XXdWY2it/stage/manifest.json) · [Registry rejection](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tsv-writer-controls-5hGKTeTn/changed.log) · [Queue recovery](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXaxeYZ3/recovery.json) · [Gap regressions](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXAa7BMZ/controls.json)

A clean repeat at the same registry pin reproduced all 1,169 staged files and the executable bundle manifest. It took 149.07 wall seconds and 27.03 process CPU seconds. Both runs retained their own timed receipts outside the portable stage. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tsv-writer-XXhrx7gq/stage/manifest.json)

## H1b typed row filter

The supplied-use audit joins 39 of its 40 binding rows to the active legacy migration ledger by component, binding, two ports and the exact raw-row hash. Five have isolated staged qualification in that snapshot and 34 are pending. The remaining row is the detached TSV registration. `filter_records` ranks first pending at 72 requests, followed by `report_fields` at 58 and `group_rows` at 51. The scoped qualification binds the ledger header digest and the same row digest `a9fb8a59897653b34dd0bc310a144c3784150d77ae7ec848e49df17f0767c1a4`. [Frozen priority](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-supplied-priority-XXv6uciB/priority.json) · [Migration snapshot](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXZ54mW8/snapshot/summary.json)

The worker reused the cached official Arch DuckDB 1.5.6-1 binary and debug packages. It verified both signatures and their PKGBUILD attestations. The binary package's DuckDB library matched the retained runtime. The debug package supplied the original `physical_filter.cpp` source, and the retained kernel exported the symbol named in the legacy receipt. The authored adapter, its table helper and the provider ABI matched their original Git bytes. The package preserves the DuckDB and provider-ABI MIT notices and the local review scope. [Source and runtime evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-records-XXiiW9hq/stage/source.json)

The separate C++ oracle checked 24 combinations of four types and six comparators. Every successful case visited the same producer twice in each of two processes, preserving encounter order, duplicate rows, complete fields and nonmonotonic source positions. Eight additional cases established the observed construction or visitation failure phase and zero output callbacks. The oracle distinguished lexical interpretation of integers in 12 comparisons, swapped operands in 16 and sorting by source position in 17. The fixtures cover signed-64-bit endpoints, signed zero, leading plus, case, a quoted field and UTF-8 text. [Frozen fixtures](fixtures/filter-records.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-records-XXiiW9hq/stage/standalone.json)

Two supplied TSV programs compared integer fields or selected an exact text literal. Each catalog arm passed all 12 combined executions with identical generated binaries. The tested bad integer and missing-column cases preserved a pre-existing destination or left an absent one absent. Removing the exact row blocked both ordinary plans. The detached `unllm.scoped-row-evidence/1` manifest covers 23 files. Its domain pins the exact ABI, kernel, environment, contract, ranked priority and tested parameter fixtures. The ordinary verifier rejected the detached schema. Invalid audit and ledger pins and a rehashed registry lacking the approved job were rejected. This qualifies finite fixture behavior for review. There were zero new implementations and zero activations. [Ordinary programs and exact removal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-records-XXiiW9hq/stage/integration.json) · [Detached domain](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-records-XXiiW9hq/stage/domain.json) · [Rejection logs](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-records-controls-UQEMmvXX)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-filter-records-XXiiW9hq/stage/sources.json"
.build/v5-inventory --qualify-filter-records "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 --source-registry "$registry" c5698e1ece5e3bf4337587a570cf14d95ec514af595997455463509ff300a013
```

The primary and frozen-registry repeat took 25.55 and 27.72 wall seconds and reproduced all 23 file hashes and manifest SHA-256 `edb096a68e141cffc13ff3b8bfcce1ea9c2e326c5e8f6e9d53595b12e7d9a78d`. The contract digest is `9a8958617f148fba25966dd5a61f61641898b98992c19d82f397a203dcbbc196` and the domain digest is `f34b0aac2b947c679519f2cf129da458236edc38129857674bd4c4d35b7c13da`. The separate priority command produced a byte-identical `priority.json` at SHA-256 `626c3aa1c45c17e8d43ac28a47e202ad98071b297cd96b66ac048c1a595067b8`. The first qualification attempt rejected a mistyped source-member digest. The successful runs use the digest independently read from the signed debug archive. Both retired their five scratch executables after pinning them. Cross-file, language and capability-gap regressions passed. [Primary manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-records-XXiiW9hq/stage/manifest.json) · [Frozen-registry repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-records-XX8NjTMs/stage/manifest.json) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXGJOAnF/controls.json)

The queue regression caught the registry edit while its first run was preparing publication. On the finalized registry the retry completed 18 jobs in 19 attempts and passed all 31 controls. [Queue recovery](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XX1LGwFW/recovery.json)

## H1b ordered row reports

The worker reused the frozen 100-request audit and migration ledger. It checked all 23 files in the `filter_records` scope and joined its domain back to the next pending row in the ranking before advancing to `report_fields`. The selected binding appears in 58 supplied requests. Its raw row SHA-256 is `a2786f9da8866c50ca9932a3402ff0cfad6f7e4ad92c27d3f16acf06a7b901dd`. The frozen ledger retains its original dispositions. [Selection receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-report-fields-XXV6xuCq/stage/selection.json)

The report and filter jobs now share the same relational qualification worker. The report job rebuilt zero implementation libraries and checked the cached DuckDB 1.5.6-1 binary and debug package signatures, exact `concat_ws.cpp` member, retained local `ConcatWSFunction` symbol, adapter, table helper and provider ABI. Both MIT notices remain in the package. The existing filter run with its frozen registry reproduced the original 23 files and manifest. [Report source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-report-fields-XXV6xuCq/stage/source.json) · [Filter regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-records-XXnGshZn/stage/manifest.json)

Eight direct cases matched the independent C++ oracle on two calls in each of two fresh processes. Seven negative cases checked selector failure before input access and late row or producer failure. The fixture catches removal of empty fields in three cases, removal of repeated selector entries in two, sorting by position in six and replacing supplied positions with encounter numbers in three. In the raw direct case, embedded tab, CRLF and NUL bytes passed through verbatim. Those bytes can cross field or record boundaries in a TSV consumer. The emitted TSV cases use compatible fields. [Frozen fixtures](fixtures/report-fields.json) · [Direct observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-report-fields-XXV6xuCq/stage/standalone.json)

The ordinary emitter built a reordered field-and-position report and a position-only report. The legacy, regular staged and detached TSV-registration arms each passed ten file checks across both destination states. Program hashes match across all three arms. The late short row left the destination intact or absent. Removing only `report_fields` blocked both plans on each output-format arm. The exact TSV writer delta, selected row, runtime and fixture scope are pinned in the detached stage. [Ordinary evidence and removal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-report-fields-XXV6xuCq/stage/integration.json) · [Domain](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-report-fields-XXV6xuCq/stage/domain.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-report-fields-XXV6xuCq/stage/sources.json"
.build/v5-inventory --qualify-report-fields "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 --source-registry "$registry" cd16d41cfac38958b67bce5fb9dc166bc42c12c6cd1ae6db8400077f85698b87
```

The primary run and finalized frozen-registry repeat took 45.88 and 30.63 wall seconds. Both reproduced all 24 file hashes and manifest SHA-256 `ca2f58dc944825e5e0bd6c55b646a76305aab8a1cbe038455c096c0dddd41ea6`. The contract digest is `db15baea46b456172c9c7a119f79f3be598d08dd85d306ab4d63684c3b225f17` and the domain digest is `ddb2db2318a47d86665c11890b62deb60a245cffe3eea9345153e564f9760aa5`. Both runs retired their seven scratch executables. The rehashed registry without the job, the mutated predecessor manifest in a private mount and the ordinary verifier's detached-package control all produced the expected rejections. Cross-file, C++ language and capability-gap regressions passed. [Primary manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-report-fields-XXV6xuCq/stage/manifest.json) · [Frozen-registry repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-report-fields-XXldjDJy/stage/manifest.json) · [Rejection logs](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-report-fields-controls-WhFLLCvo) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXpN4Ri1/controls.json)

The queue stopped its first regression on the sibling roadmap digest change. The November 26 amendment in main commit `f96d864` directs miner acquisition and qualification to continue alongside main's maintenance route. The retry mounted that revised roadmap and the planner inputs read-only at their usual paths in a private namespace. It completed 18 jobs in 19 attempts and passed all 31 controls. [Pinned recovery inputs](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-report-recovery-inputs-I9ozbyiQ/SHA256SUMS) · [Queue recovery](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXpg6a6u/recovery.json)

## H1b exact row grouping

The frozen audit and migration ledger identify the retained `group_rows` binding at 51 supplied requests and raw row SHA-256 `6aedec96fa37b25641571889c8c3f944b7656106996f2d43aabf00a3d3c5581e`. The shared worker rechecked the scoped filter and report manifests and joined both to their exact ranked rows before selecting the grouping binding. [Selection receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-group-rows-XXljHvAQ/stage/selection.json)

The worker verified the cached Arch DuckDB 1.5.6-1 binary and debug package signatures and PKGBUILD attestations. It matched the grouping hash-table and list-aggregate sources against both the signed archive and the retained extraction, checked the linked kernel and registration symbols, and matched the C SDK and provider ABI. The package includes the original adapter, source units and notices. The instrumented execution evidence is from the existing row-operations experiment. The new observations use the retained production kernel. [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-group-rows-XXljHvAQ/stage/source.json) · [Historical extraction and instrumentation](../row-ops/mined/RESULTS.md)

The independent C++ oracle passed nine grouping cases, twice per producer in two fresh processes, and seven argument or producer failure cases. It checked encounter, ascending and descending order, exact composite and repeated selectors, empty input and selected fields containing NUL. The fixtures distinguish concatenated composite keys in one case, NUL truncation in eight, ignored group order in six, position-sorted members in eight and dropped duplicate rows in eight. The original fields and signed positions were preserved. [Fixtures](fixtures/group-rows.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-group-rows-XXljHvAQ/stage/standalone.json)

The first emitted program groups interleaved rows in encounter order, flattens the groups and reports the original positions and fields. The second reports counts by composite key in descending byte order. Both passed ten combined file checks in each catalog arm, including both destination states, empty inputs and a late missing grouping key. Baseline and staged programs matched byte for byte. Removing the group binding blocked both plans while retaining the same-header `flatten_row_groups` sibling. [Ordinary evidence and exact removal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-group-rows-XXljHvAQ/stage/integration.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-group-rows-XXljHvAQ/stage/sources.json"
.build/v5-inventory --qualify-group-rows "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 --source-registry "$registry" 96c03168538051fa7f3fea284ca188b772aaf166149ad7fe5741572ef76025b6
```

The primary and frozen-registry repeat took 31.10 and 27.82 wall seconds. Both reproduced all 25 file hashes and detached manifest SHA-256 `1a0c5d06417235060e0d2479f74e2548f4af4ea4fa35183c25755dbb3b1c6dfa`. The contract digest is `d81b5aed14e8eafb0746bd3f11d9751aaf5af955770369a18eed29e3119deeb8` and the domain digest is `e309a78d8413351e44408174a08cf649d9e359cb0247a6c0dea9363eebf68fa9`. Both runs retired their five scratch executables. The missing-job registry, altered predecessor and ordinary verifier controls produced their expected rejections. The shared worker also reproduced both previous filter and report manifests from their frozen registries. Cross-file, language and capability-gap regressions passed. [Primary manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-group-rows-XXljHvAQ/stage/manifest.json) · [Repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-group-rows-XXRh8z6e/stage/manifest.json) · [Rejection logs](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-group-rows-controls-JyeUNzFE) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXnymNnY/controls.json)

At this checkpoint the next ranked legacy row was `write_lines` at 42 requests. Its existing detached stage matches the same parent and ranked raw row and header digests, and all 15 manifest files verified again. The following pending row was t80 `column` at 36 requests, with raw row SHA-256 `7aa9f07fe89c311972289a8d1bc4bfb53f4e2e14b030a0e10e089efa4af9439a`. [Existing writer manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-writer-XXdWY2it/stage/manifest.json) · [Ranked bindings](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-group-rows-XXljHvAQ/stage/priority.json)

The queue recovery regression reused the pinned roadmap and planner inputs. It completed 18 jobs in 19 attempts and passed all 31 controls. [Queue recovery](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXTrgD06/recovery.json) · [Pinned inputs](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-report-recovery-inputs-I9ozbyiQ/SHA256SUMS)

## H1b ordered column projection

The native rank check consumed the reviewed filter, report and grouping stages, then verified the existing 15-file `write_lines` stage against the same pinned parent. It joined the ranked raw row, exact ports, logical identity, header and contract digest, the test receipts and SQLite lookup. Omitting the writer evidence kept `write_lines` first pending. Six mutations were rejected, including rehashed payload and SQL changes that replaced an absent effect with an empty string. Requalifying the writer with the current planner preserved the contract, standalone results, integration evidence and both programs. Its fresh manifest records a different `brick-provider-plan` binary digest. [Rank selection](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-column-XXLM5mc1/stage/selection.json) · [Predecessor controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-column-controls-k9AQg57X/controls.json) · [Writer rerun](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-writer-XXrGOrnt/stage/manifest.json)

The next binding was t80 `column` with 36 supplied uses. The worker matched all three retained C++ headers to both catalog bundles and the reviewed Git archive at `a13caea53e2db128e4a2b62ffd1d38c3ae3a709a`, retained the MIT notice, and checked the historical `ordered_column` declaration. Manual work comprised the scope annotation, fixture expectations and independent client. The six direct cases and five failures reproduced in two processes with two calls per case. The observations cover visit order, duplicate and empty fields, ownership of returned strings, exact bytes including NUL, ragged rows, and propagated producer failure. Four substituted outputs differed from the fixture expectations. [Source and closure](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-column-XXLM5mc1/stage/source.json) · [Standalone evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-column-XXLM5mc1/stage/standalone.json)

The ordinary emitter projected the second column to plain lines and the third column to JSON. The baseline and staged programs were byte-identical and passed 16 executions per arm across the two destination states. Short rows and missing input preserved an existing destination and left an absent one absent. Both plans became unavailable after exact `column` removal, with `tab_records` still present. The detached SQLite view records both identities and qualifies only the projection. This is retrospective qualification of an existing implementation, with zero newly passing archived requests and zero activations. [Ordinary evidence and removal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-column-XXLM5mc1/stage/integration.json) · [Binding view](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-column-XXLM5mc1/stage/payload.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-column-XXLM5mc1/stage/sources.json"
.build/v5-inventory --qualify-column "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry "$registry" 993fc2ed9cde19701d3211bf08b74f8c9ba9e1066257eb96eb1a9a7f009734b0
```

The primary and clean repeats produced the same 20 file pins and detached manifest SHA-256 `bb65d71b1de87118f28664ebd93a6b87256c09ee75a2a5493153ece9637e4dab`. Logical binding ID `e7e544ff04a83e403b9346a0cb7918beb1e9786854f86046a0339974b97ef7e2` joins to contract `58634bcbb58c87040ed0f9fc5c2280de42f8d3d0d7bb6b6021f233e7946ac346`. The grouping regression reproduced the historical manifest. Cross-file, source-language and capability-gap regressions passed. The current-registry queue recovery completed 18 jobs in 19 attempts and passed 31 controls. [Primary stage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-column-XXLM5mc1/stage/manifest.json) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-column-XXF8r07b/stage/manifest.json) · [Grouping repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-group-rows-XXmVpFh7/stage/manifest.json) · [Gap controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXArYGDF/controls.json) · [Queue recovery](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXT6Jsvt/recovery.json)

## H5 optional dispatch-repair transfer

The V5 amendment at `0a4b681` keeps live maintenance attempts optional and makes the H6 catalog comparison a separate matched test after a promoted expansion. The independent screen of 11 installed and documented native command entry points at that revision found no live documented command with an implemented same-unit handler missing from dispatch. No real issue was assigned or scored within this family. The intentionally omitted public branch remains a development control. The miner continues ranked qualification while the transfer comparison awaits a real eligible issue. [V5 H5 and H6](/home/whisper/repo-work/unllm-upgrade/docs/UNLLM_MASTER_PLAN_V5.md:1523) · [Pinned source screen](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h5-dispatch-screen-14Vxlpmt/review.json)

## H1b positioned group selection

The worker rechecked five ranked predecessor scopes through `column` before selecting `select_group_row` at 32 supplied uses. It joined the exact raw binding, header and ABI to the frozen migration ledger. The retained adapter and grouping header were identical in the original Git revision and both catalog arms. The signed DuckDB binary and debug archives matched the retained grouping and first/last source units, linked factories and historical execution evidence. The new runs used the retained production library. The manual inputs were the scope annotation, frozen row coordinates and acceptance cases. [Rank selection](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-select-group-row-XXLn5X7i/stage/selection.json) · [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-select-group-row-XXLn5X7i/stage/source.json)

The standalone C++ client passed 11 selection and nine failure cases in two fresh processes, with two selection calls per case. It consumed each returned producer after the local input groups were destroyed. The checks covered first and last choice, empty groups, stable numeric and byte ties, NUL-bearing keys, equal and extreme signed positions, malformed parameters, short rows and integer overflow. Four alternative parameter choices differed from the frozen expectations. [Fixtures](fixtures/select-group-row.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-select-group-row-XXLn5X7i/stage/standalone.json)

The ordinary rank-first and encounter-last TSV constructions each reported original positions. Baseline and staged programs were byte-identical and passed all 12 file executions per arm. Invalid ranking operands retained an existing destination and left an absent one absent. Exact removal blocked both plans and retained the grouping binding. This is detached evidence for an existing provider with zero newly passing archived requests and zero activations. [Ordinary programs and removal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-select-group-row-XXLn5X7i/stage/integration.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-select-group-row-XXLn5X7i/stage/sources.json"
.build/v5-inventory --qualify-select-group-row "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry "$registry" bf19230f9abfba8cacf7c9633be946c3f7c2b749b67fdd6579b0946600a772bc
```

Both runs reproduced the 26-file manifest at SHA-256 `38c36465bfb5e40d9e7bf9df6c37f268df3582c6dd025f825ddc200c057a6692`, including contract `d4987e4cfcd81369adef32e5ebc48ac2978ca1e9f4562aadd451916e47980728` and domain `4e2e984531f4b6a54a9dbe612d2dd813b9fdd75406b764dcf12f6a1731049750`. The primary and frozen-registry repeat took 71.12 and 85.39 wall seconds while other regressions were running. Both recorded five executable digests and released the scratch programs. The normal package verifier rejected the detached scope. A wrong registry pin and a rehashed registry omitting the column predecessor also failed. Grouping, report and filter replays reproduced their earlier manifests. Cross-file, language and capability-gap regressions passed. [Manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-select-group-row-XXLn5X7i/stage/manifest.json) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-select-group-row-XXv4C5Ox/stage/manifest.json) · [Controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-select-group-row-controls-W0cLZVEN) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXLtIsUm/controls.json)

The next two ranked bindings had 20 supplied uses each. All 33 file pins in the existing `read_json_records` scope verified, and its parent, raw binding and header digests match the ranked row. Its accepted domain still names the exact H035 selector. [JSON reader scope](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-records-XXptaI1o/stage/domain.json) · [Ranked bindings](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-select-group-row-XXLn5X7i/stage/priority.json)

## H1b ranked JSON and TSV readers

The worker validated the existing 33-file `read_json_records` evidence as a ranked predecessor, joining its binding, ports, ABI, contract and test receipts to the named catalog. The runtime pins matched libraries in the parent bundle. The selection receipt preserved the exact H035 `fields` argument for sensor, room, minute and temp. Omitting the scope kept the JSON reader first pending. Reordered fields, a rehashed empty selector predicate and a rehashed runtime checksum were rejected. [Rank selection](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tab-records-XX5wxvS7/stage/selection.json) · [JSON scope controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tab-records-controls-49OcwKJK/controls.json)

The TSV qualification reused the reviewed t80 Git archive and MIT notice. Its three original headers matched the parent and the active bundle. The standalone client passed eight successful cases, two read errors and a throwing-visitor retry in two processes. It checked one-based positions, blank and ragged rows, trailing empty cells, one terminal CR, literal quotes, raw NUL and invalid UTF-8 bytes. Both read errors occurred during visitation with no callbacks. Repeated visits restarted at row one, including after the consumer exception. The fixture and annotation were authored for this qualification. [Source closure](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tab-records-XX5wxvS7/stage/source.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tab-records-XX5wxvS7/stage/standalone.json)

Positioned plain reports and first-column JSON programs passed 16 file executions per arm. Their baseline and staged binaries and observations matched byte-for-byte. The positioned report used the pinned retained DuckDB runtime. Missing and directory inputs preserved an existing destination or left an absent one absent. Exact reader removal yielded a single `in:text/tab-separated-values → rows` hole in each partial plan and preserved both downstream chains. The detached SQLite projection distinguishes the reader from the retained `column` binding. The stage adds no newly passing archived requests and zero production activations. [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tab-records-XX5wxvS7/stage/integration.json) · [SQLite binding payload](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tab-records-XX5wxvS7/stage/payload.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-tab-records-XX5wxvS7/stage/sources.json"
.build/v5-inventory --qualify-tab-records "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry "$registry" d37400cb7fd402763ed9b16ec6cb78bcab232a389f45b1bd497e5451c53dd4df
```

Both TSV runs reproduced the 20-member manifest at `472f2da59bc34051e00282db81bb0a8a73ae8e3012e610cc294176ee6ac1d0d4`, including contract `375c285df0908877a90945980e45277dc6aa17a1b5dd54ce192ff325c562abf0`. The shared worker also reproduced the earlier `column` manifest. The ordinary verifier rejected the detached schema. Cross-file, language and capability-gap regressions passed. The two superseded attempts retained their specification and executable digests before releasing scratch programs. [Manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tab-records-XX5wxvS7/stage/manifest.json) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tab-records-XXUOGTLm/stage/manifest.json) · [Column regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-column-XX0crMmi/stage/manifest.json) · [Qualification controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tab-records-controls-49OcwKJK) · [Gap controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXEij6gU/controls.json)

## H1b checked group aggregation

The worker verified eight earlier ranked scopes through `tab_records` and selected the exact `aggregate_groups` row at 19 supplied requests. It matched the cached signed DuckDB 1.5.6-1 binary and debug archives to the retained count, sum and grouping source units, original adapters, C ABI and linked symbols. Historical instrumentation covers the factory and partition symbols. The new tests used the retained production kernel and preserved original implementation bytes. Fixtures and contract annotations were authored for this qualification. [Selection and predecessor evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-aggregate-groups-XXquUnhX/stage/selection.json) · [Source and rights receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-aggregate-groups-XXquUnhX/stage/source.json)

The standalone client passed 12 positive cases and eight named failures in each of two processes. It checked exact keys, fresh one-based positions, groups with duplicate key tuples or no members, byte-distinct values including NUL, and stable numeric ordering. Count ignored the selected field in the recorded cases. Both tested signed extrema survived cancellation after intermediate totals left the signed result range. Final positive and negative overflow, malformed numbers, short rows and unsupported measure `min` raised the expected exceptions. The client consumed repeated results after the input groups had been destroyed, and four alternative parameter choices produced distinguishable results. [Frozen cases](fixtures/aggregate-groups.json) · [Standalone evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-aggregate-groups-XXquUnhX/stage/standalone.json)

The ordinary emitter built compound-key count, byte-distinct count and signed-sum TSV programs. Both catalog arms produced identical binaries and passed 18 file executions apiece across absent and pre-existing destinations. Invalid operands and final overflow preserved the previous destination state. Exact binding removal blocked all three plans while retaining `group_rows`. This detached backfill established zero additional fully passing archived requests and zero production activations. [Ordinary executions and exact removal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-aggregate-groups-XXquUnhX/stage/integration.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-aggregate-groups-XXquUnhX/stage/sources.json"
.build/v5-inventory --qualify-aggregate-groups "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry "$registry" 1885d85eced76bacdf97193a91d1dc087e94f2278b3127e164fcee1f0e5b842c
```

Both runs reproduced the 27-member detached manifest `2fcd1aafbf24fb37573839ea977e4810c53e04d8dd1018eb2ae7df75104c414b`, including contract `f6beebee03c322a72afbd56640b9ae010353e821c76c7ee1b972da8a4c27ddc0` and domain `ba0ba4f14fd1ed46bc17312823ca402f1b95ab922fc79c44e4c1db3133ac5fb7`. The primary and frozen-registry repeat took 55.29 and 108.05 wall seconds. They each recorded seven executable digests and released their scratch programs. A wrong registry pin and rehashed job omitting the TSV reader were rejected, and the normal verifier rejected the detached schema. Row selection and grouping reproduced their earlier manifests. Cross-file, C++ language and capability-gap tests passed. [Manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-aggregate-groups-XXquUnhX/stage/manifest.json) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-aggregate-groups-XXntHpNR/stage/manifest.json) · [Rejection controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-aggregate-groups-controls-Oboio7rQ) · [Gap checks](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXkRsACY/controls.json)

## H1b group-measure annotation

The frozen usage ranking and nine pinned predecessor scopes selected `annotate_group_measure` at 13 supplied requests. The worker verified the retained C++ adapter and table helper against Git, checked the extracted `WindowAggregateExecutor::EvaluateInternal` symbol against historical provenance and the signed Arch debug source, and matched the linked DuckDB library to the signed Arch binary. The measurement implementations run through the retained linked runtime. The binding was already present in the active catalog. Its new evidence is detached and bounded to the recorded scope. The run added zero production activations and established zero additional passing archived requests. No sources were downloaded. [Rank selection](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-annotate-group-measure-XXxz7DOd/stage/selection.json) · [Source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-annotate-group-measure-XXxz7DOd/stage/source.json)

The standalone C++ client tested nine result cases and nine failure cases in two processes, with two visits or checks for each case. The checks verified original fields, positions and encounter order with interleaved keys, duplicate positions, case-sensitive and NUL-sensitive equality, and signed inputs. Four substituted parameter choices produced different rows. The ordinary planner and emitter composed the retained TSV reader, annotation binding, field renderer and plain line writer to produce TSV bytes. All 30 executions per arm passed across four measurement modes, including failure cases with absent and pre-existing destinations. Both arms produced byte-identical programs. Removing only the annotation binding blocked all four plans. [Frozen cases](fixtures/annotate-group-measure.json) · [Direct results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-annotate-group-measure-XXxz7DOd/stage/standalone.json) · [Ordinary programs and removal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-annotate-group-measure-XXxz7DOd/stage/integration.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-annotate-group-measure-XXxz7DOd/stage/sources.json"
.build/v5-inventory --qualify-annotate-group-measure "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry "$registry" e23aa999235a17553b499edd6672d419f08cdb54d27b5f3d6f8b6374108c2144
```

The primary and frozen-registry repeat took 51.41 and 97.58 wall seconds and reproduced all 24 files and the same manifest SHA-256 `bb3fc936d1675ef0b0c93fee5be72892f33b6b5a6ebf222b490d419af7019088`. Both retained nine executable digests and released the scratch programs. The contract pin is `dee13cf3ec85f966870a81d8227df8bdfebc95a64a49d08ea21cb071ee8a02c9` and the domain pin is `e8a2a0170ed857538b57a49b49c3d6110fd6b5e779e2fee625ed62897e8594aa`. A wrong registry pin and a rehashed job omitting the aggregation predecessor were rejected. The ordinary catalog verifier rejected the detached schema. Both previous aggregation and field-rendering manifests reproduced. Cross-file, source-language and capability-gap checks passed. [Manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-annotate-group-measure-XXxz7DOd/stage/manifest.json) · [Repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-annotate-group-measure-XXIv4W3g/stage/manifest.json) · [Rejection controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-annotate-group-measure-controls-L1gPBJEB) · [Gap checks](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXJnYlH4/controls.json)

The next ranked binding, `write_texts`, also reached 13 supplied requests. Its 15-file detached stage was rerun on this parent with the same contract, standalone and integration evidence. The planner binary digest changed, so the environment and linked evidence carry new hashes. The raw binding and archived header matched the ranked pins. The stage retains the per-record valid UTF-8 and signed-int byte-length predicates and was used for the subsequent ranked predecessor check. The new writer manifest SHA-256 is `07907e7d8896ccbedbdeb9c5c1d5a79bc4831c4b259119a4c3007fc52d9d7439`. [Same-parent writer manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-writer-XXAKQoSf/stage/manifest.json)

## H1b JSON writer and checked integer derivation

The ranked check joined `write_texts` to its exact string input binding, archived header, contract, passing receipts and measured runtime on the same catalog parent. Its scope applies to each record of the input vector and requires valid UTF-8 and a byte count of at most 2,147,483,647 on the tested ABI. That integer bound comes from representability. When the evidence was omitted, `write_texts` remained first in the pending queue. Six controls rejected a missing UTF-8 predicate, a widened bound, an argument-wide quantifier, the destination port in place of the record port, an inverted UTF-8 predicate and substitution of the integer writer. Four controls used rehashed manifest copies so they reached the semantic checks. [Ranked receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-derive-integer-XX5WFPEH/stage/selection.json) · [Writer domain](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-writer-XXAKQoSf/stage/domain.json) · [Scope controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-derive-integer-controls-Iaf7EFCL/controls.json)

After eleven reviewed predecessors, the frozen replay selected `derive_integer` at 12 supplied requests. The worker matched the C++ adapter and table helper to the retained Git revision, verified the projection symbol and its source against signed Arch DuckDB inputs, and recorded the linked runtime. There were zero downloads. A standalone client tested eight successful cases, sixteen failures and four distinguishable substitutions in two fresh processes. The fixtures checked field and constant operands, retained row positions, original spelling, truncation toward zero, zero divisors and signed overflow in each operation. [Source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-derive-integer-XX5WFPEH/stage/source.json) · [Frozen cases](fixtures/derive-integer.json) · [Standalone results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-derive-integer-XX5WFPEH/stage/standalone.json)

The ordinary TSV reader, arithmetic binding, field renderer and line writer produced four programs that passed all 34 executions per catalog arm. Baseline and staged programs were byte-identical. Tested failures preserved an existing destination or left an absent one absent. Removing only the arithmetic binding blocked all four plans. This retrospective qualification remains detached and establishes zero additional passing archived requests and zero production activations. [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-derive-integer-XX5WFPEH/stage/integration.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-derive-integer-XX5WFPEH/stage/sources.json"
.build/v5-inventory --qualify-derive-integer "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry "$registry" 029a14947d8b494a586fb3667cd51bdfd2c0189db2a82316f55d04ee62ec9329
```

The primary and clean replay took 55.67 and 72.09 wall seconds. Both reproduced all 24 sealed files and manifest SHA-256 `65169deda7955223d9e5149bc0c34cddbc50b622f8d02d4539d3f77467ba79b7`, including contract `feeefc886f27f6fcf454f488663ae27a26677364fba469eed3995673a812ac11` and domain `4759cde0fac48d8e99a7c4036d75b8a9b0cebf367e0a5570763092da0bbcfff8`. Both retained nine program digests and released the scratch executables. The previous annotation manifest reproduced, the normal verifier rejected the detached schema, and language, cross-file and capability-gap regressions passed. [Primary manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-derive-integer-XX5WFPEH/stage/manifest.json) · [Clean replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-derive-integer-XXeC2Ort/stage/manifest.json) · [Annotation regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-annotate-group-measure-XXBbPu4A/stage/manifest.json) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XX2B3LvY/controls.json)

## H1b stable row ordering

The frozen usage ranking selected `order_records` at 12 supplied requests after twelve approved predecessor scopes. The worker checked the retained C++ adapter and table helper against Git, the `PhysicalOrder::Sink` symbol against extracted-kernel provenance and signed Arch DuckDB debug source, and the linked shared library against the signed Arch binary. All source inputs were already local. [Ranked selection](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-order-records-XXLV4JLB/stage/selection.json) · [Source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-order-records-XXLV4JLB/stage/source.json)

The standalone C++ client checked nine exact row permutations, ten failure cases and five alternative sort specifications in two fresh processes. Both visits preserved every field and the original position of each row. The cases distinguished numeric and text order, primary and secondary directions, signed original positions, embedded NUL and UTF-8 bytes, and stable ties across both repeated positions and differently spelled equal numbers. Invalid selectors failed before consuming rows. On tested missing or malformed fields, no row reached the visitor. [Frozen cases](fixtures/order-records.json) · [Standalone results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-order-records-XXLV4JLB/stage/standalone.json)

The ordinary TSV reader, sort, field renderer and line writer produced three byte-identical programs across the two catalog arms. Each arm passed all 22 executions for mixed numeric and text sort keys, descending source position and encounter order. Tested sort errors preserved an existing destination or left an absent one absent. Exact removal blocked all three plans. This scoped evidence for a retained provider records zero new production activations and establishes zero additional passing archived requests. [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-order-records-XXLV4JLB/stage/integration.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-order-records-XXLV4JLB/stage/sources.json"
.build/v5-inventory --qualify-order-records "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry "$registry" 01cd0819a8d1ca4c1de9395421ccb1436a3979f8f47b230d75499f4a4d48379d
```

The primary and clean replay took 30.59 and 38.80 wall seconds. Both reproduced all 24 file pins and manifest SHA-256 `5847db06b312936ef9fa00b646845bc26c27c387cd5c82e2e61a3f45405e9151`, including contract `5dec46bc56712950749b8cec8b1b29c7604ff994a15e4150bf1452927210d10a` and domain `9645618fa6dcab0c5c6222371defa167a86e2b01689f2afffc97b0d71bb3e9a3`. Both runs kept seven program digests and released their scratch executables. The worker rejected an incorrect registry pin and a rehashed job that omitted the reviewed integer-derivation scope. The ordinary verifier rejected this detached schema. Integer derivation, field rendering and group aggregation reproduced their previous manifests. C++ language, cross-file and capability-gap checks passed. [Primary manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-order-records-XXLV4JLB/stage/manifest.json) · [Clean replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-order-records-XXAOr8BJ/stage/manifest.json) · [Rejection controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-order-records-controls-l1qaA9IK) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXWOyw2j/controls.json)

## H1b partition row numbering

The frozen usage ranking selected `rank_records` at 10 supplied requests after thirteen pinned predecessor scopes. The worker matched the C++ history adapter and table helper against Git, checked the retained `WindowRowNumberExecutor::EvaluateInternal` symbol and source against the historical extraction and signed Arch DuckDB debug inputs, and matched the linked library to the signed Arch binary. All source inputs were local. [Ranked selection](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-rank-records-XXIbrCYj/stage/selection.json) · [Source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-rank-records-XXIbrCYj/stage/source.json)

The standalone client verified nine successful cases, twelve failures and five alternate parameter choices in two fresh processes. Each partition started at one, numeric and text keys respected their requested directions, and exact ties received consecutive numbers in encounter order. The output retained every original field, position and visit order. The suite covered compound keys, embedded NUL in partition keys, signed positions, and the difference between global and per-group numbering. Invalid selectors failed before consuming rows. Tested missing, malformed and overflowing input fields failed before any row reached the visitor. [Frozen cases](fixtures/rank-records.json) · [Standalone results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-rank-records-XXIbrCYj/stage/standalone.json)

Three programs composed the TSV reader, row numbering, field rendering and line writing. Each catalog arm passed 24 executions across the mixed compound-key, global numeric and compound-key encounter cases. Both arms produced identical binaries. Tested failures preserved an existing destination or left it absent. Removing only the exact ranking binding blocked all three plans. Qualification remains detached and establishes zero additional passing archived requests and zero production activations. [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-rank-records-XXIbrCYj/stage/integration.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-rank-records-XXIbrCYj/stage/sources.json"
.build/v5-inventory --qualify-rank-records "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry "$registry" e9fe43f2f20032003423bf895648b785cebcc9472b34b8ff9b791c4e6b923b28
```

The primary and clean replay took 34.37 and 90.56 wall seconds. Both reproduced all 24 files and manifest SHA-256 `1b76b0589900ef37c6813f450ea21ca895f47c23e197048671243df760f6569d`, including contract `0df0c0af4372b04b462036e1e1c91c44ca3a7e8710e94b9ceae6714de925614b` and domain `ce723b4265c95a0d620c69f48d06b6ab83f3fc073034800afbad191d88a9b165`. Both kept seven program digests and released scratch executables. The worker rejected a wrong registry pin and a rehashed job that omitted the reviewed ordering scope. The ordinary verifier rejected the detached schema. The previous ordering and group-measure manifests reproduced. C++ language, cross-file and capability-gap checks passed. [Primary manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-rank-records-XXIbrCYj/stage/manifest.json) · [Clean replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-rank-records-XXRD8RcG/stage/manifest.json) · [Rejection controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-rank-records-controls-p6F4SJ2c) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXrw9cV4/controls.json)

## H1b CSV header modes

The frozen usage ranking selected `read_csv_records` at 10 supplied requests after fourteen pinned predecessor scopes. The shared reader worker checked the retained adapter against Git, matched the extracted `StringValueScanner::Flush` source against the signed Arch DuckDB debug package, verified the exported symbol, and checked the linked DuckDB runtime against the signed binary package. All source inputs were already local. [Ranked selection](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-csv-records-XXWJj36i/stage/selection.json) · [Source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-csv-records-XXWJj36i/stage/source.json)

The independent client passed eleven cases in each header mode, with two fresh processes per case and two calls to each successful producer. The suite covered quoted commas, doubled quotes, quoted CRLF in a field and in the first parsed record, UTF-8 text, embedded NUL, missing and empty files, duplicate records, and textual numeric spellings. In the tested dialect, a standalone blank line was skipped and empty fields yielded empty strings. The tested ragged, unterminated and invalid UTF-8 inputs failed before any row reached the visitor. The unsupported selector `auto` failed during producer creation. [Frozen cases](fixtures/csv-records.json) · [Standalone results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-csv-records-XXWJj36i/stage/standalone.json)

The ordinary emitter produced two programs over the frozen byte fixtures, one per header mode. Both catalog arms passed 44 executions each and produced identical binaries for each mode. Tested failures preserved the destination state and all fixtures preserved input bytes. Removing the exact CSV binding blocked both plans. The detached domain records two exact header values and separate direct and ordinary evidence for each. The ranked check accepted that scope and selected `sqlite_records` at 10 next. It rejected an added mode, the wrong argument index, a rehashed domain that omitted one mode, and a rehashed receipt that substituted the other mode's results. No new production capability was activated and no gain in fully passing archived requests was measured. [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-csv-records-XXWJj36i/stage/integration.json) · [Header domain](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-csv-records-XXWJj36i/stage/domain.json) · [Scope controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-csv-records-controls-1UExEIjW/controls.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-csv-records-XXWJj36i/stage/sources.json"
.build/v5-inventory --qualify-csv-records "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry "$registry" 3b84fa6da59e3fa18fadf87847955bef6beb50c00b4f99dcb9935ccb65e76403
```

The primary and clean replay took 44.17 and 54.66 wall seconds. Both reproduced all 33 files and manifest SHA-256 `a4944767e66a4669d96ebe291c4eb35e19a8c24503d2b78a3844caf7e0b55888`, including contract `25455da0e3aadd15eaf66fa01665aa06daf43c304e29d08c40d9efb39601fdba` and domain `51a5c31d830178f57bf2b5c08c2df41fd9aca6c28ebe3176b2c00df3ade07707`. Both kept five program digests and released scratch executables. The ordinary verifier rejected the detached schema. Cross-file, C++ language and capability-gap checks passed. [Primary manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-csv-records-XXWJj36i/stage/manifest.json) · [Clean replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-csv-records-XXceO7sS/stage/manifest.json) · [Verifier control](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-csv-records-controls-1UExEIjW/ordinary-verifier.log) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXwfekC1/controls.json)

The shared worker reran JSON, ZIP and directory qualification. Standalone, integration and contract files matched the original receipts after restoring their explicit null exception field. The different planner digest changed each environment file and its dependent domain and test receipts. [JSON regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-records-XXHnAsnR/stage/manifest.json) · [ZIP regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-records-XXS56IGK/stage/manifest.json) · [Directory regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tree-records-XX1WpVhJ/stage/manifest.json)

## H1b read-only ordered SQLite projection

The frozen replay selected `sqlite_records` at 10 supplied requests after fifteen reviewed predecessor scopes. The saved H021–H030 recipes start with the same tuple, `scans`, `parcel,depot,state,minute,seq` and `seq:asc`. This scope qualifies that exact tuple on independently written input cases. The worker matched the retained adapter to Git, verified the signed Arch SQLite runtime, header and license notice, and matched the adapter's imported `sqlite3_step` to the retained library's export. Fixture databases were built in the isolated client using the same pinned SQLite library and set to mode 0444 before reading. [Ranked selection](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sqlite-records-XXyWtkg1/stage/selection.json) · [Source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sqlite-records-XXyWtkg1/stage/source.json) · [Frozen cases](fixtures/sqlite-records.json)

Nine direct cases and eight selector controls passed in two fresh processes. Successful probes repeated the same producer and preserved all input file hashes. The results cover integer and text order for `seq`, ordering of tied keys by the selected fields, numeric text conversion, quoted identifiers, UTF-8, embedded NUL and separate positions for duplicate rows. The reader rejected missing tables and fields. Late selected NULL and BLOB values raised an exception after one valid row had reached the direct visitor. [Standalone results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sqlite-records-XXyWtkg1/stage/standalone.json)

The ordinary SQLite reader, field renderer and line writer produced byte-identical programs across the two catalog arms. Each passed 18 executions. Tested failures preserved the destination state, including the late NULL and BLOB cases. Removing the exact reader left the typed plan incomplete. The qualification remains detached and establishes zero additional passing archived requests and zero production activations. [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sqlite-records-XXyWtkg1/stage/integration.json) · [Exact selector tuple](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sqlite-records-XXyWtkg1/stage/domain.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-sqlite-records-XXyWtkg1/stage/sources.json"
.build/v5-inventory --qualify-sqlite-records "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry "$registry" a9c4e3283fd37f15ada6c838c6d86e1ad7a18c4eb772c6ccc15d83eadd7d1843
```

The primary and clean replay took 23.85 and 27.94 wall seconds. They reproduced all 32 files and manifest SHA-256 `a92cee8a464b72922efa83ed00d6e00746c5a2db8df2331402bee95149f50a53`, including contract `f90637b171dc6461181971e070aed0fe6ea21b159b831dfa7646eb91d87404b7` and domain `6150212fc1e066c57a371b1de1bb79a11f1c58e7b1bdff2f06b7b955b2021376`. Both kept three program digests and released scratch executables. The ordinary verifier rejected the detached schema. The prior CSV manifest reproduced and C++ language, cross-file and capability-gap checks passed. [Primary manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sqlite-records-XXyWtkg1/stage/manifest.json) · [Clean replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sqlite-records-XXNIZ3AD/stage/manifest.json) · [CSV regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-csv-records-XX9pZuFr/stage/manifest.json) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXKIA8b6/controls.json)

The ranked selector check requires all three SQLite arguments and joins them to the matching ordinary receipt. The first checker compared a parsed signed JSON position with an unsigned generated position and rejected the valid receipt. The corrected checker accepted the exact tuple and rejected a changed sort, a rehashed wrong argument index, an omitted predicate and a rehashed ordinary goal with different ordering. It then verified all 23 files of the existing `tree_file_records` stage on the same parent, matched its `parent,ext` scope and rejected the swapped selector. The frozen rank now points to `xml_records` at 10 supplied requests. [Rank and scope controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sqlite-records-controls-wFwUArVh/controls.json) · [Directory scope](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tree-records-XXSIq5vi/stage/manifest.json)

## H1b article XPath projection

The frozen replay selected `xml_records` at 10 supplied requests after seventeen reviewed predecessor scopes. The saved H031–H040 recipes start with the exact tuple `/feed/article` and `@editor,@section,@state,title`. The worker checked the retained adapter against Git, verified the signatures and build attestations of the cached Arch pugixml binary and debug archives, matched the retained SDK and XPath source bytes, and identified the extracted evaluator symbol in the pinned input library. [Ranked selection](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-records-XXMtbRmy/stage/selection.json) · [Source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-records-XXMtbRmy/stage/source.json)

The C++ client passed eight direct cases and eight selector controls in two fresh processes. Successful visits preserved document order, selected field order and decoded values. Tests covered entity references, CDATA, UTF-8, empty values, duplicate article positions, mixed-content direct text and a nested article outside the record path. The XPath union control visited selected nodes in document order. Invalid XPath and field cardinality were distinguished. A late missing or repeated field failed after one valid row had already reached the direct visitor. [Frozen cases](fixtures/xml-records.json) · [Standalone results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-records-XXMtbRmy/stage/standalone.json)

The ordinary emitter composed the XML reader, field renderer and line writer. Both catalog arms passed 16 runs and produced identical binaries. Tested failures preserved the destination state and the input inventories. Removing the exact reader blocked the plan. The detached scope covers the two selectors together and remains separate from the historical restricted XML writer evidence. This qualification established zero additional passing archived requests and zero production activations. [Ordinary and removal results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-records-XXMtbRmy/stage/integration.json) · [Selector tuple](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-records-XXMtbRmy/stage/domain.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-xml-records-XXMtbRmy/stage/sources.json"
.build/v5-inventory --qualify-xml-records "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry "$registry" 4648c5d9ea2c23fbb32f6f9956655e8da5ffc056c69fde30e21ed3e9f149e147
```

The primary and clean replay took 10.21 and 21.02 wall seconds. Both reproduced all 33 files and manifest SHA-256 `1d0d9dace233aeee77b205c5b32d1b329a450788086f71d13890c14d80f00416`, including contract `ebae30ceb527a01b846f4ed03202d59a1a211e34cc3d87bcbd6508346b3e9339` and domain `cedea79536a6d0a6784a5428bfb688c018f6cce324815c30cbffda97fd58f1dc`. Both retained three program digests and released scratch executables. The ordinary verifier rejected the detached schema. The shared worker reproduced the prior SQLite manifest and the directory manifest recorded with the current planner. C++ language, cross-file and capability-gap checks passed. [Primary manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-records-XXMtbRmy/stage/manifest.json) · [Clean replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-records-XXWhl5uW/stage/manifest.json) · [SQLite regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sqlite-records-XXOvbHJe/stage/manifest.json) · [Directory regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tree-records-XXY0W4Wt/stage/manifest.json) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXGU3uPy/controls.json)

The ranked check accepted the scoped XML receipt with both selector predicates and selected `previous_field` at 9 supplied requests. It rejected a broadened record path and four rehashed receipts. Those controls changed an argument index, omitted the field selector, substituted an ordinary goal with different field parameters, or removed the retained XPath symbol provenance. [Scope controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-records-controls-bEIWmj5g/controls.json)

The separate restricted XML writer regression also passed. Its receipt SHA-256 is `a342dee546ab34e3e1a5456b239ccefdc57e392abf4c137c569dbe1eaa83a462`. [Writer regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-domain-XXYWvYF1/receipt.json)

## H1b per-key previous field

The frozen usage ranking selected `previous_field` at 9 supplied requests after eighteen pinned predecessor scopes. The worker matched the retained history adapter and table helper against Git. It matched the extracted `WindowLeadLagExecutor::EvaluateInternal` symbol and source unit to the historical extraction and signed Arch DuckDB debug package, and checked the linked runtime against the signed binary archive. All source inputs were already local. [Ranked selection](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-previous-field-XXzf5UL8/stage/selection.json) · [Source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-previous-field-XXzf5UL8/stage/source.json)

The C++ client passed seven direct cases, eight failures and three alternative parameter choices in two fresh processes. It checked compound and global partitions, interleaved groups, duplicate and signed positions, and keys and values containing NUL. The first row in each partition returned flag `0` and empty text. A later row whose preceding field was empty returned flag `1` and that same empty text. Repeated visits restarted the tested histories. Invalid arguments failed before reading rows, and tested missing fields failed before delivering a row to the visitor. [Frozen cases](fixtures/previous-field.json) · [Standalone results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-previous-field-XXzf5UL8/stage/standalone.json)

Two ordinary programs composed the TSV reader, previous-field transform, field renderer and line writer. Each catalog arm passed all 18 executions. Both arms produced byte-identical binaries. Tested failures preserved an existing destination or left it absent. Removing the exact transform prevented both plans from completing. The qualification remains detached and establishes zero additional passing archived requests and zero production activations. [Ordinary and removal results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-previous-field-XXzf5UL8/stage/integration.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-previous-field-XXzf5UL8/stage/sources.json"
.build/v5-inventory --qualify-previous-field "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry "$registry" 158972ff0c3cbc88e376c92d64e90b9880d88fedfc133f060832ee9896b15d2b
```

The primary and clean replay took 35.71 and 25.34 wall seconds. Both reproduced all 24 files and manifest SHA-256 `0c00fdfcb9b75acb03de0f8f8e37e82fde14b39648a6b6bcc557fb28961db8b3`, including contract `9792c19f51f7a23129d2c679604104449251a0e96016776cb77bc18121f848fb` and domain `67786784fecd842379d97f317fb46b2ef3af9d1dde445072664edce8c42bb3a6`. Both kept five program digests and released scratch executables. The normal verifier rejected the detached schema. C++ language, cross-file and capability-gap checks passed. The XML manifest reproduced. The ranking suite reproduced its behavioral results and contract, with a different planner digest in the environment and dependent receipts. [Primary manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-previous-field-XXzf5UL8/stage/manifest.json) · [Clean replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-previous-field-XXbSftqT/stage/manifest.json) · [XML regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-records-XXdqD6Ao/stage/manifest.json) · [Ranking regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-rank-records-XXIpA1Rl/stage/manifest.json) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXt7KVd4/controls.json)

The ranked check then verified all 29 files of the existing `zip_file_records` stage on the same parent and reconciled its exact `ext,parent` selector. This credits the earlier H058 qualification without widening it. The check rejected the swapped selector and blocked an attempt to advance past `previous_field` without its evidence. The next pending binding is `uri_records` at 8 supplied requests. [Rank and selector controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-previous-field-controls-BXwHtWKA/controls.json) · [ZIP scope](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-records-XXkiGzWl/stage/manifest.json)

## H1b ordered URI record projections

The frozen replay selected `uri_records` at 8 supplied requests after twenty reviewed predecessor scopes. The worker matched the retained C++ adapter to Git, checked the uriparser import and export against the retained shared libraries, and matched the parser library, headers and BSD-3-Clause notice to the signed Arch archive. It also verified the unchanged retained GLib URI-list adapter and the exact installed GLib library against the previously approved signed package. Acquisition used local pinned inputs. [Ranked selection](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-records-XXQq3dMG/stage/selection.json) · [Source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-records-XXQq3dMG/stage/source.json)

The eight saved recipes use six different ordered field selections. The test covered all six plus an all-five-fields projection. Each projection passed seven direct cases in two fresh processes, with repeated visits to the successful cases. The direct client also rejected two invalid selectors. The expected rows covered ASCII scheme and host folding, hostless URIs, IPv6 host text, an empty fragment delimiter, percent-encoded hashes, comments, duplicates and encounter order. A late relative or malformed URI failed after one valid row reached the visitor. Late embedded NUL and invalid UTF-8 failed before any rows were emitted. [Frozen cases](fixtures/uri-records.json) · [Standalone results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-records-XXQq3dMG/stage/standalone.json)

Seven ordinary reader, report and writer compositions passed 98 executions per catalog arm. The programs matched byte for byte between arms. Input fixture bytes and destination state were preserved on the tested errors. Exact binding removal blocked every plan. The detached domain uses an explicit disjunction over seven exact ordered selector values. This qualification establishes zero additional passing archived requests and zero production activations. [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-records-XXQq3dMG/stage/integration.json) · [Selector predicates](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-records-XXQq3dMG/stage/domain.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-uri-records-XXQq3dMG/stage/sources.json"
.build/v5-inventory --qualify-uri-records "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry "$registry" 051a53679a0b6c8b67014bbec8d5d6fdba841d13b0ca854162147da2f9319f81
```

The primary and clean replay took 80.03 and 98.22 wall seconds. Both reproduced all 38 files and manifest SHA-256 `383145108d2138bf0e9d9a765a2393fd7213788669a1344a87e96cfd55937e75`, including contract `b3b16d9f44bec7eb8b6af63cc7840ebfd2e9fcfa88f4b0608677b8bebd556246` and domain `1d046d5ccb8eda4e491c4943d75e383edc99cf660834baf0686ca116b52553f8`. Both kept 15 program digests and released scratch executables. The ordinary verifier rejected the detached schema. The shared worker reproduced the prior CSV and SQLite manifests. C++ language, cross-file and capability-gap checks passed. [Primary manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-records-XXQq3dMG/stage/manifest.json) · [Clean replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-records-XXmONcrJ/stage/manifest.json) · [CSV regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-csv-records-XXW9jNcJ/stage/manifest.json) · [SQLite regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sqlite-records-XXZpUApw/stage/manifest.json) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXDeXv3r/controls.json)

The ranked selector check accepted the exact evidence and selected `running_total` at six supplied requests. It rejected an untested added projection and three rehashed receipts that omitted one projection, substituted another projection's ordinary results, or changed the tested GLib runtime. [Rank and scope controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-records-controls-ZM1RPxMV/controls.json)

## H1b checked running totals

The frozen usage ranking selected `running_total` at 6 supplied requests after twenty-one reviewed predecessor scopes. The worker checked the C++ history adapter and table helper against Git, matched the retained window aggregate symbol to its historical extraction and the signed Arch DuckDB debug source, and checked the linked runtime against the signed binary archive. All source inputs were already present. [Ranked selection](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-running-total-XXhEK5Zi/stage/selection.json) · [Source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-running-total-XXhEK5Zi/stage/source.json)

The C++ client passed eight direct cases, thirteen failures and three alternative parameter controls in two fresh processes. Tests covered compound and global accumulation, interleaved groups, byte-exact keys containing NUL, duplicate positions, signed decimal spellings and empty input. Both signed bounds succeeded in range. Positive and negative prefix overflow failed even when a later term would bring the total back into range. Missing fields and invalid operands failed before a row reached the visitor. [Frozen cases](fixtures/running-total.json) · [Standalone results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-running-total-XXhEK5Zi/stage/standalone.json)

Two ordinary programs composed the TSV reader, running total, field renderer and line writer. The catalog arms produced byte-identical binaries and passed 32 executions each. Tested failures preserved an existing destination or left it absent. Removing only the running-total binding blocked both plans. The qualification remains detached and establishes zero additional passing archived requests and zero production activations. [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-running-total-XXhEK5Zi/stage/integration.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-running-total-XXhEK5Zi/stage/sources.json"
.build/v5-inventory --qualify-running-total "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry "$registry" 6ca9bfb21f01879a59b8b1e5e5cbca6513ea019f83f092cf5d88a62b56339567
```

The primary and clean replay took 29.82 and 85.11 wall seconds. Both reproduced all 24 files and manifest SHA-256 `2b5dd6ab18b81f0f74dc2231a5da2e2db8de5598735b2006a2466e80547c7aea`, including contract `fc88ec50935284b3034a5a2b4a640e6aabedbf1271ee073a4462fa70953a5121` and domain `3bbec2a3b2786c5af4fe901da2864e9e7f7bb5b1c7144b7a484cd052610bae9c`. Each kept five program digests and released scratch executables. The ordinary verifier rejected the detached schema. C++ language, cross-file and capability-gap checks passed. The previous-field manifest reproduced. Group-measure annotation reproduced its standalone and integration results and contract. Its rerun used a different planner digest, which changed its environment and dependent receipts. [Primary manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-running-total-XXhEK5Zi/stage/manifest.json) · [Clean replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-running-total-XXY6tX4Z/stage/manifest.json) · [Previous-field regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-previous-field-XXe4B0gI/stage/manifest.json) · [Group-measure regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-annotate-group-measure-XXPnSKLy/stage/manifest.json) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXEYwMYj/controls.json)

The ranked check accepted the evidence and selected `first_items` at five supplied requests. It rejected an attempt to skip the reviewed URI scope and a rehashed running-total receipt carrying a different raw binding digest. [Rank controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-running-total-controls-D5QLEZQd/controls.json)

## H1b ordered prefix selection

The frozen usage ranking selected `first_items` at five supplied requests after twenty-two reviewed scopes. The worker selected the exact x17 `bricks::take_first` binding and matched the header and provider ABI to the pinned Git archive, active catalog and staged parent. It verified the archived `count:column` operation declaration and retained the MIT notice. All source inputs were local. [Ranked selection](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-first-items-XXb58VpY/stage/selection.json) · [Source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-first-items-XXb58VpY/stage/source.json)

The direct C++ client tested nine cases in two fresh processes, with two calls per case. It checked empty and nonempty zero counts, the saved counts of one and three, exact-size and oversized counts, and the maximum native 64-bit count. Prefixes preserved order, empty strings, duplicates, whitespace, UTF-8 and embedded NUL. Changing a returned string left the original vector and repeated result intact. The suffix, sort-before-selection and drop-empty alternatives gave different results. [Frozen cases](fixtures/first-items.json) · [Standalone results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-first-items-XXb58VpY/stage/standalone.json)

The ordinary programs composed plain line input, prefix selection and JSON writing for counts zero, one, three, four and nine. Both catalog arms passed all 18 executions per arm, including missing input and a directory destination, with identical binaries. Removing the exact binding blocked all five plans. The planner rejected a negative, fractional or missing count before delivering a program. The maximum count is direct ABI evidence. The evidence is detached and establishes zero additional passing archived requests and zero production activations. [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-first-items-XXb58VpY/stage/integration.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-first-items-XXb58VpY/stage/sources.json"
.build/v5-inventory --qualify-first-items "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry "$registry" 96348a771bf57bf4529b313d235c58eac6acd94f2f0bafeee9c3affc76f615da
```

The primary and clean replay took 72.81 and 85.60 wall seconds. Both reproduced all 18 files and manifest SHA-256 `ad852c70ca16af7ecbf0d40b67ca91562791e6b0a3879451821044b5f8fbcd44`, including contract `ad7ecbd008358541994ffdd9217a19e24a03ec078105253bd36be3c28448fe11` and the SQLite binding lookup. Each kept eleven program digests and released scratch executables. The ordinary verifier rejected the detached schema. The running-total manifest reproduced. C++ language, cross-file and capability-gap checks passed. [Primary manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-first-items-XXb58VpY/stage/manifest.json) · [Clean replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-first-items-XXFCqYgG/stage/manifest.json) · [Running-total regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-running-total-XX7eSktY/stage/manifest.json) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXNyBHhX/controls.json)

The ranked check accepted the exact binding and selected `filter_membership` at four supplied requests. Omitting the higher-ranked running-total scope stopped advancement. [Rank controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-first-items-controls-yOFu6qhg/controls.json)

## H1b exact row membership

The frozen usage ranking selected `filter_membership` after twenty-three reviewed predecessor scopes. It occurs in H065, H073, H081 and H082. The worker verified the retained adapter and table helper against Git, matched the extracted `PhysicalHashJoin::ExecuteInternal` to the signed Arch debug source, and verified the linked DuckDB library against the signed binary archive. The literal-pool parser uses yyjson through this retained DuckDB runtime. The inputs were local. [Ranked selection](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-membership-XXPUC8CM/stage/selection.json) · [Source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-membership-XXPUC8CM/stage/source.json)

The direct C++ client reproduced nine successful cases, eleven failure cases and four substitutions in two fresh processes. It checked complete rows, duplicate rows and duplicate positions, encounter order, both list modes, both column modes, and the empty pool. The whole-input case required a value from a later row that was rejected by the filter. The comparison fixtures distinguished case, leading zeros, Unicode normalization forms and embedded NUL. Invalid parameters failed before input enumeration. The tested missing fields failed during result visitation before emitting a row. [Frozen cases](fixtures/filter-membership.json) · [Standalone results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-membership-XXPUC8CM/stage/standalone.json)

Six ordinary TSV-input programs covered all four replayed parameter tuples and both remaining mode and pool combinations. They passed 22 executions per catalog arm, with byte-identical binaries. On the tested missing-field failures the programs preserved an existing destination or left an absent one absent. Exact binding removal blocked all six plans. The ordinary verifier rejected the detached schema. This scope adds zero production activations and establishes zero additional passing archived requests. [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-membership-XXPUC8CM/stage/integration.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-filter-membership-XXPUC8CM/stage/sources.json"
.build/v5-inventory --qualify-filter-membership "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry "$registry" 655a8cb644083cf4f83fde74eeb826d4c1512d2dce5d6bb249fb0bda7a750489
```

The ranked check accepted the exact detached binding and selected `first_matching_field` at four supplied requests. Omitting the preceding `first_items` scope blocked advancement. [Rank controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-membership-controls-y1dVlUi8/controls.json)

The primary and clean replay took 96.84 and 65.89 wall seconds. Both reproduced all 24 files and manifest SHA-256 `857cf23223b8cc6a8afdbce1c59dcb66eff67a3a87aedea263580a4bc6faeffd`, including contract `552ee9f6d4b3e6f9a210e2d278db9d6a3d0f5878e4ec8b510bce72ae6ca49771` and domain `10de5dfe0eed399e9e44ce9f07565a0bf8c43f4c16c29246a76683b6bf87867e`. Each kept thirteen program digests and released scratch executables. The `first_items` manifest reproduced. The C++ language, cross-file and capability-gap regressions passed. [Primary manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-membership-XXPUC8CM/stage/manifest.json) · [Clean replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-membership-XX0NM1yI/stage/manifest.json) · [Prefix regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-first-items-XXf6mpJX/stage/manifest.json) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XX7E3PKg/controls.json)

## H1b first matching field

The frozen ranking selected `first_matching_field` after twenty-four reviewed scopes. The four replay uses are H009, H023, H026 and H056. The worker matched the retained adapter and table helper to Git, checked the extracted `WindowFirstValueExecutor::EvaluateInternal` and source unit against retained provenance and the signed Arch debug package, and matched the linked DuckDB library to the signed binary package. All inputs were local. [Ranked selection](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-first-matching-field-XXtTGsyK/stage/selection.json) · [Source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-first-matching-field-XXtTGsyK/stage/source.json)

Ten success cases, fourteen failure cases and five parameter substitutions reproduced in two fresh C++ client processes. The fixtures distinguished a missing match from a matched empty field, whole and strictly preceding frames, encounter and declared sort order, signed numeric and text comparisons, and stable ties across interleaved compound keys. They also checked duplicate positions, embedded NUL and a nonmatching row with an absent carry field. Tested invalid selectors failed before source enumeration. Tested missing fields and invalid integer operands failed during result visitation before any output row. [Frozen expectations](fixtures/first-matching-field.json) · [Standalone results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-first-matching-field-XXtTGsyK/stage/standalone.json)

Six ordinary programs covered the four saved selector tuples and a matched whole versus strictly preceding pair over sorted input. Both catalog arms passed all 26 executions per arm with identical binaries. On the tested errors, existing destinations were preserved and absent destinations stayed absent. Exact binding removal blocked all six plans. The detached evidence covers the recorded fixtures and runtime. It establishes zero additional passing archived requests and zero activations. [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-first-matching-field-XXtTGsyK/stage/integration.json)

```sh
make .build/v5-inventory
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
registry="$r/v5-first-matching-field-XXtTGsyK/stage/sources.json"
.build/v5-inventory --qualify-first-matching-field "$pkg" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry "$registry" 77556145128a238aa29cee63cca1d90d7203d34d55c56f353970a06fa363ab23
```

The canonical catalog verifier rejected the detached schema. The ranked check accepted the scope and selected `conditional_field` at three supplied requests. Omitting `filter_membership` blocked advancement. [Rank controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-first-matching-field-controls-6ha2t2rM/controls.json)

The primary and clean replay took 71.22 and 140.29 wall seconds. Both reproduced all 24 files and manifest SHA-256 `ac6bd24e4fc80f511011172e9784f1cf9277c328c4eb080f746e68b9b1b05236`, including contract `d05329e7a1ef1f95fb89d8a3d692ccfdc47ffdadef697c290fc20b640abe996a` and domain `f9882aec5a3d30505de57f39777011513486fe2d6c7f0025d0db36f02d07a945`. Each kept thirteen program digests and released scratch executables. The language, cross-file and capability-gap checks passed, and the membership regression reproduced its manifest. [Primary manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-first-matching-field-XXtTGsyK/stage/manifest.json) · [Clean replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-first-matching-field-XXgfBqNL/stage/manifest.json) · [Membership regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-membership-XXFOrm39/stage/manifest.json) · [Gap regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXmsTBvn/controls.json)

## Testing harness adoption

The active *Automated Testing and Experimental Evaluation Harness* supplement reviewed here has SHA-256 `4ae557855c8e0d0a9855ca14d8b989b959cd93d7426e90aa06e7b1f9b6ea65c5`. V5 retains its milestone and promotion rules, including amended §9.1e. The separately supplied *Research directions and experimental techniques* has SHA-256 `14cec3c27f83cf19a09c17681460f73d3e9a92fe40921078cfc793d704fd5482` and is the post-V5 research backlog. [Active supplement](</home/whisper/Downloads/Automated Testing and Experimental Evaluation Harness.md>) · [Research backlog](</home/whisper/Downloads/Research directions and experimental techniques.md>)

The miner T0 draft registers seven public development cases through six native runner IDs. The baseline pins the miner revision and tree, the effective local language policy, the amended V5 plan, the active catalog, and the native binaries and host tools inspected on Linux x86-64. Independent acceptance policy and sealed examples stay with the evaluator. [Draft registry](test-registry.json) · [Baseline observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-harness-t0-0PpGxM2T/observations.json)

| Existing entry point | Existing check and evidence | T0 disposition |
|---|---|---|
| `.build/language-check .` | C++ source-tree policy, including ignored and extensionless files. Native audit exits nonzero on a violation. | Reusable native |
| `.build/project-regression` | Cross-file discovery, relocation, rejection and an isolated compiled client against explicit fixture expectations. | Reusable native |
| `.build/v5-gap-check` | Positive and malformed capability-gap receipts checked against fixed public source inputs. Writes `controls.json` under the corpus experiment root. | Reusable native |
| `.build/v5-recovery` | Faults and expected queue states are specified in the native test. Writes `recovery.json` with queue, completed-stage pin and control names. | Reusable native |
| `.build/v5-xml-domain` | Frozen C++ XML writer guard, component exception and CLI output cases. Writes an atomic `receipt.json` under the corpus experiment root. | Adapt the existing receipt |
| `.build/v5-inventory --qualify-first-matching-field` | Versioned detached provider scope with signed source, frozen C++ expectations, baseline/parent plans, byte output, exact removal and immutable stage. Uses a 30-second bound per direct client and 10 seconds per emitted application check. | Adapt the existing receipts |

The mounted-volume language control returned 1 for the deliberate policy violation and 2 for an absent root. Only the policy control expects a refusal. The mounted-volume cross-file run reached the 120-second wrapper limit on its first attempt and passed within 300 seconds on retry. The first attempt's exit, diagnostics and program digests are retained. Both scratch runs released generated executables. The capability-gap regression passed and the XML check reproduced the prior receipt. All 1,225 members of the previous queue recovery stage and all 24 members of the first-match qualification stage matched their recorded digests. [Language refusal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-harness-t0-0PpGxM2T/language-policy-violation.log) · [Cross-file retry](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-harness-cross-file-jNm82TU5/cross-file.log) · [Capability-gap controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XX25lTkg/controls.json) · [XML receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-domain-XXRPAZfQ/receipt.json)

The joint draft uses `unllm.test-registry/1` for fixed runner IDs with structured inputs and `unllm.test-receipt/1` for resolved pins, outcomes and artifact digests. Registry artifact references resolve under the approved brick-miner experiment root. Its budgets are proposed outer runner limits. The baseline observations retain the existing native per-process bounds. These public development fixtures have no admitted goal obligation IDs. Their milestone tags identify the supported checks within each gate.

The other pilot and replay families still need registry coverage. The next ranked H1b binding is `conditional_field` at three replay uses.

### T1 miner language adapter

The native `v5-harness` runs the two registered language cases with the existing checker inside the miner sandbox. Explicit case selection allows the T0 inventory to retain entries for adapters still under development. The adapter verifies the registry and baseline digests, takes its runner from the build directory, and mounts the selected scan root read-only. It accepts the seeded refusal only with child exit 1, exactly one violation and the matching forbidden-cache diagnostic. The missing-root fixture retains child exit 2 as an infrastructure failure. A stale baseline produces an infrastructure failure before a child starts. The shared supervisor bounds elapsed time and combined output on this route. [Adapter](native/test_harness.cpp) · [Protocol tests](../tests/v5/harness.cpp)

Run `make check-v5-harness` to reproduce the public protocol controls. The direct invocation is `.build/v5-harness run v5/test-registry.json REGISTRY_SHA256 NEW_CORPUS_DIR --test miner.language.maintained_tree`. The work directory must be fresh and under the miner experiment root. Select `miner.language.forbidden_cache` for the refusal control. Each run atomically seals the frozen registry, logs and `unllm.test-receipt/1` containing the resolved pins, actual child status and artifact digests.

The protocol tests rejected an unpinned registry, an unsupported runner, an injected executable field, a mismatched expected verdict and a receipt overwrite. They also verified a one-byte combined output budget and a forced supervisor deadline. Two fresh runs reproduced the observed verdicts and resolved pins. The live working-tree scan counted different file totals during local builds, with zero violations both times. The receipt envelope and passing case fields matched the main T1 receipt. [Clean scan](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-miner-harness-XX85X9eC/clean/receipt.json) · [Expected refusal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-miner-harness-XX85X9eC/refused/receipt.json) · [Missing root](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-miner-harness-XX85X9eC/absent-root/receipt.json) · [Main comparison](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-harness-t1-z4IPIts5/full-first/receipt.json)

`make check check-v5-gap` passed with cross-file scratch on the corpus volume. The active catalog pin still matches the T0 baseline. [Capability-gap controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXsijJ1v/controls.json)

### T1 registered cross-file regression

The native protocol test starts a descendant that holds a file lock and calls `setsid` to move into a separate process session. The probe independently checks that the lock is held before triggering each stop. The host reacquires it after normal exit, a deadline, and an output-cap kill. Both runs reproduced all three observations. [Cleanup evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-miner-harness-XXL09YMM/cleanup.json)

The `miner.cross_file` registry case verifies the frozen fixture tree and runs the existing C++ compiler and extraction regression in a network-isolated sandbox. The fixture and build tools are read-only inside the sandbox. The test uses only per-run writable scratch on the corpus drive and invokes the native project miner directly. It reports seven callable symbols, nine test inputs per symbol, and three fixture variants. Relocation and reversed compilation order must produce identical inventory and payload hashes. Renaming must change the selected callable IDs. The stale-tree control returns a typed infrastructure failure before launch. [Registry](test-registry.json) · [Stale fixture control](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-miner-harness-XXL09YMM/stale-cross-fixture/receipt.json)

Run `make check-v5-harness` for the cleanup, language and cross-file protocol controls. The direct cross-file entry point is `.build/v5-harness run v5/test-registry.json REGISTRY_SHA256 NEW_CORPUS_DIR --test miner.cross_file`. The first test-driver attempt inherited a 120-second deadline and stopped before the cross-file receipt was published. The retry driver uses the registered runner budget and a bounded allowance for receipt publication. The first attempt's input and diagnostic files were retained, and its 87 scratch executables were hashed and released. The independent language, cross-file and capability-gap checks passed via `make check check-v5-gap`. [First attempt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-miner-harness-XXGraC1M/cross/driver-timeout.json) · [Capability-gap controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXn7yB2B/controls.json)

The end-to-end retry passed in 144.32 seconds with fixture tree SHA-256 `628063be4306436f5678f68740da26f23bfd316380ae8180b2ee6bfaa9d2cb04`. Both inventory hashes matched the direct sandbox probe, stdout and stderr matched their recorded digests, and the run released its scratch files before recording the passing receipt. The receipt SHA-256 is `d7d4c48daecca26b44eef2181ed9b4b71159397219fcd35cf24ace6dd7976021`. The active catalog still matched the T0 baseline. [Cross-file receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-miner-harness-XXL09YMM/cross/receipt.json)

### Registered detached-row qualification

The `miner.detached_row` adapter resolves the pinned parent manifest, source registry, and three fixture files before launching an allowlisted native inventory worker. The worker writes to a fresh directory inside the case. Its material and build steps use an owned process group with bounded wall time and output. Generated clients and emitted programs retain the worker's existing network-isolated execution path. The protocol checks verified descendant cleanup on a deadline and an output-cap stop. A stale fixture pin stopped the adapter before it started a worker. [Owned group controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-miner-harness-XXGEThf4/group-cleanup.json) · [Stale fixture control](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-miner-harness-XXGEThf4/stale-detached-fixture/receipt.json)

The adapter verifies each recorded stage member and joins the sealed binding to the selected test. It checks that the native verdict pins the recorded fixture, environment and observations, that baseline and staged executions agree, and that exact removal blocked every fixture plan. The shared receipt records `application_delivered: false` because this is qualification evidence for a scoped binding. [Registry](test-registry.json) · [Adapter](native/test_harness.cpp)

### H1b conditional field

The frozen replay ranking selected `conditional_field` at H011, H012 and H034 after twenty-five reviewed scopes. The worker matched the retained C++ adapter and table helper to Git, associated `ExpressionExecutor::FillSwitch` with the extracted symbol and signed Arch debug source, and matched the retained DuckDB runtime to the signed binary package. All inputs were local. [Frozen fixtures](fixtures/conditional-field.json) · [Direct source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-conditional-field-direct-qUZnLuc1/qualification/stage/source.json)

The direct clients reproduced nine success cases, twelve errors and four substitutions in two fresh processes. The cases cover exact case-sensitive text, selected fields and literals, signed int64 boundaries, an inclusive cutoff, duplicates, empty strings and embedded NUL. One direct case verified that a missing unselected branch field can be skipped. Three emitted programs used the saved parameter tuples. They passed all 22 executions per catalog arm, including tested error cases with both destination states. Removing the exact binding blocked all three plans. [Standalone evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-conditional-field-direct-qUZnLuc1/qualification/stage/standalone.json) · [Ordinary evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-conditional-field-direct-qUZnLuc1/qualification/stage/integration.json)

```sh
make .build/v5-harness
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
d=$(mktemp -d "$r/v5-conditional-replay-XXXXXXXX")
.build/v5-harness run v5/test-registry.json 18f59e16363856b6043777cc6ff2572cc92b3094995d8fd3f7c17387bd183fbd \
  "$d/conditional" --test miner.detached_row.conditional_field
```

The registered replay took 53.61 seconds. It reproduced the direct stage manifest SHA-256 `7caddc5343eeedaa4bee3da1dd13d90cdd1f34c3317899ebb9ed28061304f578` and verified all 24 member hashes. The stage retained seven program digests and released the scratch executables. The canonical verifier rejected the detached schema. The ranked control accepted this exact scope, rejected omission of `first_matching_field`, and selected `graph_witnesses` at three replay uses. [Harness receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-detached-row-harness-3mOFBl3Y/conditional/receipt.json) · [Stage manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-detached-row-harness-3mOFBl3Y/conditional/miner.detached_row.conditional_field/qualification/stage/manifest.json) · [Rank controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-conditional-field-controls-eHHJx22k/controls.json)

The registered first-match regression reproduced all 24 members of its prior manifest and passed 26 executions per arm. The language, cross-file harness, capability-gap and process cleanup controls passed. The active catalog hash still matches the T0 baseline. [First-match regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-first-match-harness-regression-awPfoYIZ/first-matching/receipt.json) · [Capability-gap controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXCtkEAA/controls.json)

### H1b directed graph witnesses

The frozen ranking selected `graph_witnesses` after twenty-six reviewed scopes. H087 uses positive closure and H088 and H089 use exactly two edges, with the same endpoint columns. The worker matched the retained adapter and table helper to Git, verified the extracted `PhysicalRecursiveCTE::GetDataInternal` symbol and signed Arch debug source, and checked the DuckDB runtime against the signed binary package. [Source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-graph-witnesses-direct-RegpYpGG/qualification/stage/source.json) · [Frozen cases](fixtures/graph-witnesses.json)

The independent C++ client used breadth-first reachability for closure and successive frontiers for exact lengths. Twelve successful cases, eight errors and four substitutions reproduced in two fresh processes. They checked first-hop identity, direct-edge flags, distinct tuples, lexical output ranks, duplicate edges, shifted and reversed endpoint columns, and empty, UTF-8 and embedded-NUL labels. Tested cycles yielded positive self-reachability. The diamond fixture distinguished that behavior from an acyclic graph with no zero-length seed. [Oracle](fixtures/graph-witnesses-client.cpp) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-graph-witnesses-direct-RegpYpGG/qualification/stage/standalone.json)

The ordinary programs covered both replayed parameter tuples and a reversed-column closure control. Both arms passed 20 executions each with matching binaries. Tested missing-endpoint failures preserved existing destinations and left absent destinations absent. Exact binding removal blocked all three plans. The receipt records scoped qualification evidence and `application_delivered: false`. [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-graph-witnesses-direct-RegpYpGG/qualification/stage/integration.json)

```sh
make .build/v5-harness
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
d=$(mktemp -d "$r/v5-graph-witnesses-replay-XXXXXXXX")
.build/v5-harness run v5/test-registry.json 7ee1be9e0d90664fb7b33fce670cc1ebd4233b818e22239f498ebf1867d620bb \
  "$d/graph" --test miner.detached_row.graph_witnesses
```

The first fixture client build used a C++20 set method under the worker's C++17 compiler setting. The corrected client uses a C++17 lookup. Fresh registered and direct runs reproduced all 24 files and manifest SHA-256 `87880f6988a56d15babc0120ff66c8562232c5c4c0555ae72d6366bece3f1ba4`. They retained seven program digests and released the executables. The ordinary verifier rejected the detached schema. The ranking check accepted this scope and selected `match_intervals` at three replay uses. Omitting the previous conditional scope blocked advancement. [Registered receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-graph-witnesses-harness-cLmh1ZU0/graph/receipt.json) · [First build receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-graph-witnesses-harness-mIMHWqbi/graph/receipt.json) · [Rank controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-graph-witnesses-controls-nyldH0uf/controls.json)

The conditional-field regression reproduced its prior manifest. The native language, harness and capability-gap checks passed. The active catalog hash still matches the T0 baseline. [Conditional regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-graph-conditional-regression-djoRF18V/conditional/receipt.json) · [Capability-gap controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXIAFQgG/controls.json)

### H1b interval pair relations

The frozen ranking selected `match_intervals` after twenty-seven reviewed scopes. H091 uses overlap, H097 uses touches, and H098 uses contains. The worker matched the retained adapter and table helper to Git, verified the extracted `PhysicalHashJoin::ExecuteInternal` against the signed Arch debug source, and checked the linked DuckDB runtime against the signed binary package. All inputs were local. [Frozen cases](fixtures/match-intervals.json) · [Source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-match-intervals-direct-rZY7m1nM/qualification/stage/source.json)

The independent C++ pairwise oracle checked twelve direct cases, nine errors and four substitutions in two fresh processes. Positive overlap excludes adjacency. Touching preserves the direction from predecessor to successor. Proper containment allows a shared start or stop when the other endpoint is inside, and excludes identical intervals. The cases checked signed int64 boundaries, original left positions, pair sorting, key isolation, repeated labels across keys, and exact UTF-8 and embedded-NUL labels. [Oracle](fixtures/match-intervals-client.cpp) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-match-intervals-direct-rZY7m1nM/qualification/stage/standalone.json)

The three ordinary programs used the saved parameter tuples. Each arm passed 26 executions, with matching binaries. The tested missing, malformed, overflowing, zero-length and inverted endpoint errors preserved both destination states. Exact binding removal blocked all three plans. [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-match-intervals-direct-rZY7m1nM/qualification/stage/integration.json)

```sh
make .build/v5-harness
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
d=$(mktemp -d "$r/v5-match-intervals-replay-XXXXXXXX")
.build/v5-harness run v5/test-registry.json 6263d65a910d7a558a31dea817bc592596ec489a5096062b5a8639bc18dccc50 \
  "$d/intervals" --test miner.detached_row.match_intervals
```

The registered run took 48.26 seconds and reproduced all 24 members of the direct stage. Manifest SHA-256 is `0c754348155ff94c98809ce00a450145b539f39f5cca5f17b147d3c31e9a26ba`. The stage retained seven program digests and released its scratch executables. The receipt records scoped binding qualification with `application_delivered: false`. [Registered receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-match-intervals-harness-hszsqgE1/intervals/receipt.json) · [Direct manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-match-intervals-direct-rZY7m1nM/qualification/stage/manifest.json)

The graph regression reproduced its prior manifest. The native harness, language and capability-gap tests passed, and the active catalog hash still matches the T0 baseline. The canonical verifier rejected the detached schema. The ranking accepted the interval scope, rejected omission of the graph scope, and selected `gir_g_uri_list_extract_uris` at two replay uses. Its existing qualification is on an earlier parent. [Graph regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-interval-graph-regression-nNFeRfuf/graph/receipt.json) · [Capability-gap controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXhQKazM/controls.json) · [Rank controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-match-intervals-controls-fEDTbCDR/controls.json)

### H1b ranked GIR URI-list reader

The frozen rank chose `gir_g_uri_list_extract_uris` at H071 and H074 after twenty-eight reviewed scopes. The registered reader harness reuses the native qualifier and historical fixtures with a pinned source registry and case-owned workspace. On parent `d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63`, the worker regenerated the exact per-line header and rechecked the already installed GLib runtime against the cached signed package. The logical binding and contract SHA-256 `ee820d1597a62d336ba3cf081b4f7f7d179805a37c623722845d05e6bcc5138e` match the earlier qualification. [Registry case](test-registry.json) · [Source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-reader-XXaZR37G/stage/source.json)

The historical client and all seven direct cases passed. The whole-file control still returned comment lines following a blank line. The URI-list → reversal → JSON program passed seven cases per catalog arm, with identical binaries. Exact removal left a typed gap at the URI-list input. The registered run verified all 16 stage members and joined the reader's raw binding, logical identity, absent effect, per-line header and ordinary chain to the sealed evidence. The canonical catalog verifier rejected its detached schema. [Registered receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-reader-harness-8pkgMRjT/uri/receipt.json) · [Direct manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-reader-XXaZR37G/stage/manifest.json)

The ranked audit verified all 81 file pins in the separate, previously recorded consumer replay. That replay uses the same parent, raw scalar reader and GLib runtime. H071's reversal and H074's adjacent deduplication each passed five saved cases and two fresh witnesses. The H074 global-uniqueness substitution passed only three of five saved cases and dropped the later nonadjacent repeat on the mixed witness. The ranked audit rejected the qualification on the old parent, accepted the current stage through the native SQLite binding verifier, and advanced to `interval_endpoints` at two replay uses. [Consumer replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-residual-uri-replay-XXNy7n6G/report.json) · [Rank and lineage controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-reader-rank-controls-bxJILYIL/controls.json)

```sh
make .build/v5-harness
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
d=$(mktemp -d "$r/v5-uri-reader-replay-XXXXXXXX")
.build/v5-harness run v5/test-registry.json 1eb2e8ca038f6e1b7f0023453cf19fc22c1136183a341a7048a3c6399efe5221 \
  "$d/uri" --test miner.uri_reader.gir_g_uri_list_extract_uris
```

The registered run took 9.66 seconds and reproduced manifest SHA-256 `b5f97aeee513c2c7bcd587d7a7a43921af933214b24aeb1fbe59cff916f8737d`. Both runs retained five program digests and released their executables. The reader receipt records scoped qualification with `application_delivered: false`.

The legacy command on its original parent reproduced all 16 files and its original manifest. The registered interval regression reproduced its earlier manifest. The language, harness and capability-gap checks passed, and the active catalog hash still matches the T0 baseline. [Legacy reader regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-reader-XXxAOvNL/stage/manifest.json) · [Interval regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-uri-interval-regression-jMqVkYbg/intervals/receipt.json) · [Capability-gap controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXUfFfE8/controls.json)

### H1b ordered interval endpoints

The frozen ranking selected `interval_endpoints` after twenty-nine reviewed scopes. H094 and H100 both use key column 1, start column 2 and stop column 3. The worker matched the retained adapter and table helper to Git, checked the extracted `PhysicalUnnest::ExecuteInternal` against the signed Arch debug source, and checked the DuckDB runtime against the signed binary package. All inputs were local. [Frozen cases](fixtures/interval-endpoints.json) · [Source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-interval-endpoints-direct-FRmygUzg/qualification/stage/source.json)

An independent C++ oracle expanded and sorted events for eight direct cases. Both fresh processes reproduced those cases, ten errors and three alternate reference controls. The cases distinguished departures before arrivals, numeric minute sorting, and encounter order for equal key, minute and change even when input positions were out of order or repeated. They also checked original positions, duplicate intervals, int64 limits, canonical zero and exact UTF-8 and embedded-NUL keys. [Oracle](fixtures/interval-endpoints-client.cpp) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-interval-endpoints-direct-FRmygUzg/qualification/stage/standalone.json)

Two emitted programs used the shared replay selector and a shifted-column control. Both catalog arms passed 22 executions each with matching binaries. Tested missing, malformed, overflowing, zero-length and inverted interval errors preserved a pre-existing destination or left an absent one absent. Exact binding removal blocked both plans. The receipt records scoped binding qualification with `application_delivered: false`. [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-interval-endpoints-direct-FRmygUzg/qualification/stage/integration.json)

```sh
make .build/v5-harness
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
d=$(mktemp -d "$r/v5-interval-endpoints-replay-XXXXXXXX")
.build/v5-harness run v5/test-registry.json 6c46459ae36ef0b3b11e6b2b87b044653d8dfdfe763a9edbcb5607c85c3cdf42 \
  "$d/endpoints" --test miner.detached_row.interval_endpoints
```

The registered run took 45.21 seconds and reproduced all 24 files and direct manifest SHA-256 `970a1c5a0c2dda67c85053206069b9b9a5d8f3ea31ffaf0327c5afeb1d2db26c`. Both runs retained five program digests and released their scratch executables. [Registered receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-interval-endpoints-harness-90HIemX2/endpoints/receipt.json) · [Direct manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-interval-endpoints-direct-FRmygUzg/qualification/stage/manifest.json)

The canonical verifier rejected the detached schema. The ranking accepted the endpoint scope, rejected omission of the GIR reader and advanced to `reachable_nodes` at two replay uses. The GIR and interval-pair regressions reproduced their previous manifests. The language, harness and capability-gap checks passed. The active catalog hash still matches the T0 baseline. [Rank controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-interval-endpoints-controls-Zgk2KkUW/controls.json) · [GIR regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-endpoints-predecessor-regression-2A72hqA5/uri/receipt.json) · [Interval-pair regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-endpoints-pair-regression-F14G1Lfk/pairs/receipt.json) · [Capability-gap controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXdwb96e/controls.json)

### H1b seeded graph reachability

The frozen ranking selected `reachable_nodes` after thirty reviewed scopes. The two saved typed routes use columns 0→1 with seed `core` for H085 and 1→0 with seed `app` for H086. Qualification reused the retained C++ adapter and table helper, checking both against Git, `PhysicalRecursiveCTE::GetDataInternal` against the signed Arch debug package, and the runtime against the signed binary package. [Saved replay](../replay-gaps/RESULTS.md) · [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reachable-nodes-direct-Vf0X3uoo/qualification/stage/source.json)

An independent C++ graph oracle matched eight direct cases and reproduced five errors in two fresh processes. The tested cases covered cycles, converging paths, duplicates, absent seeds and exact label spelling, including embedded NUL and distinct UTF-8 spellings. Four controls distinguished one-hop traversal, reversed edges, retaining the seed and discovery order. Out-of-range selectors failed before reading any rows. A missing selected field failed even in the tested disconnected edge. [Frozen cases](fixtures/reachable-nodes.json) · [Standalone receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reachable-nodes-direct-Vf0X3uoo/qualification/stage/standalone.json)

The ordinary planner emitted TSV-to-JSON for H085's selector and TSV-to-text for H086's selector. Each catalog arm passed eighteen executions with matching binaries. The tested short-row errors preserved existing destinations or left absent ones absent. Removing the exact binding blocked both plans. The harness records scoped binding qualification with `application_delivered: false`. Fresh from-English selection remains unmeasured. [Ordinary and removal receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reachable-nodes-direct-Vf0X3uoo/qualification/stage/integration.json)

```sh
make .build/v5-harness
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
d=$(mktemp -d "$r/v5-reachable-nodes-replay-XXXXXXXX")
.build/v5-harness run v5/test-registry.json 4fcd0f9317c39ed896ee55ef9850d12d05e2dcee5b71cf8f5f33873b39ea5a85 \
  "$d/reachable" --test miner.detached_row.reachable_nodes
```

The registered run took 49.40 seconds, verified all 24 file pins, and reproduced direct manifest SHA-256 `5e003782e2d438209bbdbae1a17f67a8f662a46109d1abbc960c68f608225cf5`. Both runs kept five executable digests and released their scratch programs. The canonical verifier rejected the detached schema. The active generation hash remained at its T0 baseline. [Registered receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reachable-nodes-harness-YKq4yCg9/reachable/receipt.json) · [Manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reachable-nodes-direct-Vf0X3uoo/qualification/stage/manifest.json)

The interval-endpoint regression reproduced its manifest. The language, harness and capability-gap checks passed. The ranked control rejected omission of the endpoint scope, accepted the reachability stage, and advanced to `archive_files_zip` at one replay use, H051. Its existing qualification on the same parent includes the observed libarchive pathname-spelling limitation and is ready for ranked intake review. [Endpoint regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reachability-endpoint-regression-vRIxjlcM/endpoints/receipt.json) · [Rank controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reachable-nodes-controls-UZ5U8rCi/controls.json) · [ZIP spelling evidence](#h1b-zip-filename-spelling)

### H1b ranked ZIP reader reconciliation

The ranked review joined the exact x42 ZIP row, header, contract and SQLite record to the current parent. Its verified scope is regular-member pathnames as reported by libarchive 3.8.11. The pinned ZIPs store `a\b` and `a/b` respectively. Info-ZIP lists distinct spellings. Libarchive, the direct C++ client and the emitted programs report `a/b` for both. The evidence covers the reader step of H051's supplied construction. Basename projection and stable deduplication are separate steps. [Fresh stage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-names-XXCwzNQt/stage/manifest.json) · [H051 replay](../replay-gaps/RESULTS.md#zip-requests-with-uncovered-prose)

The native rerun passed nine standalone cases and eighteen ordinary executions per catalog arm. Exact ZIP removal blocked the ZIP plan, and the TAR sibling still produced `["z","d/a.txt"]`. All four executable hashes, the contract and the behavioral receipts matched the historical stage. The fresh manifest differs in the planner hash recorded in `environment.json` and the corresponding test-receipt hash. All 19 file pins verified in each stage. [Spelling observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-names-XXCwzNQt/stage/spelling-observations.json) · [Ordinary and removal receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-names-XXCwzNQt/stage/integration.json)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
.build/v5-inventory --review-ranked-stages reachable_nodes \
  "$r/v5-queue-XXH5XMi9/stage/package" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  "$r/v5-reachable-nodes-direct-Vf0X3uoo/qualification/stage/manifest.json" 5e003782e2d438209bbdbae1a17f67a8f662a46109d1abbc960c68f608225cf5 \
  "$r/v5-zip-names-XXCwzNQt/stage/manifest.json" 5bd2536e11af2ea0b89c6948b0432f72da954abf4032a56e04441c44533aa6ac
```

Both complete ZIP stages led to the same next binding after 32 reviewed scopes. The verifier rejected the earlier stage without spelling evidence, a rehashed copy with changed central-directory evidence, a wrong parent, a wrong manifest digest and omission of the reachability predecessor. The registered reachability regression reproduced its full manifest. The language, harness and capability-gap checks passed. The active generation remained at the T0 hash. Next is x26 `basenames` for H051, using the retained MIT path header and a fixture that distinguishes basename projection from stable deduplication. [Ranked review](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-ranked-zip-controls-dOi9KeK3/accepted/fresh.json) · [Refusals](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-ranked-zip-controls-dOi9KeK3/refused) · [Reachability regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-ranked-reachability-regression-68IGoRM8/reachable/receipt.json)

### H1b lexical basename projection

The ranked worker matched x26 `basenames` to the exact row, header and callable in the reviewed MIT archive. Two sandboxed C++ processes agreed with an independent last-slash oracle on six fixed sequences and 35 constructed triples. The fixtures distinguish bare names, trailing separators, dot components, backslashes, exact case and Unicode spelling. They also cover empty input and embedded record bytes. [Fixtures](fixtures/basenames.json) · [Source and license evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-basenames-XXJYXr8J/stage/source.json) · [Direct observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-basenames-XXJYXr8J/stage/standalone.json)

Each catalog arm passed seven ordinary text-input cases and the two pinned ZIP witnesses for H051. The emitted projection-only program returned 15 names on the mixed ZIP, including repeated leaves. The full chain's separate `unique_lines` step reduced them to 10 exact names in first-occurrence order. Both chains returned an empty array on the directory-only ZIP. Removing exactly x26 blocked both the text and composed ZIP goals. The test uses supplied typed goals and does not measure fresh selection from English. [Integration and ablation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-basenames-XXJYXr8J/stage/integration.json) · [Pinned ZIP witnesses](../replay-gaps/RESULTS.md#zip-requests-with-uncovered-prose)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
.build/v5-inventory --qualify-basenames \
  "$r/v5-queue-XXH5XMi9/stage/package" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry "$r/v5-basenames-input-VPMDDmiX/sources.json" d429a5f87c7b9348594837bbcb6fdd757bfa96778216b2c98ad8946092037ea5
```

The clean repeat reproduced all 17 files and manifest SHA-256 `b05f22e66c16cb68dcadd0f5fe1fe718463ea09d6bcc79ca6e72120a44289bb2`. Both runs retained six executable digests and released their scratch programs. The shared parent-path worker reproduced its contract, behavioral receipts and program hashes under the newer planner pin. Language, harness and capability-gap checks passed. The active catalog remained at its T0 hash. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-basenames-XXAElxMo/stage/manifest.json) · [Parent-path regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-parent-paths-XX7c0LJJ/stage/manifest.json)

The ranked review accepted the stage after 32 preceding scopes. It rejected the parent projection that shares its header and a sequence that skips the ZIP reader scope. The next ranked binding is `field_text_length` for H048, where title length means Unicode code points. [Ranked review and controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-basenames-rank-controls-H1dtubY3/accepted.json)

### H1b Unicode code point counts

The worker qualified `field_text_length` for H048 using the retained C++ adapter, matching its source and table helper to Git, DuckDB's `LengthFun::GetFunctions` source unit to the signed Arch debug package, and the linked runtime to the signed binary package. Two fresh subprocesses reproduced six direct sequences, three failure cases and three distinct measurement controls. The valid UTF-8 cases preserve the positions, original fields, duplicate rows and encounter order. Precomposed é counted as one, decomposed e plus its combining mark counted as two, and the woman-technologist ZWJ sequence counted as three. The scope covers well-formed UTF-8. [Source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-field-text-length-direct-H1Nl0NWD/qualification/stage/source.json) · [Direct oracle](fixtures/field-text-length-client.cpp) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-field-text-length-direct-H1Nl0NWD/qualification/stage/standalone.json)

Two ordinary programs produced a TSV field count report and H048's longest decoded title per section. Each passed eight executions in each of the legacy, staged and explicit TSV-writer arms. The XML witnesses distinguished byte counts, UTF-16 code units and graphemes from code points. Earlier titles won code point ties, and the decoded text determined the length. Tested malformed XML and short TSV rows preserved both initial destination states. Exact binding removal blocked both plans with either output adapter. This qualification uses fixed typed goals. [Fixtures](fixtures/field-text-length.json) · [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-field-text-length-direct-H1Nl0NWD/qualification/stage/integration.json)

```sh
make .build/v5-harness
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
d=$(mktemp -d "$r/v5-field-text-length-replay-XXXXXXXX")
.build/v5-harness run v5/test-registry.json 6a792b7671c5b4f01c99b374ffcd18715592e812abb1eea3c6f562cae3819c12 \
  "$d/length" --test miner.detached_row.field_text_length
```

The registered run took 50.22 seconds and reproduced all 24 files and manifest SHA-256 `a7ecde7bb793567f630699a9fea9ee943db85605f5b705ceac54f753586c9638`. Both runs retained seven executable digests and released their scratch programs. The `report_fields` regression reproduced its behavioral receipts and program hashes. Its manifest reflects the newer planner pin. The language, harness and capability-gap checks passed. The regular package verifier rejected the detached schema, and the active catalog remained at its T0 hash. [Registered receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-field-text-length-harness-dE8giJwR/length/receipt.json) · [Report regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-report-fields-XXkhCoi0/stage/manifest.json)

Ranked review accepted the 34th pending binding in this frozen supplied-request list and returned a null next selection. It rejected a skipped basename scope and an extra stage after the final ranked binding. The list covers 40 bindings with supplied use, including six earlier dispositions. The next H1b task is to reconcile the scoped evidence against all 105 active binding rows in the frozen migration inventory and identify remaining qualification work. [Ranked review](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-field-text-length-rank-5yQGqseH/accepted.json) · [Migration inventory](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXZ54mW8/snapshot/summary.json)

### H1b reconciliation of all active binding rows

The native reconciliation verified all 105 exact active binding revisions against the frozen SQLite inventory and verified the cited package and detached stage hashes. Nine rows match contracts in the regular isolated stage. Another 36 have detached evidence on the same parent, including the 34 reviewed supplied-request scopes plus `filter_extension` and `parent_paths`. Of the 60 rows still needing current-parent evidence, 59 have no reviewed evidence in this reconciliation and `recursive_files` has verified evidence on the earlier parent. The report preserves each row's legacy version, evidence parent, contract digest, qualification scope, and recorded claim statuses where available. `write_tsv_lines` appears separately because it is a detached registration outside the 105 active rows. [Itemized reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXiJr6O6/report.json)

Thirteen of the 60 pending rows were selected in saved English interpretations. `recursive_files` has eight distinct saved requests and `nested_lists` has three. The other eleven each have one. These are observed selections in the saved interpretations. The report retains the supplied-recipe counts separately. The next qualification can rerun the recursive-reader worker on the current parent with its approved cached MIT source and existing fixture set. [Saved selection evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-replay-usage-XXhxnKda/usage.json) · [Recursive reader evidence](#h1b-recursive-directory-reader)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
.build/v5-inventory --reconcile-active-bindings \
  "$r/v5-queue-XXH5XMi9/stage/package" d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry "$r/v5-active-binding-input-1oT0QHhH/sources.json" 60df0fd30dbd6c2290e86320a0d472c565123f0bb51900e77a149f9baeff4e4b
```

Two fresh runs reproduced report SHA-256 `cfbea733600dd72e6a9fab2dfbf2039abcffaa0db81b811ace8e7ee1bc447cbf`. A separate read-only SQLite query matched all 105 revision IDs and the nine regular-stage rows. Five controls rejected a wrong registry pin, a skipped rank predecessor, earlier-parent evidence submitted as current, a sibling sharing the same header, and altered replay metadata naming a different component. The frozen ledger and active catalog kept their hashes. Language, harness and capability-gap regressions passed. [Repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXm06Zwt/report.json) · [Refusal controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-controls-xSbqLA3b)

### H1b recursive directory reader on the current parent

The existing qualifier reused the pinned MIT archive and verified the exact x23 binding. Both current-parent runs passed eight standalone cases and 16 ordinary executions per arm. They reproduced the contract, SQLite binding, all four program hashes, and the old behavioral receipts. Exact removal blocked the recursive plan while the shallow reader still passed both destination-state checks. The current manifest pins the new parent and planner version. [Current stage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recursive-files-XXve0VFr/stage/manifest.json) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recursive-files-XXFjw7NU/stage/manifest.json) · [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recursive-files-XXve0VFr/stage/integration.json)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
.build/v5-inventory --qualify-recursive-files "$pkg" "$pin" \
  --source-registry "$r/v5-recursive-files-XX1WSLM2/stage/sources.json" 4237aa418252c5a1f10ccf1dd1fcf364108c1a2cf42d6e60fe0ad0cdc67460c2
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-recursive-reconciliation-input-UqMBnLKv/sources.json" 4b3a583e5bb89e35234f39a51552fc793a4cad00f4a5b67498ff24244b5d9153
```

Both qualification runs reproduced all 15 file hashes and manifest SHA-256 `0d5b03335792b1d4ba6989ebcb51d9b1e09d58e3f093a2df80912c220ad8803d`. Both reconciliation runs reproduced report SHA-256 `c41471b948679ba1d2e6fdb42ff1b14b3009698264bd336a9aaec27629af48d0`. Only x23's evidence changed among the 105 binding rows. The report counts nine regular-stage bindings, 37 with current-parent detached evidence, and 59 pending. The verifier rejected the earlier receipt when submitted as current and reproduced the original reconciliation from its frozen registry. Language, harness and capability-gap checks passed. The active catalog kept its hash. [Reconciled report](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXHX5m4v/report.json) · [Earlier-parent control](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recursive-reconciliation-control-aTMg95JU/wrong-parent.stderr)

The next pending binding is x03 `nested_lists`, selected in three saved interpretations. Its retained `structure.hpp` matches the MIT project header at revision `a13caea`. Qualification should cover ordered JSON string arrays and preserve the archived refusal cases for nonempty telemetry object arrays. [Telemetry reader observations](../replay-gaps/RESULTS.md#telemetry-reader-and-output-format-controls-h033-h035-h038)

### H1b ordered JSON string-array reader

The native qualifier matched x03 `nested_lists` and its provider ABI to the pinned MIT project archive. It checked the project operation declaration, independent example, installed Qt6Core runtime digest, and retained dependency notices. Seventeen direct cases passed. The valid cases preserved empty groups, duplicates, order, Unicode escapes and embedded NUL. All four nonempty archived telemetry object arrays reproduced the expected refusal. Their shared empty array returned zero groups. These observations qualify the string-array reader's own domain. [Fixture and expectations](fixtures/nested-lists.json) · [Source evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-nested-lists-XXv1K9VG/stage/source.json) · [Standalone receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-nested-lists-XXv1K9VG/stage/standalone.json)

The ordinary `nested_lists → write_nested_lists` path passed 34 checks per catalog arm with identical binaries and observations. In the tested failure cases, a destination stayed absent or retained its sentinel. Exact x03 removal blocked the nested-list plan. The same-header named-collection sibling still passed both destination states. [Ordinary and removal receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-nested-lists-XXv1K9VG/stage/integration.json)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
.build/v5-inventory --qualify-nested-lists "$pkg" "$pin" \
  --source-registry "$r/v5-nested-lists-input-ENKRacmr/sources.json" 3b36d82559f265042879f59c54cd6bc0388160373b59e68e480c94a147f72bdb
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-nested-lists-reconciliation-input-eozk8JdW/sources.json" cb420cdbe8e5a528e3a08642cd9b470ff8e68888e8cae5e6daf861b9561684e9
```

Two qualification runs reproduced all 22 file pins and manifest SHA-256 `5f6f25e7d046196d521369519995cc8deee3cf01d3a6817bf155430a3ca53d03`. They retained four program hashes and released the scratch executables. Reconciliation changed only x03 among the 105 reviewed rows, yielding nine regular-stage bindings, 38 with current-parent detached evidence and 58 pending. Two reconciliation runs reproduced report SHA-256 `59249188fbfa514d4dfbc8c9def46edab4809a3223a270746c92b439d740db4d`. The verifier rejected changed telemetry fixture metadata and an attempt to credit the x03 stage to its named-list sibling. Language, harness and capability-gap checks passed. The active catalog kept its hash. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-nested-lists-XXCIN9Bx/stage/manifest.json) · [Updated reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXh8RHqO/report.json)

The next pending binding in the frozen usage ordering is x41 `archive_members_zip`, which appears in H052 and ties with ten other once-selected bindings. Its approved retained archive header and installed libarchive runtime are already available. Its all-entry behavior can be distinguished from x42's regular-member scope using the earlier archive witnesses. [Regular-member qualification](#h1b-zip-regular-member-names)

### H1b all-entry ZIP member pathnames

The native qualifier reused the retained MIT archive header, signed libarchive runtime and exact nine ZIP/TAR input fixtures used for x42. It matched x41 `archive_members_zip` to the archived `bricks::archives::names<>` declaration and the exact ZIP alias. Info-ZIP independently identified a directory and a symlink in the mixed archive. The x41 sequence included both entries and preserved the repeated regular pathname. In the archive containing only the directory and symlink, x41 returned both paths and x42 returned an empty list. [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-members-XXmdTfq9/stage/source.json) · [Entry types](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-members-XXmdTfq9/stage/entry-types.json)

All nine direct checks and 18 executions per catalog arm passed. Removing either exact ZIP binding stopped its own plan. The other binding still passed both destination states on the mixed and nonregular-only archives. The x41 TAR sibling remained available. A valid TAR also passed on the x41 ZIP port, and both stored separator spellings still produced the same slash pathname through libarchive. The output is the observed sequence of reported pathnames. [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-members-XXmdTfq9/stage/integration.json) · [Spelling observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-members-XXmdTfq9/stage/spelling-observations.json)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
.build/v5-inventory --qualify-archive-members "$pkg" "$pin" \
  --source-registry "$r/v5-zip-members-input-fU6LfmnC/sources.json" 2df8811bd678eedf5daf6e2fe08e5249b3ff05b251051c06ff0b2fe90fef657d
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-zip-members-reconciliation-input-30isSo9H/sources.json" 07fdc4d714dc73e343d7aaf756d944b65852c5a6b8d9fa9a95108f93d8aa7bbc
```

Both clean runs reproduced all 20 file pins and manifest SHA-256 `a019e8c57adaaf69093d3e2b555845ae7c7080508cf5ea37d50be4ccec4c29c7`. They retained six executable digests and released their scratch binaries. The regular-file regression reproduced its full historical manifest. Reconciliation updated only x41, yielding nine regular-stage bindings, 39 current-parent detached bindings and 57 pending among the 105 active legacy rows. Two reconciliations reproduced report SHA-256 `fb08bfb6f1c72830d006ba42971a5d073a016e6d72ea12eab0d618640a7a9424`. A rehashed TAR alias and changed spelling fixture metadata both received the expected refusals. Language, harness and capability-gap checks passed. The active catalog kept its hash. [Stage repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-members-XXeRnDZK/stage/manifest.json) · [Regular-file regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-names-XXWtCGbu/stage/manifest.json) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXJUe85X/report.json)

Next in the frozen usage ordering is `last_items` for H029. The approved sequence archive contains the retained `take_last` implementation and documented count selector. Its qualification can reuse the prefix-selection worker with an independent expected suffix, including zero and oversized counts. [Prefix-selector qualification](#h1b-ordered-prefix-selection)

### H1b ordered suffix selection

The shared sequence worker verified x18 `last_items`, the retained MIT header and provider ABI, and the `count:column` declaration. An independent reverse traversal matched all ten direct cases in two fresh processes. Zero produced an empty sequence, and exact-size, oversized and maximum-native counts returned all input records. The maximum count was tested directly on the 64-bit ABI. The tested suffixes preserved duplicates, encounter order, empty strings, UTF-8 and embedded NUL. [Frozen cases](fixtures/last-items.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-last-items-XXvE50jl/stage/standalone.json)

The ordinary programs passed 19 executions per catalog arm across counts zero, one, three, four and nine, with identical binaries. All five plans were blocked by exact suffix removal. The prefix sibling still emitted and passed its three probes. The planner rejected negative, fractional and missing counts. On the H029 witness the raw suffix gave `["north","dock","dock"]`, and the independently computed newest distinct sequence gave `["dock","north","west"]`. H029's full report requires the separate grouping and recency operations in its supplied construction. [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-last-items-XXvE50jl/stage/integration.json) · [H029 replay](../replay-gaps/RESULTS.md#effect-on-the-original-requests)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
.build/v5-inventory --qualify-last-items "$pkg" "$pin" \
  --source-registry "$r/v5-last-items-input-w9tSSR91/sources.json" bcc08c5366eac545bba88f1e84205ecee686bb8eecf613f28a33993ec2dc8c3b
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-last-items-reconciliation-input-EN5MHtEM/sources.json" 8d4befe6e6c95492952b96b67ddfc2a41a12cdf4deaacc9e589354cbffbc6baf
```

Both final runs reproduced all 17 staged file hashes and manifest SHA-256 `fa035f6268a9aa184b0869757be5023c0141137042f453b97ea22637023739ee`. They retained 12 program hashes and released their scratch executables. The prefix regression reproduced its full earlier manifest. Two reconciliation runs reproduced SHA-256 `ec376039d18b399c19255f888822d5d840b7e0099bcafdf53478de93cb79cd3e`, updating only x18 and recording nine regular-stage, 40 current-parent detached, and 56 pending bindings. The verifier refused prefix evidence submitted as suffix evidence and a changed priority pin. C++ language, harness and capability-gap checks passed. The active catalog kept its hash. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-last-items-XXuguqQE/stage/manifest.json) · [Prefix regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-first-items-XXA6ZjFX/stage/manifest.json) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXVqdOxZ/report.json)

The next pending binding is x15 `matching_lines`, selected in H016. Its retained `contains_text` implementation is in the same approved project archive. Literal substring selection can be checked against anchored prefix and case-folded alternatives.

### H1b literal substring selection

The native qualifier checked the exact x15 `matching_lines` binding, its `needle:text` port, the retained MIT header and ABI, and the pinned operation declaration. A separately pinned project example reproduced three duplicate matches. An independent C++ byte-sequence oracle passed all 11 direct cases in two fresh processes. The `.csv` case distinguished literal substring matching from prefix matching, regex evaluation and ASCII case folding. The direct client also covered embedded NUL and a newline in the needle. [Frozen fixtures](fixtures/matching-lines.json) · [Source and usage evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-matching-lines-XXobXqI7/stage/source.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-matching-lines-XXobXqI7/stage/standalone.json)

The ordinary `read_lines → matching_lines → write_texts` chain passed 11 checks per catalog arm with identical emitted source, binaries and results. Exact x15 removal blocked all six needle variants, and the remaining prefix sibling passed three probes. Three malformed argument forms were rejected. The `book` and `bank` cases pin selectors from the saved H016 interpretation. They also show why literal substring matching cannot implement H016's exact field checks and per-reference bank totals. This checkpoint qualifies the substring binding. H016's from-English outcome remains open. [Ordinary and removal evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-matching-lines-XXobXqI7/stage/integration.json) · [H016 replay](../replay-gaps/RESULTS.md#effect-on-the-original-requests)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
.build/v5-inventory --qualify-matching-lines "$pkg" "$pin" \
  --source-registry "$r/v5-matching-lines-input-JBMWoJjp/sources.json" daba5c6b8d397da68fba0c140e1e66d9205f4ddd7704d896010cb6b2b1d2190a
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-matching-lines-reconcile-input-I2M9VW8K/sources.json" d75ea4bcc7bd1122f5e045137990b62031d392134108d405c27c8d0181382914
```

Both clean runs verified all 17 file pins and reproduced manifest SHA-256 `1a9e37d71aaae5eef21a0feeef3af70ab066fa8a3fb363d60f0847b72e62fd4d`. They recorded 14 executable hashes before releasing the scratch binaries. The older extension filter reproduced its ordinary results, contract and binary hashes. Its environment receipt and dependent manifest hash changed with the newer planner binary. Language, harness and capability-gap checks passed. The verifier rejected a sibling's evidence submitted as x15, a changed H016 pin and direct intake through the regular package route. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-matching-lines-XXoCeiw0/stage/manifest.json) · [Extension regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-filter-extension-XXniD4TY/stage/manifest.json) · [Refusal controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-matching-lines-controls-q3aSsIb7)

Both reconciliations reproduced report SHA-256 `155dfee39e08556c969872676ffa74939346e2c4991e1b71ba2c26f4b2c93d0b`. Only x15 changed among 105 active legacy bindings. Nine have regular-stage evidence, 41 have current-parent detached evidence and 55 remain pending. The active generation kept its hash. Next in the saved-use ordering is x01 `named_lists` for H037. Its review should distinguish named JSON string lists from the qualified anonymous nested-list reader and record what H037's telemetry requires. [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XX78b9bd/report.json) · [H037 replay](../replay-gaps/RESULTS.md#named-lists-and-sensor-histories-h037)

### H1b named JSON string lists

The shared reader worker matched x01 `named_lists` and its parameter-free binding to the pinned MIT template instantiation, provider ABI and Qt6Core runtime. The direct C++ client and independent JSON parser passed 19 cases in two fresh processes per case. The five successful cases preserved list order, repeated and empty values, empty names, and embedded NUL in names and values. Composed and decomposed Unicode names remained distinct. In the duplicate-name probe, Qt kept the later value after decoding the name. That observation is specific to the pinned runtime. [Frozen fixtures](fixtures/named-lists.json) · [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-named-lists-XXL6Js1h/stage/source.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-named-lists-XXL6Js1h/stage/standalone.json)

The ordinary `named_lists → write_named_lists` chain passed all 38 checks per catalog arm with identical source and binaries. Exact x01 removal stopped that chain. The remaining nested-list reader decoded an anonymous array, and the named-set reader collapsed the repeated item in the exact same archived object. All five H037 telemetry arrays, including the empty array, returned `Expected an object` in the direct client. Their emitted equivalents failed before creating or replacing the destination. The saved H037 interpretation selected x01 for both plain-text outputs. The supplied row route still accounts for the temperature tests, grouping and text delivery. [Ordinary and removal receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-named-lists-XXL6Js1h/stage/integration.json) · [Pinned H037 interpretation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-named-lists-XXL6Js1h/stage/saved-interpretation.json) · [H037 replay](../replay-gaps/RESULTS.md#named-lists-and-sensor-histories-h037)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
.build/v5-inventory --qualify-named-lists "$pkg" "$pin" \
  --source-registry "$r/v5-named-lists-input-MW2TIAnx/sources.json" f3df583ff08b93a97ef37a8369fad8d7cf45f9f137393151d646576c21e7d8a1
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-named-lists-reconcile-input-swqRMCha/sources.json" 0d615934d10b865fac0328c8624848a194cfe2cf91d899534c83ba4b248ad095
```

Two clean runs reproduced all 23 file pins and manifest SHA-256 `d0f0b6a437f096208c17fc703f72cc8445f95f145debe3373e23e69c3c896c21`. Each recorded five executable hashes and released its scratch binaries. The x03 regression reproduced its prior manifest byte for byte. Language, harness and capability-gap checks passed. The intake controls rejected a same-header sibling receipt, a changed interpretation pin and direct use of the detached stage as a regular package. Both reconciliations reproduced report SHA-256 `6caaf8f698c1bede649cdbd2c9553178ad60992ce4ccb9a21d7a8086326ad868`. Only x01 changed among 105 active bindings. Nine have regular-stage evidence, 42 have current-parent detached evidence and 54 remain pending. The active generation kept its hash. Next in the saved-use ordering is x02 `named_sets` for H096. Its duplicate collapse and rejection of booking-object arrays can be tested from the same approved archive and the pinned booking replay. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-named-lists-XX3EJbYC/stage/manifest.json) · [x03 regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-nested-lists-XXasjh25/stage/manifest.json) · [Intake controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-named-lists-controls-LX4Oq47i) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XX92NUxm/report.json)

### H1b named JSON string sets

The collection reader worker matched the exact x02 `named_sets` binding to the retained MIT source, provider ABI and pinned Qt6Core runtime. A direct C++ client and independent parse, sort and duplicate-removal oracle passed 20 cases in two fresh processes per case. Each named set retained one copy of each exact string and preserved empty sets, Unicode distinctions and embedded NUL. Cycles, self-references and undeclared labels survived reading. Consumers that need a valid dependency graph must establish that property separately. All five H096 booking arrays, including the empty array, raised `Expected an object`. [Frozen fixtures](fixtures/named-sets.json) · [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-named-sets-XXLEXxJ4/stage/source.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-named-sets-XXLEXxJ4/stage/standalone.json)

The ordinary `named_sets → write_named_sets` chain passed 40 checks per catalog arm with identical source and binaries. Read failures left destinations absent or preserved their sentinels. Exact removal blocked the explicit `named_sets` outcome. The remaining `named_lists` binding kept both copies of the duplicate on the same JSON object. The separate `read_named_sets` registration of the same callable and ports still fed `schedule` for `parallel_layers`. It emitted two waves on the prerequisite input and rejected the booking array under both destination conditions. The initial control used the implementation ID `schedule` as its goal and produced no plan. The sealed reruns use the declared `parallel_layers` outcome. Both saved H096 roles still select a shape that rejects their input. The supplied row route establishes the booking-state predicates and report output. [Ordinary and removal receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-named-sets-XXLEXxJ4/stage/integration.json) · [H096 interpretation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-named-sets-XXLEXxJ4/stage/saved-interpretation.json) · [Booking replay](../replay-gaps/RESULTS.md#prerequisite-graphs-and-booking-states-h096)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
.build/v5-inventory --qualify-named-sets "$pkg" "$pin" \
  --source-registry "$r/v5-named-sets-input-kzPZjqAn/sources.json" bb5d85e34e0fbd55a463a808a2a890a3a311c61fecc99fa4472f045cfeb3f691
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-named-sets-reconcile-input-mNn5oRSA/sources.json" 84f4eac7a12102ca6b1e284d8bb4e353c1f0fa37fcaed05186d07315cae30bf7
```

Two clean runs reproduced all 23 file pins and manifest SHA-256 `1e63b177842aaf593acfd369ff849ede9ae5d71a9c0a0441dd6b4adf8ee55936`. Each recorded five executable hashes and released scratch binaries. Both earlier collection reader manifests reproduced byte for byte. Language, harness and capability-gap checks passed. The intake controls rejected an x01 receipt submitted as x02, a changed booking-replay pin and direct intake of the detached stage as a regular package. Two reconciliations reproduced SHA-256 `f5ebe0bd310e940d069bbdf0f0174d0ec9819d393a9cd7a2b414ec896d65d7c5`. Only the `named_sets` binding changed among 105 active bindings. Nine have regular-stage evidence, 43 have current-parent detached evidence and 53 remain pending. The active generation kept its hash. The next binding is x09 `read_lines`, using the already approved `text_ops.hpp` archive. Its remaining checks include byte-preserving LF splitting and exact removal with same-component writer evidence. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-named-sets-XXVIEvDV/stage/manifest.json) · [Intake controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-named-sets-controls-6hzSPLJv) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXPMemGd/report.json)

### H1b byte-preserving plain-text line reader

The x09 `read_lines` binding matched the approved MIT text-operations archive, provider types and a separately pinned upstream registration. The direct C++ client and independent byte splitter passed 13 cases in two processes per case. LF split records, consecutive delimiters retained empty records, and an unterminated tail was returned. A final LF added no extra record. The tested reads preserved CR, BOM, embedded NUL, invalid UTF-8, order and duplicates. A missing path raised `Cannot open text`, and a directory path raised `Read error` on the pinned environment. [Frozen fixtures](fixtures/read-lines.json) · [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-read-lines-XXGYMeD0/stage/source.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-read-lines-XXGYMeD0/stage/standalone.json)

The emitted `read_lines → sort_lines → write_lines` programs passed 26 checks per catalog arm with identical generated source, binaries and results. Both input failures preserved an existing destination or left it absent. Exact removal opened only the `in:text/plain → strings` conversion and kept the sorter and writer. The exact writer still emitted JSON object keys as LF-delimited bytes in both destination states. Both saved H016 branches used the qualified reader and still had a separate TSV output conversion gap. H016 also requires the field predicates and per-reference bank totals tested by the supplied row route. [Ordinary and removal receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-read-lines-XXGYMeD0/stage/integration.json) · [H016 saved use](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-read-lines-XXGYMeD0/stage/saved-use.json) · [H016 replay](../replay-gaps/RESULTS.md#effect-on-the-original-requests)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
.build/v5-inventory --qualify-read-lines "$pkg" "$pin" \
  --source-registry "$r/v5-read-lines-input-gj8b6b1R/sources.json" e2aa8a1f1a07ba61e5789c315e01c5365f468c6faeb91b5a92433160b0aa7f2a
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-read-lines-reconcile-input-E9O7lN5Q/sources.json" b081933eae3c532464550e39a0f8dea87b89a31338723d08bb37226183927554
```

Two clean runs reproduced all 17 file pins and manifest SHA-256 `9f96dcae0c9b6e6744ed9b3c4c7944858b3585652b5c10bad3411f7157e064e6`. Each recorded four executable hashes and released scratch. The existing writer reproduced its contract, program hashes and behavioral receipts. Its environment receipt and dependent manifest hash reflect the newer planner binary. Language, harness and capability-gap checks passed. The verifier rejected the writer receipt submitted as the reader, a changed H016 emission pin and direct intake as a regular catalog package. Both reconciliations reproduced SHA-256 `76bc968997f6fdf20e259d927d56cdc0048325ddf845300dfed52b6f742764ab`. Only `read_lines` changed among 105 bindings. Nine have regular-stage evidence, 44 have current-parent detached evidence and 52 remain pending. The active generation kept its hash. The next pending binding is d82 `schedule` for H085. Its retained header matches the project-owned MIT source at `6ba6c92`. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-read-lines-XXgeqDnP/stage/manifest.json) · [Writer regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-writer-XXx2DX8Z/stage/manifest.json) · [Intake controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-read-lines-controls-ALCkKjtI) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXY9qLrq/report.json)

### H1b dependency scheduling in ready waves

The d82 `schedule` binding matched the project-owned MIT header and upstream registration at `6ba6c92`. The retained code was compiled unchanged. An independent readiness scan and compiled C++ client passed 13 cases in two processes per case. The positive cases checked simultaneous wave boundaries, sorted names, disconnected nodes, repeated JSON prerequisites, empty input, and exact Unicode and NUL labels. The negative cases reproduced unknown-prerequisite and cycle errors, including a cycle after independent work could have run. [Frozen fixtures](fixtures/schedule.json) · [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-schedule-XXn87VHp/stage/source.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-schedule-XXn87VHp/stage/standalone.json)

The emitted `read_named_sets → schedule → write_nested_lists` chain passed 26 checks per catalog arm with identical source, binaries and results. Failures preserved an existing destination or left it absent. Removing d82 stopped `parallel_layers`, and the independent named-set round trip still passed. The fresh plan for H085's saved interpretation reproduced the original TSV-to-prerequisites gap and uncovered reachability requirements. The pinned replay scored the saved route 0/5 and the supplied reachability route 5/5. [Ordinary and removal receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-schedule-XXn87VHp/stage/integration.json) · [H085 saved-use receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-schedule-XXn87VHp/stage/saved-use.json) · [H085 replay](../replay-gaps/RESULTS.md#a-scheduling-input-gap-in-a-reachability-request-h085-h086)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
.build/v5-inventory --qualify-schedule "$pkg" "$pin" \
  --source-registry "$r/v5-schedule-input-vkOowIfT/sources.json" 4569f69c4a7afdb7a10a85d7e98f74e514c687a003cb5bff9e4218ffcf0d526c
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-schedule-reconcile-input-gezbE41a/sources.json" 16c48214e345ee81d53866521e914576a7ee12ea1604b2d40843f5643fe001cb
```

Two clean runs reproduced all 16 file pins and manifest SHA-256 `9a22b29f56b8f5126cd87cdbd3643046977868b4dc41111ef85d06f32e13f05e`. Each retained four executable hashes and released scratch. The named-set regression reproduced its previous manifest byte for byte after the JSON probe helper moved. Language, harness and capability-gap checks passed. The verifier rejected the graph reader's receipt submitted as the scheduler, a changed H085 interpretation pin and direct package intake of the detached stage. Both reconciliations reproduced SHA-256 `ffd53c1406dce787a92b4e007de3cca8b2d192850fe6686ad01424919b5bf186`. Only `schedule` changed among 105 active bindings. Nine have regular-stage evidence, 45 have current-parent detached evidence and 51 remain pending. The active generation kept its hash. Next is x38 `text_column` for H029. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-schedule-XXIUTHhm/stage/manifest.json) · [Intake controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-schedule-controls-XCt4h5JT) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXyYDGWD/report.json)

#### One-time parallel preflight

While the scheduler's final qualification ran, one subagent independently traced x38 and repeated five successful direct probes and eleven refusal cases. The paired window ran about 3m52s from launch through verification of the preflight receipt. The scheduler's parallel phase reached its final regression receipt in about 2m02s, and the preflight took 3m22s from scratch creation to sealing. Running those two phases back to back gives an estimated 5m24s before handoff review. This estimate uses the observed phase durations. A matched serial run and total token usage are unavailable.

Parent review covered roughly 1m17s of wall time, including overlap with receipt preparation. It rechecked the project header bytes, current SQLite archive signature and installed header, repeated fixture bytes and output, and the complete seal. The subagent corrected one initial runtime assumption. The earlier SQLite 3.53.3 approval establishes lineage, while the installed runtime is the separately verified 3.54.1 package. No implementation edits came from the preflight. The next qualifier still needs a frozen registry job and ordinary emission with exact removal. Its ordering claim should cover unshadowed `rowid` tables, as the probe showed that a user-defined `rowid` column changes the ordering key. [Preflight receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-text-column-preflight-s9ydsk6B/preflight.json) · [Test proposal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-text-column-preflight-s9ydsk6B/preflight.md)

### H1b read-only SQLite text-column projection

The x38 `text_column` binding matched the approved MIT header and archived operation declaration. The qualifier reverified the signed SQLite 3.54.1 and Qt6Core packages against installed bytes and matched the direct client's linked SQLite library. It preserved the pinned project example and independently reran the preflight database through 17 direct cases in two fresh processes each. The six successful cases covered signed rowid order, duplicates, quoted identifiers, an empty table, and empty and NUL-containing text. The shadowed-`rowid` control showed that SQLite orders by the user column when it shares that name. The hidden-rowid claim therefore covers unshadowed rowid tables. [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-text-column-XXAGgXXp/stage/source.json) · [Frozen fixtures](fixtures/text-column.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-text-column-XXAGgXXp/stage/standalone.json)

The emitted `text_column → write_texts` chain passed 18 checks per catalog arm across seven selector pairs. Both arms produced the same binaries and results. The tested input failures left the database and both destination states unchanged. Removing x38 blocked all seven selector pairs, while `database_tables → write_texts` still passed in both destination states. Three malformed planner parameter forms were refused. The harness's first run expected the specialized ID from H029's multi-operation plan. The clean reruns checked the ordinary single-outcome binding and verified the specialized ID separately in the saved H029 replay. That replay still has a TSV sink gap and uncovered distinct-recency requirements. [Ordinary and removal receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-text-column-XXAGgXXp/stage/integration.json) · [H029 saved-use receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-text-column-XXAGgXXp/stage/saved-use.json) · [H029 replay](../replay-gaps/RESULTS.md#effect-on-the-original-requests)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
d=$(mktemp -d "$r/v5-text-column-reproduction-XXXXXXXX")
mkdir -m 700 "$d/gpg" "$d/scratch"
TMPDIR="$d/scratch" GNUPGHOME="$d/gpg" LC_ALL=C \
  .build/v5-inventory --qualify-text-column "$pkg" "$pin" \
  --source-registry "$r/v5-text-column-input-64YlNlqB/sources.json" c253c6e353a89fb4d3b541626267920866e5cf6d40f53cde9a976bd92cfe50f3
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-text-column-reconcile-input-LQ8gudxx/sources.json" 31d53fc8134bb4af45a13651af0d4fceabd20a7309e40eeac70aa87ba2131324
```

Two clean runs reproduced all 27 file pins and manifest SHA-256 `d47cc2bb50439805fdc18df46426587080ca2065dd90edad5f4908a97add5123`. Each recorded 16 executable hashes and released scratch. Language, harness and capability-gap checks passed. The verifier rejected unrelated reader evidence, a changed preflight pin and direct intake of the detached stage as a regular package. Both reconciliations reproduced SHA-256 `2e6caa77cd8a09e03b054f6e2a6ddc02bf7c6212e51ac2e62d522a59809b27be`. Only x38 changed among 105 active bindings. Nine have regular-stage evidence, 46 have current-parent detached evidence and 50 remain pending. The active generation kept its hash. Next is j85 `write_nested_lists` for H085 using the already reviewed `structure.hpp` archive. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-text-column-XXg3qesy/stage/manifest.json) · [Intake controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-text-column-controls-eSLZ4Y62) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXAkNpye/report.json)

### H1b nested JSON writer

The exact j85 `write_nested_lists` binding matched the reviewed MIT source, ABI and upstream registration. The direct C++ client passed 16 case and destination-state checks in two fresh processes each. It preserved group and member order, duplicates, empty groups, NUL and escaped controls on valid text. An independent parser checked the resulting JSON. The direct malformed-byte probe returned U+FFFD for each of two invalid bytes on pinned Qt6Core. Lossless round trips are therefore qualified for valid UTF-8. The direct missing-parent, directory and eight-byte file-limit probes all returned `JSON write failed`. The file-limit probe preserved the existing sentinel and left the absent destination absent. [Frozen fixtures](fixtures/write-nested-lists.json) · [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-nested-lists-XXy1MTYl/stage/source.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-nested-lists-XXy1MTYl/stage/standalone.json)

The ordinary nested-list round trip passed 14 checks per catalog arm, and `read_named_sets → schedule → write_nested_lists` passed eight. Both matched their active and staged binaries and results. Exact j85 removal left one `layers → out:application/json` hole in each pipeline. The remaining named-list writer on the same component still passed both destination states. The qualifier reverified the pinned d82 schedule evidence, and H085's saved plan again selected the writer with a separate TSV-to-prerequisites input gap. H085 asks for downstream reachability and a flat output, so this writer qualification leaves that interpretation issue open. [Ordinary and removal receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-nested-lists-XXy1MTYl/stage/integration.json) · [H085 saved-use receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-nested-lists-XXy1MTYl/stage/saved-use.json) · [H085 replay](../replay-gaps/RESULTS.md#a-scheduling-input-gap-in-a-reachability-request-h085-h086)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
.build/v5-inventory --qualify-nested-writer "$pkg" "$pin" \
  --source-registry "$r/v5-write-nested-lists-input-TV2dblIc/sources.json" 62e9f6f7bb19a33b7b3a6ce262fbb318bca8e3eafa2cf77ce72050dd0e7facdd
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-write-nested-lists-reconcile-input-U6Y2pdcM/sources.json" 62c314866c12d740cc76384447acbd270a393356c60543f5bc3db2cfe9ccb170
```

Two clean runs reproduced all 23 file pins and manifest SHA-256 `ea444d243ad716761a96e2d01a337dd2e685dd3123fac5d350acd3ac02699972`. Each recorded six executable hashes and released scratch programs. The scheduler and named-set regressions reproduced their earlier manifests byte for byte. Language, harness and capability-gap checks passed. Intake refused a scheduler receipt submitted as writer evidence, a changed predecessor pin and use of the detached package in the regular intake. Both reconciliations reproduced SHA-256 `5f0af5412642ad755e4ce1cd963bee2e5e06590a079561bccb17ca60df4cb577`. Only `write_nested_lists` changed among 105 bindings. Nine have regular-stage evidence, 47 have current-parent detached evidence and 49 remain pending. The active catalog kept its hash. Next is x08 `xml_attributes` for H047. The retained `structure.hpp` archive and local pugixml package provide the inputs for a separate attribute-name qualification. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-nested-lists-XX085R1a/stage/manifest.json) · [Intake controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-nested-lists-controls-FMCOZ59l) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXUnJYHY/report.json)

### H1b XPath-selected XML attribute names

The x08 `xml_attributes` binding matched the reviewed MIT source and archived example. The qualifier verified the signed pugixml package, checked the installed header and library bytes, and matched the linked client to pugixml 1.16. Fourteen direct cases passed in two fresh processes each. Reversed union operands still yielded document order. Each element's attributes kept their source order, including qualified spellings and repetitions across elements. Attribute-only and text-node selectors yielded empty sequences in the tests. Missing, empty and malformed XML failed, as did malformed and scalar XPath. The direct NUL probe showed truncation at the first NUL, so the ordinary claim covers NUL-free selectors. [Frozen fixtures](fixtures/xml-attributes.json) · [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-attributes-XXNtRQvL/stage/source.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-attributes-XXNtRQvL/stage/standalone.json)

The emitted `xml_attributes → write_texts` chain passed 20 checks per catalog arm across six selectors. Both arms matched their binaries and results. Tested read and XPath failures preserved both destination states. Exact removal stopped all six trials, while the separate `xml_text` binding still returned the selected state values. Both saved H047 roles reproduced five uncovered requirements with no typed port gaps. The attribute-name fixture confirms the lost information in that interpretation. The requested state and section grouping needs attribute values and further operations. The earlier supplied H047 route remains the evidence for the complete request. [Ordinary and removal receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-attributes-XXNtRQvL/stage/integration.json) · [H047 saved-use receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-attributes-XXNtRQvL/stage/saved-use.json) · [H047 supplied replay](../replay-gaps/RESULTS.md#inventory-and-publishing-close-the-prose-obligation-cohort)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
d=$(mktemp -d "$r/v5-xml-attributes-reproduction-XXXXXXXX")
mkdir -m 700 "$d/gpg" "$d/scratch"
TMPDIR="$d/scratch" GNUPGHOME="$d/gpg" LC_ALL=C \
  .build/v5-inventory --qualify-xml-attributes "$pkg" "$pin" \
  --source-registry "$r/v5-xml-attributes-input-QmnSjSbM/sources.json" 0391b2c372f02cd694df9a6ac5f4c3fb7e6f5411c15781f70c849e4881ce1c86
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-xml-attributes-reconcile-input-QbS3FXid/sources.json" 42f2e3ff74cea2a19ec5d72f9832cb59786e9beaceaf34e8a86e47f34ef189e0
```

Two clean runs reproduced all 24 file pins and manifest SHA-256 `57d6212dc1257bc88415cdc0e2f6c1b2fc63b5a84da1656b0f9084e56fe41279`. Each recorded 14 executable hashes and released scratch. The nested writer reproduced its previous manifest byte for byte. Language, harness and capability-gap checks passed. Intake refused same-header writer evidence, a changed runtime pin and detached evidence submitted to the regular intake. Both reconciliations reproduced SHA-256 `a507b6fd34d578eb71c43833c78b52b768cc3999ea1deeb4a8db36a824e958bc`. Only x08 changed among 105 bindings. Nine have regular-stage evidence, 48 have current-parent detached evidence and 48 remain pending. The active generation kept its hash. Next is x06 `xml_text` for H041. The same retained archive and pinned runtime support qualification of exact text and attribute-value extraction. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-attributes-XXvFCzUM/stage/manifest.json) · [Intake controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-attributes-controls-zz5gj0U5) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXmSEGMB/report.json)

### H1b XPath-selected XML text and values

The shared XML qualifier matched x06 `xml_text` against the retained MIT header and archived example. It reverified the signed pugixml 1.16 package and the linked client using the pinned x08 source receipt. Fourteen direct cases passed twice each. They checked document order, duplicate values, entity decoding, empty results, the first direct text chunk of a mixed-content element, CDATA and XML newline normalization. The direct NUL probe again stopped at the first NUL. The ordinary claim covers NUL-free XPath. The first test client stopped on an unhandled `runtime_error` for missing XML. The clean reruns captured the actual exception and verified all five refusals. [Frozen fixtures](fixtures/xml-text.json) · [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-text-XXEob1En/stage/source.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-text-XXEob1En/stage/standalone.json)

The emitted `xml_text → write_texts` chain passed 22 checks per catalog arm across six selectors. Both arms matched their binaries and results. Input and XPath failures preserved the destination state. Exact removal stopped all six selector trials while `xml_attributes` still returned the archive's attribute names. The saved H041 plan retained one uncovered requirement with no typed gap. Its XPath produced `["Shared & Name","Twin","Shared & Name","twin"]` on the witness. The supplied `xml_text → unique_lines → write_texts` chain produced `["Shared & Name","Twin","twin"]` in both destination states, confirming that first-occurrence exact deduplication is a separate step. [Ordinary and removal receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-text-XXEob1En/stage/integration.json) · [H041 saved-use and deduplication control](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-text-XXEob1En/stage/saved-use.json)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
d=$(mktemp -d "$r/v5-xml-text-reproduction-XXXXXXXX")
mkdir -m 700 "$d/gpg" "$d/scratch"
TMPDIR="$d/scratch" GNUPGHOME="$d/gpg" LC_ALL=C \
  .build/v5-inventory --qualify-xml-text "$pkg" "$pin" \
  --source-registry "$r/v5-xml-text-input-xZdb4q90/sources.json" 69b997b68296f43903c756cbde9fdfa7c47fe66c79289694dfbb7640ed0ef823
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-xml-text-reconcile-input-kSJcAl8Q/sources.json" 1673c50226667062e74b66d81841d68e6ae703530a40e07fe5e6d341780dc916
```

Two clean runs reproduced all 24 file pins and manifest SHA-256 `013b290e8cae6888658f90af336d2a8f55a9f3822edce92a3e7d5d9016d1ef1c`. Each recorded 15 executable hashes and released scratch. The x08 regression reproduced its earlier manifest byte for byte. Language, harness and capability-gap checks passed. Intake rejected same-header sibling evidence, a changed runtime predecessor and direct intake as a regular package. Reconciliation reproduced SHA-256 `157f52b68d39da5dbabcdd33c537267c0e92fb983df282b8cc382b32fa850c83`. Only x06 changed among 105 bindings. Nine have regular-stage evidence, 49 have current-parent detached evidence and 47 remain pending. The saved-interpretation priority queue is empty and the active generation kept its hash. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-text-XX89m8eP/stage/manifest.json) · [Intake controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-text-controls-g4sz0KYv) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXIXuCRO/report.json)

For the remaining H1b inventory, the next candidate is `read_named_sets`. Its raw row matches the already qualified `named_sets` row after removing the binding ID and outcome label, and it is used by both verified dependency-wave compositions. Reuse the implementation evidence and check its exact conversion role and removal before reconciling its separate binding record. Count the executable capability once. [Named-set qualification](#h1b-named-json-string-sets) · [Scheduler qualification](#h1b-dependency-scheduling-in-ready-waves) · [Nested writer qualification](#h1b-nested-json-writer)

### H1b named prerequisite reader alias

The x02 `read_named_sets` conversion shares the retained MIT implementation, dependency closure, structural ports and direct evidence of `named_sets`. Its distinct logical binding ID and null effect identify the input conversion in the planner. Detached intake verifies the pinned canonical manifest, the exact row difference and byte identity of the contract and direct evidence. The ledger records both binding IDs and links them to one executable capability. [Source and alias proof](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-read-named-sets-XXqUTRRz/stage/source.json) · [Canonical contract](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-named-sets-XXLEXxJ4/stage/contract.json)

The ordinary `read_named_sets → schedule → write_nested_lists` program passed eight checks per catalog arm. The four pinned cases cover ready waves with repeated dependencies, an empty graph, a cycle and an eight-byte output limit, each against absent and existing destinations. Active and staged binaries and results matched the earlier writer trial. Removing the exact alias left one JSON-to-prerequisites gap with the scheduler and sink still present. The separate `named_sets → write_named_sets` route passed its archived duplicate-and-empty-set example in both destination states. [Fixtures](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-read-named-sets-XXqUTRRz/stage/alias-fixtures.json) · [Ordinary and removal receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-read-named-sets-XXqUTRRz/stage/integration.json)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
d=$(mktemp -d "$r/v5-read-named-sets-reproduction-XXXXXXXX")
mkdir -m 700 "$d/scratch"
TMPDIR="$d/scratch" LC_ALL=C .build/v5-inventory --qualify-read-named-sets "$pkg" "$pin" \
  --source-registry "$r/v5-read-named-sets-input-x57rXBik/sources.json" f66085c346f558af2b7399e10394ccb9faeaffc4bbda7eb381fce78ce6126447
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-read-named-sets-reconcile-input-dNu3EF7u/sources.json" 4c65c182b6493611334a4ded3fe160707e489723c8779abf158f9d2c710217ca
```

Two clean runs reproduced all 24 files and manifest SHA-256 `840c8f8065ba0c1ec3f310949f132b1e091dfaaeb6eb967cff50173abaa1a6a6`. Each recorded three program hashes and released the scratch executables. Intake refused the canonical receipt substituted for the alias, a rehashed scope pointing to the named-list reader, altered direct evidence with updated hashes and use of the alias stage as a regular package. The canonical reader reproduced its earlier manifest byte for byte. The language, harness and capability-gap checks passed. Both reconciliations reproduced SHA-256 `512b65894da3c132204589c181502ddd5f142865e186b495cbc8cebc70ee56b9`. Only `read_named_sets` changed among 105 bindings. Nine have regular-stage evidence, 50 have current-parent detached evidence and 46 remain pending. The active catalog kept its hash. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-read-named-sets-XXwUBX8m/stage/manifest.json) · [Intake controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-read-named-sets-controls-Tq2gcLYk) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXDZt2K3/report.json)

Next is the retained j85 `write_named_lists` binding. It survived the nested-writer removal trial and supports the qualified named-list reader. Use a direct map-of-vectors client to check order, duplicates, empty vectors and file effects, then remove the exact sink from the ordinary round trip. [Previous named-writer observation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-nested-lists-XXy1MTYl/stage/integration.json)

### H1b named JSON string-list writer

The j85 `write_named_lists` binding uses the retained MIT `save_named` specialization for a map of string keys to string vectors. The shared writer qualifier verified the upstream registration, archived example, original headers, notices and pinned x01 reader evidence. The independent C++ client passed 14 case and destination-state checks in two fresh processes each. Parsed results preserved list order, repetitions, empty lists and tested UTF-8 including NUL. The invalid-byte fixture showed two malformed keys collapsing to U+FFFD, with the later entry replacing the earlier one. The lossless claim covers valid UTF-8 keys and values. Missing-parent, directory-target and eight-byte file-limit failures preserved the tested file trees. [Frozen fixtures](fixtures/write-named-lists.json) · [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-named-lists-XXrdu08g/stage/source.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-named-lists-XXrdu08g/stage/standalone.json)

The ordinary `named_lists → write_named_lists` program passed 12 checks per catalog arm with identical binaries and results. Exact removal left the x01 reader and one `named_lists → out:application/json` sink gap. Both destination states still passed through the named-set and nested-list siblings. On the same archived input the set route emitted one copy of the repeated value, while the list route emitted both. The SQLite row preserves the exact ABI, null effect and contract digest. [Ordinary and removal receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-named-lists-XXrdu08g/stage/integration.json) · [Exact binding record](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-named-lists-XXrdu08g/stage/payload.json)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
d=$(mktemp -d "$r/v5-write-named-lists-reproduction-XXXXXXXX")
mkdir -m 700 "$d/scratch"
TMPDIR="$d/scratch" LC_ALL=C .build/v5-inventory --qualify-named-writer "$pkg" "$pin" \
  --source-registry "$r/v5-write-named-lists-input-OsE0iL7w/sources.json" 0dcf90a02ef1328926633c7e62858ffb55f5807c87c206912954d2165795bcd5
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-write-named-lists-reconcile-input-LHNWDACg/sources.json" 5475850cfb739f2653aa1eb535ef5faa9abcc2eea251c3583bb589e1d6f9a30c
```

Two clean runs reproduced all 22 files and manifest SHA-256 `2dec43593950da944d305a3d66ef16e1e147cdacac81ce572e96c98ac9779543`. Each recorded five program hashes and released the scratch executables. The nested writer reproduced its earlier manifest byte for byte. Intake refused the same-component sibling, a rehashed contract with the wrong source port and submission to regular intake. Language, harness and capability-gap checks passed. Two reconciliations reproduced SHA-256 `b66691f63fa266a26487eb7435106c14b6fd9bc2e3c1c85f64987539139fbb82`. Only `write_named_lists` changed among 105 bindings. Nine have regular-stage evidence, 51 have current-parent detached evidence and 45 remain pending. The active catalog kept its hash. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-named-lists-XXIuqY5W/stage/manifest.json) · [Intake controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-named-lists-controls-9AhoWgDf) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXvFnL8p/report.json)

Next is j85 `write_named_sets`, with its own prerequisites-to-JSON binding and graph-map specialization. Use a direct map-of-sets probe to separate writer serialization from reader deduplication, then verify scoped removal from the ordinary named-set round trip. [Named-set reader evidence](#h1b-named-json-string-sets)

### H1b named JSON string-set writer

The j85 `write_named_sets` binding uses the retained MIT `save_named<brick_data::Graph>` specialization. The qualifier verified the original headers and notices, registration, archived example and pinned x02 reader evidence. A direct C++ client passed 18 case and destination-state checks in two fresh processes apiece. The client supplied unique elements, including an unsorted fixture, and verified set iteration order and unchanged inputs. A map with a self-cycle and a reference to an absent key serialized successfully. The malformed UTF-8 probe showed two raw keys collapsing to one U+FFFD key and two distinct raw set members serializing as repeated U+FFFD strings. Preservation claims cover the tested valid UTF-8 domain. Missing-parent, directory-target and file-limit failures preserved the tested file trees. [Frozen fixtures](fixtures/write-named-sets.json) · [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-named-sets-XX6dzl5k/stage/source.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-named-sets-XX6dzl5k/stage/standalone.json)

The ordinary `named_sets → write_named_sets` round trip passed 14 checks per catalog arm with identical binaries and results. The x02 reader removed repeated source items while building its sets. On the same archived input, the named-list sibling kept the repeated values. Removing the exact writer left the x02 reader and one `prerequisites → out:application/json` sink gap. The named-list and nested-list siblings both passed with an absent and an existing destination. The SQLite record identifies the exact writer, ports and contract digest. [Ordinary and removal receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-named-sets-XX6dzl5k/stage/integration.json) · [Exact binding record](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-named-sets-XX6dzl5k/stage/payload.json)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
d=$(mktemp -d "$r/v5-write-named-sets-reproduction-XXXXXXXX")
mkdir -m 700 "$d/scratch"
TMPDIR="$d/scratch" LC_ALL=C .build/v5-inventory --qualify-named-sets-writer "$pkg" "$pin" \
  --source-registry "$r/v5-write-named-sets-input-MlkkajFu/sources.json" 4029aafb49036ea8435adfe58a10a85bd2604866bfc7fbf660e205cfe9245537
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-write-named-sets-reconcile-input-22QHFd4B/sources.json" 74f1e18585b74f503b9a54b7760167d65ec919d6d7ad68e05a6cf97025a8b811
```

Two clean runs reproduced all 22 files and manifest SHA-256 `056ca07b22e2b821e818a1211dabd3b91bf62502fa956d564dcc0d3ef9912987`. Each recorded five program hashes and released its scratch executables. The two earlier structured writers reproduced their manifests byte for byte. Intake rejected the named-list sibling as set-writer evidence, a rehashed contract with the wrong source port and submission to regular intake. Language, harness and capability-gap checks passed. Both reconciliations reproduced SHA-256 `28bb016c14716893884ea447df21d929ae1756f856b1cf29c1bff3175a6abc8d`. Only `write_named_sets` changed among 105 bindings. Nine have regular-stage evidence, 52 have current-parent detached evidence and 44 remain pending. The active catalog kept its hash. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-named-sets-XXzFKXQt/stage/manifest.json) · [Intake controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-named-sets-controls-C1JgZlgg) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXjqAWVq/report.json)

Next is x03 `read_nested_lists`. The ordinary planner selected it for `read_nested_lists → reverse_groups → write_nested_lists` on the pinned parent. Reuse the x03 canonical reader evidence and qualify the distinct alias through this emitted path and exact removal. [Planner preflight](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-nested-reader-preflight-iiZP54jS/components/emission.json)

### H1b nested-list reader alias

The x03 `read_nested_lists` binding shares the callable, structural ports, source closure, direct receipts and contract bytes of `nested_lists`. Detached intake verified the pinned canonical manifest and the exact registration difference. The ledger links two logical binding IDs to one executable capability. The qualification verified the retained MIT archive and notices, the detached j85 writer evidence, and the exact legacy x10 reversal bytes recorded by the planner preflight. The x10 transform still awaits its own contract qualification. [Source and alias proof](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-read-nested-lists-XXzuEih3/stage/source.json) · [Canonical contract](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-nested-lists-XXv1K9VG/stage/contract.json)

The ordinary `read_nested_lists → reverse_groups → write_nested_lists` program passed 20 checks per catalog arm. The emitted code matched the preflight, and both arms produced identical binaries and results. The fixtures checked outer reversal, preservation of order within each group, repeated and empty groups, Unicode, escaped NUL, and preservation of both destination states on malformed, missing and output-limited cases. Exact removal left one JSON-to-layers gap with the transform and writer still selected. The canonical `nested_lists → write_nested_lists` path still passed its archived example in both destination states. [Frozen fixtures](fixtures/read-nested-lists-reversal.json) · [Ordinary and removal receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-read-nested-lists-XXzuEih3/stage/integration.json)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
d=$(mktemp -d "$r/v5-read-nested-lists-reproduction-XXXXXXXX")
mkdir -m 700 "$d/scratch"
TMPDIR="$d/scratch" LC_ALL=C .build/v5-inventory --qualify-read-nested-lists "$pkg" "$pin" \
  --source-registry "$r/v5-read-nested-lists-input-5cA6smMn/sources.json" 433afd70121b8322dd89137019e019915aac9b7884e050db04c8926eff114327
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-read-nested-lists-reconcile-input-W6AUOa4h/sources.json" ee7b38a5bf2d9c41150d27e191f877a07399472d263fad357be8732fdb5ee268
```

Two clean runs reproduced all 24 files and manifest SHA-256 `3e62e4179af0af4eeaf318ff23bb4f7c1573198301c9a6ca93ebb9c82a86dea6`. Each recorded three program hashes and released its scratch executables. The named-set reader alias reproduced its previous manifest byte for byte. Intake refused the canonical receipt substituted for the alias, the wrong canonical reader, rehashed altered direct evidence and regular package intake. Language, harness and capability-gap checks passed. Both reconciliations reproduced SHA-256 `64624027a23b50396c20e4a03da377c0a4349cf9d76487020a39aedba1b2a626`. Only `read_nested_lists` changed among 105 bindings. Nine have regular-stage evidence, 53 have current-parent detached evidence and 43 remain pending. The active catalog kept its hash. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-read-nested-lists-XXvCjods/stage/manifest.json) · [Intake controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-read-nested-lists-controls-SfpEfnWc) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XX0X9FNB/report.json)

Next is x10 `reverse_groups`. Its header matched the approved retained text-measures archive. Qualify the exact layers specialization with a direct C++ oracle for outer order, preserved inner order and double reversal, then remove the transform from the pinned JSON chain. [Approved source entry](sources.json) · [Existing reversal path](#h1b-nested-list-reader-alias)

### H1b nested-group reversal

The exact x10 `reverse_groups` binding matched the approved MIT text-measures archive, archived registration and pinned reader and writer receipts. The unchanged `bricks::reversed<brick_data::Layers>` specialization passed four fixed cases and all 341 sequences of length zero through four over a four-group alphabet in two fresh processes. An independent positional oracle verified outer reversal, unchanged inner order and bytes, input preservation and double reversal. The alphabet included repeated records, empty groups, embedded NUL and invalid UTF-8 bytes. The oracle differed from leaving the input unchanged in 300 cases and from reversing inner groups as well in 310 cases. [Frozen fixtures](fixtures/reverse-groups.json) · [Direct client](fixtures/reverse-groups-client.cpp) · [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reverse-groups-XXCgWJOr/stage/source.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reverse-groups-XXCgWJOr/stage/standalone.json)

The ordinary JSON reversal passed 20 checks per arm with binaries and results identical to the alias qualification. The first ablation exposed a partial fallback through the strings specialization, which still needed a JSON-to-strings reader. The clean reruns verified that exact typed gap and no complete reversal path for nested lists. The unchanged nested-list round trip and a plain-text flat reversal each passed in both destination states. The SQLite row preserves `layers → layers` and the shared `reverse_order` effect. [First removal trace](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reverse-groups-XX4g4y5n/removed/components/emission.json) · [Ordinary and removal receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reverse-groups-XXCgWJOr/stage/integration.json) · [Binding record](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reverse-groups-XXCgWJOr/stage/payload.json)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
d=$(mktemp -d "$r/v5-reverse-groups-reproduction-XXXXXXXX")
mkdir -m 700 "$d/scratch"
TMPDIR="$d/scratch" LC_ALL=C .build/v5-inventory --qualify-reverse-groups "$pkg" "$pin" \
  --source-registry "$r/v5-reverse-groups-input-MzLtbBDJ/sources.json" 46ffc851bed9457d4218bdad94f1d0ba1e411569c2c569883c54c1be2e9deae9
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-reverse-groups-reconcile-input-IUIMjmzr/sources.json" ab20473ffe2265b7d61aa1fcfcb95f8d2f88989bf2d93ff654da6616c97eb195
```

Two clean runs reproduced all 17 files and manifest SHA-256 `d2f6963f3a6d34618eb8e00ffb5b7f17e62449f6a0f8ae77cbb1cf59ae6a2144`. Each recorded five program hashes and released its scratch executables. Detached intake rejected a rehashed substitution of the flat binding, a changed contract output port and regular package intake. Language, harness and capability-gap checks passed. Both reconciliations reproduced SHA-256 `cb98612e6d79c371159004ec4f0250a19ef8d1bb359d69aed4ccd9405e52d204`. Only `reverse_groups` changed among 105 bindings. Nine have regular-stage evidence, 54 have current-parent detached evidence and 42 remain pending. The active catalog kept its hash. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reverse-groups-XXKwmHu3/stage/manifest.json) · [Intake controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reverse-groups-controls-dxkltZZ3) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXUPrr1K/report.json)

Next is j85 `write_numbers`, the retained JSON array writer for integer results. The pinned planner selected it after both `byte_lengths` and `item_count`. The approved local writer archive contains the numeric registration and signed 64-bit implementation in the shared header. Review that specialization with the pinned json-c runtime, verify extreme integers and file effects directly, then remove the exact sink in both measured-output paths. [Byte-length preflight](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-numeric-writer-preflight-z7FkrtNf/byte_lengths/components/emission.json) · [Item-count preflight](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-numeric-writer-preflight-z7FkrtNf/item_count/components/emission.json)

### H1b signed integer JSON writer

The j85 `write_numbers` binding matched the archived MIT header and registration. The shared qualifier verified the signed local json-c 0.19-1.1 package, installed bytes, notices and linked runtime. The destination-first C++ client measured a signed 64-bit ABI and passed 12 case and destination-state checks in two fresh processes apiece. The fixtures verified exact decimal output at both signed limits and beyond the exact-integer range of binary64, as well as zero, repetitions, empty arrays and ordering. JsonCpp independently read the successful bytes back as the original integers. The archived usage example exercises the string specialization. [Frozen fixtures](fixtures/write-numbers.json) · [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-numbers-XX4pevSw/stage/source.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-numbers-XX4pevSw/stage/standalone.json)

The byte-length and item-count programs each passed ten checks per catalog arm with identical code, binaries and results. Missing-parent and directory-target failures preserved the tested file trees. The output limits returned failure and left an incomplete JSON prefix in both destination states. The direct eight-byte witness wrote `[-922337`. Exact removal left one `integers → out:application/json` gap in each chain and retained the reader and measure. The string sibling still passed both destination states. The numeric binding has its own SQLite row and contract. The existing string contract retains its per-record predicates. [Ordinary and removal receipts](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-numbers-XX4pevSw/stage/integration.json) · [Binding record](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-numbers-XX4pevSw/stage/payload.json)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
d=$(mktemp -d "$r/v5-write-numbers-reproduction-XXXXXXXX")
mkdir -m 700 "$d/scratch" "$d/gpg"
TMPDIR="$d/scratch" GNUPGHOME="$d/gpg" LC_ALL=C .build/v5-inventory --qualify-write-numbers "$pkg" "$pin" \
  --source-registry "$r/v5-write-numbers-input-zUrqfn3v/sources.json" 64e0ad70a47b23c634bba556a842182f7a6b7bd6d0d162487cae9ad20fadc3d9
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-write-numbers-reconcile-input-zs5AA3N0/sources.json" f0c871ab5810e50f175be08956759991ea237bbf9d58631b79875b4cf6132730
```

Two clean runs reproduced all 17 files and manifest SHA-256 `039d3c68859a10d23a6537a65360c1b498d853ebb9171e6d441d9e9d702590aa`. Each recorded six program hashes and released its scratch executables. The string-writer regression matched its prior contract, standalone and integration receipts, and every executable hash. Its new planner pin changed only the environment and dependent digests. Detached intake rejected rehashed string-binding and wrong-port substitutions and regular package intake. Language, harness and capability-gap checks passed. The reconciliation repeats matched SHA-256 `4a36931e5c47f444baad40c31290b9da22fccca10a4c146c423f4641fa0c35c8`. Only `write_numbers` changed among 105 bindings. Nine have regular-stage evidence, 55 have current-parent detached evidence and 41 remain pending. The active catalog kept its hash. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-numbers-XXhP7Kd7/stage/manifest.json) · [String regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-writer-XX5c6CZq/stage/manifest.json) · [Intake controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-numbers-controls-cgYiA896) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XX0KwCA7/report.json)

Next is x04 `object_keys`. Its retained header and archived example are available locally, and the pinned planner emitted `object_keys → write_texts`. Verify top-level key ordering, spelling, duplicate handling and input failures against an independent parser, then remove the exact reader from that ordinary path. [Planner preflight](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-object-keys-preflight-EQHe9mV9/components/emission.json)

### H1b sorted top-level JSON keys

The x04 `object_keys` binding matched the retained MIT source, closure, operation declaration and archived example. All 12 direct cases matched in two fresh processes apiece. The seven accepted objects agreed with the independently parsed and sorted key lists. Cases distinguished UTF-8 byte order from source order and UTF-16 ordering, preserved tested spelling and controls including NUL, and collapsed duplicate escape spellings of the same decoded name. Composed and decomposed names stayed distinct. The array, scalar, malformed-member, trailing-data and missing-file cases failed with the expected exception types. [Frozen fixtures](fixtures/object-keys.json) · [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-object-keys-XXrh8WsE/stage/source.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-object-keys-XXrh8WsE/stage/standalone.json)

The ordinary `object_keys → write_texts` program passed 24 checks per catalog arm with the same emission, binaries and outputs. The tool verified the scoped string writer on the same parent, checked the installed json-c files, and confirmed that every successful observed key met its per-record UTF-8 and byte-length conditions. Input failures preserved both destination states in these trials. Exact removal yielded zero chains for the key-listing goal. The named-list sibling still emitted the values from the same archived object in both destination states. [Ordinary and removal receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-object-keys-XXrh8WsE/stage/integration.json) · [Writer domain](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-writer-XX5c6CZq/stage/domain.json)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
d=$(mktemp -d "$r/v5-object-keys-reproduction-XXXXXXXX")
mkdir -m 700 "$d/scratch"
TMPDIR="$d/scratch" LC_ALL=C .build/v5-inventory --qualify-object-keys "$pkg" "$pin" \
  --source-registry "$r/v5-object-keys-input-TtQJ3Bpi/sources.json" e0bd245165ac76956bfb642dc3ca0cd3a26c900fcb7b2658ba45478db5324510
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-object-keys-reconcile-input-DS49tZwt/sources.json" 89b7a837280257c9d1a3e06ad06fb542e170ec9b9665f8ba74ac9bc7ba7d3186
```

Two clean runs reproduced all 22 files and manifest SHA-256 `85effb130396abdcda2886cb38456aa94d3668821298f62c9778cfb3beaa6780`. Each recorded four program hashes and released its scratch executables. The existing named-list and nested-list readers reproduced their manifests byte for byte. Detached intake rejected the same-header named-list evidence, a rehashed wrong output port and regular package intake. Language, harness and capability-gap checks passed. Reconciliation reproduced SHA-256 `de58ad0bb171a97364f8d1482bed85249c0e7b715bfdbc3f1b125bd8e49694ce`. Only `object_keys` changed among 105 bindings. Nine have regular-stage evidence, 56 have current-parent detached evidence and 40 remain pending. The active catalog kept its hash. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-object-keys-XXolWpcA/stage/manifest.json) · [Intake controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-object-keys-controls-CDNtuiaN) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXHy9fQ8/report.json)

Next is x05 `xml_names`. The retained archive and signed pugixml runtime evidence are available. The pinned planner emitted `xml_names → write_texts` for `/root/a`. Verify selected element and attribute names, document order and unnamed nodes, then compare exact removal with the existing XML text and attribute readers. [Planner preflight](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-names-preflight-T3O85E0c/components/emission.json)

### H1b XPath-selected XML names

The x05 `xml_names` binding matched the approved MIT source, operation declaration and archived example. The qualifier reverified the signed pugixml package and the linked 1.16 library. All 12 direct cases passed twice. Reversed union operands yielded document order, lexical prefixes survived on elements and attributes, repeated names were retained, and selected text and CDATA nodes yielded empty strings. Missing, empty and malformed XML failed, as did malformed and scalar XPath. A direct selector stopped at its first NUL, so ordinary qualification covers NUL-free XPath. [Frozen fixtures](fixtures/xml-names.json) · [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-names-XX1E4JnB/stage/source.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-names-XX1E4JnB/stage/standalone.json)

The emitted `xml_names → write_texts` chain passed 20 checks per catalog arm across seven selectors with matching code, binaries and results. The tool reverified the scoped writer and checked the observed names against its per-record domain. Tested read failures preserved both destination states. Exact removal blocked all seven selectors, and three invalid parameter forms failed interpretation. The XML text and attribute readers still passed with the same input and selector in both destination states, independently yielding `["first","next"]` and `["x","y","x"]`. [Ordinary and removal receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-names-XX1E4JnB/stage/integration.json) · [Writer domain](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-json-writer-XX5c6CZq/stage/domain.json)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
d=$(mktemp -d "$r/v5-xml-names-reproduction-XXXXXXXX")
mkdir -m 700 "$d/scratch" "$d/gpg"
TMPDIR="$d/scratch" GNUPGHOME="$d/gpg" LC_ALL=C .build/v5-inventory --qualify-xml-names "$pkg" "$pin" \
  --source-registry "$r/v5-xml-names-input-P2o9Z84M/sources.json" 1adb21ad23a23c8749f8d0e5a7068d6dbac5a468cd5565328c956e15f528d69c
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-xml-names-reconcile-input-7Jr3cs6J/sources.json" fa0bfb381fda263339b84b5cf467d2d15851cd0e44080029afb31b966f9b3ba8
```

Two clean runs reproduced all 23 files and manifest SHA-256 `f63bdc26a660f70c018c66f512f1deaf143eb93a8f3107886b1be4fd271a16e2`. Each recorded 17 program hashes and released its scratch executables. The XML text, XML attribute and JSON key-reader regressions reproduced their earlier manifests byte for byte. Detached intake rejected same-header XML text evidence, a rehashed wrong output port and regular package intake. Language, harness and capability-gap checks passed. Reconciliation reproduced SHA-256 `9f63b2b052abff488354aea85e2a117e513c8ad2e1dbbec748750d894e5243f9`. Only `xml_names` changed among 105 bindings. Nine have regular-stage evidence, 57 have current-parent detached evidence and 39 remain pending. The active catalog kept its hash. [Stage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-names-XX1E4JnB/stage/manifest.json) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-names-XX4RtRzI/stage/manifest.json) · [Intake controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-names-controls-sJQsLxqL) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXwgZocQ/report.json)

Next is x07 `xml_paths`. The same retained archive and signed pugixml evidence are available, and the pinned planner emitted `xml_paths → write_texts` for `/root/a`. Verify absolute element paths, repeated paths and the attribute-selection refusal through direct calls, then remove the exact binding from the emitted program. [Planner preflight](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-paths-preflight-x97oXxem/components/emission.json)

### H1b XPath-selected XML paths

The x07 `xml_paths` binding matched the retained MIT source, operation declaration and archived example. The qualifier reverified the signed pugixml package and linked 1.16 runtime. All 14 direct cases passed twice. Selected element paths included their ancestors in document order, and repeated siblings yielded the same path. A direct probe preserved lexical namespace prefixes, while selected text and CDATA beneath the root each yielded `/root/`. Attribute-only and mixed element-and-attribute selections failed. A direct XPath stopped at an embedded NUL. The ordinary contract covers NUL-free element selections and the tested refusal cases. [Frozen fixtures](fixtures/xml-paths.json) · [Source receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-paths-XXYc0YUY/stage/source.json) · [Standalone observations](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-paths-XXYc0YUY/stage/standalone.json)

The emitted `xml_paths → write_texts` chain passed 20 checks per catalog across seven selectors. The two catalogs produced identical code, binaries and results, and the observed paths met the scoped string-writer conditions. The emitted programs preserved both destination states on the tested XML, XPath and attribute-selection failures. Exact removal blocked all seven selectors. The name reader still returned `["x"]` for the same attribute selection that the path reader refused, and the text reader still returned `["first","next"]` for the archived element selection. Both sibling routes passed with absent and existing destinations. Three malformed parameter forms failed interpretation. [Ordinary and removal receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-paths-XXYc0YUY/stage/integration.json)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
d=$(mktemp -d "$r/v5-xml-paths-reproduction-XXXXXXXX")
mkdir -m 700 "$d/scratch" "$d/gpg"
TMPDIR="$d/scratch" GNUPGHOME="$d/gpg" LC_ALL=C .build/v5-inventory --qualify-xml-paths "$pkg" "$pin" \
  --source-registry "$r/v5-xml-paths-input-2gAQLaao/sources.json" 0947831ca75e76f9394d1766aa064e00815ab14121bcbdef9ff670226eee34d9
.build/v5-inventory --reconcile-active-bindings "$pkg" "$pin" \
  --source-registry "$r/v5-xml-paths-reconcile-input-iHTSDkR3/sources.json" d6860e9c2cf229ab62eaff50cbd9dbcdfcb57be8bb1822642730e0341772f673
```

Two clean runs reproduced all 23 files and manifest SHA-256 `792dbad028383ef1e2cea7a2d374cbe8a0113a5450e1a1f02c9b5168ef2eebe4`. Each recorded 17 program hashes and released its scratch executables. The XML names regression reproduced its original manifest. Intake refused the name-reader receipt as path evidence, a rehashed wrong output port and regular package intake. Language, harness and capability-gap checks passed. Both reconciliations reproduced SHA-256 `2bc0510cb1078c1a4dbec3a5308e1f459fbc0dcce46f9290817b47cf29b7325f`. Only `xml_paths` changed among 105 bindings. Nine have regular-stage evidence, 58 have current-parent detached evidence and 38 remain pending. The active catalog kept its hash. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-paths-XXvcEijT/stage/manifest.json) · [Intake controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xml-paths-controls-vc4Mikc8) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXh9aJg9/report.json)

### Next H1b deliverable — batch qualification

Pause single-binding backfill at the `xml_paths` checkpoint. Extend the existing source registry and persistent C++ queue so one invocation discovers eligible members of an approved source family, selects or generates probes from shared rules, and runs independent and ordinary planner/emitter checks. The queue should retain a per-binding staged receipt or a specific pending or rejection reason and resume without repeating sealed work. A failed qualification should leave the remaining eligible candidates available. Preserve the existing source approval, resource, storage and staging boundaries.

Use the prior XML cases as controls. The first additional family can use the approved path-operations header. Both x27 `filename_stems` and x28 `extensions` are parameter-free string-sequence transforms in the pinned parent. The planner selected x28 from plain text and in the replay of the independently verified directory program. Demonstrate a second eligible member using the same implementation, CLI and client generation. Exercise bad-candidate rejection and interrupted resume or a clean repeat. Show the same queue entry and qualification path accepting candidates from new mining with pinned approved provenance. Escalate gaps that the batch cannot handle. [Queue and recovery implementation](native/queue.cpp) · [Plain-text preflight](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-extensions-preflight-159C0Se6/components/emission.json) · [Directory preflight](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-extensions-directory-preflight-6qftDeEa/components/emission.json)

Record batch sizes, elapsed time, authoring and review effort, exceptions, and distinct executable capability yield. Report retained-binding backfill and newly acquired yield separately, and retain the per-candidate evidence for both.

### H1b reusable batch pilot for path components

The source registry now carries a reviewed path-part profile. The existing acquisition queue freezes a batch inventory against the parent package and reconciliation hashes, then schedules the compatible pending members. The worker checks archived declarations and examples, binds the exact callable in a single C++ client, selects expected results from the shared probe table, and compiles both ordinary catalog arms. It verifies exact removal and seals a separate contract, SQLite projection and manifest for each passing binding. A rejected oracle has a diagnostic receipt. Other candidate qualification errors become pending with a reason before the queue proceeds. Scheduler and environment failures retain their existing failure path. [Batch worker](native/backfill.cpp) · [Shared probes](fixtures/path-part-probes.json) · [Final queue state](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-verified-wLnKfbiO/final-status.json)

The pilot found ten bindings in the approved header. Four already had reviewed evidence, two were eligible, and four received explicit pending reasons because their probe rules have yet to be approved. The two eligible bindings, `extensions` and `filename_stems`, used one client and four shared input cases. The independent worker ran each successful suite twice. Both ordinary arms passed eight checks per binding and exact removal blocked both goals. The seeded case paired the real extension callable with the stem oracle, which the runner rejected without emitting a qualified stage. A paused run sealed that refusal and the extension qualification. Resume kept both receipts byte-identical and ran only the stem job. A clean repeat reproduced both stages and the refusal. Mutating the frozen plan prevented resume before a worker ran. [Resumed run](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XX3n30hQ) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XX7bMUFt) · [Modified-plan control](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-verified-wLnKfbiO/tamper.log)

The resumed trial took 42.7 seconds of command wall time across its two invocations, including queue checks and excluding the shared build. The clean run took 38.7 seconds. The three resumed workers used 20.3 seconds wall time and 17.7 seconds CPU in total. Authoring added one profile, one shared client and two independently reviewed expected-output columns. Review checked one source archive, two declarations, two upstream examples and the shared fixtures. Authoring and review time were not separately instrumented. The batch qualified two distinct retained capabilities, rejected one control and acquired zero new capabilities. It activated nothing. Scratch intake consumed both detached stages and reported 60 detached, nine regular-stage and 36 pending of 105 bindings. [Timing and verdict receipts](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-verified-wLnKfbiO) · [Scratch reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXjTFaEn/report.json)

```sh
make .build/v5-miner
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
pkg="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
.build/v5-miner backfill "$pkg" "$pin"
```

For a checkpoint trial, add `--steps 2` and pass the run directory printed on the first line to `.build/v5-miner resume`. The existing `status` command reports discovered dispositions and committed qualifications.

The XML name and path controls reproduced their original manifests. The legacy queue recovery regression completed 18 jobs in 19 attempts and passed all 14 queue controls. The language, harness and capability-gap checks passed. The two detached batch manifests are `7f9be06b80f97f08e65c2b9ba3d8b34dcb4a3e7cf1482b901eb89738a5330e88` for extensions and `314b1daa60f44995443088d95506366ba92c7de8efd4aeaef4f7d1d617af0ebb` for stems. [XML controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-xml-controls-xhMSCeEE) · [Queue recovery](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXpD7lSo/recovery.json) · [Extension stage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XX3n30hQ/qualify-extensions/stage/manifest.json) · [Stem stage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XX3n30hQ/qualify-filename_stems/stage/manifest.json)

Next, add an intake for approved acquisition results to the same queue and probe runner. The pinned package contains the acquired `reverse_record_bytes` adapter with a string-sequence interface and verified acquisition provenance. Use it to exercise the shared runner with a reviewed byte-sequence oracle and record its origin and yield separately. A candidate with no supported rule or provenance remains pending with an explicit reason. [Pinned acquired adapter contract](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXH5XMi9/stage/package/contracts.json)

### H1b shared qualification for acquisition output

The acquisition pilot now includes its API extraction receipt in the sealed package. It identifies the approved source, public symbol, adapter template and generated header digest. The existing `backfill` command accepts that package through the reviewed `acquired-byte-sequences` profile. The queue matches each binding to its source contract and probe rule. The worker checks the package inventory, exact source approval, signed-package receipt, extraction phase, implementation hash and notices before compiling. Missing provenance or an unsupported rule leaves a reason in the batch records.

Both profiles use the same C++ client for parameter-free string-sequence transforms. It accepts the const-reference or by-value sequence ABI. The acquired profile adds a reviewed oracle for per-record byte reversal and a deliberately wrong identity oracle. It covers ASCII inputs, empty and repeated records, and embedded NUL. Ordinary planner/emitter checks cover byte strings that the line reader and JSON writer can carry, plus missing input with absent and existing destinations. Unrestricted Unicode behavior and scaling remain outside this qualification.

```sh
make .build/v5-miner
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
p="$r/v5-queue-XX2UYv4y/stage/package"
pin=320f4495d86882a7b331753bd31d35eea92893bfd0782121f49a132ab0ca899f
.build/v5-miner verify "$p" "$pin"
.build/v5-miner backfill "$p" "$pin" --profile acquired-byte-sequences
```

The parent came from the ordinary acquisition queue recovery run, with 18 completed jobs in 19 attempts and all 14 recovery controls passing. The generated adapter was byte-identical to the previously staged one. Its extraction receipt is `52d78c75744ecb3003520b3b6675ea0a676bb95147de320ad831fe22a028c327`. The shared batch passed four direct cases twice and eight successful ordinary executions across both destination states. Missing input gave the expected failure in both destination states. The baseline had no observable outcome for this capability, and removing the exact binding from the verified parent left the goal without a provider chain. The detached stage has 17 pinned files and manifest SHA-256 `307bbb5f32dabc52fb0ebeac65979fa7c6a299af7e96590835531eea2ed96e5d`. [Acquisition recovery](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXVBLq7E/recovery.json) · [Extraction receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XX2UYv4y/stage/package/evidence/api.json) · [Detached manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XX9F9Fl3/qualify-reverse_record_bytes/stage/manifest.json) · [Ordinary execution](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XX9F9Fl3/qualify-reverse_record_bytes/stage/integration.json)

A one-step run rejected the identity oracle. Resume preserved that job's checkpoint and result byte for byte and ran the real qualification once. A completed resume was idempotent. A clean run reproduced the 17-file manifest and the rejection receipt byte for byte. A rehashed copy with `std::sort` substituted for `std::reverse` passed package-integrity checking. The batch refused its extracted binding and committed an explicit provenance reason for both scheduled jobs. [Acquired queue status](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-acquired-batch-check-KDIKEn03/acquired-status.json) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XXnHiutv) · [Provenance refusal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XXfuRiGE/qualify-reverse_record_bytes/result.json)

The acquired batch ran two jobs in 25.2 seconds across start and resume, excluding the build and acquisition recovery run. The two isolated workers accounted for 5.4 seconds wall and 5.2 seconds CPU. The clean repeat took 25.1 seconds. The retained regression batch took 42.4 seconds. It reproduced both prior integration receipts, rejected its own control and retained four explicit pending reasons. Both XML controls reproduced their original manifests, and the language, harness and capability-gap checks passed. [Timings and test commands](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-acquired-batch-check-KDIKEn03) · [Retained queue status](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-acquired-batch-check-KDIKEn03/retained-status.json) · [XML controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-acquired-xml-controls-pUMPUCRc)

Authoring added one source profile and a four-case oracle table, extended the shared client to the supported by-value ABI, and wired the extraction receipt into the existing package and batch. Review covered one signed source pin, one exact binding and three notice files. Human authoring and review time were uninstrumented. The batch requalified one known acquired adapter and two retained capabilities. Distinct new capability yield and production activations were both zero. The active catalog manifest was `e4564e3079f0b32b3379a411b170ce9af61ec80ab7938b6a974e724abd538328`.

The next acquisition step is to feed eligible extracted adapters to the shared qualifier before publication and make that evidence the acquisition queue's qualification receipt. This checkpoint runs the shared pass after the prior qualification path. On the retained side, `normalize_paths` is the compatible pending string transform and its archive uses the existing shared input. The three pending directory readers need directory-tree probes and input effects beyond the current client.

### H1b shared qualification in the acquisition queue

The standard `pilot` route now sends the acquired `reverse_record_bytes` adapter through the shared sequence client in `test-api`. That job checks the signed source inventory, exact extraction and unchanged generated header. Its receipt binds the observed values, tools, inputs and compiled identity mutant. The old dedicated direct client remains in the historical record. The `integration` job joins the shared direct receipt to the exact planner binding and runs the ordinary JSON trials before staging. It also runs the distinct plain-text trials, including raw high bytes and the destination-directory refusal. High bytes use a numeric byte encoding in direct probes and stay outside the JSON writer trials.

The normal staged package derives the API contract and fingerprint from the shared evidence. The `shared_api_qualification` manifest interface links the release to that evidence. Verification checks the published observations against the packaged oracle and joins the exact implementation, planner row and receipts. Historical package verification continues to accept the prior manifest format. The pipeline still uses the single reviewed API unit and the existing queue and backend projections.

```sh
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
make check-v5-queue
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
p="$r/v5-queue-XXC5NB8G/stage/package"
.build/v5-miner verify "$p" 60b4e6dd88b584edc6f608a494f484c9dce78f06482037efc0983a63ab4232b8
```

The staged package verified all 1,228 file pins and returned 13 projected capabilities including the FIFO class. Its executable bundle and acquired adapter matched the previous stage by hash. The shared direct job took 1.4 seconds of isolated worker wall time. Five cases passed twice, including the high-byte case and the sampled involution. An independently compiled identity variant disagreed with the oracle. Ordinary integration passed six plain-text and ten JSON trials. Exact binding removal blocked the JSON goal. New distinct capability yield and production activations were both zero. [Staged manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXC5NB8G/stage/package/manifest.json) · [Direct evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXC5NB8G/stage/package/evidence/standalone.json) · [Ordinary evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXC5NB8G/stage/package/evidence/integration.json)

Recovery completed 18 jobs in 19 attempts across 14 queue controls. It tied each compiled API program to its stored verdict, released 56 disposable programs across the run, and rejected a rehashed package with an altered JSON observation. The recovery command and rebuild took 286.8 seconds elapsed. The detached acquired replay reproduced the prepublication direct observations, JSON receipts and program hashes, and rejected the identity oracle. Two historical package pins remained verifiable. Language, harness, capability-gap and XML-domain controls passed. [Queue recovery receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XX7DRixa/recovery.json) · [Acquired replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XXdxei31) · [Comparisons and timings](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-prestage-api-check-ARlxW4Kk)

The retained path batch reproduced both prior integration receipts byte for byte. Comparison of the new and prior staged packages found identical non-API contracts after excluding the source-registry digest. Implementation and review covered one API unit, one shared client, one extra binary case and the queue-to-contract evidence join. Human time was uninstrumented. The active catalog hash was `e4564e3079f0b32b3379a411b170ce9af61ec80ab7938b6a974e724abd538328`. Next, qualify `normalize_paths` through the retained path batch with a registry rule and archived oracle, reusing the client and queue. [Retained path regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XXtFXURu)

### H1b lexical path normalization in the retained batch

The x30 `normalize_paths` binding uses the approved retained header `path_ops.hpp` at SHA-256 `2e094684f4a73d1f97e8fe6f98ebe82037107ededc32bca91f17f6420cdffee6`. The active generation, pinned parent and archived member agree on those bytes. The archived declaration and example identify the same parameter-free string-sequence call, `bricks::normalize`. The batch gained one normalization oracle column, a boundary case shared with the sibling operations, and a binding-specific contract annotation. It reused the same C++ client and queue.

The direct suite covers five cases, including the archived example, empty paths and sequences, absolute and relative parent components, separators, Unicode spellings and repeated entries. The qualification covers Linux lexical behavior. An absolute path discarded parent components above root, an unmatched relative parent survived, and backslashes stayed within path components. The shared batch linked x30 to the ordinary `read_lines → normalize_paths → write_texts` plan and blocked the goal after removing only the exact x30 row. [Batch probe table](fixtures/path-part-probes.json) · [Normalization stage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XXEifEVT/qualify-normalize_paths/stage/manifest.json)

```sh
make .build/v5-miner .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
p="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
.build/v5-miner backfill "$p" "$pin"
.build/v5-inventory --reconcile-active-bindings "$p" "$pin" \
  --source-registry v5/sources.json "$(sha256sum v5/sources.json | cut -d ' ' -f1)"
```

Each of the three retained bindings passed all five direct cases twice and ten ordinary executions per catalog arm. Extension and stem observations and program hashes matched the previous run over its original cases. The seeded wrong oracle failed. Pausing after three jobs and resuming preserved six prior checkpoint and verdict files byte for byte. A clean repeat reproduced all three 15-file manifests. The sealed x30 manifest is `0c7b8184a4b799762ac79801a51b721f27f178761322e24a6b1c1fa70005925d`. The resumed trial took 59.7 seconds, the clean trial took 46.0 seconds, and the resumed workers used 22.4 seconds wall and 21.2 seconds CPU. Human time was uninstrumented. [Resumed queue](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-normalize-verify-aYxR7RPw/resumed-status.json) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XXmRSrXx)

The final registry carries the three detached pins. The qualification run's earlier registry snapshot has SHA-256 `211a2ff81a2bc36f00a87a91eaf540ada70bc25dd2e0abaae770d66ac02624bb`. Reconciliation now accounts for 61 current-parent detached, nine regular-stage and 35 pending active bindings. The intake control rejected the stem receipt supplied under x30's name. The shared API package verified, and the language, capability-gap and XML-domain controls passed. The new yield is one retained-binding qualification. No saved interpretation had used x30, and the run recorded zero new acquired capabilities and zero activations. [Qualification registry snapshot](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-normalize-verify-aYxR7RPw/qualification-registry.json) · [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXuxizWy/report.json) · [Wrong-binding refusal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-normalize-verify-aYxR7RPw/sibling-intake.err)

The path profile has three pending directory-input bindings. The archived examples for `file_names`, `directory_names` and `symbolic_links` use the same directory tree. Reuse the recursive reader's fixture builder and ordinary checks to qualify those three together, with rule-specific outputs for regular files, directories and links. [Existing directory fixtures](fixtures/recursive-files.json)

### H1b retained directory reader batch

The `directory-readers` profile selects exact x21 `file_names`, x22 `directory_names` and x24 `symbolic_links` bindings from the same approved MIT `path_ops.hpp` archive. It binds the directory-input ABI to the exact selected callable in one C++ client and uses the recursive reader's fixture builder and ordinary output checks. The archived behavior gallery pins the expected outputs. Its original fixture builder at `a13caea53e2db128e4a2b62ffd1d38c3ae3a709a`, `experiments/boilerplate/component-trial/expanded/check.cpp`, SHA-256 `b95f379683ff387d91452c96a12a469fe6cdfe0bad5fc157ced635776fb9635b`, specifies an `alias` symlink to `sub`. A data overlay restores it for the three-reader trial. [Shared tree fixture](fixtures/recursive-files.json) · [Reader-specific oracles](fixtures/directory-reader-oracles.json)

Each reader passed eight direct cases twice, including three invalid-root refusals. Its ordinary plan ran 16 cases per catalog arm through `write_texts`, including six refusals across absent and existing destinations. Baseline and staged results were identical, and removing each exact binding blocked its plan. The probes distinguish shallow regular files, shallow real directories and recursively listed symlink names. They include nested entries, hard links, dangling links, a nested loop link, an external target inside the fixture, a FIFO and a directory supplied through a root symlink. Temporary probe trees are released before the queue commits their declarative inputs and verdicts.

```sh
make .build/v5-miner .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
p="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
.build/v5-miner backfill "$p" "$pin" --profile directory-readers
.build/v5-inventory --reconcile-active-bindings "$p" "$pin" \
  --source-registry v5/sources.json "$(sha256sum v5/sources.json | cut -d ' ' -f1)"
```

The seeded shallow file reader failed the directory-name oracle. Resume preserved the first two jobs' checkpoint and verdict files byte for byte and ran each remaining job once. A clean batch reproduced the three 15-file manifests and the rejection verdict. The resumed command time was 61.5 seconds, the clean repeat took 54.2 seconds, and the four resumed workers used 18.3 seconds wall and 16.9 seconds CPU. Authoring and review covered one directory ABI client, three oracle columns, and one shared tree overlay. Human time was uninstrumented. [Resumed queue](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-directory-batch-verify-vjCkTFGW/resumed-status.json) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XXZWKTrw) · [Recursive reader regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recursive-files-XX60rbPu/stage/manifest.json)

The registry records the three detached manifests. The qualification snapshot has SHA-256 `7cdee2917d2d80d047f9c6a8de101716d5c865f28a048c129538ef55affef0b2`. Reconciliation accounts for 64 current-parent detached, nine regular-stage and 32 pending active bindings. Every active `path_ops.hpp` binding now has scoped evidence. Intake refused the directory-name receipt when submitted for the regular-file binding. The previous string-path trials reproduced their integration receipts, the old recursive-reader stage reproduced its manifest, and the shared API package, language, capability-gap and XML-domain checks passed. The yield was three retained qualifications, zero acquired capabilities and zero activations. [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXmCKvOn/report.json) · [Intake refusal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-directory-batch-verify-vjCkTFGW/sibling-intake.err) · [Directory stages](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XXiIFs0u)

The remaining archive header has 15 pending bindings, including archive listings and separate metadata and write operations. Reconcile the pending listing rows with the approved retained source and libarchive runtime scope. Reuse the archived-name fixture builder for the eligible siblings. [Existing archive qualifier](native/archive_names.cpp)

### H1b retained TAR listing aliases

The eligibility review matched the exact TAR `archive_members` and `archive_files` bindings to their previously executed TAR controls in the approved ZIP qualifications. Each pair shares the same component, retained header and callable. The profile requires the exact prior ZIP stage on the same parent and checks its recorded raw TAR row, runtime and ordinary observation. The 13 other pending archive bindings each retain a reason in the batch inventory. [All-member ZIP predecessor](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-members-XXmdTfq9/stage/manifest.json) · [Regular-file ZIP predecessor](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-zip-names-XXCwzNQt/stage/manifest.json)

The batch reused the approved MIT header, the signed libarchive 3.8.11-2.1 package and the archive-name fixture builder and client. Each binding passed seven direct cases twice and 14 ordinary executions per catalog arm. The suite used the original TAR bytes from the archived example, plus generated TARs with directories, symlinks, repeated names and regular entries. Missing and unrecognized inputs produced the expected refusals, preserving existing destinations or leaving absent destinations absent. It reproduced each archived TAR-control observation, and exact removal prevented each binding from delivering its goal. The contract covers the tested TAR inputs and records libarchive content detection. [TAR batch stages](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XXvcEFZs)

```sh
make .build/v5-miner .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
p="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
.build/v5-miner backfill "$p" "$pin" --profile tar-listing-aliases
.build/v5-inventory --reconcile-active-bindings "$p" "$pin" \
  --source-registry v5/sources.json "$(sha256sum v5/sources.json | cut -d ' ' -f1)"
```

The receipt audit caught a C++ fixture-loading lifetime bug that had limited the first trial to the archived example. The corrected worker requires the prior TAR control fixture, and the full trials verify all seven cases. Resume preserved four existing checkpoint and verdict files, the seeded regular-only oracle rejected the all-member executable, and a clean run reproduced both 18-file manifests. The resumed trial took 58.9 seconds, the clean repeat took 51.8 seconds, and resumed workers used 20.4 seconds wall and 19.2 seconds CPU. Authoring reused the existing client and fixture builder and added one profile and the prior-stage evidence join. Human time was uninstrumented. [Full queue receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tar-alias-full-k4Ql1If6/resumed-status.json) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XXY91ARV)

Canonical reconciliation credits the two exact TAR bindings and rejects the ZIP receipt supplied for the TAR port. It records 66 current-parent detached, nine regular-stage and 30 pending bindings. The frozen ZIP qualifications reproduced their manifests, and the shared API package, capability-gap and language checks passed. Both newly qualified bindings are retained aliases. New distinct capability yield and production activations were zero. [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXYnu87S/report.json) · [Wrong-port receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-tar-alias-full-k4Ql1If6/zip-intake.err)

Next, qualify x13 `trim_lines` through the shared sequence runner. The approved `retained-text-measures` header matches the pinned catalog, and the verified behavior-fixture archive contains the exact trim example and expected output. The retained text header uses the existing Qt dependency.

### H1b text trimming in the shared sequence batch

The `text-trim` profile binds x13 `trim_lines` to the approved `bricks::trim` callable. The batch verifies the original `text_ops.hpp` and its `provider_types.hpp` dependency against the active and staged catalogs. It compiles with the installed Qt6Core headers and the same C++ sequence client used by the path profiles. The approved behavior-fixture archive carries the exact text example and expected result, and both archives have the same operation declaration digest. The source receipt pins the example separately from the implementation. [Probe table](fixtures/text-trim-probes.json)

The cases exercise all six ASCII whitespace bytes, empty strings and sequences, repeated records, interior whitespace, NUL, and non-ASCII whitespace. Direct probes also cover embedded line separators and invalid UTF-8 bytes. The ordinary `read_lines → trim_lines → write_texts` plan uses the line-safe UTF-8 subset. It retains empty records and keeps the original order.

```sh
make .build/v5-miner .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
p="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
.build/v5-miner backfill "$p" "$pin" --profile text-trim
.build/v5-inventory --reconcile-active-bindings "$p" "$pin" \
  --source-registry v5/sources.json "$(sha256sum v5/sources.json | cut -d ' ' -f1)"
```

Six direct cases passed twice, and each ordinary catalog arm passed eight executions across both destination states. Baseline and staged program and output hashes matched. Exact removal blocked the trim plan. The seed paired the same trim executable with the independently archived reverse-order oracle and was rejected. Resume preserved the seed's checkpoint and result, and a clean run reproduced the 16-file manifest SHA-256 `d211ab35e3b36641a789eacef758364daabfc52d34d342d6d8ec72a734c02cd0`. The two resumed commands took 38.0 seconds, the clean repeat took 31.8 seconds, and the two resumed workers used 10.3 seconds wall and 9.9 seconds CPU. Authoring and review covered one profile, one probe table, the Qt include and pinned companion header, and the separate archived example join. Human time was uninstrumented. [Trim stage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XXHaOoBJ/qualify-trim_lines/stage/manifest.json) · [Resumed queue](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-text-trim-verify-NHRKdsFh/resumed-status.json) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XXlHfBIo)

Canonical reconciliation records 67 current-parent detached, nine regular-stage and 29 pending bindings. Intake rejected the matching-line receipt submitted for trim. The three path-profile integration receipts reproduced byte for byte. Language, capability-gap, XML-domain and shared API checks passed. The yield was one retained qualification, zero acquired capabilities and zero activations. [Reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXZP13UY/report.json) · [Wrong-binding control](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-text-trim-verify-NHRKdsFh/wrong-binding.err) · [Path regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XXZcAIPe)

Next, review the pending `read_named_lists` conversion alias. The exact x01 callable, header and ports match the qualified `named_lists` reader once the binding ID and outcome label are removed. The existing named-list writer and the named-set and nested-list alias qualifiers provide the approved evidence and conversion checks to reuse. [Existing reader alias qualifier](native/structured_read_alias.cpp)

### H1b named-list conversion alias reachability

The native audit verified the exact x01 `read_named_lists` binding against the pinned `named_lists` reader and `write_named_lists` receipts. Its callable, source closure and input and output ports match the canonical x01 reader. The alias declares a conversion and has an empty observable effect. [Reader evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-named-lists-XXL6Js1h/stage/manifest.json) · [Writer evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-named-lists-XXrdu08g/stage/manifest.json)

The ordinary named-list goal selected `named_lists → write_named_lists` and passed 28 executions across both destination states, including 18 expected refusals. Exact alias removal reproduced the emitted program, executable and verdicts. Removing the canonical row retained the alias and writer and left the named-list outcome without a plan. A conversion request with an empty operation list returned the planner's one-outcome minimum. The audit records `pending-planner-conversion` and preserves the two negative planner replies. Canonical reconciliation records 67 current-parent detached, nine regular-stage and 29 pending bindings, with zero activations. [Audit receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-read-named-lists-audit-XXmdPXpu/receipt.json) · [Canonical reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXdud2Th/report.json)

```sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
p="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
.build/v5-inventory --audit-read-named-lists "$p" "$pin" \
  --source-registry v5/sources.json "$(sha256sum v5/sources.json | cut -d ' ' -f1)"
```

Two fresh audits reproduced receipt SHA-256 `ba9013db6247c687a5eb73cb3d90525305565711166006300cbcc42542e9d12d`. The audit rejected a wrong registry pin. The named-set and nested-list alias regressions reproduced their frozen manifests. Language, capability-gap and XML-domain checks passed. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-read-named-lists-audit-XXQoHfs3/receipt.json) · [Wrong registry pin](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-named-list-alias-verify-LRGIFJaY/wrong-registry.err) · [Named-set regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-read-named-sets-XXwDh12n/stage/manifest.json) · [Nested-list regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-read-nested-lists-XXrv82qS/stage/manifest.json)

The next pending conversion is `decoded_text`. The normal planner found a complete `gzip_intermediate → decoded_text → trim_lines → write_texts` route on the same pinned catalog, with exact emission SHA-256 `c6c5e5303bcb702f7eb67bba6b0fe8d1bd01c5902ebabb8874ca32a08fe19d42`. Reuse the H3 gzip route's retained decoder, ownership and dependency evidence, and qualify the exact conversion with independent cases and removal. [Gzip-to-trim preflight](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-decoded-text-preflight-P9bgJ0s7/components/emission.json) · [H3 runtime evidence](../../unllm-upgrade/docs/evidence/v5-h3/multifile-assembly.json)

### H1b file-backed byte-to-record conversion

The queue's `decoded-text` profile verifies the exact x09 `bricks::decoded_lines` conversion and the approved MIT source closure. It joins both initial emitted units and their source hashes to the pinned H3 project manifest, verifies the installed package metadata from the H3 lock and records the linked runtime hashes for its own executable. The direct client released its path owner after each eager read and checked that returned records remained available. Five probes passed twice, including raw non-UTF-8 bytes, embedded NUL, LF boundaries, preserved CR and a missing decoded file. The seeded oracle expecting CR removal failed. [Probe table](fixtures/decoded-text.json) · [Direct evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XXBMd0QA/qualify-decoded_text/stage/standalone.json) · [H3 runtime evidence](../../unllm-upgrade/docs/evidence/v5-h3/multifile-assembly.json)

Both catalog arms emitted the same gzip-to-trim route and passed 12 executions each. The tests covered a line spanning gzip members, NUL and UTF-8, empty members, blank records, missing input and a truncated stream. The error cases preserved an existing destination or left an absent destination absent. The monitored temporary directory was empty after every run. The H3 receipt supplies the separate producer lifetime evidence. Removing only the conversion produced a `decoded_bytes → strings` typed hole and blocked delivery. [Ordinary evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XXBMd0QA/qualify-decoded_text/stage/integration.json)

```sh
make .build/v5-miner .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
p="$r/v5-queue-XXH5XMi9/stage/package"
pin=d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63
.build/v5-miner backfill "$p" "$pin" --profile decoded-text
.build/v5-inventory --reconcile-active-bindings "$p" "$pin" \
  --source-registry v5/sources.json "$(sha256sum v5/sources.json | cut -d ' ' -f1)"
```

The resumed batch preserved the rejected control's checkpoint and verdict. The clean repeat reproduced all 16 file pins and manifest SHA-256 `f24fee61417e1a3d40996c84ebded215a4bca1fe90536ef84459e2975fc22563` on qualification registry SHA-256 `53aae141038f21246cbc73532e1e6e9e3ed1312b7f5b4631bcd5932014cbb67b`. The two resumed commands took 42.5 seconds, the clean repeat took 37.8 seconds, and the resumed workers used 11.2 seconds wall and 10.5 seconds CPU. Authoring and review covered one registry profile, the direct `ByteFile` client and oracles, the H3 evidence join and the shared harness extensions for binary inputs and temporary-file checks. Human time was uninstrumented. [Stage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XXBMd0QA/qualify-decoded_text/stage/manifest.json) · [Resume and registry snapshot](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-decoded-text-verify-Ucz0RZjU) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XXTSPnCU)

Canonical reconciliation records 68 current-parent detached, nine regular-stage and 28 pending active bindings. Intake refused the same-header `read_lines` stage submitted under `decoded_text`. The trim integration receipt reproduced byte for byte. The C++ language, capability-gap and XML-domain checks passed. The yield was one retained-binding qualification, zero newly acquired capabilities and zero activations. [Canonical reconciliation](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-binding-review-XXP3yIW1/report.json) · [Intake refusal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-decoded-text-verify-Ucz0RZjU/wrong-binding.err)

### H1b staged review preflight

The review candidate is the isolated regular package at manifest SHA-256 `d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63`. Its active parent is `e4564e3079f0b32b3379a411b170ce9af61ec80ab7938b6a974e724abd538328`. The miner verified every row and class contract in the candidate against the staged SQLite tables and lexical documents. The pinned Tantivy reader resolved each document to its expected passage. The miner compared all nine fact inputs with SQLite and reran Soufflé, checking all five relation results against SQLite and the sealed stage. The preflight records exact binding identity, contract digest, lexical passage ID and qualification scope. Its scope is the regular package and the 105 active row bindings. [Candidate manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXH5XMi9/stage/package/manifest.json) · [Preflight receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-staged-binding-preflight-XXopXHiJ/receipt.json)

The nine active rows with synchronized projections are `threshold_keys`, `sort_lines`, `reverse_order`, `unique_lines`, `adjacent_unique`, `nonempty_lines`, `prefixed_lines`, `byte_lengths` and `item_count`. The candidate also preserves three stage-only rows, `number_option_prefix`, `reverse_record_bytes` and `line_xxh32`, plus the `u84` class. All 68 detached overlays and 28 pending active rows have explicit exclusion reasons. A live `threshold_keys` capability does not admit the pending `threshold_rows` sibling, even with the same component and effect. The preflight refused rehashed copies with that sibling's integer port inserted into the facts or its ID substituted for the qualified lexical title. The second clean run reproduced SHA-256 `6e907823ed46dd6d92dd6643fe4ae009af4f978cbdb2544026e48f9a9fd34822`. [Fact refusal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-review-verify-UdLVfsaK/pending-fact.err) · [Lexical refusal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-review-verify-UdLVfsaK/wrong-lexical-title.err)

~~~sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
p="$r/v5-queue-XXH5XMi9/stage/package"
.build/v5-inventory --review-staged-bindings "$p" \
  d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry v5/sources.json "$(sha256sum v5/sources.json | cut -d ' ' -f1)"
~~~

Language, capability-gap and XML-domain checks passed. A clean mining pilot completed in 129.2 seconds and verified all 1,228 package pins. The executable manifest, lexical shard, retrieval results and logic inputs and outputs reproduced the previous shared-API stage. The preflight added no qualifications or published capabilities. Main received the exact review candidate for protected-delivery checks. Combined generation and rollback checks remain open. [Clean pilot regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXgM6jpE/stage/package/manifest.json)

The first proposed successor input is the detached `trim_lines` evidence for exact x13. A rehashed disposable copy that appended the unchanged detached contract failed at `stale source record`. Both registry snapshots hold the same canonical approved source entry, with different full snapshot hashes. Successor intake needs to preserve both provenance pins and join the exact binding and its recorded scope before rebuilding its projections. [Trim evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-backfill-XXHaOoBJ/qualify-trim_lines/stage/manifest.json) · [Import refusal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-review-verify-UdLVfsaK/trim-as-is.err)

### H1b isolated retained trim successor

The successor manifest SHA-256 is `6c6b9e364b9f07a1108e22943306313ee650d6c6d42aad5293d4952e75348b6e` and its pinned regular parent is `d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63`. Its `unllm.retained-binding-import/1` record ties exact x13 to both registry snapshots, the approved source entry, the original detached contract, and the generated projected contract. It carries the original detached archive and parent manifest. The generated record points to the original evidence inside the package and uses the identical approved source entry in the parent registry. Qualification scope, claim statuses and fingerprints carry through unchanged. The executable bundle and all earlier row and class contracts are identical to the parent. [Successor manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXeOjjcZ/stage/package/manifest.json) · [Lineage record](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXeOjjcZ/stage/package/evidence/retained-import.json)

The preflight verified 13 row bindings and one class across live Tantivy, SQLite and a fresh Soufflé run. All 105 active rows have dispositions. Ten are included, 67 remain detached, and 28 remain pending. Importing x13 adds two explicit unknown semantic ports, which keeps all existing semantic rows and introduces zero positive role, unit or cardinality claims. The original fixed retrieval check refused a change in the first result for “whitespace.” The successor records `trim_lines` ahead of `nonempty_lines` and verifies that both documents are individually retrievable. No other fixed top hit changed. [Review receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXeOjjcZ/review.json) · [Retrieval comparison](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-trim-import-verify-Cb0UdJJp/first-ranking.tsv)

~~~sh
make .build/v5-inventory .build/v5-miner
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
p="$r/v5-queue-XXH5XMi9/stage/package"
reg=$(sha256sum v5/sources.json | cut -d ' ' -f1)
.build/v5-inventory --stage-reviewed-binding trim_lines "$p" \
  d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry v5/sources.json "$reg"
c="$r/v5-queue-XXeOjjcZ/stage/package"
.build/v5-inventory --review-staged-bindings "$c" \
  6c6b9e364b9f07a1108e22943306313ee650d6c6d42aad5293d4952e75348b6e \
  --source-registry v5/sources.json "$reg" --parent "$p"
~~~

The staged build took 16.3 seconds and the clean repeat took 10.7 seconds. The independent builds reproduced every file outside the Tantivy index, plus all tested live retrieval and logic results. Tantivy generated different segment identifiers, giving each complete package its own manifest pin. Native contract lookup added only `trim_lines` for strings-to-strings. The ordinary route emitted the same C++ and binary as the archived qualification, and all eight executions reproduced the pinned output bytes across both destination states. Language, capability-gap and XML-domain checks passed. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XX8XJCQa/stage/package/manifest.json) · [Ordinary replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-trim-import-verify-Cb0UdJJp/ordinary/receipt.json)

Rehashed controls refused altered approved source metadata, a widened qualification scope, an asserted unit, and missing lineage. The regular parent preflight reproduced its frozen receipt. This checkpoint moved one retained qualification into an isolated synchronized candidate. It added zero distinct acquired capabilities and activated nothing. The next batch candidates are the five detached path transforms, whose pinned approvals match the regular parent source entry. [Controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-trim-import-verify-Cb0UdJJp)

### H1b cumulative retained path batch

The registry's `trim-and-path-parts` batch imports five previously qualified lexical transforms in one invocation. It adds exact `basenames`, `filename_stems`, `extensions`, `parent_paths` and `normalize_paths` bindings and preserves the sealed trim contract. Members reuse their approved direct jobs or batch probe profiles. The `unllm.retained-binding-import/2` record carries six individual lineage records. Each joins a detached archive, its original registry and contract, the same approved source entry in the regular parent, and the projected contract digest. The verifier still accepts the original trim package and reproduced its preflight receipt byte for byte. [Batch manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXImg8NW/stage/package/manifest.json) · [Lineage record](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXImg8NW/stage/package/evidence/retained-import.json)

The preflight verified 1,326 pins and joined 18 row bindings and one class across live Tantivy, SQLite and fresh Soufflé. Fifteen of 105 active rows are represented, 62 remain detached, and 28 remain pending. All prior contracts, prior semantic port rows and the executable bundle matched the trim stage. The new ports explicitly record unknown role, unit and cardinality. The sampled lexical ranking change from the regular parent remains “whitespace,” where trim precedes `nonempty_lines`. The broad strings-to-strings test lookup refused the 13 matches under its eight-candidate budget. Per-binding attestation and ordinary fixed-goal replay passed. [Preflight](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXImg8NW/review.json) · [Broad lookup refusal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-path-import-verify-B8ho5UQD/broad.err)

~~~sh
make .build/v5-inventory .build/v5-miner
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
p="$r/v5-queue-XXH5XMi9/stage/package"
reg=$(sha256sum v5/sources.json | cut -d ' ' -f1)
.build/v5-inventory --stage-reviewed-bindings trim-and-path-parts "$p" \
  d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry v5/sources.json "$reg"
~~~

The sealed manifest is `e8cde5df51dc8e69bda51004ddfd9d904d3ee56d9c526cbf2c310321efef96fc`. The clean repeat took 11.1 seconds after a 22.0-second first build. The two builds matched every file outside the Tantivy index and all verified projection outcomes. The shared ordinary replay reproduced the archived source, binary and all 46 plain-file verdicts across the five path transforms. Exact removal blocked each requested operation and preserved every sibling planner row. Swapped or duplicated lineage, an asserted semantic role and a pending binding were refused. The C++ language, capability-gap and XML-domain checks passed. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXt6cu3I/stage/package/manifest.json) · [Ordinary replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-path-import-verify-B8ho5UQD/ordinary/receipt.json) · [Controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-path-import-verify-B8ho5UQD)

The batch added five retained qualifications to the synchronized stage, zero acquired capabilities, and zero activations. The next candidate family is the four detached directory readers. Their exact directory input and filesystem effects need separate review before extending the import's string-transform boundary.

### H1b cumulative directory-reader batch

The `trim-path-and-directory` registry batch extends `trim-and-path-parts` and adds four exact `in:inode/directory → strings` bindings under the existing retained import interface. The approved MIT source entry and `path_ops.hpp` bytes match all four detached archives and the pinned regular parent. `file_names` reads immediate regular files, `directory_names` reads immediate real directories, `recursive_files` reads regular files recursively, and `symbolic_links` lists child links recursively. The archived Linux fixtures show that a root symlink can resolve to a directory. The child link cases distinguish enumeration from following a link. These observations apply to the pinned fixtures and toolchain. [Manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXCZZULP/stage/package/manifest.json) · [Lineage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXCZZULP/stage/package/evidence/retained-import.json)

The verifier checks the exact declared path input, the compiled directory-to-JSON chain, and both initial destination states for each archived fixture. A fresh ordinary replay mounted the source fixtures read-only with separate writable destinations. All 64 executions reproduced the archived verdicts, including 24 invalid-root refusals that preserved the initial destination state. All four emitted sources and executable hashes matched, and each exact removal blocked its own goal while preserving every sibling raw row. Rehashed controls refused a string input substituted for the directory type and an altered destination effect on a failed read. The registry rejected a cyclic batch. [Ordinary replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-directory-import-verify-e4SxhaJr/ordinary/receipt.json) · [Controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-directory-import-verify-e4SxhaJr)

~~~sh
make .build/v5-inventory .build/v5-miner
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
p="$r/v5-queue-XXH5XMi9/stage/package"
reg=$(sha256sum v5/sources.json | cut -d ' ' -f1)
.build/v5-inventory --stage-reviewed-bindings trim-path-and-directory "$p" \
  d15aee96917ff440f58f76270e3ca48575268dcfcf2bce951805c865aae3af63 \
  --source-registry v5/sources.json "$reg"
~~~

The sealed manifest is `616209773211a95028ce6344e287efff1174704bc45a53826e43ab4d8afe9e88`. Its 1,390 pins verified. The live Tantivy, SQLite and Soufflé checks agreed on 22 rows and one class. Nineteen active rows are represented, 58 remain detached, and 28 remain pending. Native contract lookup returned exactly the four readers for the directory input. The earlier contracts, port rows and raw executable bundle matched the path batch. The 13.7-second first build and 9.6-second clean repeat matched every file outside the Tantivy index and all observed projection results. The previous path batch reproduced its frozen preflight, and language, capability-gap and XML-domain checks passed. Four retained qualifications entered the isolated stage. Distinct acquisitions and activations were zero. [Preflight](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXCZZULP/review.json) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXlgRK1M/stage/package/manifest.json)

The next archive listing audit needs to account for TAR and ZIP rows that share a component and effect. The structured projection currently uses the component as its provider key. Compare the exact MIME bindings and their observed format handling before proposing a synchronized representation.

### H1b archive listing identity audit

The miner reverified four current-parent detached bindings. `x41` supplies all-member listings and `x42` supplies regular-file listings. Each has distinct TAR and ZIP logical IDs, raw binding digests, contract hashes and input ports. The four bindings represent two capabilities. All detached archives carry the same approved local source record, project notice and libarchive notices. The installed libarchive 3.8.11 library, headers and notices matched the recorded hashes, as did the cached package and signature bytes. The regular parent and cumulative directory stage both lack the archive source entry. [Audit receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-archive-import-audit-H3IxhheD/audit.json) · [Verified bindings](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-archive-import-audit-H3IxhheD/verified-bindings.json)

The existing exact-binding trial reproduced receipt SHA-256 `5eb20f0a7e70bbb13dbd023d3e13db2248790d0498ee79350d7f513c4fb810dd` in a private filesystem overlay. SQLite and Soufflé resolved the same four effect and port pairs, and Tantivy preserved their individual identities. Each exact removal left the other three available. All three views rejected a swapped sibling contract digest. The component-only join produced four false routes. In disposable copies of the current stage's SQLite projection, adding either component's second MIME row failed the unique constraint in both `provider` and `port`. [Reproduced exact trial](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-archive-import-audit-H3IxhheD/exact/receipt.json) · [Regular projection failures](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-archive-import-audit-H3IxhheD/regular-collisions.json)

The MIME in the binding key identifies the construction port. The ZIP-labelled bindings also enumerated a valid TAR through libarchive's content detection. The stored `a\b` and `a/b` ZIP spellings both produced `a/b` on the tested runtime. The staged scope describes libarchive-reported names and supplies no MIME-validation or raw-filename preservation guarantee. [Format and spelling evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-archive-import-audit-H3IxhheD/format-observations.json)

The agreed direction for the first opt-in successor is an additive `interfaces.qualified_bindings` view for these four rows. It preserves the component-keyed compatibility projection and the executable bundle. The manifest interface identifies the following version and files. [Existing exact-binding proof and commands](../../unllm-upgrade/docs/V5_HARNESS_INVENTORY.md#t8-archive-binding-identity-across-catalog-views)

~~~json
{
  "version": "unllm.qualified-row-bindings/1",
  "records": "qualified-bindings.json",
  "review_registry": "evidence/qualified-bindings-registry.json",
  "database": "contracts.sqlite",
  "table": "binding",
  "lexical_pack": "packs/qualified-bindings",
  "facts": "binding-facts",
  "rules": "binding-rules.dl"
}
~~~

`qualified-bindings.json` uses the same schema ID with a `records` array. Each entry contains the existing exact binding `binding` record and package-relative `contract`, `source_registry` and `manifest` paths, plus `manifest_sha256`. The three files live under `evidence/retained-bindings/<logical_id>/`, with the original detached contract and registry bytes. The binding's `contract_sha256` hashes that original contract file. Contract evidence references are relative to its containing directory. The original registry pin must match the contract source field. The frozen review registry supplies the matching approved source entry missing from the regular parent. The complete original manifest and its file pins remain the evidence boundary.

SQLite reuses the tested `binding` table shape with `logical_id` as primary key. The key and raw row use SHA-256 of sorted compact UTF-8 JSON without a final newline. Tantivy uses the tested document target `unllm:binding:<logical_id>/<binding_sha256>/<contract_sha256>/<effect>`. Soufflé reuses the logical-ID join over `Binding`, `Ports`, `Qualification` and `NamedEffect`. A consumer must join effect, input and output to the exact raw row, logical identity and contract hash before admission. Property checks read the canonical contract's `claims` and their pinned evidence. An unmatched opt-in lookup returns no candidate. Compatibility lookup has a separate entry point. The archive rows await admission through this new view. [Audit artifacts](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-archive-import-audit-H3IxhheD)

### H1b opt-in archive listing stage

The archive successor sealed four exact binding registrations for two retained capabilities under `unllm.qualified-row-bindings/1`. It keeps each original detached manifest, contract, source registry, runtime evidence and notices. Each source entry matches the frozen review registry, and every structural port and callable matches the raw row in the inherited bundle. The structured projection adds only the exact `binding` table. Verification compares every inherited SQLite table and its schema with the pinned compatibility parent. The original lexical pack, logic relations, canonical contracts and executable bundle match the directory stage. [Manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XX3VuH1F/stage/package/manifest.json) · [Opt-in records](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XX3VuH1F/stage/package/qualified-bindings.json) · [Stage review](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XX3VuH1F/qualified-review.json)

~~~sh
make .build/v5-inventory .build/v5-miner
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
.build/v5-inventory --stage-qualified-archives "$r/v5-queue-XXCZZULP/stage/package" \
  616209773211a95028ce6344e287efff1174704bc45a53826e43ab4d8afe9e88 \
  "$r/v5-queue-XXH5XMi9/stage/package" \
  --source-registry v5/sources.json "$(sha256sum v5/sources.json | cut -d ' ' -f1)"
~~~

The sealed manifest `2d98998b2e43daa5bf3e7a34ded353d73b85f1f4426b17102a01d841740f5b88` verified 1,492 file pins. The 6.9-second build and 6.4-second repeat matched every file outside the new Tantivy index and all recorded projection outcomes. Every qualified document resolved in the live index, and the Soufflé result reproduced the four exact audited identities. Removing each binding from disposable copies left the other three visible across all three backends. Six rehashed controls refused sibling contract swaps in the three views, altered rules, drift in a compatibility property, and a missing interface. Default archive lookups returned empty and the directory lookup reproduced its parent result. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXj3J78g/stage/package/manifest.json) · [Exact removal results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-qualified-archive-verify-WJmRO9Nh/removal.tsv) · [Mutation receipts](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-qualified-archive-verify-WJmRO9Nh/negative-controls.sha256)

The candidate stays in private staging. The language, capability-gap and XML-domain checks passed. Main independently verified the 108 exact lookup trials, the three live projections, all 40 archived ordinary checks, and all 12 surviving plans after exact removals. The compatibility reconciliation still reports its 22 row contracts and one class. The clean repeat rebuilt the qualified views from frozen inputs. Interrupted or incremental recovery of the new interface remains open.

Next, reconcile both views in the migration ledger and prepare a registry-driven cross-family batch from `named_sets`, `object_keys`, `schedule` and `reverse_groups`. Their four current-parent receipts join to approved source entries and carry no selector or alias condition. The batch needs to preserve the existing JSON root and graph prerequisites, the exact layers specialization, and the writer's separately recorded scope. The archive-specific admission rules still limit the current opt-in view to the four verified listing bindings.

### H1b combined binding reconciliation and cross-family batch preparation

The existing staged-review command now rechecks the qualified archive view alongside the compatibility view. It verifies exact SQLite rows, queries every archived binding's Tantivy document, and reruns Soufflé from the sealed facts. The two views join the active ledger by logical binding, raw revision, and contract and evidence hashes. An overlap or a missing active identity stops reconciliation. On `2d98998b`, 23 of 105 active rows are projected, 54 remain detached and 28 await qualification. The staged union has 22 compatibility and four opt-in row bindings, representing 24 distinct row capability IDs and one separately counted class. The four TAR and ZIP bindings contribute two capability IDs. [Combined review](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-staged-binding-preflight-XXpVT11b/receipt.json) · [Independent archive controls](../../unllm-upgrade/docs/evidence/v5-harness/t8-h1b-archive-catalog.json)

The registry's `structured-io-and-graph` selection verified four next candidates against their exact current-parent receipts, approved direct jobs and matching original source registry entries. It records each precondition, the archived ordinary chain and the companion dispositions. The counts below are archived case counts. The preparation makes these four eligible for staged review and leaves their current admission unchanged.

| Candidate | Archived ordinary chain | Cases |
| --- | --- | ---: |
| `named_sets` | `named_sets → write_named_sets` | 40 |
| `object_keys` | `object_keys → write_texts` | 24 |
| `schedule` | `read_named_sets → schedule → write_nested_lists` | 26 |
| `reverse_groups` | `read_nested_lists → reverse_groups → write_nested_lists` | 20 |

The receipt preserves the JSON object and graph prerequisites as declared claims and retains the layers specialization. The `write_texts` companion remains detached with its per-record UTF-8 and byte-bound conditions. [Prepared batch](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-qualified-batch-review-XXsYdXYj/receipt.json)

~~~sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
p="$r/v5-queue-XX3VuH1F/stage/package"
base="$r/v5-queue-XXH5XMi9/stage/package"
pin=2d98998b2e43daa5bf3e7a34ded353d73b85f1f4426b17102a01d841740f5b88
reg=$(sha256sum v5/sources.json | cut -d ' ' -f1)
.build/v5-inventory --review-staged-bindings "$p" "$pin" \
  --source-registry v5/sources.json "$reg" --parent "$base"
.build/v5-inventory --prepare-qualified-batch structured-io-and-graph "$p" "$pin" "$base" \
  --source-registry v5/sources.json "$reg"
~~~

Clean repeats reproduced the combined receipt `582506666c3ee403f29d74ceb030a831be428c14d72744b92051b7a9d1a907ca` and batch receipt `6d0b8604cb4a58849f4be62c3d7fcd7df351275d21b5b31872162bde433499cd` byte for byte. The prior directory review also reproduced. A projected archive row, a changed source approval, and a repeated batch member were refused. Language, capability-gap and XML-domain checks passed. [Regression and refusal receipts](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-combined-binding-review-OHyepWcd)

### H1b opt-in structured I/O and graph batch

One inventory command stages the four prepared bindings. It carries the original detached archives forward, verifies the same source approval and direct-job fields, and checks the pinned source closure against the executable bundle. For `x02` and `x04` it verifies both the declared `providers/structure.hpp` and the emitter's `headers/structure.hpp`. For `schedule` it preserves the raw registration with omitted `args` and validates the empty callable parameter contract. The existing JSON and graph preconditions remain attached to the original contracts, including the complete acyclic graph scope for `schedule`. The `write_texts` writer and its per-record restrictions, named-set and nested-list aliases, and other companions retain their previous dispositions.

~~~sh
make .build/v5-inventory .build/v5-miner
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
.build/v5-inventory --stage-qualified-batch structured-io-and-graph \
  "$r/v5-queue-XX3VuH1F/stage/package" \
  2d98998b2e43daa5bf3e7a34ded353d73b85f1f4426b17102a01d841740f5b88 \
  "$r/v5-queue-XXH5XMi9/stage/package" \
  --source-registry v5/sources.json "$(sha256sum v5/sources.json | cut -d ' ' -f1)"
~~~

Manifest `91639372081a6a180266b0b7ca20c0df6906a96b53676bf7776fa222ec1f7cfc` verified all 1,574 files. It adds `review_batches` to the existing opt-in records document. The field identifies the ordered batch selections in the pinned review registry. The four existing exact archive records, compatibility projections and executable bundle match their parent. The rebuilt exact SQLite, live Tantivy and fresh Soufflé views agree on eight bindings. Of 105 active ledger entries, 27 are represented, 50 remain detached and 28 are pending. The staged union contains 30 row bindings, 27 distinct row capabilities and one separately counted class. Four retained qualifications entered this stage, with zero new acquisitions and zero activations. [Manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXRgVqOQ/stage/package/manifest.json) · [Combined review](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXRgVqOQ/qualified-review.json)

An archived ordinary replay rebuilt all four programs. Their emitter and binary hashes matched and all 110 file checks reproduced their original verdicts. Removing each raw row blocked complete delivery for that goal and preserved all 107 sibling rows. Removing `reverse_groups` left the previously observed partial flat reversal. Four rehashed controls refused an unregistered batch, altered job fixture, swapped contract digest and changed effective header. Reapplying the same batch to the successor refused already-projected members. The language, capability-gap, XML-domain and native harness checks passed. [Ordinary replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-structured-candidate-B80Ld4i1/ordinary/receipt.json) · [Refusal and regression evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-structured-candidate-B80Ld4i1)

The 26.5-second first build and 13.7-second clean repeat have identical canonical files outside the opt-in Tantivy directory. The Tantivy segment content agrees after normalizing segment IDs, and review receipts agree after removing the generation digest. The shared stage path required no new provider code or per-binding fixture authoring. One replay driver reused all four original suites. The timings cover stage execution. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXtCgWcc/stage/package/manifest.json) · [Evidence pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-structured-candidate-B80Ld4i1/evidence.sha256)

Interrupting the process group during private Tantivy indexing left the incomplete package under `.package`. The final package path stayed absent and the parent digest matched the input pin. A fresh 19.6-second retry from that parent sealed `0318c9b2a6ce29a336ac49b7653977523e3c3fb34d3956c2ee084df7181d4479`, with matching canonical files and normalized review results. Recovery for this stage is a fresh rebuild. [Interruption and retry pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-structured-candidate-B80Ld4i1/recovery-evidence.sha256)

The next batch preflight covers the four retained XPath readers, `xml_names`, `xml_text`, `xml_paths` and `xml_attributes`. Their direct jobs and current-parent evidence are already recorded. The current exact admission checks require an empty parameter contract and one ordinary result record. The XPath rows instead take a typed `xpath` parameter and pin multiple ordinary trials, including invalid parameter controls. The next implementation increment must validate that shared shape, preserve the NUL-free node-set scope and retain the per-reader element scope. The existing restricted XML escaping contract remains separate.

### H1b retained XPath selector matrix preflight

The registry's `xml-xpath-readers` batch uses one `xml-xpath/1` review profile for all four readers. It joins raw ordered arguments `["xpath"]` to the legacy planner and canonical contract parameter `xpath:text`, verifies both source and compiled headers, and reuses the signed pugixml runtime and dependency notice pins. It reruns the original standalone client and ordinary emitter against the archived fixture matrix. The scoped writer is reviewed once for the batch, then checked against each successful emitted value. The writer's detached disposition remains in the receipt.

~~~sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
.build/v5-inventory --prepare-qualified-batch xml-xpath-readers \
  "$r/v5-queue-XXRgVqOQ/stage/package" \
  91639372081a6a180266b0b7ca20c0df6906a96b53676bf7776fa222ec1f7cfc \
  "$r/v5-queue-XXH5XMi9/stage/package" \
  --source-registry v5/sources.json "$(sha256sum v5/sources.json | cut -d ' ' -f1)"
~~~

The batch receipt carries `evidence_profile` and sets `admission` to `review-only`. Each candidate carries `selector_abi`, the original precondition claim, and an ordinary replay summary with distinct `declared_scope` and `observed_scope_controls`. The declared success scope assumes a readable, parseable document and NUL-free node-set XPath. The `xml_paths` contract limits successful paths to element selections. Direct probes return the same result as the prefix before an embedded NUL. Scalar XPath is refused. The path reader refuses selected attributes and produces paths for tested text and CDATA nodes outside its element scope. Those outcomes document runtime behavior and leave the selector admission obligations open. The existing exact stage rejects this review-only profile at entry.

| Binding | Ordinary selector trials | Ordinary file checks | Expected runtime refusals |
| --- | ---: | ---: | ---: |
| `xml_names` | 7 | 20 | 8 |
| `xml_text` | 6 | 22 | 8 |
| `xml_paths` | 7 | 20 | 12 |
| `xml_attributes` | 6 | 20 | 8 |

All 82 ordinary checks reproduced their archived binary hashes and verdicts. The batch passed 26 exact-removal controls, 12 malformed-parameter refusals, and 54 standalone cases in two processes per case. Four extra direct executions matched the archived embedded-NUL result to the selector prefix. The 134.5-second first run and 120.4-second repeat produced byte-identical receipts and all eight detailed replay files. The shared profile adds four registry entries and reuses the archived clients and fixtures. It adds zero qualified bindings to the stage and zero newly acquired capabilities. [Review receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-qualified-batch-review-XXVaCDYf/receipt.json) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-qualified-batch-review-XXXtiAAz/receipt.json)

Rehashed controls refused a widened `xml_paths` result scope and a changed signed runtime pin. Publishing the review-only batch was refused. The existing structured batch's preparation replay matched its frozen receipt. Language, capability-gap, XML-domain and native harness regressions passed. The active catalog retained its original digest. Next, define an isolated selector-admission check against the independent consumer cases. Query text can establish the NUL condition and query return category. The element-result obligation also depends on the parsed document and needs evidence tied to the input used for delivery. [Control and receipt pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xpath-preflight-RaIAT7wP/evidence.sha256)

### H1b private XPath snapshot admission pilot

The isolated checker accepts bounded UTF-8 documents and selectors. It checks for embedded NUL before parsing, consumes the entire document with Qt's XML stream reader, excludes DTDs and non-UTF-8 declarations, and requires a node-set query under the pinned pugixml runtime. For `xml_paths`, it checks the actual selected nodes for element type. The limits in this pilot are 256 KiB per document and 4,096 bytes per selector.

The checker and the unchanged ordinary emitted program each parse the same captured document bytes. The runner feeds those bytes to the emitter's program through a read-only `bwrap --ro-bind-data` mount. The path-replacement control captured an element document, replaced the original with mixed content, and observed the expected element-scope refusal on the replacement. The read-only mount retained the captured digest, refused an attempted write, and the ordinary program delivered the original element path. A rehashed review receipt with the wrong raw binding digest was refused. The companion writer stays at its existing detached scope. [Pilot receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xpath-admission-XXKo0esN/receipt.json)

~~~sh
make .build/v5-xpath-admission
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
.build/v5-xpath-admission "$r/v5-queue-XXRgVqOQ/stage/package" \
  91639372081a6a180266b0b7ca20c0df6906a96b53676bf7776fa222ec1f7cfc \
  "$r/v5-qualified-batch-review-XXVaCDYf/receipt.json" \
  b22ae425baa8a2396d24be40cde39dd24ff6cbe138981b293794646d7c34ffe1 \
  ../unllm-upgrade/experiments/boilerplate/stress/v5/xml_reader_preflight_cases.json \
  31918bdedf2eb95eaf5087bc028a7c107425b6d78a2b4dbc181443614277c512
~~~

The 61 predeclared cases include 22 admissions and 39 refusals. Eighteen ordinary binaries passed all 44 fixture deliveries across absent and existing destinations, plus the captured-input transfer. All 78 refusal checks preserved their expected destination state. The successful UTF-8 BOM test and refused contradictory encoding control fix the tested encoding boundary. The 87.1-second first run and 85.1-second clean repeat yielded byte-identical receipts. Language, capability-gap, XML-domain and native harness tests passed. The receipt pins the catalog, review, independent input cases, both executables, emission tools and parser libraries. The test stays private with zero catalog admissions or activations. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xpath-admission-XXOC4lVk/receipt.json)

### H1b full remaining active inventory baseline

Frozen tools at `735996e11fa894a1fcc8efbdad3dec169ccdeadf` reviewed all 105 active rows against `91639372` and its regular qualification parent `d15aee96`. The 78-row benchmark consists of 50 detached and 28 pending rows, with 27 already projected rows held as controls. Historical archived versions stay outside this active run and retain their separate inventory entries. [Frozen inventory](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-full-inventory-baseline-JD2n3Ktj/inventory.json) · [Tool and registry pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-full-inventory-baseline-JD2n3Ktj/pins.sha256)

The frozen command `v5-miner backfill PACKAGE SHA --profile full-remaining` exited at qualification profile resolution with `Missing reviewed qualification batch`. The audit classified all 78 rows. Scheduler dispatch reached zero individual rows, staged zero with zero edits, and made zero individual automatic set-aside decisions. The baseline records the same shared dispatch blocker on each exact identity. Manual effort in this run was the cohort audit and command setup. Historical hand-authored lists, fixtures and code supply inherited evidence with unmeasured labour. The run did not reach a point where it could measure individual intervention requirements. Next, replace the shared profile selection blocker with ledger-driven dispatch under the existing eligibility and review gates, then rerun the same inventory. [Baseline receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-full-inventory-baseline-JD2n3Ktj/baseline.json)

### H1b ledger-driven dispatch over all 78 remaining active bindings

The native dispatcher independently reconstructs the entire frozen cohort and joins each binding by its raw digest. It applies the existing exact evidence and stage verifier to the eligible rows. The run generates one private batch selection from the passing rows and carries its digest in `unllm.h1b-active-dispatch/1`. The original registry supplies source and job approval. The private copy adds only the generated selection. No family list or binding fixture was edited for this run.

~~~sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
f="$r/v5-h1b-full-inventory-baseline-JD2n3Ktj"
.build/v5-inventory --dispatch-active-inventory \
  "$r/v5-queue-XXRgVqOQ/stage/package" \
  91639372081a6a180266b0b7ca20c0df6906a96b53676bf7776fa222ec1f7cfc \
  "$r/v5-queue-XXH5XMi9/stage/package" "$f/inventory.json" \
  4e8bfa2e8e8ea71bd999e7fb795360b1c42b3fa2bfa79ce2dfa0cbe7326ec4f0 \
  --source-registry "$f/registry.json" \
  cba301c77a5a51e01b7ba30edcb4c48cc6d4fb16a223dd0fe80209d676bd2d48
~~~

The baseline reached zero individual binding decisions. The new run reached all 78, with mutually exclusive outcomes of one staged, 76 automatically set aside and one requiring intervention. `named_lists` staged with zero fresh per-binding edits, using an inherited approved job, hand-authored fixture and prior ordinary qualification. That same binding counts under inherited evidence, so this run established zero bindings staged using only automatically authored assets. `nested_lists` needs a verifiable link between its archived source receipt and the approved direct job. The dispatcher left that evidence intact. Shared work comprised the new dispatch code and verification. Fresh per-binding edits were zero. Historical authoring time and shared human effort were unmeasured. [Dispatch receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-inventory-dispatch-XXgZULSx/receipt.json)

| Automatic set-aside reason | Bindings |
| --- | ---: |
| Missing qualification evidence | 28 |
| Domain-scoped evidence | 19 |
| Typed parameters need their intake gate | 10 |
| Structural binding needs its intake gate | 9 |
| Selector-scoped evidence | 7 |
| Alias-scoped evidence | 2 |
| Record-scoped evidence | 1 |

The successor verified all 1,598 files and live exact SQLite, Tantivy and Soufflé. The active review moved from 27 to 28 projected rows. The executable bundle, previous eight opt-in records and compatibility projections matched the parent. The 26.3-second first run and 29.0-second clean repeat had identical dispositions, canonical files outside the Tantivy directory, and Tantivy segment contents after ID normalization. Rehashed cohorts with a missing row or repeated identity were refused, as was an incorrect input pin. Language, capability-gap, XML-domain and native harness regressions passed. The run performed no activation. [Stage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXk1tahQ/stage/package/manifest.json) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-inventory-dispatch-XXPHg3H0/receipt.json) · [Controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-dispatch-verify-beJ8eynz/evidence.sha256)

Lack of sealed qualification evidence is the largest set-aside reason. Zero of those 28 exact IDs appear in the current registry's direct jobs or qualifier rule lists. The next increment uses full-cohort source and qualifier discovery to find reusable approved source and oracle paths, then measures how many can enter qualification without new per-binding setup. [Pending profile audit](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-dispatch-verify-beJ8eynz/pending-profile-audit.json)

### H1b source and oracle discovery over the 28 missing qualifications

The native discovery command reuses the full dispatch cohort check. For each pending row it verifies the effective header digest, joins to the same hashed member in existing local source archives, and checks the archive, all retained source members and the project license notice once per source. Operation declarations must match the binding ID, both ports, callable and ordered arguments before the command links an archived gallery case. The receipt carries fixture input digests and either expected values or named-test identifiers from the verified gallery. It records related declarations separately when the exact port or binding differs.

~~~sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
f="$r/v5-h1b-full-inventory-baseline-JD2n3Ktj"
p="$r/v5-queue-XXRgVqOQ/stage/package"
sha256sum --quiet -c "$f/pins.sha256" || exit 1
.build/v5-inventory --discover-pending-sources "$p" \
  91639372081a6a180266b0b7ca20c0df6906a96b53676bf7776fa222ec1f7cfc \
  "$r/v5-queue-XXH5XMi9/stage/package" "$f/inventory.json" \
  "$(sha256sum "$f/inventory.json" | cut -d ' ' -f1)" \
  --source-registry "$f/registry.json" "$(sha256sum "$f/registry.json" | cut -d ' ' -f1)"
~~~

Of 28 bindings, 24 match exact header bytes across four pinned project archives. The registry has no matching member record for `reconcile`, `inflate`, `gzip_intermediate` or `flatten_row_groups`. Seventeen bindings have exact declarations and archived examples. Sixteen gallery cases match the binding's file-input port. Ten of those give explicit expected values, six of them parameter-free. Six use named checks. The seventeenth case exercises `store_text_rows` with a text file that needs a reader before the writer's `strings` port. Five ZIP bindings share declarations with TAR rows, and `read_named_lists` has a related named-operation declaration. Those six retain their own identities and await exact evidence. [Discovery receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-source-discovery-XXwGpLJb/receipt.json)

Zero targets are in the matching source records' callable approvals, direct jobs or exact qualifier rules. The archived examples are reusable source inputs for developing the qualification harness. Independent qualification, target execution and staged yield were zero. The 11.4-second audit and 11.3-second repeat produced identical receipts. A rehashed cohort with an omitted row was refused, and the existing full dispatch reproduced all 78 outcomes. Language, capability-gap, XML-domain and native harness regressions passed. The implementation required one shared discovery path and zero per-binding edits. Human authoring time was unmeasured. The next increment derives source-and-oracle review bundles for the entire cohort, preserving companion requirements, missing source findings and the exact scope approvals needed before execution. The fresh source-batch intake uses a separately prepared manifest from H5b. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-source-discovery-XXk3NfbT/receipt.json) · [Controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-source-audit-ig5dV6pi)

### H1b source and fixture review bundle

The generator reruns discovery on the pinned active cohort, then writes one review record per logical binding ID. Each record carries the exact raw binding, ledger revision and outstanding qualification requirements. The shared archive records carry the existing source and rights records, verified source members and project notices. The package stores materials once by SHA-256 and links each applicable fixture to its original gallery assertion. File-input companions and output writers remain explicit. All 17 fixtures are archived upstream examples. Their independent qualification remains pending. [Review manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-pending-review-XXtadMtz/review/manifest.json)

The 24 archive-backed records and four Git header leads account for all 28 bindings. Seventeen archive-backed records refer to fixtures, with four distinct input files and six parameter-free value assertions. The Git leads for `reconcile`, `inflate`, `gzip_intermediate` and `flatten_row_groups` match the frozen binding header hashes. Three leads include the repository root license at the pinned commit. License applicability and dependency closure remain pending for all four. The generator reused the four manually collected Git locators and existing upstream fixtures. It required shared review tooling and zero fresh binding fixtures or source edits. Historical and shared human effort remains unmeasured. [Verified overlaps](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-review-verify-8HmbjsWN/verified-overlaps.json) · [Pinned Git leads](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-source-audit-ig5dV6pi/git-source-leads.tsv)

~~~sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
f="$r/v5-h1b-full-inventory-baseline-JD2n3Ktj"
sha256sum --quiet -c "$f/pins.sha256" || exit 1
.build/v5-inventory --prepare-pending-source-review \
  "$r/v5-queue-XXRgVqOQ/stage/package" \
  91639372081a6a180266b0b7ca20c0df6906a96b53676bf7776fa222ec1f7cfc \
  "$r/v5-queue-XXH5XMi9/stage/package" "$f/inventory.json" \
  "$(sha256sum "$f/inventory.json" | cut -d ' ' -f1)" \
  --source-registry "$f/registry.json" "$(sha256sum "$f/registry.json" | cut -d ' ' -f1)" \
  --git-leads "$r/v5-h1b-source-audit-ig5dV6pi/git-source-leads.tsv" \
  fb9f644576e22d78c353559493c649cfc83ad2e5292fa8fc87c54b1199684e9c
~~~

Manifest `bb959f7fb3ea6eb263df4400f99102abc95b32aa1ca407e792798828cff82ca1` and all 48 file pins reproduced in a clean directory. The first build took 6.3 seconds and the repeat took 6.7 seconds. Verification rehashed every raw binding, material reference and review record and matched the embedded discovery document to its prior receipt. Rehashed controls refused a swapped Git digest and a duplicate lead. Language, capability-gap, XML-domain and native harness checks passed. All 28 records are review-only. New qualification, target execution and catalog staging were zero. Next, extract a shared qualification path for parameter-free file-to-value readers and exercise it on the already approved `object_keys` and `archive_files_zip` controls. The six pending value leads become eligible for execution after exact source and callable review. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-pending-review-XXDxYu3Y/review/manifest.json) · [Controls and tool pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-review-verify-8HmbjsWN)

### H1b shared file-to-string-sequence qualification replay

The replay discovers parameter-free file-to-`strings` bindings in the verified exact view and reuses their sealed fixtures. The existing archive fixture builder materializes the archived TAR and ZIP cases, including spelling controls, into the same byte-input format as the JSON cases. All input digests are checked against the original ordinary receipt. One C++ client calls each verified reader directly through its exact header and callable. The runner checks the recorded runtime pins separately. Ordinary emission runs after validating the successful direct outputs against the independently scoped `write_texts` contract for UTF-8 and the per-record signed integer bound.

~~~sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
.build/v5-inventory --replay-file-values \
  "$r/v5-queue-XXk1tahQ/stage/package" \
  6f61746dd99d14505eae2ad5717f27d2cde4a72e27147fcee445ae6e61d56fe6 \
  "$r/v5-queue-XXH5XMi9/stage/package"
~~~

The same entry point found all five qualifying bindings. It replayed `object_keys` and the four TAR and ZIP all-member and regular-file bindings, representing three existing capabilities. It passed 44 standalone cases in two fresh processes per case. All 31 successful values satisfied the writer scope. The 88 ordinary executions reproduced five archived emitter and executable hashes and all file verdicts across absent and existing destinations. Each exact removal blocked delivery and preserved all 107 sibling rows. Two same-port substitutions reached the direct value oracle and failed where the all-member result included entries the regular-file operation excludes. Wrong package pins and a compatibility-only package were refused. [Replay receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-file-value-replay-XXjnoPd5/receipt.json)

This work adds one reusable direct client and one shared replay path. It reuses the original cases and archive generators without new per-binding code or fixture authoring. Human authoring time remains unmeasured. The first run took 73.9 seconds and the 43.1-second clean repeat produced the same receipt and fixture hashes. Language, capability-gap, XML-domain and native harness regressions passed. The tested scope is the exact staged view and the scoped string writer. New capability yield and catalog stages were zero. The next increment connects prepared source-review inputs to this qualification path with exact authorization checks before execution. The pending review includes five string-value leads and one integer-value lead. Integer delivery requires its own verified writer path, and the fresh H5b screening has zero ready candidates. [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-file-value-replay-XXmcpwdq/receipt.json) · [Control and tool pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-file-value-verify-ggwVylhA/pins.sha256)

### H1b file-value admission

The intake command uses the same structural route check as the approved reader replay. For retained bindings it verifies both catalog packages, rederives source and fixture matches from the pinned active cohort, and binds Git locators and notices to the original independently pinned TSV. It preserves the full projection preflight as historical lineage. For fresh screening it verifies the admitted goal, its diagnostic and the screened inputs, derives the two structural edges from the typed task and checks both catalogs for duplicates. Review and discovery evidence grant zero candidate executions. [Fresh screening manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-h1b-fresh-source-GZqAPbe2/manifest.json)

~~~sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
f="$r/v5-h1b-full-inventory-baseline-JD2n3Ktj"
sha256sum --quiet -c "$f/pins.sha256" || exit 1
common=("$r/v5-queue-XXH5XMi9/stage/package" "$f/inventory.json"
  4e8bfa2e8e8ea71bd999e7fb795360b1c42b3fa2bfa79ce2dfa0cbe7326ec4f0
  --source-registry "$f/registry.json"
  cba301c77a5a51e01b7ba30edcb4c48cc6d4fb16a223dd0fe80209d676bd2d48)
.build/v5-inventory --review-file-value-admission "$r/v5-queue-XXRgVqOQ/stage/package" \
  91639372081a6a180266b0b7ca20c0df6906a96b53676bf7776fa222ec1f7cfc "${common[@]}" \
  "$r/v5-h1b-pending-review-XXtadMtz/review/manifest.json" \
  bb959f7fb3ea6eb263df4400f99102abc95b32aa1ca407e792798828cff82ca1 \
  --git-leads-sha256 fb9f644576e22d78c353559493c649cfc83ad2e5292fa8fc87c54b1199684e9c
.build/v5-inventory --review-file-value-admission "$r/v5-queue-XXk1tahQ/stage/package" \
  6f61746dd99d14505eae2ad5717f27d2cde4a72e27147fcee445ae6e61d56fe6 "${common[@]}" \
  "$r/../v5-h1b-fresh-source-GZqAPbe2/manifest.json" \
  647f98bb8b8ad63d6f64911a31623193815f68a4ddbb02222558dab9bcc8a754
~~~

The retained run automatically deferred all 28 bindings with explicit prerequisites. Nine have parameter-free file-to-strings signatures, five with direct archived value fixtures. Two have parameter-free integer-sequence signatures, one with a direct value fixture. Of the other 17, six need parameter or guard support, four need a file-input companion and seven have different output types. Four of the six parameterized bindings also have archived direct value fixtures. These fixture counts overlap the route counts. All 28 lack exact callable approval, an approved qualification route and independent evidence. The four Git-only leads also need source-closure review. The fresh run deferred its one json-c candidate and confirmed both missing structural edges for the admitted integer count goal. There were zero fresh per-binding edits, zero reader compilations or executions, zero staged bindings and zero distinct capability acquisitions. Both runs reused manually prepared inputs. Shared and historical authoring effort was unmeasured. [Retained receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-file-value-admission-XXjawCOz/receipt.json) · [Fresh receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-file-value-admission-XX3ivcUH/receipt.json)

Each clean repeat reproduced its receipt byte for byte. Execution traces showed no compiler, index helper, planner, emitter or candidate process. Retained checks took 1.61 and 1.55 seconds, and fresh checks took 0.93 and 0.95 seconds under tracing. Seven negative controls refused forged callable scope, substituted Git provenance and notice, a repinned Git locator list, forged fresh readiness, unrelated gap edges and a stale digest. The old discovery receipt and five-reader qualification replay still matched byte for byte. Language, capability-gap, XML-domain and harness regressions passed. The next reusable increment is to verify how the signed-64-bit writer evidence can support file-value qualification using approved measured-output paths as controls. [Controls, timings and pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-file-value-admission-verify-2msi5fAe/pins.sha256)

### H1b signed integer writer reuse in the file-value harness

The opt-in replay verifies the detached writer manifest against the regular parent, joins the exact `j85/write_numbers` row and effective header in both packages, and checks the source registry approval, signed-64-bit ABI and installed json-c pins. The sealed writer trials supply both measured-output controls. The existing common C++ client directly calls `read_lines` and the selected measure, then the shared file oracle checks the ordinary emitted chain. The integer scope check requires integral JSON values representable as signed 64-bit integers. The detached standalone writer evidence covers both signed limits and exact decimal encoding beyond binary64 precision. The measured-output controls use the legacy text reader and cover the two tested compositions. [Original numeric writer stage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-write-numbers-XX4pevSw/stage/manifest.json)

~~~sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
.build/v5-inventory --replay-file-values "$r/v5-queue-XXk1tahQ/stage/package" \
  6f61746dd99d14505eae2ad5717f27d2cde4a72e27147fcee445ae6e61d56fe6 \
  "$r/v5-queue-XXH5XMi9/stage/package" --integer-writer \
  "$r/v5-write-numbers-XX4pevSw/stage/manifest.json" \
  039d3c68859a10d23a6537a65360c1b498d853ebb9171e6d441d9e9d702590aa
~~~

Twelve direct fixtures passed twice each. Twenty ordinary file observations reproduced both original emitter and program digests, including preserved directory targets and missing parents, and the exact truncated prefixes under the two output limits. Removing the writer left the same typed sink hole in both controls and preserved all 107 other raw rows. Substituting byte length for item count reached the value oracle and failed on empty input. Four intake negatives refused rehashed ABI and fixture changes, string sibling evidence and an incorrect manifest digest. The original numeric writer qualification reproduced its manifest and the five string reader regression reproduced its receipt. The first 13.24-second run and 21.80-second clean repeat produced the same integer replay receipt, SHA-256 `9dc82d87a16a3807d1aa39b3896be2ace8f4f6585c764bb8bf964c1d67d62805`. This work reused the existing native client and twelve measured-output fixtures with zero per-binding edits. Shared and historical human effort was unmeasured. New capability yield and catalog activations were zero. [Replay receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-file-value-integer-replay-XX0DVcnF/receipt.json) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-file-value-integer-replay-XX3k5SDu/receipt.json) · [Controls and tool pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-file-value-integer-verify-edxjIr9f/pins.sha256)

The six retained direct-value leads still need exact callable, probe and independent-evidence review. A proposed next H1b track is one review packet for the five string leads and the TAR integer-size lead. Both output types now have reusable control evidence, so the packet can focus on source scope and missing oracles across the cohort.

### H1b retained file-value approval packet

The packet selects the six direct-value leads from the sealed 28-row admission receipt. It pins each raw binding, logical ID and header, and joins both local MIT source archives to their existing rights and runtime records. The requested scope covers `archive_directories`, `archive_symlinks` and `archive_sizes` on uncompressed synthetic USTAR, plus `database_tables`, `database_views` and `integrity_check` on read-only synthetic SQLite. All six lack exact callable and qualification-route approval. The single decision belongs to the user or designated V5 evaluator and covers local build, sandboxed direct and ordinary checks, exact removal and detached evidence preparation using the recorded one-worker budget. [Approval packet](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-retained-file-value-batch-2BwgMTau/README.md) · [Pinned manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-retained-file-value-batch-2BwgMTau/manifest.json)

Seven input files regenerated byte for byte. Independent GNU tar and SQLite fixture readbacks matched all 15 manually specified value arrays. The packet adds 12 prospective input-failure cases, including missing files and malformed containers, with explicit destination-preservation checks for ordinary emission. The SQLite integrity scope covers healthy and unreadable inputs. Diagnostics for structurally readable corruption still lack evidence. Six expected-output tables and two fixture groups were hand-authored, with zero per-binding code edits. No candidate was run or staged, and distinct acquisition yield is zero. After approval, the shared qualifier still needs to accept the reviewed pending rows as candidates. Manifest SHA-256 is `a6422a23bbef34fb4c9ccdd8cf3d978d450dfbe905ce0f75ce37de920be37423`. The later H5b JsonCpp and `std::size` screening is separate and awaits its own execution approval. [Fixture and evidence checksums](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-retained-file-value-batch-2BwgMTau/SHA256SUMS) · [Separate fresh screening](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-h1b-source-batch-PBXhWkvX/manifest.json)

### H1b approved retained reader batch stopped at SQLite link verification

The evaluator approved the exact packet in one decision. The shared path consumes its unchanged fixtures and validates the exact raw bindings, source archives, compiled header, dependency pins and companion writers. It uses the existing direct client, ordinary planner/emitter and exact removal. Each completed member gets an observation receipt and releases its scratch executables. The command is supervised with the approved 600-second limit and uses the existing 8-second sandbox case limit. [Evaluator approval record](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-retained-file-value-decision-VxGcqa9m/approval.json)

~~~sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
timeout --signal=KILL 600s .build/v5-inventory --qualify-retained-file-values \
  "$r/v5-queue-XXk1tahQ/stage/package" "$r/v5-queue-XXH5XMi9/stage/package" \
  "$r/v5-h1b-retained-file-value-batch-2BwgMTau/manifest.json" \
  "$r/v5-h1b-retained-file-value-decision-VxGcqa9m/approval.json" \
  f1925c821ea7978b2650dc32c1e58c772ee1df98c9370c785eafda0ba949a6f3 \
  "$r/v5-write-numbers-XX4pevSw/stage/manifest.json"
~~~

Three TAR bindings passed with detached evidence. The harness checked 15 direct fixtures twice each, 30 ordinary cases and three exact removals. Each removal preserved 107 other raw rows. All 12 ordinary missing or malformed input failures preserved the destination state. Four separate output-limit checks on valid input left the one-byte prefix `[`, including when replacing an existing file. These are bounded observations for the frozen fixture domains. No binding entered the staged catalog. [Batch receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-retained-file-value-qualification-XXg3KRkp/receipt.json)

The batch stopped on `database_tables` at the shared linked-runtime check, before any SQLite behavior probes. The new verifier incorrectly requests the key `libsqlite3.so.3`. Static ELF readback of the blocked binary and the pinned runtime shows `libsqlite3.so.0`, which resolves to `libsqlite3.so.3.54.1` with the authorized digest. The other two SQLite members are unrun. The one run took 47.16 seconds of wall time and 44.76 CPU seconds. The interval from decision recording to run start was 2 minutes 52 seconds including compilation and review. Hands-on time and token usage were unmeasured. The only new implementation is shared tooling. There were zero provider edits and zero new per-binding fixtures this turn, with six manually authored oracle tables inherited from packet preparation. Proposed next track is to derive the expected SQLite SONAME from the pinned ELF file and resume just the three SQLite rows after evaluator review. [Static diagnosis](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-retained-file-value-decision-VxGcqa9m/sqlite-loader-readback.txt) · [Evidence pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-retained-file-value-decision-VxGcqa9m/evidence.sha256)

### H1b retained reader resume completed

The runtime verifier checks the installed library digest, reads the ELF SONAME, requires a matching executable `DT_NEEDED` entry, and compares the resolved shared object's digest. The first resume preflight compared JsonCpp signed and unsigned count representations. It stopped before building or running a candidate. The corrected comparison preserves the exact numerical case count. The resume validates the prior receipt against the same approval, packet, catalog and toolchain, and carries its completed observations by digest. [Resume evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h1b-retained-file-value-resume-VKef43sU/evidence.sha256)

~~~sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
timeout --signal=KILL 552s .build/v5-inventory --qualify-retained-file-values \
  "$r/v5-queue-XXk1tahQ/stage/package" "$r/v5-queue-XXH5XMi9/stage/package" \
  "$r/v5-h1b-retained-file-value-batch-2BwgMTau/manifest.json" \
  "$r/v5-h1b-retained-file-value-decision-VxGcqa9m/approval.json" \
  f1925c821ea7978b2650dc32c1e58c772ee1df98c9370c785eafda0ba949a6f3 \
  "$r/v5-write-numbers-XX4pevSw/stage/manifest.json" --resume \
  "$r/v5-retained-file-value-qualification-XXg3KRkp/receipt.json" \
  2c2ba5506d229cd22bec1c2c55d1d3e890a1cb813ceb5df9421c7e2b9f6cbd1c
~~~

All three SQLite readers passed on the pinned `libsqlite3.so.0`. The shared verifier rejected an incorrect digest and a different pinned library whose SONAME the SQLite executable does not need. The joined result has six detached passes, 27 direct fixtures run twice, 54 ordinary file checks and six exact removals preserving 107 sibling rows each. All 24 ordinary input-failure checks preserved the destination. Four separate writer-limit controls left the one-byte prefix `[`. Evidence is limited to the packet's synthetic USTAR and SQLite domains. The resumed qualification ran only the three SQLite bindings in 46.20 seconds. The two candidate-bearing runs used 93.36 seconds of wall time and 89.22 CPU seconds. There were zero per-binding edits or new fixtures during qualification. Six inherited oracle tables and two fixture groups were hand-authored during preparation. Manual review time remains unmeasured. Catalog staging and distinct acquisition yield were zero. Proposed next track is independent scope review and preparation of the six detached records for the existing staged-catalog review process. [Joined receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-retained-file-value-qualification-XXIHzTfC/receipt.json)

### H1b installed picker inventory on candidate 6f61746d

The migration runner joins the installed picker catalog, payload and provenance manifests by card ID, hashes each declared file, and checks that the payload tree contains exactly the manifest's files. Each card's implementation identity combines the payload map digest with a digest of its declared origin, selector and verified local donor file map. The card revision also binds the original card row digest. The original documents remain content-addressed in the snapshot. The `picker_inventory` view exposes the revision and its disposition, and `picker_file` records the verified paths and file hashes. All cards retain explicit pending reasons for rendering, dependency and rights scope, and independent construction qualification. [Candidate-bound ledger](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXwdrETU/snapshot/ledger.sqlite) · [Ledger summary](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXwdrETU/snapshot/summary.json)

~~~sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
w="$r/v5-picker-migration-verify-wu7odxAC"
.build/v5-inventory "$r/v5-queue-XXk1tahQ/stage/package" \
  6f61746dd99d14505eae2ad5717f27d2cde4a72e27147fcee445ae6e61d56fe6 \
  --frozen "$r/v5-migration-XXZ54mW8/snapshot" \
  304356b713d780760d05a075031901c6bedec7181f8970ffcfc26de9fbf12b40 \
  --picker-library "$w/inputs.json" \
  474db5c1b6f2aa1fe7acd56e1a5f51f89d0594243292ad8433ba1d74ee3f29d5
~~~

The ledger accounts for 32 cards, 82 payload files and 64 donor references across 57 distinct donor paths. Independent readback reproduced every new revision and preserved all 32 original card row hashes. Clean and upgraded frozen replays produced the same SQLite digest `dd611b6694994f5422f7d752c187ed69c03a8fd4271d00cb6c969019847df492`. A changed payload, missing provenance document and changed donor file all refused in isolated copies. SQLite integrity, foreign-key and language checks passed. The six prior detached reader receipts remain available. There were zero activations. Proposed next track is main's independent candidate-bound inventory readback before another H1b exit decision. Historic compressed and nonstandard inventory remains outside this check. [Recomputed revisions](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-picker-migration-verify-wu7odxAC/recomputed-revisions.tsv) · [Evidence pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-picker-migration-verify-wu7odxAC/evidence.sha256)

### H1b template-package inventory on candidate 6f61746d

The legacy template-package importer binds each schema-version-1 catalog row to its declared upstream repository, revision, archive digest and derivation, plus the verified local template and license paths and digests. The `template_inventory` view exposes exact revisions and pending dispositions. The `template_file` table records asset hashes by occurrence. Frozen replay rechecks the live catalog and all recorded asset pins. Template rendering, dependency and rights review, and construction qualification remain pending for the C++ package. The historical Python template is recorded as archival data outside the verified C++ route. [Successor ledger](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXSHCr0T/snapshot/ledger.sqlite)

~~~sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
.build/v5-inventory "$r/v5-queue-XXk1tahQ/stage/package" \
  6f61746dd99d14505eae2ad5717f27d2cde4a72e27147fcee445ae6e61d56fe6 \
  --frozen "$r/v5-migration-XXwdrETU/snapshot" \
  dd611b6694994f5422f7d752c187ed69c03a8fd4271d00cb6c969019847df492 \
  --picker-library "$r/v5-picker-migration-verify-wu7odxAC/inputs.json" \
  474db5c1b6f2aa1fe7acd56e1a5f51f89d0594243292ad8433ba1d74ee3f29d5 \
  --template-packages "$r/v5-template-migration-verify-yn1vvD0o/inputs.json" \
  616b3e8a18c77766990ae466ba641ca866ca08006e8c3531b45fbe0d3c35227e
~~~

Two catalogs in the pinned picker ledger account for all three template-package occurrences and eight file references. Independent readback recomputed two distinct exact revisions. Installed and historical `cpp-namespace-file-pair` share one revision covering `header.h.j2`, `source.cpp.j2` and `LICENSE`. Initial and clean imports from the picker ledger and replay from the upgraded frozen snapshot produced SQLite digest `1f0280484b74cf061f84059ec5d6960247af13286503ecdab5ad79f9bd545e0b`. The three source row digests and picker rows matched the previous ledger. A changed template, missing license and changed license were refused in isolated controls. Both package IDs returned zero hits in the candidate's qualified provider, ordinary and opt-in binding, and class lookups. SQLite integrity, foreign-key and C++ language checks passed. No templates were rendered, staged or activated. Main's next track is independent readback for the H1b exit reassessment. Historical formats beyond the frozen unpacked inventory remain unverified. [Summary](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXSHCr0T/snapshot/summary.json) · [Evidence pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-template-migration-verify-yn1vvD0o/evidence.sha256)

### H1b supported B15, B16 and B19 legacy inventory

The shared migration runner uses the existing main scope profile to load the three remaining supported formats. B16's checksum manifest feeds the picker asset join, with source records indexed by card ID. File-list records and retained snippet donors verify against local donor bytes. The three native-adapter records bind their declared API and package lists to the archived adapter payload. Dependency closure, rights and construction qualification remain pending. The B19 loader verifies the frozen checksum manifest and keeps each role's callable, header, package list and required roles in the original order. B15 catalog and provenance bytes must match the installed picker. The `picker_alias_inventory` view links each historical occurrence to the same installed revision. These links add zero distinct revisions or duplicate assets. [Main scope profile](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-supported-legacy-migration-YH5ERKpT/scope.json)

~~~sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
.build/v5-inventory "$r/v5-queue-XXk1tahQ/stage/package" \
  6f61746dd99d14505eae2ad5717f27d2cde4a72e27147fcee445ae6e61d56fe6 \
  --frozen "$r/v5-migration-XXSHCr0T/snapshot" \
  1f0280484b74cf061f84059ec5d6960247af13286503ecdab5ad79f9bd545e0b \
  --picker-library "$r/v5-picker-migration-verify-wu7odxAC/inputs.json" \
  474db5c1b6f2aa1fe7acd56e1a5f51f89d0594243292ad8433ba1d74ee3f29d5 \
  --template-packages "$r/v5-template-migration-verify-yn1vvD0o/inputs.json" \
  616b3e8a18c77766990ae466ba641ca866ca08006e8c3531b45fbe0d3c35227e \
  --legacy-formats "$r/v5-supported-legacy-migration-YH5ERKpT/scope.json" \
  c03aef38d3a3d46215c4c8fbe1d7909561f1a261fdeebe4311997b0f0155f059
~~~

The successor accounted for 43 B16 cards, 82 payload files and 68 verified donor-file references, 11 B19 roles with seven headers, and 32 B15 alias occurrences. The existing picker and template joins matched the previous ledger. Independent readback recomputed all 43 B16 revisions and verified B19's ordered rows and header pins, plus every B15 alias target. Clean and upgraded frozen replays yielded identical SQLite digest `a1a4025c98cad4c9682db25e3a414248e2fd6cc9031d03b74297dd3c04f3c6e2`. Isolated controls rejected a repinned B15 catalog that differed from its target, a changed B16 payload and a reordered B19 role input. SQLite integrity, foreign-key and language checks passed. New entries remain legacy-only pending review. Activations were zero. Main's next track is independent readback of this candidate-bound ledger and H1b exit reassessment on the supported scope. [Ledger](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXCBRone/snapshot/ledger.sqlite) · [Summary](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXCBRone/snapshot/summary.json) · [Evidence pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-supported-legacy-migration-YH5ERKpT/evidence.sha256)

### H1b category coverage across both admitted views

The shared archive and batch generator derives primary-family coverage from all admitted contracts. It counts each canonical row capability once and records the number of exact bindings separately. The versioned manifest field `interfaces.category_coverage` advertises `unllm.qualified-category-coverage/1`. In `contracts.sqlite`, `binding_category` joins the logical ID, raw binding hash and contract hash to the original component, binding and ports. Join `binding_facet` on `(view, logical_id)` to read the contract's declared memberships. The inherited component-keyed tables remain available to legacy consumers. The original coverage bytes are pinned at `evidence/qualified-category-parent.json`. Existing program and application evidence in the matrix retains its inherited scope. The `u84` class is counted separately.

~~~sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
w="$r/v5-qualified-category-verify-lMX4aQx2"
parent="$r/v5-queue-XXk1tahQ/stage/package"
base="$r/v5-queue-XXH5XMi9/stage/package"
p="$r/v5-qualified-category-stage-XXiIZ8M2/stage/package"
pin=39e3064d147e7bc1f9f2def107b4ac055f963f602692d922b3cc8aea027cbb28
.build/v5-inventory --stage-qualified-categories "$parent" \
  6f61746dd99d14505eae2ad5717f27d2cde4a72e27147fcee445ae6e61d56fe6
.build/v5-inventory --review-staged-bindings "$p" "$pin" \
  --source-registry "$r/v5-h1b-full-inventory-baseline-JD2n3Ktj/registry.json" \
  cba301c77a5a51e01b7ba30edcb4c48cc6d4fb16a223dd0fe80209d676bd2d48 --parent "$base"
.build/v5-inventory "$p" "$pin" \
  --frozen "$r/v5-migration-XXCBRone/snapshot" \
  a1a4025c98cad4c9682db25e3a414248e2fd6cc9031d03b74297dd3c04f3c6e2 \
  --picker-library "$w/picker.json" 9f27de6d9ffd2b4a48d4966019d9518c90efa8093ff917b89fd88c6668d853b0 \
  --template-packages "$w/template.json" d1019917f5fadfdf83ec26e6454ca90bc5aaa864020f8698144c0eb7eec55f32 \
  --legacy-formats "$r/v5-supported-legacy-migration-YH5ERKpT/scope.json" \
  c03aef38d3a3d46215c4c8fbe1d7909561f1a261fdeebe4311997b0f0155f059
~~~

Family coverage rose from 22 to 28 distinct qualified row capabilities. The 31 exact bindings comprise 22 compatibility and nine opt-in rows with 430 declared facet memberships. `x01/named_lists` has its `files_storage` category and application memberships. `x41` and `x42` each retain separate ZIP and TAR bindings under one capability. `d82/schedule` counts under `algorithms` as `parallel_layers`. The two `x10` bindings retain their separate ports and facets. All 28 pending and 49 detached active bindings are absent from both category tables. The active and compiled-bundle pins match the prior review. Acquisition, qualification promotion and activation counts are zero. [Sealed candidate](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-qualified-category-stage-XXiIZ8M2/stage/package/manifest.json) · [Coverage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-qualified-category-stage-XXiIZ8M2/stage/package/coverage.json) · [Exact readback](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-qualified-category-verify-lMX4aQx2/binding-categories.tsv)

Fresh staging reproduced the manifest, coverage and SQLite bytes. Live SQLite, Tantivy and Soufflé checks reproduced the combined review at `4f8e40c75c6ec76e54594ad5694d33cb1124bf8a198237929f589270f1019ab0`. A separate JSON-to-SQL readback matched all 430 memberships to the original contracts. Three rehashed copies refused an omitted coverage member, missing exact facets and an undeclared index. The supported inventory rows match the prior ledger. Frozen replay reproduced the successor SQLite ledger at `07b79007d0e2f4d587974d9aa73dce074fff03aae0f2d0cfc590c85fc1c13a59`. The C++ language, gap and harness checks passed. The proposed next step is independent main-side coverage reconstruction on this manifest and protected-delivery rollback replay before the H1b exit decision. [Combined review](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-staged-binding-preflight-XXI0fVdf/receipt.json) · [Ledger](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXF4AWw1/snapshot/ledger.sqlite) · [Evidence pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-qualified-category-verify-lMX4aQx2/evidence.sha256)

### H1b category discovery in Tantivy, SQLite and Soufflé

The shared category generator builds `unllm.qualified-category-discovery/1` from the admitted compatibility and opt-in contracts. Technical labels use the contract's declared primary family when deriving child paths. An explicitly named secondary family remains a separate root. Application labels have their own namespace and flat membership. Aliases retain declared spellings and a normalized display form. Unsupported labels and conflicting normalized IDs require reviewed vocabulary mappings. Each discovery row carries its view, logical binding ID, raw hash and contract hash. The existing `category_coverage` interface and the legacy lexical and effect lookup remain available. Category discovery establishes membership for browsing.

The manifest advertises the `category_node`, `category_parent`, `category_alias`, and `category_direct` tables and the recursive `category_membership` view in `contracts.sqlite`. Soufflé produces `CategoryAncestor` and `CategoryMembership` from the pinned `category-facts` and `category-rules.dl`. Tantivy's `packs/qualified-categories` uses role `category/<canonical path>` for exact membership and indexes paths and aliases as text. The query reader returns `pid<TAB>doc_id`. Join both values to the shard's passage and document rows. The document URL is `unllm:category-binding:<view>/<logical_id>/<raw_sha256>/<contract_sha256>`.

~~~sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
p="$r/v5-qualified-category-stage-XXKgLKJD/stage/package"
pin=88848f72d5d797f7bd92a0a8a99b0184122832f7e704d28f6d55a3dfc25c0cef
.build/v5-inventory --stage-qualified-categories \
  "$r/v5-qualified-category-stage-XXiIZ8M2/stage/package" \
  39e3064d147e7bc1f9f2def107b4ac055f963f602692d922b3cc8aea027cbb28
.build/v5-inventory --review-staged-bindings "$p" "$pin" \
  --source-registry "$r/v5-h1b-full-inventory-baseline-JD2n3Ktj/registry.json" \
  cba301c77a5a51e01b7ba30edcb4c48cc6d4fb16a223dd0fe80209d676bd2d48 \
  --parent "$r/v5-queue-XXH5XMi9/stage/package"

w=$(mktemp -d "$r/v5-category-query-XXXXXXXX")
ref=${UNLLM_TANTIVY_REFERENCE_DIR:-../unllm-upgrade/search/target/release}
c++ -std=c++17 v5/fixtures/tantivy-category-query.cpp "$ref/libunllm_search.a" \
  -ldl -lpthread -lm -o "$w/query"
category=technical/files_storage/archive_inventory
pack="$p/packs/qualified-categories"
sqlite3 -tabs "$p/contracts.sqlite" \
  "SELECT * FROM category_membership WHERE category='$category' ORDER BY 1,2,3"
../unllm-upgrade/.deps/bin/souffle -F "$p/category-facts" -D "$w" "$p/category-rules.dl"
awk -F '\t' -v category="$category" '$1==category' "$w/CategoryMembership.csv" | LC_ALL=C sort
"$w/query" "$pack/tantivy" "category/$category" 'archive inventory' 32 |
while IFS=$'\t' read -r pid doc; do
  sqlite3 -list "$pack/shard-000.sqlite" \
    "SELECT p.section||char(9)||replace(substr(d.url,24),'/',char(9)) FROM passages p JOIN docs d USING(doc_id) WHERE p.pid=$pid AND p.doc_id=$doc"
done | LC_ALL=C sort
sha256sum "$w/query" > "$w/query.sha256"
rm "$w/query"
~~~

Live review compared all 44 paths and 59 declared or normalized aliases across 115 exact membership pairs. The 17 `files_storage` hits include `x01/named_lists` through its child category. Both archive operations retain separate ZIP and TAR rows under the same archive category. The category coverage remains 28 capabilities across 31 bindings. `u84` retains its separate class projection, and all 77 pending or detached active rows are outside category discovery. Three count-preserving swaps were rejected in the SQL rows, the Soufflé inputs, and the live Tantivy index. The index control retained the verified source shard. [Stage receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-qualified-category-stage-XXKgLKJD/receipt.json) · [Live review](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-staged-binding-preflight-XXTeRLff/receipt.json) · [Evidence pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-category-discovery-verify-CZu6qG6H/evidence.sha256)

The clean repeat sealed `905cdd6a12d2c443359f25cdd35af57db5683c60f528c6116475124fe763ae46`. Every file outside the new Tantivy index matched byte for byte. Its segment payloads and metadata matched after normalizing the generated segment ID. The C++ language, gap, and harness checks passed. The candidate-bound supported inventory at `48cce604176502dbfa0dcfacd33e8798b386ebda1dd9e64a4770204ad52c8f39` reproduced the prior picker, template, alias, and role joins. No production activation occurred. Proposed next track is independent main-side category readback and protected rollback replay on the exact successor for the H1b exit review. [Sealed candidate](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-qualified-category-stage-XXKgLKJD/stage/package/manifest.json) · [Clean repeat](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-qualified-category-stage-XXyNoWo6/stage/package/manifest.json) · [Supported inventory](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXuRcjpF/snapshot/ledger.sqlite)

### H1b category discovery for qualified classes

The shared generator now advertises `unllm.qualified-category-discovery/2`. It uses the admitted `class-contracts.json` to derive class category memberships and verifies the source header and exact contract hash. SQLite's `category_class_identity` exposes provider, C++ type, header, implementation hash, and contract hash. Its `category_class_membership` view resolves ancestors over the same graph as row categories. Soufflé exposes the equivalent `ClassCategoryMembership` and expands aliases in `ClassCategoryAlias`. Tantivy's category pack uses the same category roles and a class document URL of `unllm:category-class:<provider>/<implementation_sha256>/<contract_sha256>`. The version 1 package and row readback are still accepted.

~~~sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
p="$r/v5-qualified-category-stage-XXA2RjPW/stage/package"
pin=1822836cbc91f88f4be6f49895747f59e5f65aab900d8fad09689b545b6038ff
.build/v5-inventory --stage-qualified-categories \
  "$r/v5-qualified-category-stage-XXKgLKJD/stage/package" \
  88848f72d5d797f7bd92a0a8a99b0184122832f7e704d28f6d55a3dfc25c0cef
.build/v5-inventory --stage-qualified-categories \
  "$r/v5-queue-XXk1tahQ/stage/package" \
  6f61746dd99d14505eae2ad5717f27d2cde4a72e27147fcee445ae6e61d56fe6
.build/v5-inventory --review-staged-bindings "$p" "$pin" \
  --source-registry "$r/v5-h1b-full-inventory-baseline-JD2n3Ktj/registry.json" \
  cba301c77a5a51e01b7ba30edcb4c48cc6d4fb16a223dd0fe80209d676bd2d48 \
  --parent "$r/v5-queue-XXH5XMi9/stage/package"

w=$(mktemp -d "$r/v5-class-category-query-XXXXXXXX")
ref=${UNLLM_TANTIVY_REFERENCE_DIR:-../unllm-upgrade/search/target/release}
c++ -std=c++17 v5/fixtures/tantivy-category-query.cpp "$ref/libunllm_search.a" \
  -ldl -lpthread -lm -o "$w/query"
pack="$p/packs/qualified-categories"
sqlite3 -list -separator $'\t' "$p/contracts.sqlite" \
  "SELECT a.alias,c.* FROM category_class_membership c JOIN category_alias a USING(category) WHERE a.alias='scheduling'"
../unllm-upgrade/.deps/bin/souffle -F "$p/category-facts" -D "$w" "$p/category-rules.dl"
awk -F '\t' '$1=="scheduling"' "$w/ClassCategoryAlias.csv"
"$w/query" "$pack/tantivy" category/application/scheduling scheduling 33 |
while IFS=$'\t' read -r pid doc; do
  sqlite3 -list -separator $'\t' "$pack/shard-000.sqlite" \
    "ATTACH DATABASE '$p/contracts.sqlite' AS contracts; SELECT 'scheduling',t.section,c.* FROM passages t JOIN docs d USING(doc_id) JOIN contracts.category_class_identity c ON d.url='unllm:category-class:'||c.provider||'/'||c.implementation_sha256||'/'||c.contract_sha256 WHERE t.pid=$pid AND t.doc_id=$doc"
done
sha256sum "$w/query" > "$w/query.sha256"
rm "$w/query"
~~~

All three engines returned four exact class memberships and five alias matches for `u84`. The queue declaration inherits `technical/application_state`. The class also has direct memberships for scheduling and desktop applications. The 115 row memberships remain byte-identical, and 77 pending or detached rows remained excluded. The stage retains 28 distinct row capabilities across 31 row bindings and one separately counted class. Verification refused changed implementation, type, category or alias evidence, a live Tantivy class-to-row substitution with the same passage counts, and an unordered managed-file list.

The generator sorts Tantivy's managed-file inventory before sealing. The clean and incremental builds match after normalizing generated segment IDs alone. The supported legacy inventory joins matched the prior ledger. The language, gap, and harness checks passed. The candidate is staged for review. [Candidate manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-qualified-category-stage-XXA2RjPW/stage/package/manifest.json) · [Clean replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-qualified-category-stage-XXV15O6M/stage/package/manifest.json) · [Live review](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-staged-binding-preflight-XXOQehUo/receipt.json) · [Candidate-bound ledger](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXM4W9yw/snapshot/ledger.sqlite) · [Evidence pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-class-category-final-1YHpDQoG/evidence.sha256)

### H1b migration ledger for exact opt-in bindings

The inventory importer uses the sealed `qualified_bindings` view after package validation. It resolves the component, binding ID, and both ports to one raw row and checks the full binding identity, header and original contract-file SHA-256. The reviewed-stage occurrence receives the contract's claim statuses and qualification scope. Its `qualification.provenance` records the opt-in view, candidate pin, exact binding identity, record-set pin, and retained contract, qualification manifest, and source registry references. This evidence applies to the occurrence in the reviewed package. The summary exposes its nine exact binding identities in `stage_opt_in_bindings`.

~~~sh
make .build/v5-inventory
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
inputs="$r/v5-class-category-final-1YHpDQoG"
.build/v5-inventory "$r/v5-qualified-category-stage-XXA2RjPW/stage/package" \
  1822836cbc91f88f4be6f49895747f59e5f65aab900d8fad09689b545b6038ff \
  --frozen "$r/v5-migration-XXM4W9yw/snapshot" \
  ca94550c26d46ec1718e33696d231b8a0104a1cfd92b2b0f8e7e03c15cf0eeb9 \
  --picker-library "$inputs/picker.json" 8167a1ab4786903e55c276fa38e91820a3ead2010046eb065380de2e2ed37afa \
  --template-packages "$inputs/template.json" c4112344a2a513bc3cdfe7e963033c972e0dce738a608d6e8f31dacb3a8f535d \
  --legacy-formats "$r/v5-supported-legacy-migration-YH5ERKpT/scope.json" \
  c03aef38d3a3d46215c4c8fbe1d7909561f1a261fdeebe4311997b0f0155f059
~~~

The ledger matched all 31 rows against main's frozen exact-identity join and `u84` against the typed class projection. Only the nine reviewed-stage opt-in occurrences changed. The 77 excluded raw bindings, all legacy and active dispositions, and the supported picker, template, and ordered-role joins matched the previous ledger. The importer refused a repinned candidate that substituted the TAR contract for the ZIP alias. C++ language and SQLite integrity checks passed. A frozen replay reproduced ledger SHA-256 `f2eea6e36ba7408627bb334c9bd606246e114bac3fec1c5c9e54dee4734a476e`. [Candidate-bound ledger](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXNIWkCy/snapshot/ledger.sqlite) · [Frozen replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-migration-XXMJI6IB/snapshot/ledger.sqlite) · [Evidence pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-opt-in-ledger-verify-JCpUU3ez/evidence.sha256)

### H1b shared enrichment for the ordinary XXH32 pilot

The standard queue uses `unllm.pilot-api-qualification/2` for the two reviewed public APIs. The worker joins standalone evidence to the exact planner binding and header before ordinary checks on that binding. Before staging, the shared enrichment gate checks source identity, direct evidence, ordinary results, exact removal, and the queue's compiled-program receipts. It derives the contract fingerprint from observed direct and ordinary outcomes. The probe profiles retain their own checks. The XXH32 profile checks both passes of the frozen client, the wrong-seed and NUL-truncation controls, the signed runtime, and the seven ordinary fixture results. Older sealed manifests replay through their original verification paths.

~~~sh
make .build/v5-miner check-language
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
.build/v5-miner pilot
make check-v5-queue
r=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
.build/v5-miner verify "$r/v5-queue-XX0fkQBq/stage/package" \
  1a1b95566d7e3f87bf52fb6cdb7017cfe9e6dba2cb18c96d1e3a8873b2c81c55
~~~

The queue reproduced the historical `line_xxh32` adapter bytes and admitted both API bindings through the shared gate. The XXH32 contract fingerprint uses the original oracle pin and observations digest `30d921980fb6c337275e3fa456911390aa6a7c87f8b96772a7ea406553693c1a`. Live Tantivy returned `line_xxh32` for `checksum`. SQLite resolved its exact seed-zero output role and Soufflé confirmed the tested strings-to-integers transform. The baseline and exact-removal arms produced no complete program. [Candidate manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XX0fkQBq/stage/package/manifest.json) · [Direct results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XX0fkQBq/test-xxhash/standalone.json) · [Ordinary results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XX0fkQBq/integration/integration.json)

The recovery regression removes only `line_xxh32.shared_direct` from a disposable copy of the committed materials and repins the checkpoint. The normal queue accepts the checkpoint envelope, then refuses the binding at integration with “Missing or inconsistent shared API direct evidence.” The stage job has zero attempts. The regression recorded and released the nine programs compiled for earlier bindings in that attempted integration. The full queue regression passed. Its successful repeat reproduced both API contracts, semantic ports, ordinary receipts, and the executable bundle pin. Verification also passed on the historical XXH32 stage, the original shared reverse stage, and isolated candidate `1822836c`. [Withheld evidence receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXHDvfA5/missing-api-evidence.json) · [Queue regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXHDvfA5/recovery.json)

Authoring covered the common evidence checks, queue wiring, XXH32 receipt and regression control. The existing adapter, source registry, client and oracle required zero edits. Human time was unmeasured. The full pilot took 132.14 seconds wall time. XXH32 extraction and direct testing took 1.28 combined worker wall seconds. The queue used cached sources and downloaded zero bytes. One known API gained shared qualification coverage, with zero new distinct capabilities or production activations. [Evidence pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-api-gate-verify-DYv6EGsU/evidence.sha256)

### Frozen baseline at catalog cutover

V5 mining, the frozen qualification harness, and the RSI scorer resolve the approved legacy bundle at `unllm/experiments/brick-miner/shared-needs-ot7p54bf/run-1/decisions/bundle`. They verify its original manifest SHA-256 `e4564e3079f0b32b3379a411b170ce9af61ec80ab7938b6a974e724abd538328` and run the strict member checks. The worker mounts that same bundle read-only at its original path. The live catalog is a separate selection. Queue resume still checks the recorded worker and environment pins.

Build the current tools, then use a private mount to rehearse selection of reviewed package `1822836c` while retaining the approved mining baseline. The second mining command substitutes the reviewed package's executable bundle at the legacy path inside a separate private namespace. It must fail before queue initialization.

~~~sh
make .build/v5-miner .build/rsi-score .build/v5-harness check-language
volume=/run/media/whisper/UNLLM_CORPUS
findmnt -n --mountpoint "$volume" || exit 1
corpus="$volume/unllm"
r="$corpus/experiments/brick-miner"
legacy="$r/shared-needs-ot7p54bf/run-1/decisions/bundle"
catalog="$r/v5-qualified-category-stage-XXA2RjPW/stage/package"
printf '%s  %s\n' \
  1822836cbc91f88f4be6f49895747f59e5f65aab900d8fad09689b545b6038ff "$catalog/manifest.json" \
  436db92629463daee559de2cbbc1c81519e12306d5bf01cc6d2883f3140e779c "$catalog/bundle/SHA256SUMS" \
  e4564e3079f0b32b3379a411b170ce9af61ec80ab7938b6a974e724abd538328 "$legacy/SHA256SUMS" |
  sha256sum --strict -c || exit 1
w=$(mktemp -d "$r/v5-baseline-cutover-XXXXXXXX")
mkdir "$w/boilerplate"
ln -s -- "$catalog" "$w/boilerplate/active"
ns=(bwrap --bind / / --ro-bind "$w/boilerplate" "$corpus/boilerplate" --chdir "$PWD" --unshare-net --die-with-parent)
"${ns[@]}" .build/v5-miner pilot
"${ns[@]}" --ro-bind "$catalog/bundle" "$legacy" .build/v5-miner pilot --steps 1
printf '{}' > "$w/changed-contracts.json"
"${ns[@]}" --ro-bind "$w/changed-contracts.json" "$legacy/providers/contracts.json" .build/v5-miner pilot --steps 1
~~~

For RSI input verification, use the original pinned suite, builder, and runtime arguments with `--check-inputs`. Running it through the same private mount checks those inputs and the frozen suite's catalog before scoring. The preflight matched the six public input fields in the original first-generation receipt. The scorer rejected the executable bundle substitution, and the pilot also rejected a changed provider document under the correct legacy manifest. All checks used private mounts. [RSI input preflight](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-baseline-cutover-JXFEeTfq/rsi-pins.json) · [Cutover evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-baseline-cutover-JXFEeTfq/evidence.sha256)

All 18 ordinary pilot jobs finished on their first attempt with the reviewed package selected privately. The worker inventory, queue environment and stage manifest all recorded the approved legacy digest. A zero-step resume outside the private mount returned the same stage and queue status. The frozen URI harness passed with the same legacy reference digest in its historical `active_catalog_sha256` field. The pilot's executable bundle and fixture verdicts matched the prior pilot. The fresh reverse-record fingerprint reflects main's rebuilt planner hash and its derived evidence links. Both the prior pilot and the reviewed package passed verification inside the private layout. [Pilot manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XX4DZlgu/stage/package/manifest.json) · [URI regression](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-baseline-cutover-JXFEeTfq/frozen-uri-harness/receipt.json)

### H1b numeric sequence qualification at ordinary intake

`unllm.numeric-sequence-qualification/1` binds a parameter-free sequence callable to an exact planner row, extracted header, source receipt, C++ client, and independent input and expected-output arrays. The client accepts text or signed-64 input elements selected from the row's declared type. Its output is a signed-64 sequence. The existing text-measures job uses the same client for `x19/byte_lengths` and `x20/item_count`. Both use the frozen measurement oracles and the separately declared file fixtures. The positive transfer covers the ordinary text reader, the selected measure, and the existing number writer. The reader and writer serve as companion bindings on that route.

The integration worker requires the direct evidence before emitting a numeric control. The stage joins direct and ordinary observations to the queue's released-program receipts and recomputes the exact-binding contract fingerprint. Sealed packages with the earlier measurement client use their original verifier path.

~~~sh
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
make check-language check-v5-queue
~~~

The recovery check runs the ordinary queue, then withdraws `item_count.numeric_direct` from a disposable copy of its completed materials. Resume must fail at integration and leave stage at zero attempts. The signed-64 writer replay command in the preceding numeric-writer section exercises its original scope, including both signed extremes and disk-limit effects.

Each approved measure matched seven independent value fixtures in two separate processes and nine file checks through ordinary emission. Both exact removals blocked delivery. The staged bundle reproduced the prior emitted programs and ordinary verdicts. SQLite and Soufflé agreed on the two exact output meanings, and live Tantivy lookups distinguished the two contracts. The missing-evidence control refused before staging, and verification refused a changed direct observation after its outer manifest pin was recomputed. [Staged manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-queue-XXmiG65p/stage/package/manifest.json) · [Missing-evidence receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-recovery-XXh0wKPh/missing-numeric-evidence.json)

The signed-64 transport control preserved the exact signed limits and values beyond binary64 precision. It refused six invalid input forms before invoking a callable. A separate replay of the approved number writer passed twelve direct cases twice and twenty ordinary file checks in 24.781 seconds. Its only receipt delta was the rebuilt planner digest. The shared measures job took 8.674 seconds, including its existing nonnumeric checks. Neither measure required a provider or oracle edit. Shared implementation and a synthetic transport control were authored for this trial. Per-binding elapsed and human effort were not measured. Distinct acquisition yield was zero. [Transport checks](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-numeric-profile-check-u9yxWxnZ/transport-verdicts.tsv) · [Signed-64 writer replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-file-value-integer-replay-XXCF5xBk/receipt.json)

The read-only H5b screening manifest remains outside these jobs. The JsonCpp reader and `std::size` acquisition require a current admitted construction gap and a separate exact-source, callable and job approval before execution. [Screened source batch](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-h1b-source-batch-PBXhWkvX/manifest.json)

### H6 matched GCC 15 integer-array demand trial

The scoped local approval covers the JsonCpp `Json::parseFromStream` reader and GCC 15 `std::size` counter for the frozen ballast-reading goal. The trial verifies the signed source packages, installed headers and selected runtime libraries. JsonCpp validates the document structure and integer value types. A lexical check enforces JSON integer spelling, and the adapter checks the signed 64-bit range. The counter checks the conversion from the library's unsigned size to the signed output ABI. Both adapters and their independent oracle tables were hand-authored.

The reader passed 22 direct cases twice and 44 ordinary file checks. The counter passed six direct cases twice. The combined reader, counter and retained number writer passed 44 ordinary file checks, testing both absent and existing destinations. Removing either required binding prevented delivery. Withholding the counter's direct evidence was refused before staging. The reader and counter took 3.31 and 6.68 seconds in their direct phases. The ordinary and removal phase took 12.33 seconds, with 26.12 seconds for the qualification run after intake. Human effort was unmeasured. This was a bounded local batch with two newly qualified capabilities and no scheduler jobs or activations. The reader's effectless connector is a second binding to the same capability.

The private stage preserves all 108 inherited raw rows and rebuilds the compatibility projections used by the public typed builder. Opt-in and retained-import views stay with the parent. The first public attempt refused nested evidence references. The final stage indexes the same tested receipts as fragments in immediate evidence members and the matched main scorer passed all 13 frozen public cases. This result covers the dedicated typed entry point and the public development oracle. [Stage manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-numeric-demand-XXPP3Ge2/package/manifest.json) · [Miner receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-numeric-demand-XXPP3Ge2/receipt.json) · [Public score](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-numeric-demand-XXPP3Ge2/public-gcc15/receipt.json)

A clean run reproduced the bundle, contracts, semantic ports and direct and ordinary evidence byte for byte. Only Tantivy's segment files differed. Readback also rejected a repinned stage that substituted `std::reverse` for the approved counter callable. The prior numeric stage verified and the signed writer replay reproduced its receipt byte for byte. [Readback and repeat checksums](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-numeric-demand-XXPP3Ge2/final-checks/SHA256SUMS)

~~~sh
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
make .build/v5-inventory check-language
demand_root=/run/media/whisper/UNLLM_CORPUS/unllm
demand_parent="$demand_root/experiments/brick-miner/v5-qualified-category-stage-XXA2RjPW/stage/package"
demand_live=1822836cbc91f88f4be6f49895747f59e5f65aab900d8fad09689b545b6038ff
.build/v5-inventory --qualify-numeric-demand "$demand_parent" "$demand_live" \
  "$demand_root/experiments/v5-h6-integer-array-demand-2p8AXElF/public-handoff" \
  "$demand_root/experiments/v5-h1b-source-batch-PBXhWkvX/manifest.json"
demand_trial="$demand_root/experiments/brick-miner/v5-numeric-demand-XXPP3Ge2"
demand_pin=d957f036a1b8cff849a85b6b5818b70174fcf47a6ffef5045cc1fe34f174a272
.build/v5-inventory --verify-numeric-demand "$demand_trial/package" "$demand_pin"
bash "$demand_root/experiments/v5-h6-gcc15-comparison-zouvvdO0/replay-gcc15.sh" \
  ../unllm-upgrade "$demand_trial/package" "$demand_pin" "$demand_trial/NEW_PUBLIC_REPLAY"
~~~

### H6 additive local catalog for the integer reader and counter

The additive stage starts from the full `1822836c` generation and imports the two existing qualifications and the reader connector from `d957f036`. It uses the shared compatibility and category generators. Inherited exact lookup records, Tantivy segments for the exact-binding view, and pinned evidence matched the parent byte for byte. Live SQLite, Tantivy and Soufflé review covered the compatibility, exact-binding and category views. The dedicated additive preflight checks the parent and qualification-trial pins.

Compatibility bindings went from 22 to 24 and opt-in bindings stayed at nine. Distinct row capabilities went from 28 to 30. Row category memberships went from 115 to 121, with three additions for each operation. The same class retained all four class memberships. All 77 inherited raw exclusions matched, and the reader connector accounts for the one additional uncounted row. The preflight refused `d957f036` for its omitted exact-binding and category views. It also refused a repinned substitution of one category membership that kept the count at 121.

The 16.68-second stage reused the adapters and oracle tables without per-binding edits or new qualification runs. A clean repeat matched every file apart from rebuilt Tantivy segment data. The unchanged public GCC 15 goal passed 13/13 with the same executable digest and behavior as `d957f036`. It contributes no fresh-task transfer evidence. This package is for local review. [Additive manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-numeric-additive-XXyFtifi/package/manifest.json) · [Membership and live query receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-numeric-additive-XXyFtifi/receipt.json) · [Public score](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-numeric-additive-XXyFtifi/public-gcc15/receipt.json)

~~~sh
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
make .build/v5-inventory check-language
additive_root=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
additive_parent="$additive_root/v5-qualified-category-stage-XXA2RjPW/stage/package"
additive_seed="$additive_root/v5-numeric-demand-XXPP3Ge2/package"
additive_base_pin=1822836cbc91f88f4be6f49895747f59e5f65aab900d8fad09689b545b6038ff
additive_seed_pin=d957f036a1b8cff849a85b6b5818b70174fcf47a6ffef5045cc1fe34f174a272
.build/v5-inventory --stage-numeric-additive \
  "$additive_parent" "$additive_base_pin" "$additive_seed" "$additive_seed_pin"
additive_trial="$additive_root/v5-numeric-additive-XXyFtifi"
additive_pin=1862d4b874397ab26d5687b4dfd802007ed0a3f61e0158ed2dd6a254e948cfea
.build/v5-inventory --verify-numeric-additive "$additive_trial/package" "$additive_pin" \
  "$additive_parent" "$additive_base_pin" "$additive_seed" "$additive_seed_pin"
bash "$additive_root/../v5-h6-gcc15-comparison-zouvvdO0/replay-gcc15.sh" \
  ../unllm-upgrade "$additive_trial/package" "$additive_pin" "$additive_trial/NEW_PUBLIC_REPLAY"
~~~

### H6 reviewed local batch selection

`--stage-reviewed-local-batch` takes a pinned selection. The checked-in review registry supplies the admissible parent and qualification manifests, exact binding and contract pins, source identities and connector approvals. The existing qualification verifier establishes the seed evidence. The staging code projects only selected registrations, headers, contracts and evidence fragments and rebuilds the shared compatibility and category views. The existing exact-binding lookups and inherited evidence retain their pins.

The same command staged the reader with its connector and the full reader/counter pair. The reader-only stage exposed only the reader through typed lookup and had no counter document in the lexical shard. The full selection reproduced the approved bundle and passed all 13 public cases. Compatibility bindings were 22 in the parent, 23 with the reader and 24 with the pair. Row memberships were 115, 118 and 121. Both selections preserved all nine opt-in bindings, four class memberships and 77 inherited exclusions. Each carries the same uncounted reader connector. A reader selection carrying the counter's contract pin was refused before a stage directory was allocated. These are selected reuses of the sealed qualification evidence and a repeat of the public goal. Fresh-task transfer remains unmeasured by this run.

Machine wall time was 17.59 seconds for the reader and 17.61 seconds for the pair. The shared change replaced the pair-specific staging logic. The inputs added two approval entries and two selection files, with zero adapter or oracle edits. The historic additive package remained verifiable through its existing command. [Reader manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reviewed-local-batch-XXI6Fs35/package/manifest.json) · [Pair manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reviewed-local-batch-XXdYr4lp/package/manifest.json) · [Public score](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reviewed-local-review-Ss19vdCp/pair.public/receipt.json)

~~~sh
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
make .build/v5-inventory check-language
review_root=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner
review_parent="$review_root/v5-qualified-category-stage-XXA2RjPW/stage/package"
review_qualification="$review_root/v5-numeric-demand-XXPP3Ge2/package"
for review_scope in reader pair; do
  review_selection="v5/fixtures/reviewed-local-$review_scope.json"
  read -r review_selection_pin _ < <(sha256sum "$review_selection")
  .build/v5-inventory --stage-reviewed-local-batch \
    "$review_parent" "$review_qualification" "$review_selection" "$review_selection_pin"
done
~~~

The staging command prints the new package path and manifest pin. Pass them before `PARENT QUALIFICATION SELECTION SHA256` to `--verify-reviewed-local-batch` for readback.

### Current compatibility family reporting

The shared category generator publishes `coverage-compatibility.json` from the admitted compatibility row and class contracts. The combined report also includes the opt-in contracts. The manifest's `compatibility_coverage` points at the current report and `historical_compatibility_coverage` cites the preserved snapshot. The snapshot remains bound to its original compatibility-parent manifest. Historical development evidence and test counts retain their original scope.

The existing main `v5-h1b-category-check` passed all comparisons on both rebuilt selections. Its `retained_family_capabilities` reported exactly 23 for the reader-only stage and 24 for the pair, with the reader under `files_storage` and the counter under `algorithms` in the pair. The original 22-entry snapshot and its parent manifest matched byte for byte in each package. The miner refused a repinned stale report and a repinned swap of the two capabilities between families. Main's checker also refused the swap with both family counts and the overall count held constant. [Reader stage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reviewed-local-batch-XXXWCWK2/package/manifest.json) · [Pair stage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reviewed-local-batch-XXfALVsI/package/manifest.json) · [Membership checks](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-compatibility-family-review-6yppfeVi/SHA256SUMS)

Rebuild either selection with the preceding batch command. Check the printed package and pin with `../unllm-upgrade/build/native/v5-h1b-category-check PACKAGE SHA256 NEW_DIR`. Both repaired packages remain local staged review.

### H5b typed input claim format trial

The disposable package derived from approved pair `e36d8bf5` exposes `interfaces.input_record_claims` with version `unllm.input-record-claims/1`. Its pinned record carries the logical, raw binding and canonical contract digests, the qualification manifest pin, and a typed domain claim with named witness references into three pinned evidence files. The trial consumer checks the matched compatibility row and replays the recorded witness comparisons against the frozen oracle. The numeric reader's `strict_json_int64_array` attachment matched ten named cases, with one stored direct observation and two destination-state observations per case.

The effectless numeric connector and detached `read_lines` were refused as mismatched requests. A package with a repinned connector digest substituted into the numeric record was also refused. The detached LF fixture passed the record shape projection only. The package retains the parent view, contracts, executable bundle and evidence bytes, and has a disposable trial status. [Trial manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-input-claim-trial-XX6DKwtH/package/manifest.json) · [Readback](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-input-claim-trial-XX6DKwtH/readback.json)

~~~sh
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
make .build/v5-input-claim-trial check-language
claim_root=/run/media/whisper/UNLLM_CORPUS/unllm/experiments
.build/v5-input-claim-trial stage \
  "$claim_root/brick-miner/v5-reviewed-local-batch-XXfALVsI/package" \
  v5/fixtures/input-record-claims-numeric.json \
  "$claim_root/v5-h5b-framing-claim-ihkyEiy3/claim-fixture.json"
claim_stage="$claim_root/brick-miner/v5-input-claim-trial-XX6DKwtH/package"
claim_pin=80f54781149ae8dd87968de155ec4edd4a02dd459512fe052db8e8d4b8b878bd
.build/v5-input-claim-trial read "$claim_stage" "$claim_pin" read_json_integer_array
~~~

The `stage` command prints a fresh package path and manifest pin. Supply them to `read` with the exact binding ID. The attachment and readback are for producer and consumer format review.

### H5b exact LF reader staging trial

The shared input-claim staging tool's `stage-lf` mode uses the same attachment schema on frozen pair `e36d8bf5`. The sole record addresses the effectless `x09/read_lines` row directly by logical, raw binding and detached contract digests. The package carries the byte-identical qualification archive at `evidence/retained-bindings/<logical_id>/`. Its manifest is pinned both by the package and by the claim record. The original reviewed fixture is preserved byte for byte. Only its witness paths are rebased to package-relative paths in the generated record. The inherited `sort_lines` compatibility contract and all other parent members retain their file pins.

Local readback verified LF framing and LF exclusion across six distinct frozen cases and 18 stored direct and ordinary observations, including CR and unterminated tails. It refused `sort_lines` despite the shared header and refused a repinned separator claim with only empty and unterminated inputs. The earlier numeric trial reproduced its readback byte for byte. Main owns consumer integration and the saved Guided and Expert replays. [LF package manifest](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-input-claim-trial-XX6EazNk/package/manifest.json) · [Local readback](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-input-claim-trial-XX6EazNk/readback.json)

~~~sh
findmnt -n --mountpoint /run/media/whisper/UNLLM_CORPUS || exit 1
make .build/v5-input-claim-trial check-language
lf_root=/run/media/whisper/UNLLM_CORPUS/unllm/experiments
.build/v5-input-claim-trial stage-lf \
  "$lf_root/brick-miner/v5-reviewed-local-batch-XXfALVsI/package" \
  "$lf_root/brick-miner/v5-read-lines-XXGYMeD0/stage" \
  "$lf_root/v5-h5b-framing-claim-ihkyEiy3/claim-fixture.json"
lf_package="$lf_root/brick-miner/v5-input-claim-trial-XX6EazNk/package"
lf_package_pin=0a7449074b90d2ed13c1a85966a636ddfa6be5eec448beaaa033615088c22e1f
.build/v5-input-claim-trial read "$lf_package" "$lf_package_pin" read_lines
~~~

### H5b code-point length source screen

The local screen for gap `854d6f38` joined the approved goal to catalog `0a744907`. The 111 raw bindings contain three direct `strings` → `integers` rows. The qualified output records identify these as byte length, sequence count and seed-zero XXH32. None has the requested meaning. The pinned vocabulary contains `per_input_item` and lacks `record_code_point_length` and `unicode_code_point`. The earlier miner gap reader refuses the framing-obligation field, so the screen used the unchanged public receipt and a read-only SQLite join. [Source-screen receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-code-point-source-screen-7aFd5LKI/source-screen.json)

The closest pinned source is DuckDB v1.5.6 `length(VARCHAR) -> BIGINT`, reached through the retained `brick_miner::shared::field_text_length` callable. Both local Arch signatures matched the registered signer. The debug source member, MIT notice, adapter Git source and runtime digests matched the existing H048 evidence. That approval covers the detached `rows` → `rows` job. The proposed direct adapter can feed one positioned single-field row per record to column zero and read each checked signed-64 count in order. The existing LF reader still owns record framing. The exact direct adapter and job need a separate local approval, and the typed task needs a way to carry the valid-UTF-8 premise to ordinary lookup. The screen executed no candidates and added no capabilities. [Replay and pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-code-point-source-screen-7aFd5LKI/REPLAY.md)

### H5b framed gap intake

The miner gap reader accepts the producer's two LF input fields only with the plain text sequence input and the supported separator policy. Each field requires its own normalized subset of the admitted obligations. Both lists participate in the gap identity and reconstructed admission. Legacy identities still use the original three fields.

The open intake path verifies the full sealed attachment tree and checks that the input-record attachment leaves its pinned additive parent inventory intact. It reads the inherited inventory without using the attachment to authorize any candidate. Qualification and catalog-review routes retain their existing verifier.

Two replays of input `55aa4aff` on `0a744907` returned `unsupported_semantics` to intake with the original gap and task digests, zero jobs, zero proposed providers and no activation. The three historical receipts retained their exact hashes. `make check-v5-gap` passed eight historical refusals and six framing controls. An admitted replacement obligation with the old identity failed the identity check. An unadmitted obligation with a recomputed identity failed the subset check. The C++ language audit passed. [Intake receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-review-XXXS6FMt/receipt.json) · [Replay and controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XX2AEuKj/controls.json)

~~~sh
make check-v5-gap check-language
experiments=/run/media/whisper/UNLLM_CORPUS/unllm/experiments
gap="$experiments/v5-h5b-code-point-intent-gap-7Lm87kNh/verified-a/scalars/gap/gap.json"
package="$experiments/brick-miner/v5-input-claim-trial-XX6EazNk/package"
.build/v5-gap-review "$gap" 55aa4afffdedd32abb7dd830be4c0a196ce441dbb9d30a4f75b10d2a58e53a7b \
  "$package" "$package" 0a7449074b90d2ed13c1a85966a636ddfa6be5eec448beaaa033615088c22e1f
~~~

### H5b confirmed UTF-8 premise intake

The gap reader now accepts the confirmed `valid_utf8` domain on a plain text string input. The domain and its normalized obligation subset travel together in the admitted identity. Main's sealed gap `d2b37508` retains the S1 and `field.file.input.domain` links. Malformed-input behavior remains unspecified. Two byte-identical returns preserved the original gap, typed-task and diagnostic identities and reported `returned_to_intake` for `unsupported_semantics`, with zero jobs, proposals or activation. [Premise intake receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-review-XXybrTJC/receipt.json)

`make check-v5-gap check-language` replayed both premise and plain input twice. The plain gap `ba518627` still produces `bb83a5a4`. The older framed receipt `402e2ae1` and three legacy receipts retained their exact hashes. The suite rejected six new mutations, including broken field-to-obligation links, a substituted admitted obligation with a stale identity, and an unadmitted obligation with a recomputed identity. The controls record the receipt paths and full pins for main's return readback. [Controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XX7gtEXw/controls.json) · [External pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XX7gtEXw/external-pins.sha256)

### H5b strict JSON count gap intake

The gap reader accepts `strict_json_int64_array` for JSON integer inputs under the existing confirmed-obligation rules. The pinned gap `0f8687cc` carries S2, S6 and `field.file.input.domain`. The schema check now reaches package verification. Wrong MIME, wrong port, missing obligations and a substitution with a stale identity all refuse. The UTF-8, plain, older framed and legacy receipt hashes still match. [Regression controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXShaqQq/controls.json)

Both exact-origin attempts on `cb664994` refused before inventory return with `Qualified view changed inherited manifest metadata`. The generic verifier compares the reader-only additive header against its compatibility parent. They differ in bundle hash, status and the reviewed-local-batch interface. This checkpoint leaves the package gate in place. The next review can connect the existing batch verifier with its pinned parent, qualification and selection. [Blocker and pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-strict-json-gap-hOqr8XiG/blocker.json)

~~~sh
make check-v5-gap check-language
experiments=/run/media/whisper/UNLLM_CORPUS/unllm/experiments
gap="$experiments/v5-h5b-catalog-miss-E4myqk15/verified-a/reader-only/jobs/file-build-ACDMrw/gap.json"
package="$experiments/brick-miner/v5-reviewed-local-batch-XXXWCWK2/package"
.build/v5-gap-review "$gap" bf9fb1191ed0a4539e8deb0613b93556aee5d9eda89638608fc1816a812ef636 \
  "$package" "$package" cb664994c9cbf1aa7489bd6e4f1ff7740f4609fa52b820afefe6be9a21793f47
~~~

### H5b reviewed reader-only catalog return

The explicit batch option checks a `catalog_review` gap against its exact origin and review manifest. It calls the existing read-only batch verifier in `v5-inventory` with the pinned parent, qualification and selection. A substituted pair selection with its correct hash fails against the reader-only manifest. A different review package fails the origin check. The default generic verifier continues to refuse the additive header. [Controls and external pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-controls-XXnZqdv5/controls.json)

Two returns on `cb664994` matched byte for byte. The pinned inventory has 110 raw bindings, the JSON integer reader and its connector, `write_numbers`, and zero direct `integers` → `integers` bindings. The disposition is `no_direct_binding_in_reviewed_catalog`, with the original gap and task identity and zero jobs, proposals or activation. The legacy and UTF-8 receipt hashes still match. `make check-v5-gap check-language` passed. Main can run its independent return readback with the original gap and this exact package. [Returned receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-review-XXeJvLfN/receipt.json)

~~~sh
make .build/v5-gap-review
experiments=/run/media/whisper/UNLLM_CORPUS/unllm/experiments
miner_root="$experiments/brick-miner"
gap="$experiments/v5-h5b-catalog-miss-E4myqk15/verified-a/reader-only/jobs/file-build-ACDMrw/gap.json"
package="$miner_root/v5-reviewed-local-batch-XXXWCWK2/package"
.build/v5-gap-review "$gap" bf9fb1191ed0a4539e8deb0613b93556aee5d9eda89638608fc1816a812ef636 \
  "$package" "$package" cb664994c9cbf1aa7489bd6e4f1ff7740f4609fa52b820afefe6be9a21793f47 \
  --reviewed-local-batch "$miner_root/v5-qualified-category-stage-XXA2RjPW/stage/package" \
  "$miner_root/v5-numeric-demand-XXPP3Ge2/package" v5/fixtures/reviewed-local-reader.json \
  b1ded64dc811d7c0f69db65b72a9c52cbeb905903ef5774eb9800d94b3db4b56
~~~

### H5b sort permutation evidence readback

On catalog `0a744907`, the exact x09 `sort_lines` binding still hashes to `2a58ba60` and uses the same `text_ops.hpp` as the H2b order review. The current `daac60f1` contract differs from the reviewed `ddbee7c0` record only in `source.source_registry_sha256`. The archived source registries match `0c7abfb` and `26031ca`. Within the retained text source entry, the later registry adds the literal-prefix symbol and its tests. The sort implementation, suite, standalone sort record and ordinary sort-to-JSON record match across the two packages. [Readback](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sort-permutation-readback-PCSYfpLv/first.json)

Both readbacks matched byte for byte. The stored outputs retain every record count in seven fixed and 121 bounded cases, including five and 105 duplicate-bearing cases respectively. The exact binding check refused the same-header `read_lines` row. Removing one duplicate from a fixed output failed the stored pin and the multiset check. An independent comparison also matched the seven fixed output hashes to the archived ordinary JSON probes. [Replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sort-permutation-readback-PCSYfpLv/REPLAY.md) · [Artifact pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sort-permutation-readback-PCSYfpLv/SHA256SUMS)

The historical permutation rule derives from the old order review and still requires its exact contract hash. No reviewed current-contract link was established in the pinned materials. The Guided resolver reports `missing_evidence` before selection on goal `b78c3207`. Main and the evaluator can review a current binding, contract and evidence link using this receipt. The stored sort-to-JSON probes cover the transform on their original scope. Guided ordering and LF output remain separate checks.

### H5b sort port cardinality readback

Both semantic port rows for x09 `sort_lines` match SQLite on `0a744907` and record a null cardinality with status `unknown`. The pinned callable takes and returns a vector of strings. The seven stored fixed cases show empty, singleton and multi-record collections in both directions. Every recorded count matches across the transform. The six-record case reorders its records, so the observations support collection shape without the original-order correspondence required by `per_input_item`. [Port readback](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sort-cardinality-readback-EUdNTvUo/first.json)

The vocabulary defines `sequence` as “A collection of input records.” The same catalog's JSON integer reader already uses `sequence` with observed status on its output. Its direct and ordinary records cover empty, singleton and multi-item returned arrays. This establishes output usage of the term. The sorter still needs separate scoped review for its two port claims. Main's isolated S5 review covers record permutation on the frozen Guided goal and leaves both cardinalities unknown. [Main lookup and review scope](../../unllm-upgrade/docs/evidence/v5-h5b/guided-sort-permutation-resolve.json)

Two complete readbacks matched byte for byte. The exact join refused both an output-for-input substitution and the JSON reader's observed output substituted for the sorter. Replay reads the pinned files and performs no provider execution, qualification or catalog update. [Replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sort-cardinality-readback-EUdNTvUo/REPLAY.md) · [Artifact pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sort-cardinality-readback-EUdNTvUo/SHA256SUMS)

### H5b S7 writer byte evidence readback

The raw x09 `write_lines` row on `0a744907` matches the row on historical parent `d15aee96` and the detached writer stage `0e0bfbb5`. The readback matched the logical and raw binding hashes, `bricks::save_lines`, the retained header and ABI bytes, detached contract `6f814a2f`, and all 15 stage files. Main's earlier private x09 review binds that writer contract to the historical parent. The current qualified views supply no writer row or output-framing claim. [Readback](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-s7-writer-readback-v5w8lJUd/first.json)

Five stored direct and four stored ordinary successes match their frozen byte digests. An empty sequence writes zero bytes. One empty record writes `0a`. The archived ordinary duplicate case writes `610a620a7a0a7a0a`. The same-header sorter fails the exact writer join, and dropping the final `0a` from the duplicate case fails its byte check. The two readbacks match byte for byte. Main can use them to review the scoped S7 predicate for goal `b78c3207` and the current writer identity. The ordinary evidence retains its historical development goal. [Replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-s7-writer-readback-v5w8lJUd/REPLAY.md) · [Artifact pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-s7-writer-readback-v5w8lJUd/SHA256SUMS)

### H5b exact line writer admission preflight

On goal `b78c3207` and catalog `0a744907`, the exact raw x09 writer, detached writer contract and both parent manifests matched their pinned materials. The regular qualification parent is `d15aee96`. The LF reader attachment's immediate parent is `e36d8bf5`. Main's S7 review supports one LF after every output record and zero bytes for an empty sequence. The current compatibility and exact views have no admitted writer. The historical private x09 trial verifies all three bindings under its own parent, including separate removal and rejection of a same-header contract swap. [Pinned main S7 lookup](../../unllm-upgrade/docs/evidence/v5-h5b/guided-sort-writer-resolve.json) · [Historical trial](../../unllm-upgrade/docs/evidence/v5-harness/t8-x09-qualified-writer.json)

The native prepare command returned `Unknown or empty reviewed import batch: x09/write_lines` before package reconciliation. Source review confirmed two further constraints. The input claim verifier expects the original inherited inventory, and the general exact importer expects a named effect, a single-binding payload and a stage source registry. The writer has a null effect and a two-row detached payload. Two read-only receipts matched at SHA-256 `630b6f901362ffc2b78bfc5e86c57a79e08b9b34cba23422e0fc9c88958a4026`. [Receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h5b-writer-admission-PatpVNcw/first.json) · [Replay and source gates](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h5b-writer-admission-PatpVNcw/REPLAY.md) · [Artifact pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-h5b-writer-admission-PatpVNcw/SHA256SUMS)

The next decision is scoped approval for one isolated effectless sink transfer. Reuse the private trial's exact-binding approach and pin the current catalog, historical qualification, frozen goal and S7 claim for that transfer. Preserve the LF reader attachment and sorter compatibility contract. Verify the writer's exact canonical, SQLite, Tantivy and Soufflé identities and check removal and same-header substitution. Main owns the positive admission resolver and the ordinary construction check. This preflight performed no provider run, qualification, staging or activation.

### V5 I1 integration audit

The active pointer resolves to reviewed catalog `1822836c`. All 1,621 member pins verified. The audit matched the signed Arch xxhash 0.8.4-1 archive, four package members, retained BSD notice, the raw binding and adapter bytes. The historical qualification and active stage retain identical direct and ordinary XXH32 observations. Their source registry pins refer to the same approved source entry. The later common-gate replay retains the executable bundle and exact implementation. Its contract and fingerprint have distinct hashes. [Release evidence](../../unllm-upgrade/docs/evidence/v5-harness/t8-h1b-live-activation.json) · [Common-gate replay](../../unllm-upgrade/docs/evidence/v5-harness/t8-h1b-two-api-exit-review.json)

Live Tantivy on a copy of the released index ranked `line_xxh32` first for `checksum`. SQLite and fresh Soufflé results agreed on its four category memberships, and the tested transform is `strings → integers`. The archived live semantic selection chose the exact binding among three candidates. Ordinary emission used `read_lines → line_xxh32 → write_numbers`, and all five recorded binary outputs matched the fixture oracle. The original qualification records five successes, two expected refusals and an exact removal that blocked delivery. The audit used release receipts for program execution evidence and ran no new provider programs. [Receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-i1-integration-audit-BVyztHJb/first.json)

The released raw inventory retained all 105 baseline rows and added three previously qualified operations. Of the 105 retained rows, 28 were admitted, 49 stayed detached and 28 were pending. The 31 exact qualified row bindings represent 28 distinct capabilities, alongside one class. The original audit covered nine supported legacy locations. Six separately qualified detached readers remain separate from release and novelty credit. The local source pilot used 18 jobs and 14 selected test subjects, comprising 12 operations, one class and one sketch. It reproduced two API profiles, requalified one known operation and added zero distinct capabilities. Its producer used 109.39 summed worker wall seconds and downloaded zero bytes. Human time and fresh-task transfer were unmeasured in that pilot.

The integrated provider and scoped backfill links are supported. I1 still lacks the §4.13.5 matched source-yield comparison across pinned STL/Boost, another API family, portable direct extraction and application usage mining. It needs per-source discovered and eligible denominators, matched independent tasks, qualification cost and separately scored composition transfer. Two audit replays produced identical receipt SHA-256 `3cdde506253652f1654498550b6b3e3f68732f8efaf2d50d03fafbe5f7bcc0c7`. The evaluator owns acceptance. Main can replace the old activation prerequisite with the verified live-switch evidence. [Replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-i1-integration-audit-BVyztHJb/REPLAY.md) · [Artifact pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-i1-integration-audit-BVyztHJb/SHA256SUMS)

### V5 I1 log-triage source-yield cohort

The public development freeze keeps the full first row for each exact event ID in encounter order. The restart cases restore committed marks by file identity and event ID from a fresh process. Seven row cases and six restart cases have miner-authored expected outputs, pending independent review. The Groundwork map pins the coverage baseline to live `1822836c`. It finds detached grouping and selection components with zero reviewed live hits and no exact reviewed acknowledgement owner. [Frozen cases](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-source-yield-log-triage-WAToBBQz/fixtures.json) · [Groundwork coverage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-h4-log-triage-inventory-K8cAnYob/report.md)

Six screened leads across the four source arms produced five behavior-fit candidates and zero confirmed approvals for this exact comparison. The matched row slice uses GCC 15 unordered-set insertion, SQLite 3.53.3 with an in-memory keyed table, and the retained DuckDB group/select pair. The direct arm is a reuse control. The restart slice carries one SQLite write/read candidate and a pinned Qt application save/resume donor, with separate recipe-transfer scoring. The contiguous-only `std::unique` lead is excluded. The replay verified signed package identities, retained runtime and raw binding pins, and the Qt donor source, license and fresh-process test by Git digest. [Cohort and approval scope](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-source-yield-log-triage-WAToBBQz/cohort.json)

Two read-only replays matched at SHA-256 `6d0fa6cc36c0cdc63c547b550a8fcd99da22b211dbb86adcb1ec588b78f3e8dd`. Changing a candidate's approval flag failed under the frozen pin. No candidate was built or scored. The smallest next decision is local approval of the five fit members for the frozen slices, immutable inputs and scratch-only budgets. After approval, measure the common row route and the SQLite acknowledgement seam, and have the evaluator score the application recipe transfer separately. Main owns application policy, ordinary construction and application acceptance. [Replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-source-yield-log-triage-WAToBBQz/REPLAY.md) · [Receipt and pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-source-yield-log-triage-WAToBBQz/SHA256SUMS)

### H4 fleet-ledger XLSX source screen

Live catalog `1822836c` has no `application/vnd.openxmlformats-officedocument.spreadsheetml.sheet` input to `rows`. The exact compatibility lookup, nine opt-in records, latest 78-row unprojected inventory and 261 historical binding revisions found zero XLSX bindings. The three sealed workbooks each have one `Ledger` sheet and four data rows. Archived Calc CSVs agree with the original cells. June Alder fuel moves from sheet row 5 to row 2 and its imported cents change from −21,640 to −23,940. The 525-cent adjustment stays in the separate application action. [Workbook packet](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-fleet-ledger-public-sF6vURzY/README.md) · [Screen receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xlsx-source-screen-ROCCjVrA/first.json)

The lead is `orcus::orcus_xlsx::read_stream` with the Orcus spreadsheet model and Ixion's typed cell access. The screen verified the signed CachyOS liborcus 0.21.0-8.1 and libixion 0.20.0-9.1 archives, their MPL-2.0 declarations, the exported functions and 16 static native dependency nodes. The positioned-row adapter, actual inline-string behavior and executable closure remain untested. The numeric API returns `double`. The sealed cases have bounded integer lexemes. A wider exact-cents scope needs an integer-lexeme and range premise or a lossless validation step. Local execution requires a scoped source approval. Upstream source and complete notice evidence would be needed for redistribution review. [Replay and approval scope](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xlsx-source-screen-ROCCjVrA/REPLAY.md)

Two discovery replays matched at SHA-256 `15159679cdd6d6cddf5b7e694c9d0f1ab8f7295b8e6e8b4f75ea8449d3451357`. The proposed local pilot would compare the three positioned row tables to their sealed oracles and check invalid cells, sheet selection and exact reader removal. Main owns reimport, keyed updates and adjustment persistence. [Artifact pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xlsx-source-screen-ROCCjVrA/SHA256SUMS)

### H4 approved fleet-ledger XLSX trial

The user approved one offline, scratch-only reader trial on the two signed Orcus and Ixion packages and three sealed public workbooks. The runner rechecked both archive digests, package signature file digests, screened headers, linked-module files and the 16 screened runtime files. It copied and pinned the three XLSX inputs, then verified the workbook relationships and all 12 original signed integer lexemes on those exact bytes before building. CSV values are reserved for scoring. [Scoped approval](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xlsx-approved-pilot-m7P9MyX9/approval.json) · [Integer premises](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xlsx-approved-pilot-m7P9MyX9/first/integer-premises.json)

The sandboxed C++ compile stopped before linking at `ixion/formula_tokens_fwd.hpp:11`. The installed header is identical to the signed Ixion archive member and includes the absent `boost/intrusive_ptr.hpp`. The system and cache contain `boost-libs 1.92.0-2.1`, whose archive lacks Boost development headers. Local package metadata names the matching development package `cachyos-extra-v3/boost 1.92.0-2.1`. It is absent from both installation and the package cache. There were zero provider executions and no positioned-row verdict. The runtime graph remains a preflight artifact. [Receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xlsx-approved-pilot-m7P9MyX9/first/receipt.json) · [Dependency readback](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xlsx-approved-pilot-m7P9MyX9/dependency-readback.json)

The next input is an approved, signed copy of the matching Boost development-header package for a scratch-only include path. Resume the same reader and three workbook pins once that input is available. Main owns keyed reimport and adjustment persistence. The build exit, command, input premises and receipt SHA-256 `7c4945662573643d961370576d80f75b380b9241adbb5af3d7cb1a6242961f38` are preserved. [Replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xlsx-approved-pilot-m7P9MyX9/REPLAY.md) · [Artifact pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xlsx-approved-pilot-m7P9MyX9/SHA256SUMS)

### H4 fleet-ledger inline string callback audit

Using the same signed packages and three sealed workbooks, both evaluator model observers rebuilt without Boost development headers. Their corrected June outputs matched the archived probe. Across May, June and corrected June, each observer recovered all 12 positioned amounts and zero complete rows. The forwarding import probe received 16 inline text calls and four numeric calls on each workbook through the documented `set_string(row, col, string_view)` and `set_value` methods. No string ID or pool callbacks were observed for these fixtures. [Receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xlsx-inline-callbacks-LxuvPZKU/first/receipt.json) · [Callback code](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xlsx-inline-callbacks-LxuvPZKU/callbacks.cpp)

After forwarding all calls to the public model, the probe exported that model in the same process. All three exports matched the uninstrumented model and omitted the inline text. The direct callback values independently reconstructed 4/4 complete positioned rows per workbook. All 12 amounts matched the byte-bound lexical integer premises, and all 12 complete rows matched the score-only CSVs. The original and corrected June streams preserve `2026-06 / BOAT-ALDER / FUEL` while the row moves from 5 to 2 and the amount changes from −21,640 to −23,940 cents. [Corrected June positioned rows](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xlsx-inline-callbacks-LxuvPZKU/first/2026-06-corrected.callbacks.rows.tsv) · [Per-workbook scores](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xlsx-inline-callbacks-LxuvPZKU/first/scores.json)

Two fresh replays produced identical receipts and outputs. Each used three native probes on three workbooks, and all nine processes initialized the 16 screened runtime libraries, including Ixion. The model's ELF dependency list also names Ixion. The evidence supports a future bounded importer that owns positioned inline text and numeric values at the callbacks. Qualification and ordinary admission still require scope review. Main owns keyed reconciliation and the separate adjustment. [Replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xlsx-inline-callbacks-LxuvPZKU/REPLAY.md) · [Artifact pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xlsx-inline-callbacks-LxuvPZKU/SHA256SUMS)

### V5 unattended nomination and queue handoff

`v5-miner unattended PACKAGE SHA256 CATALOG SHA256` verifies the two packages, scans registered qualification profiles, and filters approved nominations against the comparison catalog's exact qualified bindings. It freezes one eligible family in the normal queue. The selection policy favors the largest eligible family and breaks ties by profile ID. The receipt exposes each profile's prior qualification review, preselected rules, probe file and client. The queue pins the comparison inventory and resumes the frozen plan. No profile, candidate, adapter or expected value was supplied at launch. This run reused previously authored qualification inputs. [Replay and scope](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-unattended-check-Upk918H9/REPLAY.md)

Against historical qualification parent `d15aee96` and live comparison catalog `1822836c`, six profiles exposed 44 distinct bindings. Eleven had approved nominations, ten were exact qualified duplicates, and one `decoded_text` replay qualified and staged as detached evidence. The existing CR-stripping control was rejected. Five standalone cases ran in two processes, and both ordinary arms passed 12 file checks. Exact removal exposed the `decoded_bytes → strings` gap. The resumed run reused its completed control and reproduced manifest `261e535a` and the frozen plan. The unattended run took 41.249 seconds with zero downloads. The stage represents zero new distinct capabilities. [Receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-unattended-check-Upk918H9/receipt.json) · [Preselected inputs and results](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-unattended-check-Upk918H9/first.status.json)

With the live package as its own qualification parent, five retained profiles lacked a matching reviewed parent and the single acquired nomination was already qualified. The queue started zero jobs. A wrong comparison pin failed before queue creation. The next scope is one approved fresh source family with an independently reusable qualification oracle. Main retains release selection. [Live-only boundary](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-unattended-check-Upk918H9/current.status.json) · [Detached stage pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-unattended-check-Upk918H9/queue-artifacts.sha256)

### V5 §4.13 upstream digest nomination

The native inventory command `--discover-digest-family POLICY SHA256` verifies the signed cached Qt package and discovers the public digest stream API from the exact header. The policy supplies the family and streaming signatures. Two Clang passes derive 27 enum names in 23 parameter groups, including four aliases that change targets with the compatibility macro. The installed nettle tool lists 20 independent algorithms and seven stable name matches. The public F3 demand selects one reviewable parameter, `Sha256`. No candidate names or expected answers were authored for individual choices. [Family approval packet](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-digest-family-di6IxYOC/first.json)

The exact structural search found zero hits among 108 live raw bindings and 105 rows in the pinned historical detached review. The live lexical lead `line_xxh32` is a per-record transform. The independent oracle reproduced the public missing, unchanged and same-length changed file verdicts. Separate controls refused a stale package manifest pin and an ambiguous SHA-3 alias demand. Two dry runs and one process-traced run produced receipt `103cf3700a0077bca1da16b75418d5ae7d6d5c7a30532e41648e6cefdd5494e8`. [Replay, scope and budgets](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-digest-family-di6IxYOC/REPLAY.md) · [Artifact pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-digest-family-di6IxYOC/SHA256SUMS)

The source allows discovery only. Candidate execution, qualification, staging and new distinct yield each remain zero. The next approval requested is one bounded offline qualification of raw-file SHA-256. Candidate behavior, dependency closure, ordinary-path transfer and failure effects remain unmeasured. Main owns semantic intake and release.

### V5 §4.13 pending family nomination in the normal queue

The unattended command now finds discovery-only families in the source registry for the exact comparison generation. F3 derives one pending QtCore digest nomination from the signed package policy and the checked gap on `1822836c`. The generated packet matches the standalone discovery receipt `103cf370`. The stable nomination stays in the frozen batch and is surfaced by ordinary status. Resume validates the registered inputs, including fixture bytes, without rerunning declaration discovery or the oracle. [Status and nomination](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-pending-family-check-Dhpb6yjD/fresh.status.json)

Fresh and resumed status matched byte for byte and the ledger held zero attempts. Changing the pinned gap in a private mount caused status and resume to refuse. Removing the pending entry from the frozen batch caused a separate integrity refusal. An existing approved decoded-text queue rejected its original mutant and resumed to one known detached qualification alongside the same pending nomination. Its stand-alone, ordinary, control and program evidence matched the prior run. Qt attempts and distinct new capabilities were zero. [Replay and controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-pending-family-check-Dhpb6yjD/REPLAY.md)

The family remains pending explicit offline qualification approval. Main owns semantic intake and release.

### V5 §4.13 typed-demand declaration ranking

The inventory command `--rank-upstream-declarations SOURCE_POLICY SHA256 TYPED_TASK_OR_GAP SHA256` takes the signed package and a module directory. It derives the umbrella and uses the existing Clang scanner and SQLite FTS5 to rank declarations from the typed role and port. No target header, owner, symbol list or signature was supplied. The QtCore scan entered 283 of 286 flat headers and recorded 21,842 declaration sites across 235 headers. [Replay and coverage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-upstream-rank-T4HyK9TX/REPLAY.md)

F3 matched the one literal SHA-256 line. The AST tied it to `QCryptographicHash::Sha256` and returned 22 same-owner callables, including the constructor, device `addData` overload and result accessor. Independently checked member and line pins support those four declarations. Two ranked runs matched at `c2e11386`. The synthetic SHA-999 control matched nothing. An unseen Base64 task surfaced `QByteArray::toBase64` alongside CBOR tags and decoding, with an explicit ambiguity flag. [F3 result](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-upstream-rank-T4HyK9TX/first.json) · [Unseen result](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-upstream-rank-T4HyK9TX/unseen.json)

The scan is a source-review aid in the current host configuration. Candidate execution, qualification and staging remained at zero. Queue integration can replace the manually supplied F3 header and owner with reviewed declaration evidence while retaining the qualification approval gate.

### V5 §4.13 directional declaration shortlist in the unattended queue

The queue now derives its live F3 shortlist from the signed QtCore module policy and checked gap. Port and role tokens on each side identify comparable operations and the requested direction. The shortlist records direction-marker evidence with signatures and archive member and line pins. It retains the opposite operation as annotated evidence. The historical digest preflight remains replayable on its original inputs. [Replay and public controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-directional-shortlist-VL0CITT0/REPLAY.md)

F3 retained `QCryptographicHash::Sha256` at rank 1. In a private overlay, two reversed Base64 byte tasks ranked `toBase64` and `fromBase64` first, at literal positions 432 and 213. Fresh and resumed output matched in both queues. A stale demand and a modified declaration witness each refused. The three nominations stayed pending with zero attempts and zero growth. [Rank comparison](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-directional-shortlist-VL0CITT0/rank-comparison.tsv) · [Queue receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-directional-shortlist-VL0CITT0/receipt.json)

Main owns read-only desktop consumption. The shortlist provides source leads for review. Qt execution and release require their existing approval gates.

### V5 §3.2 verified gap batch intake

`v5-miner unattended PACKAGE SHA256 CATALOG SHA256 --gap-batch FILE SHA256` accepts checked gap, decision and origin references under one discovery-only module registration. The batch uses the shared §3.2 identity validator, checks the decision and vocabulary against the original catalog, and groups identical exports by gap ID and catalog. The registry carries source policy only. [Replay and envelope](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-batch-77ucCYBo/REPLAY.md)

The shared F3 ID returned to intake on live `1822836c` and yielded one pending shortlist on isolated `5a22465d`. Resumes matched fresh status. A repeated trial export kept the same shortlist, crossed origin and decision references were refused, and a stale checked receipt failed readback. The queue ran zero Qt attempts and produced zero qualified or staged capabilities. Historical directional queue status read back unchanged using its archived registry. [Trial receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gap-batch-77ucCYBo/receipt.json)

Main owns the desktop export handoff. Qualification and release still require their own approval.

### V5 §3.2 verified desktop action batches

The same `--gap-batch` format now accepts checked Qt desktop exports. The read-only sandbox runs Main's pinned spec/action/job verifier, preserves the resolver's original task digest and decision, and rechecks the historically recovered intake diagnosis. `2bf87e46` returned to intake and `f8277d63` stayed in catalog review. The QtCore search found zero matching `xxh32` declarations and recorded the empty search without adding a pending approval. [Replay and proof scope](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-desktop-gap-batch-BFtR8euz/REPLAY.md)

Fresh and resumed status matched for both desktop-only and mixed submissions. The mixed batch preserved the file-to-file F3 routes and shortlist, and the historical file-only status read back byte-identically. Crossed report and action controls refused. Qt candidate execution, qualification, staging and release stayed at zero. [Trial receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-desktop-gap-batch-BFtR8euz/receipt.json)

### V5 §3.2 multi-action desktop batch readback

The unattended queue verifies `reviewed/<action>.gap.json` against the matching decision and report entry in the original job through Main's pinned multi-action checker. It keeps the archived singleton checker for `gap.json`. The four reviewed exports from two action orders and one unchanged producer batch each reproduced their fresh status on resume. Each checksum gap stayed in catalog review with zero QtCore declaration matches, and each code-point gap returned to intake. The successful byte-length action yielded no gap or nomination. [Receipt and input pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-multi-action-gap-readback-ATYwhaKL/receipt.json)

A byte-identical decision from another job and a swapped action report both failed before queue creation. The prior mixed singleton and file F3 status and the prior file-only status reproduced byte for byte. Both new runs recorded zero jobs, candidate attempts, staging and new capabilities. [Replay and controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-multi-action-gap-readback-ATYwhaKL/REPLAY.md)

### V5 §3.2 unattended desktop producer pickup

`v5-miner unattended PACKAGE SHA256 CATALOG SHA256 --producer-root DIR` discovers job reports under one corpus experiments directory. It reads the producer's own batch pointers and pins and verifies every scoped action against the original job. Its queue freezes the report list and preserves each report, envelope and checked action as a separate proof. Distinct jobs share a disposition only when their gap, decision, checked result, catalog, vocabulary and verifier evidence agree after omitting the job-specific report hash. [Replay and bounds](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-desktop-pickup-pCu90K3P/REPLAY.md)

Nine genuine jobs, including `run-b` and `run-c` in both action orders, supplied 18 proofs and four dispositions. Two catalog-review searches returned zero QtCore matches and two requests returned to intake. Resume reproduced the fresh status with zero source searches. Crossed producer pointers, a byte-identical checked receipt from another job, a changed envelope and a changed report on resume were refused. The run made zero candidate attempts and staged zero providers. [Checkpoint receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-desktop-pickup-pCu90K3P/receipt.json)

### V5 §3.2 incremental pickup for a linked desktop requirement

The requirement-aware desktop checker binds the original `check.differences` assignment to the F3 obligation and rederives the saved task from the admitted specification. The queue records the action and obligation separately and pins the original job's requirement link. Substituting the F2 link in a later job or in the frozen job was refused. Earlier singleton, multi-action and file receipts retain their verifier paths. [Replay and checker pins](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-f3-incremental-bSaIDDkJ/REPLAY.md)

`v5-miner pickup DIR` rescans the producer root frozen in `DIR`, verifies its prior proofs and creates a new queue when more completed jobs are present. The two later F3 jobs added one proof per catalog without a repeat search. The live `1822836c` result returned to intake. The isolated `5a22465d` result retained `QCryptographicHash::Sha256` as its highest-ranked discovery lead. A clean four-job pickup produced the same frozen batch and status. Both snapshots remain resumable. [Evidence and comparison](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-f3-incremental-bSaIDDkJ/receipt.json)

### V5 §4.13 signed single-header declaration discovery

The existing declaration ranker now accepts a pinned C header member as its scan entry. The queue's explicit discovery registration binds that member and its package digest to the source registry. It checks the package signature and inventories the exact header through a C17 syntax-only translation unit. No per-symbol selector is used. Exact callable names rank ahead of token-only matches after applying directional evidence. [Policy, replay and controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xxhash-header-GYwOQRU8/REPLAY.md)

The archived `f8277d63` checksum gap yielded `XXH32` first among the ranked declarations. The comparison on live `1822836c` records `line_xxh32` as an already qualified binding with both requested typed ports, backed by the exact binding, contract and observed port hashes. The original gap remains pinned to its separate catalog. Stale header pins refused before the scanner launched. The fresh and resumed queue produced identical status, with no candidate execution, staging or new capability. [Checkpoint receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-xxhash-header-GYwOQRU8/receipt.json)

### V5 §4.13 signed package header discovery for F3

The package-level C policy takes a signed archive and limits on headers, bytes and directory scans. It derives eligible `.h` members under the package's public include root and scans them through the existing C17 declaration inventory. A registered `--discovery-module` selects that policy for an unchanged producer batch and preserves the producer's original module and evidence pins. [Policy, source and commands](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-openssl-header-discovery-oeZ0oxby/REPLAY.md)

The original isolated F3 export produced `SHA256` as the first OpenSSL lead. The scanner entered 144 headers, recorded 7,723 declarations and listed 61 entered headers with no indexable declaration. The pinned declaration takes an input buffer, length and digest buffer. Whole-file reading, hexadecimal output and failure behavior still need an adapter contract and independent tests. The comparison found zero qualified provider-port matches from the same archive. Two fresh runs and resume agreed, stale source pins and an exceeded header cap refused, and the xxHash control reproduced. [Checkpoint evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-openssl-header-discovery-oeZ0oxby/receipt.json)

### V5 §4.13 static adapter assessment from a checked v2 gap

The normal queue verifies the original v2 F3 job with Main's corrected `079bfee` checker and retains the v1 verifier for archived jobs. A producer-root queue can retain its registered package discovery choice across an empty snapshot and later pickup. From the checked file-digest task, pinned role definitions and ranked declarations it records a static adapter assessment. The assessment separates the C prototype from the caller's complete raw file reads, lowercase hexadecimal output and failure handling. Buffer extent, pointer ownership, error semantics and resource limits remain explicit unknowns. [Invocation and review limits](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-f3-adapter-assessment-KCR94X6F/REPLAY.md)

The same F3 assessment classifies `SHA256` as a one-shot candidate with a byte span and writable buffer. It classifies `EVP_sha256` as a zero-argument alternative with an unresolved companion-call protocol. Pickup and clean status agreed, resume ran no new scan, and both the archived prohibition and disabled verifier refused before discovery. The v1 and prior package receipts still replay, and candidate execution and staging stayed at zero. [Verified receipt](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-f3-adapter-assessment-KCR94X6F/receipt.json)

### V5 §4.13 corrected admission of archived v1 desktop attribution

Linked desktop proofs now run Main's corrected `5bb86174` checker at intake and readback. For valid frozen queues, readback can reconstruct the recorded v1 verifier provenance after the active check. `pickup DIR` can revalidate an intact legacy discovery ledger with no jobs or attempts into a new queue, preserving the source search when the frozen task, declaration packet and registration still match. The successor records both verifier pins and the predecessor batch digest. [Replay and provenance](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-v1-admission-uFyJnJuC/REPLAY.md)

Fresh intake and old resume refused both misattributed F1 and F2 jobs. The archived F2 catalog-review queue with a pending `SHA256` lead also refused before source search on fresh intake, resume and pickup. Valid F3 carried forward four original proofs and reused its search without scanning again. The archived v1 status and the v2 assessment both reproduced byte for byte. The original ledgers remained intact. [Checkpoint evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-active-v1-admission-uFyJnJuC/receipt.json)

### V5 §4.13 packaged manual evidence for ranked callables

Package-level discovery now joins ranked C declarations to exact callable names in the signed archive's manual pages. It resolves bounded archive symlink aliases inside the manual directory and pins the page payload, decoded text and supporting line ranges. The assessment keeps declaration evidence and documented claims separately. Unsupported claims remain open. [Replay and evidence format](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-f3-upstream-docs-djDvgYHD/REPLAY.md)

The F3 replay found four canonical pages and eleven aliases. The shared SHA page gives `SHA256` a digest-pointer return and a minimum 32-byte output buffer. Its `Init`, `Update` and `Final` calls describe a separate streaming protocol and integer success codes. A repinned control copied the streaming return claim onto the one-shot entry and failed archive revalidation. Ownership, whole-file reading, hexadecimal formatting and caller failure policy remain open. Fresh runs and resume agreed, with zero new declaration scans on resume. [Sealed checkpoint](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-f3-upstream-docs-djDvgYHD/receipt.json)

### Registered discovery sources for producer pickup

New `unattended --producer-root` runs use the reviewed declaration registrations under one budget of three modules and 24 searches per snapshot. The queue keeps the original producer module and proof. It records leads and empty searches by exact gap, origin catalog and source policy. An intake return triggers no scan. `pickup` and `resume` reuse matching source records. A frozen single-module queue keeps its original scope.

The unchanged checksum job found `XXH32` and matched its requested ports to the existing qualified `line_xxh32` binding in live `1822836c`. On the isolated F3 job, OpenSSL ranked `SHA256` first and Qt reported an enum lead separately. F3 on the live catalog remained an intake return. A delayed F3 pickup matched the clean queue byte for byte, and resume launched zero searches. Missing and crossed source records, a stale policy pin and an exceeded budget refused. The trial qualified and staged zero new capabilities. [Receipt and replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-registered-discovery-QqCFHp9Q/receipt.json)

### Verified existing desktop provider returns

Ordinary producer pickup checks registered Main delivery evidence before discovery. A return requires the same action and exact lookup task, a complete consumer selection, and matching binding, contract, implementation, dependency and qualification evidence on the reviewed catalog. The queue emits the existing acquisition receipt shape with a versioned desktop witness. It preserves the origin catalog, decision and producer report separately from the reviewed selection. Main owns retry and closure.

The checksum action on `fd0c171f` returned the qualified `line_xxh32` selected by Main on live `1822836c`. Two equivalent producer reports retained both proofs in one return, with zero acquisition jobs or declaration scans. The isolated F3 goal still has no verified whole-file adapter and kept its OpenSSL discovery result. Crossed provider and catalog witnesses and a repinned return mutation refused. [Receipt and replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-desktop-provider-return-63GolMnY/REPLAY.md)

### Unattended exploratory declaration batch

The no-gap queue uses the same signed declaration scanner as demand-driven discovery. It groups public callable sites by packaged header and owner, deduplicates exact live API witnesses, and samples under one source and family budget. The live comparison includes 108 raw rows. The historical detached review includes 105 rows, 77 of which carry detached or isolated-stage evidence. Family names supply lexical comparison leads. Exact API duplicate credit requires a pinned live adapter witness.

Three sources yielded 29,609 declaration sites, 720 callable groups and nine review leads. The single exact API duplicate was the already-qualified `XXH32` adapter. OpenSSL's UTC conversion family has an independent C++20 reference cross-checked against GNU date on nine valid examples. Its signed header and manual synopsis disagree on one parameter type. Local candidate execution needs a scoped grant and an exact runtime and adapter review. Two fresh batches and resume matched, stale and crossed evidence refused, and zero candidate jobs or stages ran. [Replay and review packet](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-exploratory-K6qD0gqp/REPLAY.md)

### Exploratory dispatch of the approved XXH32 replay

The normal queue joins the full signed declaration inventory to the original pilot source, operation, header, signature, adapter, oracle and budget before taking family samples. An exact match dispatches existing pilot phases under the exploratory stream. Discovery-only scopes still produce pending leads. The worker checks extraction and signer evidence before the standalone run.

Historical `4f87953e` supplied one match and committed inventory, extraction and standalone test in three attempts. The approved client passed twice, rejected the wrong-seed and truncated-NUL controls, and reproduced the live binding's archived binary digest. The live catalog `1822836c` skipped the duplicate. Resume reopened the frozen ledger without scans or repeated completed work. Crossed declaration, oracle, fixture and budget controls refused. The standalone replay adds zero distinct capabilities. [Replay and exact receipts](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-exploratory-dispatch-XdBUtFn7/REPLAY.md)

### Prepared UTC family qualification plan

`v5-inventory --prepare-utc-family` revalidates a frozen ordinary exploratory batch and applies one reusable UTC policy. It derives both conversion directions from signed header lines and their Clang declarations, and records the direction-specific manual claims. The pair uses fixed-width POSIX seconds and six UTC civil fields. The reverse manual synopsis passes `struct tm` by value. The signed header declares `const struct tm *` and supplies the proposed ABI for review.

Two preparations and readback agreed byte for byte. Each direction has 15 generated valid cases checked by C++20 and the pinned GNU date reference. Four out-of-domain or invalid cases remain diagnostic. A crossed direction with a recomputed plan pin refused before the references ran. No source names, hand-authored adapter or expected table are required at launch. Candidate execution needs scoped approval and a runtime/link check. [Plan and replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-utc-family-plan-xBAt3Bnz/REPLAY.md)

### UTC family preparation in the ordinary queue

The no-gap unattended launch applies one registered UTC policy to signed exploratory evidence. It freezes the bidirectional plan, budget, content digest and originating discovery digest inside the normal queue batch. The receipt records independently checked reference results, an unverified runtime ABI and discovery-only source permission. Eight families without a match retained their pending state.

On live `1822836c`, the ordinary launch generated the same call shapes and cases as the standalone preparation. Resume and status reproduced the frozen result without declaration scans or reference execution. An altered plan with a stale inner digest and a repinned crossed direction refused before reference execution. No candidate job, staging or distinct capability resulted. [Replay and queue evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-utc-unattended-p37c5o5c/REPLAY.md)

### V5 §4.13 measured discovery in ordinary producer pickup

The queue checks a per-record measurement against its typed output role, unit and cardinality in the producer's pinned vocabulary. It keeps the original lexical and declaration results. The first static rule recognizes octet extents from signed C++ pointer ranges and cites exact header bytes and declaration sites. A catalog-review gap with no matching signed unit evidence stays open. Intake exports launch no source searches.

The public Count export kept its unspecified input encoding and received `measurement_evidence_gap` after three source searches. The signed Qt `QByteArray::size` witness is a byte match for the paired Measure task and a unit mismatch for Count. Resume reused the results. Swapping in the byte-task evidence refused even with updated queue hashes. The scope is static source discovery. Decoded scalar-count evidence and an input representation remain open. [Replay and checkpoint](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-measured-pickup-8LXchIBl/REPLAY.md)

### V5 §4.13 measured conversion and element count

New producer queues can join a signed UTF string conversion to an element-count call on the same intermediate type. The static rule checks bounded conversion bodies, a signed helper declaration where applicable, and a signed use of the receiver's element count. It derives both endpoints from declarations in the registered scan. Frozen measurement screen /1 queues remain replayable.

The original Count export now yields one conditional QtCore lead. `QString::toStdU32String` sizes its result with the count returned by a signed-declared UTF-16-to-UTF-32 helper. A second signed definition uses `std::u32string::size()` as the element count of that type. The corresponding UTF-16 conversion counts code units, and the byte witness counts octets. Input encoding, malformed-input behavior and the conversion's actual behavior remain open. [Replay and checkpoint](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-measured-composition-5ELq0yBE/REPLAY.md)

### V5 §4.13 persistent exploratory cohorts

Successive no-demand launches advance through the registered per-source rankings at the existing family and sample limits. The survey identity pins both catalogs, the registry and the native tools. A source scan commits its inventory before the next scan. An interrupted cohort can use ordinary `resume` to finish preparation. The finished queue retains its nominations, duplicate evidence and source pins. The next launch reuses the committed declarations, and exhausted sources contribute zero new groups.

The active-catalog trial compares successive cohorts and a source-boundary interruption with an uninterrupted run. The output tracks cumulative family coverage and qualification yield independently. Later cohorts reserve discovery capacity while previously scheduled work retains its own queue and approval evidence. [Replay and checkpoint](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-exploratory-cohorts-sNEZ2sDc/REPLAY.md)

### V5 §4.13 independent digest references for exploratory cohorts

Ordinary exploration records a disposition for each sampled family. The digest rule requires a signed one-shot byte-span declaration, a packaged manual that binds the callable to its algorithm and width, the matching header width, and an exact normalized entry in the pinned Nettle inventory. It records deprecation markers and preserves the source execution scope.

The cohort cap permits two reference plans. Deterministic byte spans provide six cases per plan, and the pinned independent tool supplies the expected digests. Each plan stays attached to its exact declaration, algorithm, source document and input bytes. Resume reuses the saved reference digests, and the equal-width crossed-algorithm control exercises the identity check. [Replay and checkpoint](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-exploratory-digest-references-twMXfikh/REPLAY.md)

### V5 §4.13 grant review during exploratory discovery

The ordinary cohort joins registered scouts to local-pilot source and archive pins. It records source selectors, operation registrations, reusable batch rules, scoped test references and the comparison queue's budget. Live and detached coverage retain their binding identities and distinguish exact target-and-callable joins from target-only leads. An existing replay uses the same verified worker grant as dispatch.

On active `1822836c`, 40 source grants supplied 78 operation registrations. The single scout overlap was the live XXH32 duplicate. The historical comparison retained the exact approved replay with zero attempts; a crossed Qt grant refused. The local QSaveFile proposal pins the adjacent catalog coverage and requests approval for one byte-preserving file replacement operation. [Replay, receipt and proposal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-exploratory-grant-batch-Kc8a7JTO/REPLAY.md)

### V5 §4.13 scoped retained replay and novelty decisions

The ordinary grant review derives new eligibility from binding decisions. Reviewed batch candidates use their pinned parent, registered fixture and client, and comparison budget. Exact live registrations, witnessed live duplicates, known detached bindings, historical replays and unscouted grants have separate dispositions.

The existing `write_tsv_lines` grant joins the original detached manifest, binding, fixture and passing receipts. It is ready for archived readback on `d15aee96`. The same exact implementation has a detached duplicate on `1822836c` for acquisition accounting. Its recorded TSV domain and parent continue to govern the evidence. The historical controls preserve zero growth. [Replay and checkpoint](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-exploratory-scoped-eligibility-7Ju1q1nt/REPLAY.md)

### V5 §4.13 unattended pass over registered local grants

The first ordinary exploratory cohort now derives its remaining source scopes from the grant review. It verifies archive pins and declared members, fixture locators and any explicit fixture pins. Exact binding and contract joins retain the source revision and distinguish current qualified providers, current registrations and prior detached evidence. Worker eligibility continues to use the existing queue and approval rules.

On `1822836c`, 38 previously unscouted scopes spanned 18 archives and 70 operation registrations. Of those registrations, 23 matched qualified live records, 44 matched prior detached records, one matched the live legacy `read_named_lists` registration, and two described the same Lzip composition. `write_tsv_lines` retained its detached duplicate disposition. The queues scheduled zero candidate jobs and produced zero new capabilities. [Replay and checkpoint](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-unscouted-operation-pass-4yF6rivR/REPLAY.md)

### V5 §4.13 three-family preflight

The ordinary queue accepts a frozen, scoped public-family grant. The signature routes for byte transformations and iterator positions generate the observation adapters and neutral probes before any semantic admission. A candidate needs a unique independent reference match and an ordinary emitted program with parent and exact-removal controls. Existing signed approvals, queue limits, known binding checks, SQLite receipts and additive projection tools are reused.

The preparation ledger marks the inspected calendar and iterator meanings and their prepared variants. Their development queue has no staging job. The approved SQLite runtime was recovered from the signed cache with its exact loader dependencies. This preflight still needs a reusable stateful reference profile for SQLite. The scored queue requires the evaluator's public readiness signal and reserves the approved batch once across restart. [Preparation ledger](FAMILY_PREPARATION.json) and [preflight handoff](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-family-release-preflight-P6QG4411/REPLAY.md)

### Reviewed exact return from the scored family stage

The local exporter derives its selection from the sealed five-member return and the evaluator's pinned authority. It reuses the additive stage builder and exact SQLite, Tantivy and Soufflé projections. The two sequence-position operations carry their saved observations, exact raw/header identities and parent/removal controls into detached qualification capsules. The original compatibility path keeps its existing semantic facts. Three ASCII-only record transforms retain explicit pending dispositions until the exact consumer can discharge their input-domain restriction.

Main's unchanged exact lookup returned the two admitted effects and all nine inherited qualified rows. The rebuilt view accounted for 11 exact rows and 22 compatibility rows. The conversion used no new acquisition, provider edits or oracle edits. The original scored stage and its scores govern the historical run. [Return replay and evidence](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-reviewed-family-handoff-QnbsYg36/REPLAY.md)

### Evidence-derived semantic selection for the reviewed family

The ordinary reviewed export replays the frozen family hypotheses, checks the original adapter and derives port annotations from the selected observation model. Two sequence-position roles retain separate comparison, tie and boundary evidence. The canonical contract serves exact lookup and semantic lookup with one counting identity. The ASCII byte-domain requirement is recorded for the three text transforms and remains pending for selection.

Main's native semantic resolver selected both roles from synthetic typed goals. The input and output shapes alone stayed ambiguous. The retained parent, wrong units and pending transforms yielded no selection in the respective controls. SQLite, Tantivy and Soufflé use the same reviewed annotations. [Producer evidence and command](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-semantic-selection-o2fzr5ok/public/miner-return.json)

### Reviewed semantic return from the completed family queue

`v5-miner resume DIR` now emits the reviewed package on the scoped completed family queue. The pinned scoring receipt authenticates the saved ledger, freeze, release and raw-stage result. The queue verifies its committed checkpoints and uses the existing semantic export approval. It atomically publishes the verified package, receipt and handoff in the adjacent `DIR-reviewed-return` directory. A restart verifies and reuses that return. `status` reports the handoff once available. Unfinished queues still check the full worker environment.

An isolated replay with the saved queue mounted read-only returned both sequence-position bindings. Three ASCII transforms remain pending input refinement. Missing approval and substitution of the earlier exact-only approval both stopped before publication. The replay preserved all ten job receipts. Restart produced identical status and kept the same published files, with no worker or projection build in the process trace. Main can consume the package and pins in the handoff. This replay adds no new qualifications. [Machine handoff](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-family-queue-return-TyferoqU/scored-reviewed-return/handoff.json) · [Replay and controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-family-queue-return-TyferoqU/REPLAY.md)

### Relocatable reviewed family exports

The ordinary queue reads [the operator-controlled export registry](reviewed-family-exports.json) from the miner configuration. The qualification worker sees that configuration read-only. An entry keyed by the immutable family freeze authorizes only local semantic export. Copy the pinned files into the sibling `DIR-export-evidence` and put the exact parent package at `DIR-export-evidence/parent`. The queue obtains the raw stage from its committed `DIR/family-stage` checkpoint. It checks the acquisition approval, scope, release, ready signal, frozen worker identity, parent, completion receipt and ledger without following original locations from the receipt. A capsule supplied by the worker cannot authorize its own export. The handoff pins the selected operator scope.

The installed entry records one historical completion migration and pins the original export decision and migration direction. The archived manual commands retain their original authority and exact path checks.

An unchanged binary exported from relocated read-only evidence with the original scoring receipt, decision and parent locations masked. Both semantic lookups matched the earlier return. Restart reused the same handoff and ran no worker or projection build. Missing registry authority, an exact-only decision substituted for the semantic decision and a crossed ledger each refused before publication. [Relocated handoff](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-portable-family-return-4bFY039g/checkpoint-reviewed-return/handoff.json) · [Replay and controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-portable-family-return-4bFY039g/REPLAY.md)

### Native coordinator completion

A prospective export grant pins the approved inputs and names the coordinator-owned reservation. Queue initialization records the grant scope digest before jobs begin. At terminal completion the same scope must still match. The coordinator checks the pre-run reservation and request, its frozen job identities and dependency order, committed attempts and limits, and the raw stage against the qualification receipts. It verifies expected ordinary output digests and replays the stored reference evidence. The staged package, receipt and native `unllm.scoped-family-completion/1` record are published together. The approval carries no expected completion, ledger or result digest.

The `terminal-engineering-replay` decision kind uses this completion path on existing coordinator files mounted read-only. It cannot advance an unfinished queue. The replay checks file identity against the trusted reservation and rejects a copied ledger even when its job names and freeze match. The operator controls the registry and reserved paths. The ordinary qualification sandbox mounts those inputs read-only and gives the candidate only its attempt workspace to write. No prospective acquisition is authorized by the replay.

The isolated replay generated one completion, preserved all ten existing job receipts and matched the historical score on the worker, freeze, release, parent, ledger, raw package and five qualified members. Both semantic roles resolved and three ASCII transforms stayed pending. Restart reused all four sealed outputs. An absent scope, an unfinished queue, a substituted ledger and a changed saved observation produced no return. The prior relocated handoff verified with the new binary. [Native handoff](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-family-terminal-return-cKlb6YD2/checkpoint-reviewed-return/handoff.json) · [Replay and controls](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-family-terminal-return-cKlb6YD2/REPLAY.md)

### Prospective SQLite lifecycle preflight

`v5-miner unattended PARENT PIN PARENT PIN --family-batch PROPOSAL SHA256 --preflight` verifies a proposal against the previously signed source packet and the pinned catalog. It derives an independent scope ID and proposed readiness and reservation paths without creating a queue. Waiving the preflight flag cannot launch a proposal. Historic freezes still use the original approval, readiness and spent reservation.

The prospective scope models two interleaved prepared read statements with signed, duplicate integer rows. Independent in-memory traces distinguish a rewind that preserves bindings, an unchanged cursor, loss of bindings and a reset that changes a second statement. These are reference predictions. The ordinary acquisition worker does not yet qualify this statement lifecycle, and its installed SQLite runtime differs from the signed archive. Complete the shared qualification and private runtime binding before seeking execution approval. [Scope and replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sqlite-lifecycle-preflight-qL8vOJXc/REPLAY.md)

### Prepared SQLite lifecycle qualification

The authorized development freeze schedules one prepared statement control in the ordinary family worker. Its adapter owns a private in-memory database and two read-only statements for one invocation. The guarded transition requires both statements to be positioned on a row. Neutral observations compare against the independent two-cursor model. The ordinary typed program uses `read_lines`, the control transform and `write_numbers`. Its build selects the exact archived header and library, and the loader rejects the installed alternate runtime by digest. Prepared workers cannot reserve a scored run.

Preflight can now verify an isolated development checkpoint. It still refuses scored launch. Automatic eligibility for uninspected declarations needs documented safe-call evidence and a separately approved scoped dispatch before execution is in scope. [Development-control replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sqlite-lifecycle-control-mjFCXBMf/REPLAY.md)

### Documented SQLite family dispatch

The ordinary family proposal entry uses a separate operator registry keyed by proposal digest and pins the independent launch decision. The coordinator reserves that identity exactly once. Reuse keeps the saved deadline, ledger and committed jobs. The scope admits up to four total jobs, including a stage job if applicable, and caps worker launch against the 600-second deadline. The installed registry has no launch grants.

Documented eligibility requires the exact ABI and an adjacent, callable-specific passage that explicitly supports the active read state, borrowed lifetime, bounded effects and subsequent observation of both statements. The worker repeats that join before compiling. Semantic outcomes still come from joint traces. The development-only decision can select only the pinned fixture header and cannot reserve a scored run. One renamed fixture matched the binding-preserving rewind model. The other matched an unchanged cursor and received a no-effect disposition. The same-shaped wrong-state fixture received no job. The original prepared control remains exposed. The real SQLite declarations remain unexamined. [Dispatch evidence and finite decision](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sqlite-doc-dispatch-rdNx8Dz6/REPLAY.md)

### Conditional ASCII family return

The ordinary queue can export three already measured transforms from the sealed family ledger under the scoped terminal replay approval. The local package carries a versioned conditional view with exact callable, contract, source, ABI and witness pins. Each entry requires a proof on argument zero before that call can run. Main's earlier guard report validates the interface shape for this return. The condition-aware consumer must establish proof on the actual call's argument.

All 1,704 predecessor files are byte-identical. Ordinary lookup still returns no match for these transforms and selects both previously admitted position operations. Rehashed callable, contract and predicate changes were refused, as were missing authority and changed interface evidence. The replay ran zero providers and qualified zero new capabilities. Guarded construction and independent acceptance remain with Main and the evaluator. [Package, verification and lookup replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-conditional-family-return-ndMXmPDN/REPLAY.md)

### SQLite lifecycle behavior and distinct credit

The ordinary stage compares committed two-statement observations against the sealed development control, documented fixtures, the applicable catalog and detached inventory, and earlier jobs in the batch. It binds the observed effect to the admissible state, runtime, exact program receipts and unsupported-state refusal. Qualification attempts and observed providers are accounted for separately from staged distinct additions.

The bounded development run produced two observations and one stage review. The renamed rewind was equivalent to the prepared control. The unchanged cursor had a distinct trace and retained the no-effect disposition. The wrong-state declaration had zero invocations. The stage and restart both report zero additions. Model controls cover the distinct-effect and equivalent-peer branches. The replacement SQLite 3.53.3-1 proposal awaits an independent operator decision on the exact four-job, 600-second scope. Its dry preflight reproduced with zero real declarations screened, attempts or reservations. [Proposal, pins and replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sqlite-distinct-behavior-G5C1T97f/REPLAY.md)

The ZIP positional comparison leaves a separate demand-driven gap for exact stored member spelling. The reader returned one spelling for distinct on-disk path bytes in the public fixture. [Main's ZIP comparison](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-zip-positional-delivery-1pVSujrT/REPLAY.md)

### Relational file referral readback

Standalone review and ordinary batch intake use the same verifier for sealed relational jobs. It binds confirmed access, operation and framing or replacement obligations to the original typed task. For the read-only SQLite-to-rows projection, it independently checks the exact input edge and preserves the row association, duplicates and column domains. For the existing-database transaction it checks the reviewed LF reader, signed net-row prefix and exact destination edges. Both paths compare the pinned SQLite binding table with the qualified records and rebuild the saved lookup evidence.

Both referrals returned pending catalog review on both captured origins. Readback kept the historical scalar return to intake. A repinned claim that discarded duplicates failed on both paths, and a standalone copy lacking its original producer proof also refused. The relational reviews scheduled zero jobs and authorized no mining. Statement-lifecycle proposal `c83d581d` remains a separate operator decision. [Miner handoff and replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-relational-gap-intake-J1Ecpwiw/REPLAY.md)

### Read-only SQLite projection acquisition preflight

Ordinary unattended gap-batch preflight grouped the two checked SQLite-to-rows origins into one demand and retained both proofs. It joined the compatibility row and runtime on both origins to the registered SQLite 3.53.3-1 source and its sealed exact-selector qualification. The retained ABI supplies string fields. Its observations show numeric conversion to text and late selected NULL refusal after one valid row. The scope covers the ordered scans projection.

The dry run stopped at the shared typed-row ABI. A candidate needs to preserve integer and nullable text values, row association and multiplicity before an independent family oracle and ordinary qualification can establish readiness. Stock stayed a separate deferred demand. Two read-only runs matched and performed zero source screening, reservations, attempts or staging. No operator proposal was emitted. [Preflight handoff and replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-relational-projection-preflight-jhy0fUDO/REPLAY.md)

### Prepared SQLite typed projection

The prepared API adapter implements Main’s pinned trial declaration. The compile-only packet binds GCC 15 C++17 inputs, the SQLite 3.53.3-1 header and library, the public example and the independent oracle commitment. The repeated build was byte-identical. The trial accepts stable rollback-format database files and named, bounded stored-table projections. No candidate ran.

The ordinary gap preflight verified the compiled candidate and draft two-job budget. The first blocker moved to the prepared typed-row qualification route. The SQLite worker has no profile that binds this call to standalone, ordinary emission and exact removal checks. No launch-ready proposal was emitted. [Candidate, preflight and replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-prepared-typed-projection-emw96774/REPLAY.md)

### SQLite typed projection qualification preflight

The ordinary family queue now defines separate standalone and ordinary-emission jobs for the prepared projection. The sealed driver rebuilt byte-identically, and preflight verified its ELF import and both original catalog proofs. Three readbacks matched. The stale driver pin and crossed Main proof refused, and the ordinary launch entry stopped before reservation. The original gap-only readback matched its archived receipt.

Main's pinned ordinary compile and exact-removal bundle is the remaining input for an approval-ready proposal. The evaluator's independent case plan and operator decision are required for a subsequent launch. No reader or emitted program ran. No jobs were scheduled or reserved, and no capability was qualified or staged. [Preflight, bundle interface and replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-typed-qualification-IbeY9pw9/REPLAY.md)

### Typed projection proposal with Main's ordinary build

The family preflight consumes Main's sealed emission handoff directly. It joins both original catalog gaps, the compile-only selected declaration, the emitted ELF and exact dependency pins, and the removal arm that reproduces the original gap before compilation. Two ordinary preflights matched. Crossed removal, catalog, and runtime evidence, a changed plan reference, and a stale handoff digest refused. The normal reservation entry refused the complete proposal because its operator grant is absent.

The standalone job preserves every case in its own committed `DB TABLE COLUMN...` set and compares tagged rows as multisets. The emitted `DB OUTPUT` app has a separate set for the pinned `alias_claim` schema and TSV result. Synthetic metadata validated denominators of three and two and refused empty, truncated and crossed scopes. The evaluator retains the actual case sets and their denominators for the independent decision. Zero jobs ran or reserved, and the isolated proposal grants no catalog admission. [Proposal digest, replay and case commitments](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-typed-worker-integration-lLOEzeCg/REPLAY.md)

### Reviewed numeric and guarded-record siblings

The local composition reuses the original numeric verifier and independently derives the guarded sibling from its read-only coordinator ledger and export authority. Both reviews retain their original parent. The composed catalog uses the existing numeric approval paths for strict input lookup, archives the guarded sibling's original approval and selection bytes with their lineage, and preserves the conditional records and witness digests. Its synchronized projections contain 32 distinct qualified row capabilities compared with 28 on the common parent, with three further transforms available only through the conditional view.

Main's frozen resolver selected the same count and shelf-position bindings on the combined catalog as on their respective siblings. It retained the argument-zero ASCII proof requirement for whitespace collapse and refused the sibling handoff on the combined package. The historic programs reproduced 13/13 and 10/10 public or development checks. Main owns the ordinary two-application delivery comparison. The local composition acquires zero new distinct capabilities. [Verified package, handoff and replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-combined-review-u2PnZANv/REPLAY.md)

### Station visit run-compression review

The native inventory review binds the real checked transform gap on `cbe649d6` to the current `x12/adjacent_unique` contract `d542a9be`, raw row, effective header and archived ABI. An independent byte-equality reference matched seven fixed and 121 bounded observations. Empty sequences, collapsed consecutive duplicates and separated returns have explicit witnesses. All four same-shape alternatives in the archived cohort differed. Seven direct value hashes also matched the archived ordinary JSON output, and the original exact removal stopped emission. The observations support bytes matching the first representative of each run. Formal generalization remains unknown.

The producer returned both proposed ordered sequence ports with a finite observation scope. The installed fields remain unknown, and exact qualification lookup has no matching binding. The retained importer read-only gate failed on inherited manifest metadata before staging, and no existing reviewed import batch names this exact binding. The original source approval authorizes local review. The record grants no transfer. The archived LF writer remains separate. [Machine-verifiable review and replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-current-run-review-IvGVarli/REPLAY.md)

### Composed retained-import preflight

The ordinary retained importer now reuses the reviewed-sibling verifier for the composed parent. The exact request joins the original current-contract review, raw binding, implementation, ordered ports and goal to that verified parent. The pinned source registry returned no decision for the exact scope. Preflight and the normal staging entry share the same gate. The staging entry refused before allocating a generation.

Two readbacks matched byte for byte. Changed ancestry, a crossed binding, a repinned change to a port and a substitute registry path were refused. The legacy trim import preflight and the historical run review still pass. The composed parent retained 32 distinct qualified row capabilities and its unchanged conditional view. Main’s native LF sink removes the external writer dependency for the station task within its checked ASCII scope. No binding was selected, executed or staged. [Exact decision scope and replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-composed-retained-preflight-GjwLuKl4/REPLAY.md)

### Composed retained-import publication

The ordinary approved branch now wraps the selected original contract and its archived qualification in the existing exact-binding format. It retains the original evidence member and fragment paths, source bytes, notice and finite observation scope. The shared publisher reprojects exact lookup and the two reviewed ports, verifies live SQLite, Tantivy and Soufflé results, and publishes the isolated package atomically. The executable bundle and inherited conditional view retain their pins.

Two development stages for `x11/unique_lines` matched on normalized files, lookup results and observations. Exact coverage increased from 11 to 12 rows with 32 distinct capabilities, 26 compatibility rows, one class and three conditional-only transforms. The development control calls the shared publisher with prepared fixture inputs and its own decision. A crossed or declined decision refused. The genuine `x12/adjacent_unique` command reproduced its missing exact decision before generation allocation. No provider ran and no capability entered production. Main can replay the frozen station task after an exact grant and local publication. [Control packages, refusal and replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-composed-publisher-4auqxDfp/REPLAY.md)

### Guarded workflow on a retained successor

The retained publisher records a separate guarded-return disposition in its exact-import receipt. It joins the source and successor manifests, original guarded document and witnesses, argument-zero obligations, and exact import scope. The original reviewed sibling verifier still authenticates the accepted parent's handoff. The frozen family grant and ordinary exact-import decision leave transfer to the new catalog pending.

Read-only replay on the sealed x11 control retained its exact qualified lookup and matched two producer dispositions byte for byte. The development seed lacks an authenticated conditional return, and the successor lacks its own transfer decision. Two crossed identity controls refused. Main's unchanged two-file bench independently rebuilt the accepted parent's original binary and passed 29/29. On the x11 successor it verified the integer reader, then required conditional authority. It rejected the accepted parent's handoff on that successor. No new stage or grant was made. [Disposition, protected bench and replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-guarded-return-hold-neujvSjm/REPLAY.md)

### Approved station and guarded successor

The ordinary retained importer used the exact decision at `768eb71` to admit x12 on `2385dc87`. Main’s ordinary qualified lookup resolved the original binding and the evaluator’s frozen structured goal passed 7/7. This was admission of an existing binding. The separate guarded successor return verifies the reviewed source, exact import receipt, decision, and inherited guards before making an atomic byte-identical catalog copy with its own guarded receipt. The unchanged two-file bench rebuilt the same binary and passed 29/29. Applying the decision to the unrelated x11 catalog refused. [Station and guarded handoffs](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-finish-directed-Q9vwhHkv/public)

The prospective SQLite lifecycle grant screened 10 real declarations using the signed archive and archived worker. Nine lacked the documented scope for the two-statement transition and one was the exposed reset control. The ordinary spent reservation records zero eligible jobs, attempts, observations, or additions. The separately prepared typed reader has a different qualification and import decision. [Scored lifecycle denominator](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-finish-directed-Q9vwhHkv/public/lifecycle-result.json)

### Scoped prepared SQLite typed reader

The reviewed importer joins the approved declaration and candidate archive to the original two committed worker jobs and evaluator result. Its isolated typed lookup pins the reader ABI, exact rollback-format stored-table scope, original shared library and archived SQLite runtime. The 4/4 standalone and 7/7 ordinary checks were already qualified. The new stage admits that prepared reader and launches no worker. Exact lookup succeeded for the complete scope and returned no row on the parent or when the sidecar constraint was omitted.

The station binding and all inherited package files retain their pins. The typed view has its own SQLite index and manifest interface because the ordinary compatibility table cannot encode the input-domain requirements. Guarded evidence stays intact and runtime transfer to the new manifest requires a separate decision. Main owns ordinary scoped application selection and replay. [Typed reader handoff and lookup](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-finish-directed-Q9vwhHkv/public/typed-reader-return.json)

### Prospective discovery across signed declaration inventories

The ordinary exploratory queue screens the first cohort’s full signed declaration snapshots for one-shot memory-span APIs with caller-owned digest buffers. It checks exact variant documentation, header widths and independent Nettle algorithms before generating bounded raw-byte reference cases. The archived SQLite transition profile remains separate. It expected state changes and could not score predicate or count returns.

The complete registered scan examined 17,732 declaration sites and found 10 distinct candidates with the supported ABI. Four signed OpenSSL SHA-2 variants matched independent evidence and received ten cases each. Six lacked the required variant-specific evidence. Resume reproduced the same status without running Clang or Nettle. No candidate was executed or admitted. Whole-file reads, hexadecimal formatting and failure handling require their own integration evidence. [Prospective discovery milestone](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-finish-directed-Q9vwhHkv/public/documented-digest-discovery.json)

The qualification proposal generator accepts the frozen ordinary scan and one packaged shared library. It verifies the signed public headers, exact ELF exports, transitive native dependencies and notice. From the four matched plans it generates one caller-owned buffer adapter per algorithm. All four passed syntax checking against the pinned headers and complete package generation reproduced byte for byte. They remain unexecuted. A separate scoped grant covers actual candidate tests and downstream qualification. [Exact source and execution proposal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-finish-directed-Q9vwhHkv/public/digest-qualification-proposal.json)

The ordinary family queue now accepts this proposal for standalone value observation. It pins the complete runtime capsule and checks the actual loaded digest library. The driver compares return bytes from caller-owned storage with the independent Nettle values and refuses an oversized record. Standalone results are counted separately from ordinary integration and stage admission. Two live preflights agreed. The exact proposal refused launch before reservation without a grant, and the altered-header control failed its artifact check. [Worker and pending decision handoff](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-finish-directed-Q9vwhHkv/public/miner-progress.json)

### Regular release candidate and scoped Zstandard stage

The reviewed publisher converted exactly cumulative catalog `326e5f9a` into regular candidate `147f1c8f` with the same runtime bundle. Main’s unchanged snapshot recognized the new candidate, refused a changed bundle and restored the private predecessor. The regular return binds the profile and guarded evidence to the new manifest. [Regular release handoff](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-finish-directed-Q9vwhHkv/public/regular-release-return.json)

Two signed Zstandard first-frame operations advanced from the spent standalone queue into separate local child `4b3ed525`. Each passed eight frozen value checks and four guard controls in one ordinary job. Removing either selected binding blocked the exact plan. SQLite, Tantivy and Soufflé agreed on the qualified entries, with 38 distinct row capabilities up from 36, one class and 78 excluded rows. Parent SQLite and guard scope carried through. Main’s unchanged public guarded bench passed 29/29. Restart reused the stage with zero attempts. [Zstandard return](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-finish-directed-Q9vwhHkv/public/zstd-frame-ordinary-return.json) and [replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-frame-ordinary-evidence-kzcbGcmm/REPLAY.md)

The signed libpng cohort supplies a read-only source lead for dimensions from a PNG memory buffer. Discovery reused the prior 256 callable sites, pinned the relevant manual, verified the three focused declarations, and found zero matching image rows in the regular and Zstandard children. Static ELF checks pinned the exact zlib dependency. A bounded independent oracle, runtime load evidence and scoped execution decision remain open. [Discovery screen](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-libpng-metadata-screen-0yKqhajy/screen.json)

### Signed PNG header dimensions

The normal unattended queue spent one exact grant on the signed libpng 1.6.59 simplified memory reader. The family adapter and probe were authored for this route. They used six frozen public answers and two derived size controls. The probe distinguished a signature-only input from readable dimensions, recorded one release for every admitted call and confirmed all three hooks remained unused at 4097 bytes. The worker’s loader resolved the pinned archive libpng and zlib in its private namespace. The terminal attempt committed with 6/6 reference cases and 2/2 controls. Normal resume matched the terminal receipt and preserved the queue, batch and checkpoint hashes. The parent’s 119 raw rows and scoped semantic inventory disclosed no matching dimensions binding. The run earned one standalone qualification and zero admissions. [Terminal return](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-finish-directed-Q9vwhHkv/public/png-header-terminal-return.json) and [ordinary proposal](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-finish-directed-Q9vwhHkv/public/png-header-ordinary-proposal.json)

### First authorized bulk qualification

The freeze covered 26 signed packages, 863 headers, 37,311 declaration sites and 21,032 distinct candidate identities. Two hand-authored reusable profiles selected 100 candidates before scoring. The normal native queue committed one job per candidate under the original reservation. It withheld 43 jobs before candidate execution for lack of an independent property and rejected one executed predicate that differed from the reference on eight scalars. Fifty-six distinct behaviors passed ordinary emission and exact removal. The cumulative staged child `bc129aea` retained the live regular parent's bindings, scoped SQLite reader and argument-bound guards. The scoped Zstandard sibling participated in duplicate comparison. Independent installed-consumer scoring belongs to Main.

The first setup stopped before installing the job ledger. Its recovery retained the original grant, source and preflight pins. The frozen worker's export hit a primary-family schema error after all attempts committed. A separate exporter corrected classification using those same terminal results. Cached replay uses canonical JSON comparison. The scored job interval was 1,059 seconds with zero downloads, models or per-symbol interventions. [Bulk handoff](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-corpus-throughput-XBYBkcka/public/bulk-qualification-return.json)

### Cumulative bulk and Zstandard stage

The exact union stage `03db5f68` retains all 56 measured additions, both Zstandard readers and the 16 shared exact rows. The two parent SQL sets union to the 74 child exact rows. Native readback verified SQLite, Tantivy and Soufflé, inherited exclusions and the scoped SQLite reader. The new guard receipt binds three inherited conditional members to the child manifest. The cached repeat matched exactly and the wrong proposal pin refused. The 100-attempt ledger and frozen batch retain their original hashes. [Return](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-corpus-throughput-XBYBkcka/public/bulk-frame-union-return.json) · [Replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-bulk-frame-union-evidence-vDxqVCTe/REPLAY.md)

### Prospective GMP qualification

The native preflight joins the full 21,032-candidate discovery inventory to the measured run, the signed GMP reference and the signed GIR handoff. One ABI adapter covers 36 principal GMP profiles. The compiler checked their signed declarations and the ELF export table matched the archive runtime. The independent executable returned results for 206 accepted cases and 82 expected refusals. The 33 GMP specializations earn zero additional behavior credit. GIR supplies 4,290 usable annotations across 5,429 declarations and three supplier examples on two candidates. Independent qualification evidence is still needed for those GIR candidates.

The GMP ceiling is 36 before ordinary qualification and semantic overlap review. The preflight spent zero reservations, ran zero provider calls and added zero capabilities. The next gate is ordinary worker integration and exact removal on a prepared control, followed by the scoped execution decision. [Replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-bulk-gmp-plan-evidence-nZEH0vwO/REPLAY.md)

### Scored GMP principal family

One scoped run committed all 36 principal candidates on their first attempts. The shared native profile passed 432 standalone and 432 ordinary-emitter checks, including 82 refusals in each arm. Removing each exact binding blocked its plan. The 36 observed behavior fingerprints were distinct in the frozen suite. The grant compared the live, prior bulk and cumulative union catalogs. The queue used 682 seconds from first attempt to final commit, with zero downloads, model calls or per-symbol decisions.

Worker `c7e0fa5` completed the score. Its first export failed the string claim schema. Exporter `80563dd` used the unchanged terminal ledger and generated schema-compatible claim text from the same evidence. Local child `1cd50ec4` retained all 74 parent exact rows and added 36. The stage preserved the typed SQLite reader, both Zstandard bindings and all three conditional members. Native restart returned the same handoff with zero additional attempts. A staged sample passed all 12 cases across four programs and four exact removals. [Main handoff](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-corpus-throughput-XBYBkcka/public/gmp-principal-execution/return.json) · [Verification and replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-corpus-throughput-XBYBkcka/public/gmp-principal-execution/verification.json)

### Scored MPFR bounded rounding

Worker `c5f0bb6` used the independent manual profiles to process the 32 eligible IDs out of 314 MPFR discoveries. All 32 qualified on their only attempts. Direct execution and ordinary emitted programs passed 512 checks each, including 128 refusals per arm. Each exact removal blocked planning. Grouped ordinary observations agreed on five common inputs per alias. The stage admitted the broadest qualifying variant for each of 14 normalized expressions and retained 18 equivalent variants in the ledger.

Local child `c9111f79` contains 124 exact bindings and preserves all 110 inherited rows, the typed SQLite reader and the three conditional members. The scored attempt interval was 595 seconds, with zero downloads, model calls or per-member decisions. A staged sample passed 16 MPFR checks and four removals. The four inherited GMP programs passed 12 checks and four removals on the same child. Restart returned identical bytes with zero new attempts. [Main handoff](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-corpus-throughput-XBYBkcka/public/mpfr-profile-execution/return.json) · [Replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-mpfr-scored-evidence-QJt7oLEg/REPLAY.md)

The read-only `review-bulk-eligibility` command walks the authenticated catalog ancestry and joins the three terminal ledgers to the original 21,032 discovery identities. It accounts for 168 attempts, 106 admitted identities across the three runs, 18 equivalent variants and 44 measured gates that did not qualify. It groups still-pending independent profiles by source and signed ABI shape and preserves the three conflicting discovery dispositions for review. A crossed catalog pin refused. This readback spent zero attempts and keeps the cross-family target as a separate measured goal. [Verification and census usage](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-corpus-throughput-XBYBkcka/public/mpfr-profile-execution/verification.json)

### Scored seven-family glibc batch

The ordinary worker `40a6955` verified the signed libc and libm binaries, public declarations, manual evidence, and frozen Go-derived reference cases before reserving the cohort. The shared C++ adapter selected one checked ABI per normalized behavior. The 2,597 passive declaration IDs included 163 bounded declarations and 85 reference groups. Nine behavior groups were prior overlaps. The queue selected 76 behaviors and left 73 other bounded declaration profiles as unselected variants. Groundwork's 103 authored reference rules are prior preparation. Scoring used zero model calls, downloads, retries or per-symbol decisions.

The standalone and ordinary-emitter arms each matched all 2,575 cases. All 76 exact binding removals blocked planning. The additive child `161433d5` contains 200 exact bindings, including all 124 inherited bindings and 76 new bounded JSON operations. The live SQLite, Tantivy and Soufflé checks agreed and the publisher kept the 78 inherited exclusions, the scoped SQLite reader and the child-bound guard evidence. Native, GMP and MPFR staged samples passed 14, 12 and 16 checks respectively. The original guarded application reproduced its binary and passed 29/29. Restart matched the terminal handoff byte for byte with zero attempts. [Main handoff](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-corpus-throughput-XBYBkcka/public/native-seven-family-execution/return.json) · [Replay and measured funnel](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-native-seven-evidence-Nhp3AntV/REPLAY.md)

The scored command took 1,293.502 seconds wall time, including preflight and publication. The committed attempt interval was 1,203 seconds. The 76 worker receipts record 559.292 CPU seconds and 337,684 KiB peak process RSS. Eligibility readback joins the native declarations to the measured queue by exact signed source, ABI and runtime. It preserves the separate 21,032-ID inventory. Groundwork's complex reference handoff reuses 184 passive IDs and supplies a ceiling of 18 additional groups. Complex ABI preflight and separate execution authority are pending. The 200-net-additions single-batch target remains open.

### Scored source-derived complex binary64 batch

The bounded grant `4e3909cc` allowed one scored native cohort on `161433d5`. Worker `b73bb87` used the signed glibc declaration closure and a shared C++ ABI adapter for ordered real and imaginary arguments and results. Synthetic controls exercised binary operand order, scalar projection, nearest rounding and restoration, and eight refusals. The complete independent reference replay matched 190 results across 19 profiles. The queue withheld the `cabs` overlap with `native_hypot` and selected the other 18 profiles. Readback accounts for the 184 passive IDs within the earlier 2,597-ID set, including 133 precision aliases and 32 sites in four roots without adequate independent evidence. Groundwork's first blind result was 6 of 11 unseen roots. The revised 7 of 11 followed a general literal-reader repair.

All 18 jobs qualified on their first attempts. Both arms matched all 180 frozen results and all 18 exact removals blocked planning. The 36 executable payloads resolved the pinned libc and libm. Cumulative stage `183df1bb` contains 218 exact bindings and retains all 200 parent bindings, 78 exclusions, the typed SQLite reader, and child-bound guard evidence. Six staged sample programs replayed 60 independent rows, refused six inputs on the negative real axis while preserving the destination, and passed six exact-removal controls. The inherited guarded program was byte-identical and passed 29/29. Restart returned identical bytes without extra attempts. Production activation remains with the release process.

The scored command took 382.482 wall seconds, with 269 seconds between the first and final commitments. Worker receipts recorded 136.200 CPU seconds, 338,112 KiB peak process RSS, and zero downloads. The scored run used zero model calls or per-symbol decisions. The evidence separates the 18 admissions, the 76 prior additions, and the open 200-net-additions single-batch target. [Main handoff](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-corpus-throughput-XBYBkcka/public/native-complex-execution/return.json) · [Verification and replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-complex-work-42gvoRFB/REPLAY.md)

### First scored GNU C++17 conformance cohort

The bounded grant `8b9a60fa` allowed a single run on `183df1bb` over up to 23 groups. Worker `56b7340` reproduced the signed reference manifest with 1,575 test files, 114 declaration IDs, 180 profiles, 41 behavior groups and 6,111 cases. The adapter verifies actual read and write intervals, iterator origin, heap prerequisites, arithmetic and callback restrictions. Synthetic sanitizer controls accepted owned write-only capacity and refused ten invalid cases without target calls. The compiler, frontend, resolved headers and four native runtimes matched the signed archives. Groundwork's first blind result and repaired result retain 12 and 13 exclusively withheld groups respectively.

The gate selected 20 groups and 881 reference cases after the approved exclusions for `includes`, `push_heap` and 16 heap rows with unknown reads. It withheld `nth_element` and `pop_heap` because the available mutation projections were too narrow. It treated the defined integral `transform_reduce` projection as overlapping the admitted `inner_product` profile. All 20 selected jobs passed on their only attempts, including `remove_copy` with owned write-only storage. Standalone and ordinary programs each matched all 881 signed observations and all 20 exact removals blocked planning. All 40 payloads resolved the same four pinned signed runtimes.

The child `86bd8714` retains all 218 parent exact bindings and adds 20 for a total of 238. The live projections verified the 238 exact bindings, 1,493 category memberships and 78 inherited exclusions. The child preserves the scoped SQLite reader and exports the guarded application evidence. The scored command took 494.634 wall seconds, with 348 seconds across committed attempts. The worker receipts record 171.439 CPU seconds, 348,328 KiB peak process RSS and zero downloaded bytes. The scored run used zero models or per-symbol decisions. The 200-net-additions single-batch target stays open. [Main handoff](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-corpus-throughput-XBYBkcka/public/stdlib-first-execution/return.json) · [Verification and replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-stdlib-scored-O4rchST6/REPLAY.md)

### Scored GNU C++17 sequence and inclusion cohort

Grant `a5f40aaa` authorized nine potential groups on `86bd8714`. Worker `ea81e14` reproduced both frozen importer outputs and joined 21 signed declarations to 32 profiles and 111 authorized cases. The shared owned receiver adapter validates initialized contents, current-generation iterator tokens, ordered extents and projected results before execution. The sorted inclusion adapter validates both input ranges before the native call. Four distinct profiles entered the scored run. Clear and the four push/pop labels were excluded as logical presets of general erase, insert and resize. Root-only heap observations remain outside the grant.

All four jobs qualified on their only attempts. Both execution arms matched all 37 signed cases, and each exact removal blocked delivery. Cumulative child `265634ed` retains 238 parent bindings and adds four. The fresh staged sample passed 13 executions and four removals. Eight invalid inputs preserved the destination, and a separate instrumented check recorded zero invocations for those inputs. The existing typed SQLite lookup was byte-identical and the protected guarded program passed 29/29 with the original binary. Restart returned identical bytes and performed zero new attempts.

The scored command took 143.539 wall seconds, including 63 seconds across attempts. Worker receipts record 32.256 CPU seconds, 358,888 KiB peak process RSS and zero downloaded bytes. The measured run used zero models or per-symbol decisions. Preparation included one reusable sequence policy and new public staged fixtures. The 200-distinct single-batch target stays open. [Main handoff](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-corpus-throughput-XBYBkcka/public/stdlib-sequence-execution/return.json) · [Replay and scope](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-sequence-scored-orHmuJgN/REPLAY.md)

### Unattended program-source intake

`v5-miner mine-corpus` now derives a pinned roster from source and reference evidence and routes authorized execution through the existing bulk queue and publisher. The byte-program development controls passed all 16 direct and ordinary checks, including inputs beyond the witnesses and four destination-preserving refusals. Two exact-removal controls blocked delivery. An unapproved command created no reservation. The interrupted GSL cohort remains parked with 56 completed attempts, one interrupted attempt and 49 unstarted jobs. Its original queue digest and the live manifest still match.

Two byte-identical preflights cover 1,645 declarations from seven projects. Gnumeric accounts for 607 registrations and 325 boxed callbacks joined to signed modules. Of the reviewed independent reference groups, 200 join the executable's source and standard identities. All 105 installed dependency libraries match signed archives, and the two missing package families are present in the pinned archive set. These are source and static ELF observations. The first true qualification still needs an ordinary boxed invocation profile, verified behavior and exact execution authority. The run attempted zero fresh candidates and produced no stage. [Native interface](AUTONOMOUS_CORPUS.md) · [Public preflight return](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-miner-autonomous-200-n9FiROMn/public/miner-preflight-return.json) · [Replay](/run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-autonomous-harness-kEMuptVH/REPLAY.md)
