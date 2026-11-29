# H5b S4 producer evidence

The miner reads the sealed S4 witnesses and local catalog generation `e36d8bf5`.
One batch joins each witness to its exact ordinary binding, qualified
contract, category membership and pinned question descriptor. The batch emits
review evidence on stdout. Main owns the reviewed relationship format and its
use in Guided drafts. The receipt grants no relationship or answer authority.

- `application/text_processing` / `byte_lengths` → `file.output.unit`.
  The qualified output port names `byte` with observed status in both the
  semantic-port file and SQLite. The result references the pinned measure
  source, standalone probe and ordinary integration evidence.
- `application/integer_records` / `read_json_integer_array` → `file.input.domain`.
  The prior bounded input-domain review supports `strict_json_int64_array`.
  Ten reviewed cases match the pinned direct record and both ordinary
  destination states. The generation has no discoverable typed input claim.

Both links are ready for relationship review in the context of their witnessed
bindings. Category membership alone supplies no general applicability rule.
The receipt preserves the catalog contract hash (canonical pretty JSON with
trailing LF) and main's witness digest (compact JSON without LF). Each registry
hash covers the complete file, and each descriptor hash covers the compact
object.

## Replay

Run from the miner checkout. The archived inputs and prior receipts are read
from the corpus drive. The extractor itself runs with a read-only mount and
isolated network.

```sh
make .build/v5-category-question-evidence check-language
experiments=/run/media/whisper/UNLLM_CORPUS/unllm/experiments
package="$experiments/brick-miner/v5-reviewed-local-batch-XXfALVsI/package"
plan="$PWD/v5/fixtures/category-question-evidence-s4.json"
pin=2a95652228ae67e23f8a0ed540d90ba893f788219036416ab1b28c9753a56b25
bwrap --unshare-all --die-with-parent --ro-bind / / --proc /proc --dev /dev \
  --tmpfs /tmp -- "$PWD/.build/v5-category-question-evidence" \
  "$experiments" "$package" "$plan" "$pin"
```

Expected stdout SHA-256
`ca862680f3e19d5f80e68b2572706b89e2aa13c84ff909dfaf8aa5a1a005eb7c`.
The sealed runs and controls are under
`experiments/brick-miner/v5-s4-producer-evidence-BYPGXcs5` relative to the
corpus root. Both successful runs matched byte for byte. The earlier
generation, the swapped descriptor digest, and the repinned substitution of the
already qualified counter for the reader each returned exit 1 with empty
stdout. The exact membership rows and witness digests matched main's sealed
readback.

The two batch entries were assembled from existing public witness pins by
hand. The shared extractor used their existing qualifications and no
binding-specific code, new probes, or acquisition. The measured first replay
took 0.925 wall seconds. This is evidence extraction for two proposed links,
with zero new capabilities or activation.
