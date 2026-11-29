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

## Reviewed local links

The V5 project evaluator independently matched the two results to main's
membership, registry, descriptor and qualification evidence and approved them
as local advisory links. [The recorded decision](reviews/category-question-s4.json)
pins the whole evidence receipt and each canonical result. Its two rationales
summarize the independently reviewed evidence. The producer requires the
decision digest from that review checkpoint. It appends the decision, receipt
and result hashes to each rationale.

The producer writes one link and review pair per registry digest, using the
wire format frozen in main at `a23d4c1`. The pairs carry wire scope
`catalog-review`. Main's existing consumer fixtures retain wire scope
`consumer-fixture` and their original review files. The new bundle is a
standalone advisory handoff beside the pinned local catalog.

```sh
make .build/v5-category-question-links check-language
experiments=/run/media/whisper/UNLLM_CORPUS/unllm/experiments
evidence="$experiments/brick-miner/v5-s4-producer-evidence-BYPGXcs5/evidence.json"
decision="$PWD/v5/reviews/category-question-s4.json"
pin=aae10ccccdd1522719373525d967aa25aa127fa8de19de58460e8815130e1349
bundle=$(.build/v5-category-question-links "$evidence" "$decision" "$pin")
sha256sum "$bundle/manifest.json"
(cd "$bundle" && jq -r '.files | to_entries[] | [.value,.key] | join("  ")' \
  manifest.json | sha256sum --strict --quiet -c -)
```

Both complete bundles produced manifest SHA-256
`6c63f183e9886e6c840348bcb25096b0159bf742eb66387c979ba3f79ec3167b`.
The first run is at `experiments/brick-miner/v5-s4-reviewed-links-XX6ZWrlH`
relative to the corpus root. Its manifest lists the original question
registries and the corresponding files. For main's widget replay, pass the
pair's `links.json` and file SHA-256 with the unchanged catalog and that
registry, as in main's format guide. The first run's `pair-pins.tsv` is ordered
by case, registry hash, link file hash and review file hash.

Both link objects matched main's fixture objects and independently recomputed
canonical link hashes. Their review rationales, scope and review file pins
come from the scoped decision. Swapping the LF receipt's registry for the JSON
registry failed the evidence pin. Swapping the LF result digest for the JSON
result digest in a repinned decision failed the per-result join. Each control
exited 1 with empty stdout before staging. Controls and inputs are beside the
first bundle.

Only the review record and two rationales required manual transcription. The
producer projected the link and review files from pinned inputs, with one
shared implementation. The first run took 0.041 wall seconds. These links add
zero executable capabilities. Ranked discovery and independent widget replay
remain with main.
