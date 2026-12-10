# Signed GIR annotations

The native extractor reads the public bulk-discovery handoff, the exact batch and their pins. It looks for signed GIR members in the approved archive inventory, verifies the package signatures and signed header bytes, and joins the pending C declarations by package, C identifier and candidate ID. No individual symbol list or adapter configuration is required. The reader shares the GIR document parser with the existing library pilot.

```bash
public=/run/media/whisper/UNLLM_CORPUS/unllm/experiments/v5-corpus-throughput-XBYBkcka/public
handoff="$public/groundwork-discovery-return.json"
batch="$public/batch.json"
handoff_pin=$(sha256sum "$handoff" | cut -d' ' -f1)
batch_pin=$(sha256sum "$batch" | cut -d' ' -f1)
run=$(mktemp -d /run/media/whisper/UNLLM_CORPUS/unllm/experiments/brick-miner/v5-gir-replay-XXXXXXXX)
make BUILD_DIR="$run/build" "$run/build/v5-gir-annotations" check-gir-annotations
"$run/build/v5-gir-annotations" "$handoff" "$handoff_pin" "$batch" "$batch_pin" > "$run/annotations.json"
```

Add `--source PACKAGE` to inspect one package and its documents. The complete command enumerates documents in all approved packages. Archive locators, signatures, keyring, header inventory and declaration inventory are rechecked from the sealed inputs.

## Reading the manifest

The schema is `unllm.signed-gir-annotations/1`. It records sources, GIR namespaces and member digests, raw identifier joins, exact signed C prototype matches, dispositions and a candidate map keyed by `candidate_id`. Under a candidate, each `view` retains its source document, C prototype comparison, XML line and supplier location where present, parameter roles, return role and verbatim documentation fields. `annotation_view` points to the selected view for a `usable_annotation` candidate.

The extraction checks whitespace-normalized C spellings and arity, with a literal symbol at the pinned header site. It checks a supplied GIR source position. A relocated source header must have a unique basename among the archive's discovered headers and match the exact declaration line. When the GIR omits a position, the literal signed header site plus exact type spelling are the available join. The `throws="1"` convention is accepted only when the matching C signature has the additional trailing `GError**`. Different type spellings, nested declarators, missing types and guard-dependent include locations remain unresolved. An exact signed C prototype does not establish calling safety, exported symbols or runtime ABI.

Explicit fields record their attribution. Missing transfer ownership stays unknown. GIR parser defaults for direction, nullability and native C-array termination are marked `parser_default`. Legacy `allow-none` is interpreted as nullable for input and optional for output, separately from the modern attributes. Array length indices join to the non-instance parameter list and retain the actual C argument index. Malformed and contradictory facts remain visible. A length link constrains the array shape. It does not by itself establish bytes versus elements, mutability or a safe traversal rule. [GNOME GIR reader](https://gnome.pages.gitlab.gnome.org/glib/coverage/girepository/girparser.c.gcov.html) · [GI annotations](https://gi.readthedocs.io/en/latest/annotations/giannotations.html)

Equivalent ABI-matching views share a candidate only when the extracted roles and documentation agree. Alternate or conflicting views remain on the row. Moved, renamed and shadowing links are kept as supplier metadata. They do not merge distinct C symbols or establish interchangeable behavior.

The example reader supports explicit literal calls followed by counted lists of literal strings. It checks arity, input role, applicable result-array metadata and the supplied count. The emitted input/output values are supplier-document examples for independent replay. Documentation text is read as data and is never compiled or executed. Other example formats remain in the attached documentation, with no generated expected values. No runtime call, scoring, qualification or export happens in this tool.
