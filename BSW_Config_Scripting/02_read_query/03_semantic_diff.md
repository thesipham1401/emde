# Read & Query 03 — Semantic Diff

Companion script: `07_exercises/code/03_diff.py`.

## 1. Why text diff fails on ARXML
The obvious idea — `diff old.arxml new.arxml`, or let git show the change — barely works. Config tools:
- **reorder elements** on save (containers come out in a different sequence),
- **rewrite whitespace and indentation**,
- **renumber or reformat** values (`0.1` becomes `0.100`, `256` becomes `0x100`),
- **move elements between files** in a split configuration.

The result: a three-parameter change shows up as thousands of changed lines, most of them noise, and the real change is invisible in the diff. You cannot review that, and CI cannot gate on it.

## 2. The fix: compare meaning, not text
Flatten each configuration to a canonical, order-independent structure — a dict keyed by the thing's stable identity (its short-name path), whose value is the set of parameters and references:
```python
{
  "/ActiveEcuC/Com/ComConfig/ComSignal_VehicleSpeed": {
      "ComBitSize": "16", "ComBitPosition": "0",
      "ComSignalType": "UINT16", "ComSignalIPduRef->": ".../ComIPdu_ChassisData"
  },
  ...
}
```
Now comparison is set arithmetic on dictionaries, immune to ordering and formatting:
```python
added   = set(new) - set(old)          # containers only in new
removed = set(old) - set(new)          # containers only in old
common  = set(old) & set(new)
changed = {p: deltas for p in common if (deltas := diff_params(old[p], new[p]))}
```
That's the whole of `03_diff.py`. `arxml.flatten()` produces the dict; the script does the set math and prints added / removed / changed.

## 3. What the semantic diff catches on the sample data
Running it on `sample_ecu.arxml` → `sample_ecu_variant.arxml` reports exactly the three real changes and nothing else:
```
ADDED    ComSignal_BrakePressure
REMOVED  ComSignal_CoolantTemp
CHANGED  ComIPdu_ChassisData : ComRxIPduTimeout 0.100 -> 0.200
```
No noise from reordering or reformatting — because the comparison never looks at order or formatting.

## 4. Identity is the crux
A semantic diff is only as good as its choice of *identity key*. Short-name path works because it's the stable identity ARXML itself uses for references. Two subtleties:
- **Renames look like add+remove.** If a container is renamed, its path changes, so it appears as one removal and one addition. That's usually the honest answer (a rename *is* a new identity for references), but if you need to track renames you match on secondary attributes.
- **Duplicates collapse.** If two containers share a short-name (illegal, but it happens — it's one of the planted defects in the variant), a path-keyed dict keeps only one. The diff therefore *under-reports* in the presence of duplicates. That's fine: catching the duplicate is the validator's job (`07_validate.py`), not the differ's. Diff answers "what changed"; validation answers "what's legal." Keep the two concerns separate.

## 5. Uses in practice
- **Release comparison:** "what changed between the shipped config and this candidate?" Attach the diff to the release notes.
- **CI gate:** run the diff on a merge request; a change to a frozen module fails the build (the script returns non-zero when differences exist — usable directly as an exit code).
- **Debugging:** the ECU behaves differently after a config tool upgrade — diff the before/after to find what the tool silently changed.
- **Review:** a small, readable diff turns config review from "trust me" into "here are the four things that changed."

## 6. When text diff *is* right
Text/`difflib` comparison is appropriate for **generated output** — two versions of `Com_Cfg.c`, say — where formatting is deterministic and you *want* to see every byte that changed. The rule: semantic diff for the model (ARXML), text diff for the artifacts generated from it.

## Self-check
1. List three reasons a text diff of ARXML is misleading.
2. What structure do you flatten a config into, and why does that make the diff order-independent?
3. What identity key does the diff use, and why that one?
4. Why does a rename show up as add + remove, and why is a duplicate short-name under-reported?
5. When is a plain text diff the right tool instead?
