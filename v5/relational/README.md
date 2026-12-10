# Signed relational source evidence

The C++ importer reads a ranked program registry and its factory census. It
checks the distribution signature, build-recipe digest, source-archive
checksum, and each factory's signed metadata, declaration and implementation
member. It never loads or calls the target library. The source release also
pins the SQLLogicTest result-format implementation.

```bash
make BUILD_DIR="$run/build" "$run/build/v5-relational-source-evidence" check-language
"$run/build/v5-relational-source-evidence" "$plan" "$plan_sha256" "$run/source-evidence"
"$run/build/v5-relational-source-evidence" --preflight "$run/source-evidence/source.json" "$manifest_sha256"
```

The plan names the ranked package, census, suite prefixes, frozen partition
and one of the development, held-out or full phases. Output directories must
be new. The public handoff pins all replay inputs and records first results.

The SQLLogicTest projection accepts fixed scalar calls with typed literal
arguments. A multirow inline `VALUES` query must give an explicit integer
order or project enough distinct integer anchors to recover a one-to-one
join to its retained result rows. The importer keeps aliases under their
signed factory class. It reads factory constructor signatures, simple
literal type loops and consistent template substitutions. A likely widening
selection or required binding callback stays pending native bind resolution.
An official example without a result appears only as an input witness.

Each discriminating profile exports a file of neutral argument rows, the
paired signed expected rows, a ledger of original result cells, and an
arity refusal control. Where a signed error has a concrete typed source
join, the importer also retains the arguments and upstream diagnostic.
The native runner must verify that the error maps to refusal and preserves
the destination. Cases carry source roles and descriptions where the
registration supplies them. A finite witness set supports the stated
profile and provides inputs for later verification.

The suite deliberately withholds ambiguous display values, approximate
floating-point outputs, unsupported structured output encodings, generated
queries, relational state, and unresolved type or registration shapes.
Aggregate factories remain inventoried under their signed declarations.
Preflight checks file pins, row alignment, identity, discrimination, and
ledger agreement. The manifest leaves native materialization open. The
separate native runner must establish binding, transitive effects,
admission, and ordinary execution before qualification.

## Fresh relational cohorts

Add a pinned `unllm.relational-cohort-history/1` document to the ordinary
qualification policy's `reserved_evidence` array. The document supplies
`novelty_ledger`, `attempt_receipts`, and `additional_preflights`.
The ledger binds the earlier roster to its launch and reviewed catalog
pins. Additional preflights reserve already enrolled development jobs.
Attempt receipts account for failed preparation separately from a
qualified catalog binding.

The registered SQL factory route joins signed tests to the new census
before materialization. It prioritizes unseen factories and then
factories with discriminating signed cases, retaining the configured seed
as the tie-breaker. A previously seen factory can contain several typed
contracts and remains available when the budget reaches it.
`cohort_selection` in the parts report records the rank, selected slots
and deferred factories.

Ordinary preflight checks the exact signed declaration and ordered
contract. It holds possible aliases and changes of evidence scope on the
same typed factory. Validated reviewed catalog anchors take precedence
when a catalog publishes its standard-program projection. The preflight
includes the source history pins and disposition of matching contracts.

```bash
"$build/v5-prepare-relational" "$request" "$request_sha" "$discovery" "$discovery_sha" "$out"
"$build/v5-miner" mine-corpus "$out/qualification-plan.json" "$(sha256sum "$out/qualification-plan.json" | cut -d' ' -f1)" --preflight
```

## Independent binary64 evidence

The optional qualification-policy pin `relational_independent_math`
flows through `v5-prepare-relational` into ordinary `mine-corpus --preflight`.
It requires `relational_reference_policy` and a pinned
`unllm.relational-mpfr-reference/1` document. The document supplies:

- `keyring` with the trusted package signing keyring pin.
- `packages.mpfr` and `packages.gmp` with the exact cached archive,
  detached signature, signer fingerprint, and package version.
- `header` with the MPFR development header pin.
- `libraries` with the installed `libmpfr.so.6` and `libgmp.so.10` pins.
  Their bytes must also match the signed packages.

The reader selects a mathematical law from the authenticated factory
description (DuckDB) or catalog entry (PostgreSQL) and compares the
existing typed original-engine observations with MPFR. The supported
domain is the intersection of the documented real-valued law and the
ordinary numeric wire. Inputs must be binary64 normal numbers or zero,
with magnitude at most 16. Outputs must be normal numbers or zero within
the wire bound. The reference uses 53-bit nearest-even rounding. A
difference beyond two ULPs records a counterexample. Enrolled cases keep
the original engine's checked wire value and the independent value in
their provenance. Existing wire discrimination and history gates apply.

With cohort history enabled, the reader checks the pinned reviewed
catalog contracts for the same law in a published binary64 numeric
scope. Those matches are held with their binding and contract pins.
Radian and degree laws have distinct groups. Each supported group
enrolls at most once across a combined source preflight.

Run the synthetic numeric controls with the verified MPFR library path.

```bash
make BUILD_DIR="$build" RELATIONAL_MPFR="$mpfr_library" check-v5-relational-math
```
## PostgreSQL documented witnesses

```bash
make BUILD_DIR="$run/build" "$run/build/v5-pg-source-witnesses"
"$run/build/v5-pg-source-witnesses" "$plan" "$plan_sha256" "$run/pg-witnesses"
"$run/build/v5-pg-source-witnesses" --verify "$plan" "$plan_sha256" "$run/pg-witnesses"
```

The pinned `unllm.pg-source-witness-plan/1` supplies the materialization and
source partition. Generate into a new directory. The ordinary literal
reader takes `witnesses.json` (`unllm.pg-signed-literal-witnesses/1`), which
contains the examples from the signed documentation and regression output.

`operator-relations.json` (`unllm.pg-signed-operator-relations/1`) pins the
literal envelope bytes, materialization, source archive and signed
`pg_operator.dat` member. Each relation records a signed commutator or
negator edge. The edge's `parent_witness_sha256` identifies its immediate
example, including the earlier edge for a two-step chain. A service `id` can
repeat across examples. Parent and relation row hashes use the UTF-8 bytes
returned by `miner::dump(row, false)`. `--verify` replays the pinned inputs
and verifies both files without running PostgreSQL or any candidate.
