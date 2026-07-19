# Modify & Generate 01 — Editing a Configuration Safely

Companion script: `07_exercises/code/04_modify.py`.

## 1. The stakes
A script that edits configuration is editing safety-relevant data that will compile into a shipping ECU. A subtle mistake — a corrupted reference, an invented parameter, an off-by-one in renumbering — can produce a configuration that builds cleanly and behaves wrongly. So editing gets more discipline than reading.

## 2. The five safety rules
1. **Never edit in place.** Read the input, modify the in-memory tree, write to a *new* file. The original is your rollback. `04_modify.py` takes `in_path` and a distinct `out_path` and never overwrites the source.
2. **Only change what you matched.** Update existing parameters; refuse to invent them. `arxml.set_param` returns `False` rather than creating a missing parameter, because a missing parameter may be missing by design (default value, or a different config variant), and silently adding one changes meaning.
3. **Validate references you create.** When adding a container that references another, confirm the target exists *first*. `04_modify.py`'s `add_signal` refuses to create a signal pointing at a non-existent PDU — creating dangling references is the fastest way to make a config the generator rejects.
4. **Log every change.** Emit exactly what changed (and what was refused). The log is the reviewable record of the edit.
5. **Diff afterwards.** Run the semantic diff of input vs output. If the diff shows anything you didn't intend, the script has a bug. This closes the loop.

## 3. The three kinds of edit
**Bulk parameter change** — the same edit across many containers:
```python
for pdu in arxml.of_definition(com, "ComIPdu"):
    current = arxml.get_param(pdu, "ComRxIPduTimeout")
    if current is None:
        continue                       # SEND pdus have no Rx timeout - skip, don't add
    arxml.set_param(pdu, "ComRxIPduTimeout", f"{float(current)*1.5:.3f}")
```
Note the `continue`: you touch only the containers that already have the parameter.

**Structural fix** — restoring an invariant the config must satisfy:
```python
for new_id, pdu in enumerate(arxml.of_definition(com, "ComIPdu")):
    arxml.set_param(pdu, "ComIPduHandleId", new_id)   # dense, unique, 0-based
```
Handle IDs index generated arrays, so after adding/removing PDUs they must be renumbered densely. This is a classic "the tool won't do it but the build needs it" edit.

**Adding elements** — building new containers with their parameters and references, guarded by existence and duplicate checks (see `add_signal`).

## 4. Creating elements correctly
Building a container means creating the whole sub-tree: `SHORT-NAME`, `DEFINITION-REF` (with its `DEST` attribute), each parameter, and any references. The two easy mistakes:
- **Forgetting the `DEST` attribute** on `DEFINITION-REF`/`VALUE-REF`. Tools use it; omit it and the file may load but fail validation.
- **Wrong parameter element type** — a numeric value in an `ECUC-TEXTUAL-PARAM-VALUE` or vice versa. `arxml.add_param(..., numerical=True/False)` picks the right element.

Always read a newly written file back and re-query it (as `test_all.py` does) to prove the structure is correct — well-formed XML is not the same as valid configuration.

## 5. Idempotence is a virtue
A good edit script run twice should produce the same result as running it once. Renumbering handle IDs is naturally idempotent (running again assigns the same dense sequence). Adding a signal is made idempotent by the duplicate-name check — the second run refuses and reports it, rather than creating a second copy. Idempotent scripts are safe to rerun after a partial failure, which matters in automation.

## 6. Preserving what you didn't touch
Editing via ElementTree keeps every element you didn't modify exactly as it was (order, other parameters, comments are mostly preserved). This is why in-tree editing beats "parse to my own model, regenerate everything": regeneration risks dropping parameters your model didn't know about. Touch the minimum; leave the rest alone. The semantic diff then shows a small, honest change set.

## Self-check
1. State the five safety rules for editing a configuration.
2. Why does `set_param` refuse to create a missing parameter?
3. Why must handle IDs be renumbered densely after deleting a PDU?
4. What two mistakes commonly make a newly-created container fail validation despite being well-formed XML?
5. What makes the `add_signal` operation idempotent, and why does idempotence matter in automation?
