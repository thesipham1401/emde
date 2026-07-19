# Modify & Generate 02 — Generating Configuration from a Spec

Companion script: `07_exercises/code/05_generate.py`. Spec: `data/signals.csv`.

## 1. The pattern that pays for itself
The communication matrix — which signals exist, their sizes, positions, PDUs — originates outside the config tool: a spreadsheet from the OEM, a DBC file, a FIBEX/ARXML system description, a database. Hand-transcribing it into the tool is slow, and every revision of the matrix desynchronises the configuration.

The winning move is to treat the **spec as the single source of truth** and *generate* the configuration from it. Change the matrix, rerun the generator, and the config follows. This is how large projects keep hundreds of signals consistent.

```
signals.csv  --(05_generate.py)-->  generated_ecu.arxml  --> config tool / build
   ^ source of truth
```

## 2. Validate the spec before you generate
The most important line in a generator is the one that rejects bad input:
```python
problems = validate_spec(rows)
if problems:
    print("SPEC REJECTED - fix the source data, not the generated config")
    return 1
```
Catching an error in the *spec* is far cheaper than generating a config the BSW generator later rejects, or worse, that generates and misbehaves. `05_generate.py` checks the spec for:
- **duplicate signal names,**
- **bit sizes out of range** (1..64),
- **bad enumeration values** (endianness, type),
- **bit-range overlaps within a PDU** — two signals claiming the same bit,
- **payload overflow** — a signal extending past bit 63 of a classic CAN frame.

Bit-overlap detection is the star: it's the exact defect that a human transcribing 40 signals into a frame will eventually introduce, and it's invisible until the data corrupts on the bus. A script catches it in milliseconds.

## 3. Building the ARXML tree
Generation is the inverse of parsing: create elements instead of reading them. A tiny `sub()` helper keeps it readable:
```python
def sub(parent, tag, text=None, **attrs):
    e = ET.SubElement(parent, arxml.q(tag))
    if text is not None: e.text = str(text)
    for k, v in attrs.items(): e.set(k, v)
    return e
```
Then the structure mirrors the EcuC hierarchy exactly: `AUTOSAR → AR-PACKAGES → AR-PACKAGE → ELEMENTS → ECUC-MODULE-CONFIGURATION-VALUES → CONTAINERS → …`. You build one container per PDU and one per signal, wiring each signal's reference to its PDU by short-name path.

Two details that make the output *valid*, not just well-formed:
- Every `DEFINITION-REF` and `VALUE-REF` carries its `DEST` attribute.
- Handle IDs are assigned densely as you emit PDUs (`enumerate`), so the generated config satisfies the same invariant `04_modify.py` had to repair.

## 4. Prove the output
A generator that emits a file nobody checks is a liability. `05_generate.py` reads its own output back and asserts:
- the expected number of signals and PDUs,
- zero dangling references.

`test_all.py` goes further and confirms the generated config passes the same checks as a hand-written one. The discipline: **generate, reload, validate.** Never trust generated output you haven't parsed back.

## 5. Choosing the spec format
- **CSV** — universal, diffs well, opens in Excel, trivial to parse. Great default for tabular data like a signal list. Used here.
- **YAML / JSON** — better for hierarchical or optional data (per-PDU settings, nested groups). Needs a parser (`pyyaml`) or is stdlib (`json`).
- **DBC** — the actual CAN database format; parse it with a library like `cantools` on a real project to go straight from the network database to configuration.
- **The OEM's ARXML system description** — the most authoritative source; you extract the ECU's slice (the "ECU extract") and transform it into EcuC.

Whatever the format, the principle holds: one authoritative input, a validating generator, reproducible output.

## 6. Round-tripping and regeneration
A subtlety on real projects: if engineers *also* edit the generated config by hand in the tool, regenerating clobbers their edits. Two ways out — either the generated portion is strictly owned by the generator (hand edits forbidden, enforced by CI diffing the regenerated output), or the generator *merges* into an existing config, touching only the parameters it owns. The first is simpler and is what most teams choose for matrix-driven modules. Decide the ownership boundary explicitly.

## Self-check
1. Why generate configuration from a spec instead of entering it in the tool?
2. Why validate the spec before generating, and name three things worth checking?
3. Why is bit-overlap detection especially valuable?
4. What two details make generated ARXML *valid* rather than merely well-formed?
5. What is the "generate, reload, validate" discipline, and why does it matter?
6. What goes wrong if engineers hand-edit a generated configuration, and what are the two resolutions?
