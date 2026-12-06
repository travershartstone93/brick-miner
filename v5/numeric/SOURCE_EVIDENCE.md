# Numerical source evidence

Build and run `v5-numeric-source-evidence` using Qt Core, JsonCpp, libarchive,
Tree-sitter, and the pinned signed Tree-sitter language grammar. The producer
reads the selected source archive, signed package, and capsule as data. It
verifies the detached package signature and the archive checksum in the recipe
bound to the signed package's build metadata. It checks module bytes across
source, package and capsule before accepting an import or definition.

The input is one pinned `unllm.numeric-source-evidence-plan/1` record. It
names the ranked discovery receipt, passive census, capsule, grammar proof,
frozen transfer partition, active and staged catalog manifests, and phase.
The optional `include_source_discoveries` flag also considers public
callables found by joining typed source witnesses to definitions. It uses the
same partition and evidence checks for those discoveries.

```bash
make BUILD_DIR="$run/build" "$run/build/v5-numeric-source-evidence" check-language
"$run/build/v5-numeric-source-evidence" "$plan" "$plan_sha256" "$run/source-evidence"
"$run/build/v5-numeric-source-evidence" --preflight "$run/source-evidence/source.json" "$manifest_sha256"
```

Use a new output directory for each run. The public experiment handoff pins
the exact plans, source fragment and replay evidence. The producer reads
upstream assertions and documented examples through static syntax and
binding analysis. The C++ reference evaluates a typed formula over exact
integers, Booleans, nulls and bounded ordered collections. It checks upstream
literal answers before generating crossed inputs. The closure records signed
dependency locations. The normalized formula digest removes local name and
source location differences so equivalent formula projections can be withheld.

A prepared declaration carries its signed signature, formula, source
provenance, observed argument and result types, domain limits, pinned input
and expected output files, and an arity refusal case. Preflight verifies the
case envelopes and digests and re-evaluates each recorded positive and
refusal against the reference. Domain admission depends on successful
evaluation inside the documented bounds. In particular, the ordinary
service must reject values outside this profile before invoking the target.
The case pack preserves separate type and refusal obligations for the
ordinary worker.

The fragment leaves `materialization` null. The compiled verifier and
isolated service supply runtime linkage, enforcement of the bounded domain,
a checked file refusal and destination-preservation test, ordinary route
verification, and scoring. The producer checks exact and structural
identities in the pinned catalog projections. Equivalence to differently
implemented catalog operations remains unmeasured.
