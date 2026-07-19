# Exercise Answers & Explanations

> Attempt first. Code answers are one correct form, not the only one.

## Set A — Read & query
**A1.**
```python
import arxml
_, root = arxml.load("data/sample_ecu.arxml")
for m in arxml.modules(root):
    print(arxml.short_name(m), len(list(arxml.containers(m))))
# Com 6, CanIf 3, Os 2
```

**A2.**
```python
com = arxml.module(root, "Com")
for s in arxml.of_definition(com, "ComSignal"):
    print(arxml.short_name(s), arxml.get_int(s,"ComBitSize"), arxml.get_param(s,"ComSignalType"))
```

**A3.** Follow the reference from each signal back to the PDU:
```python
idx = arxml.build_path_index(root)
pdu_path = arxml.short_name_path(root, next(p for p in arxml.of_definition(com,"ComIPdu")
                                            if arxml.short_name(p)=="ComIPdu_EngineData"))
members = [s for s in arxml.of_definition(com,"ComSignal")
           if arxml.get_ref(s,"ComSignalIPduRef")==pdu_path]
print(sum(arxml.get_int(s,"ComBitSize",0) for s in members), "bits")   # EngineRpm+CoolantTemp = 24
```

**A4.** `max(sigs, key=lambda s: arxml.get_int(s,"ComBitSize",0))`. In the valid sample **three signals tie at 16 bits** (VehicleSpeed, EngineRpm — CoolantTemp is 8); `max` returns the first, `ComSignal_VehicleSpeed`. A good answer notes the tie and, if it matters, returns all maxima.

**A5.**
```python
canif = arxml.module(root,"CanIf")
for d,idp in (("CanIfTxPduCfg","CanIfTxPduCanId"),("CanIfRxPduCfg","CanIfRxPduCanId")):
    for c in arxml.of_definition(canif,d):
        print(arxml.short_name(c), hex(arxml.get_int(c,idp,0)))   # 0x100, 0x200
```

**A6.**
```python
def signals_in_pdu(root, pdu_name):
    com = arxml.module(root,"Com")
    pdu = next(p for p in arxml.of_definition(com,"ComIPdu")
               if arxml.short_name(p)==pdu_name)
    path = arxml.short_name_path(root, pdu)
    out = []
    for s in arxml.of_definition(com,"ComSignal"):
        if arxml.get_ref(s,"ComSignalIPduRef")==path:
            pos=arxml.get_int(s,"ComBitPosition",0); size=arxml.get_int(s,"ComBitSize",0)
            out.append((arxml.short_name(s),(pos,pos+size-1)))
    return sorted(out, key=lambda t: t[1][0])
```

**A7.** `[s for s in sigs if arxml.get_int(s,"ComBitPosition",0)+arxml.get_int(s,"ComBitSize",0) > 64]`. Empty on the valid config; on the variant it flags `ComSignal_GearRatio` (pos 0, size 99).

## Set B — Compare
**B1.** Added `ComSignal_BrakePressure`; removed `ComSignal_CoolantTemp`; changed `ComIPdu_ChassisData.ComRxIPduTimeout` 0.100 → 0.200. (The variant also contains three *defects*, but those are validation findings, not "changes"; two of them — OilPressure and GearRatio — do show as additions, while the duplicate does not: see B2.)

**B2.** The diff keys on the short-name *path*, which is supposed to be unique. The duplicate `ComSignal_EngineRpm` has the *same* path as the original, so in a path-keyed dict the two collapse to one entry — the diff can't see a second copy. Detecting duplicates is `07_validate.py`'s job, not the differ's. Diff answers "what changed"; validation answers "what's legal."

**B3.** After changing one `ComBitSize`, the diff shows exactly one `CHANGED` entry with `ComBitSize: old -> new` and nothing else — because flattening compares meaning, so untouched containers and reformatting produce no output.

**B4.** Compute `added/removed/changed` first, print the summary line, then the detail loop. (Move the existing `len(...)` summary above the detail blocks.)

**B5.** A shell `diff` compares text: element reordering, whitespace, and value reformatting from the config tool produce huge, noisy diffs where the real change is invisible. `03_diff.py` flattens to `{path:{param:value}}` and compares meaning, so it reports only the true changes.

## Set C — Modify
**C1.** Yes — `04_modify.py`'s change log and the semantic diff of input vs output agree: the Rx timeout scaling and the added `ComSignal_SteeringAngle`. (Handle-ID renumbering is a no-op here because the sample is already dense, so it doesn't appear.) This agreement *is* the safety check: if they disagreed, the script has a bug.

**C2.**
```python
def force_little_endian(root, log):
    com = arxml.module(root,"Com")
    for s in arxml.of_definition(com,"ComSignal"):
        if arxml.get_param(s,"ComSignalEndianness")!="LITTLE_ENDIAN":
            arxml.set_param(s,"ComSignalEndianness","LITTLE_ENDIAN")
            log.append(f"{arxml.short_name(s)}: endianness -> LITTLE_ENDIAN")
```

**C3.** It refuses (a) `Nonsense` — its target PDU `ComIPdu_Imaginary` doesn't exist, so creating it would make a dangling reference; and (b) `VehicleSpeed` — a signal with that short-name already exists, so adding it would create a duplicate identity. Both refusals prevent exactly the defects `07_validate.py` checks for. Refusing and logging beats creating a broken config.

**C4.** `renumber_handle_ids` only logs when `old != str(new_id)`, so unchanged IDs are silent. If IDs weren't renumbered densely after a delete, the generated `Com_Cfg` arrays — indexed by handle ID — would have a gap or an out-of-range index, a real runtime defect. (`07_validate.py`'s `HANDLE-IDS` check guards against exactly this.)

**C5.**
```python
import sys, arxml
def main(inp, outp, factor):
    tree, root = arxml.load(inp); com = arxml.module(root,"Com"); log=[]
    for pdu in arxml.of_definition(com,"ComIPdu"):
        t = arxml.get_param(pdu,"ComRxIPduTimeout")
        if t is None: continue
        new = round(float(t)*float(factor),4)
        arxml.set_param(pdu,"ComRxIPduTimeout",f"{new:.3f}")
        log.append(f"{arxml.short_name(pdu)}: {t} -> {new:.3f}")
    arxml.save(tree, outp); print("\n".join(log)); return 0
if __name__=="__main__": sys.exit(main(*sys.argv[1:]))
```

## Set D — Generate
**D1.** 7 signals, 2 PDUs. The seven CSV rows name only two distinct `ipdu` values (`ComIPdu_ChassisData`, `ComIPdu_EngineData`), so the generator emits one PDU container per distinct PDU and one signal container per row.

**D2.** The spec is rejected *before any ARXML is written*, with a message like `ComIPdu_ChassisData: 'BrakePressure' overlaps 'VehicleSpeed' at bit 0`, and the script returns exit code 1. The overlap is found in `validate_spec`'s per-PDU bit-occupancy scan. (Catching it in the spec is far cheaper than generating a corrupt config.)

**D3.** After adding a row with a new `ipdu` value and rerunning, `05_generate.py` reads back "3 I-PDU(s)"; running `07_validate.py` on the output reports zero errors, because the generator only emits dense handle IDs and resolvable references.

**D4.** Yes. The generated `Com_Cfg.c/.h` compiles clean with `gcc -std=c99 -Wall -Wextra` against a stub `Std_Types.h` (recipe in `code/README.md`), and indexing `Com_SignalConfig[COM_SIGNAL_VEHICLESPEED]` returns the expected position/size.

**D5.** Because an error in the spec is cheapest to fix at the spec. Generating first would either produce a config the BSW generator later rejects (slow feedback) or, worse, one it accepts that misbehaves. Validating input up front fails fast and points at the real source of truth.

## Set E — Tool automation
**E1.** EB tresos scripts in **Tcl**; DaVinci's Automation Interface uses **Groovy**. Because the two market leaders picked different languages, there's no single "AUTOSAR scripting syntax" — so the durable, transferable skill is the tool-independent ARXML model that both tools store underneath.

**E2.** Tool automation (Tcl/Groovy). Only edits made through the tool's API respect its consistency model and are treated as if a human authored them; a raw-ARXML edit can produce something the tool later flags or "corrects."

**E3.** Use the vendor generator. It's qualified, complete, and supported; a hand-rolled generator won't be. Script *around* it (drive it from CI, check its output), don't replace it. `06_codegen.py` exists to teach the pattern, not to ship production code.

**E4.** You can run everything that only needs raw ARXML + Python: parsing/well-formedness, `07_validate.py` custom linting, `03_diff.py`, `test_all.py`, and (with lxml + the XSD) schema validation. You *can't* run the vendor validate/generate/compile steps without a license on the runner — those go on a licensed build stage.

**E5.** Python + raw ARXML does the fast, portable, project-specific work on every commit (analysis, custom checks, diffs, reports, generation from a spec). The vendor tool does the authoritative, qualified work (consistency-preserving edits, production code generation). They meet in CI, with the cheap Python gates first.

## Set F — Validate & CI
**F1.** `sample_ecu.arxml` passes — "clean, no findings", exit 0. `sample_ecu_variant.arxml` fails — 3 errors + 1 warning, exit 1.

**F2.** `DANGLING-REF` catches `ComSignal_OilPressure` → non-existent PDU; `DUPLICATE-NAME` catches the repeated `ComSignal_EngineRpm`; `SIZE-RANGE` catches `ComSignal_GearRatio` with `ComBitSize` 99. (A `PAYLOAD-OVERFLOW` warning also fires on GearRatio.)

**F3.**
```python
def check_task_priority(root, index):
    os_mod = arxml.module(root,"Os")
    if os_mod is None: return
    for t in arxml.of_definition(os_mod,"OsTask"):
        p = arxml.get_int(t,"OsTaskPriority",0)
        if p > 20:
            yield Finding(WARN,"TASK-PRIORITY",arxml.short_name(t),
                          f"priority {p} exceeds project cap of 20")
# then append check_task_priority to CHECKS
```
Add an `OsTask` with priority 25 to a copy and rerun — the warning fires.

**F4.**
```python
def check_send_pdu_cycle(root, index):
    com = arxml.module(root,"Com")
    if com is None: return
    for p in arxml.of_definition(com,"ComIPdu"):
        if arxml.get_param(p,"ComIPduDirection")=="SEND" and \
           arxml.get_param(p,"ComTxIPduCycleTime") is None:
            yield Finding(ERROR,"MISSING-CYCLE",arxml.short_name(p),
                          "SEND I-PDU has no ComTxIPduCycleTime")
```
Delete the cycle time from a SEND PDU in a copy and rerun — it's an ERROR, exit 1.

**F5.** Add a `test_*` function that loads a fixture containing the violation, runs `validate`, and asserts your `Finding` appears; append a call in `main()`. Keep all checks green.

**F6.** Order (fail fast): parse/well-formedness → schema validation → `07_validate.py` (custom rules) → `03_diff.py` vs base (gate frozen modules) → `test_all.py` (scripts still work) → vendor generate → compile. Any ERROR-level linter finding, a failing self-test, or a non-zero generate/compile fails the build; the semantic diff typically informs review rather than blocking, unless a frozen module changed.

## Mini-projects
No single answer — but a good DBC importer (project 1) mirrors `05_generate.py`: parse the `.dbc` into the same per-signal record shape, validate (overlaps, ranges), then build the ARXML tree. The cross-module checker (project 3) is the highest-value real-world one: build a path index, match `ComIPdu` handle IDs to `CanIf` PDU IDs, and flag any Com PDU with no CanIf counterpart.
