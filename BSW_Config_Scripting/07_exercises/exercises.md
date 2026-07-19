# BSW Config Scripting — Exercises

These are deliberately "make the script do X" tasks, because configuration scripting is a doing skill. Attempt each, then check `answers.md`. All work happens in `code/`; run `python3 test_all.py` any time to confirm you haven't broken anything.

```bash
cd code
python3 01_query.py            # and 02..07
python3 test_all.py            # 43 checks - keep them green
```

---

## Set A — Read & query (Phase 2)
Work in `code/`, importing `arxml`.

A1. Print every module and how many containers it has. (Hint: `modules`, `containers`.)
A2. List all Com signals with their bit size and type.
A3. For `ComIPdu_EngineData`, list the signals mapped to it and the total bits used. (Follow `ComSignalIPduRef`.)
A4. Which signal has the largest `ComBitSize`? Print its name and size.
A5. Print each CanIf PDU with its CAN ID in hex.
A6. Write `signals_in_pdu(root, pdu_name)` returning a list of `(signal, bit_range)` tuples, sorted by bit position. This is the Phase 2 checkpoint.
A7. Find every signal whose bit range would *not* fit in a classic CAN frame (position + size > 64). (The valid config has none; try it on `sample_ecu_variant.arxml`.)

## Set B — Compare (Phase 3)
B1. Run `03_diff.py` on the two sample configs. What are the three real changes?
B2. Explain, in your own words, why the duplicate `ComSignal_EngineRpm` in the variant does *not* appear in the diff output.
B3. Make a copy of `sample_ecu.arxml`, change one signal's `ComBitSize`, and confirm the diff reports exactly that one change and nothing else.
B4. Modify `03_diff.py` to also print a one-line summary count of `added/removed/changed` at the very top (before the details).
B5. Why would `diff sample_ecu.arxml sample_ecu_variant.arxml` at the shell be far less useful than `03_diff.py`?

## Set C — Modify (Phase 4)
C1. Run `04_modify.py`, then diff its output against the input. Do the reported changes match the diff?
C2. Add a function to `04_modify.py` that sets `ComSignalEndianness` to `LITTLE_ENDIAN` for every signal, and logs each change. Confirm with a diff.
C3. The `add_signal` function refuses two of its four attempts. Which two, and why is refusing correct in each case?
C4. Add a guard to `renumber_handle_ids` that only logs PDUs whose ID actually changed (it already does — trace how). What would break if handle IDs were *not* renumbered after deleting a PDU?
C5. Write a new script `bump_timeouts.py` that reads a config, multiplies every `ComRxIPduTimeout` by a factor given on the command line, writes a new file, and prints a change log. Reuse `arxml.py`.

## Set D — Generate (Phase 4)
D1. Run `05_generate.py`. How many signals and PDUs does it produce, and why 2 PDUs from 7 signals?
D2. Edit `signals.csv`: give two signals in the same PDU overlapping bit ranges. Rerun `05_generate.py`. What happens, and at which line does it report the overlap?
D3. Add a new signal row to `signals.csv` in a new PDU, rerun, and confirm the generated ARXML has 3 PDUs and passes `07_validate.py`.
D4. Run `06_codegen.py` on your generated config. Does the C compile? (Try the compile recipe in `code/README.md`.)
D5. Explain why `05_generate.py` validates the *spec* before generating, rather than generating first and validating the output.

## Set E — Tool automation (Phase 5, read-and-reason)
E1. EB tresos and DaVinci both script configuration, but in different languages. Which is which, and why does that make raw-ARXML skills more valuable, not less?
E2. You must bulk-edit a config so the change is accepted by the tool exactly as if a human made it. Raw ARXML or tool automation? Why?
E3. You need production `Com_Cfg.c`. Do you write your own generator or use the vendor's? Why?
E4. For a CI job that runs on every push with no tool license on the runner, which checks can you run and which can't you?
E5. Give the hybrid Python + vendor-tool division of labour in your own words.

## Set F — Validate & CI (Phase 6)
F1. Run `07_validate.py` on both sample configs. Which passes, which fails, and what exit code does each return?
F2. Name the three ERROR-level defects the variant contains and the check that catches each.
F3. **Add a new rule** to `07_validate.py`: warn if any Os task has a priority above 20. Add a task with priority 25 to a copy of the config and prove your rule fires.
F4. **Add an ERROR rule**: every `ComIPdu` with direction `SEND` must have a `ComTxIPduCycleTime`. Plant a violation and prove it's caught.
F5. Extend `test_all.py` with a test for one of your new rules. Keep the suite green.
F6. Sketch (in comments or prose) a CI pipeline that runs these scripts on every pull request, in the right order, and say which step fails the build.

## Mini-projects
1. **DBC importer.** Parse a real `.dbc` (or a simplified one you write) and generate a Com configuration from it — the same shape as `05_generate.py` but from an actual network database format.
2. **Config coverage report.** For each module, report how many of its containers set each optional parameter vs use the default. Reveals under-configured modules.
3. **Cross-module consistency checker.** Verify every `ComIPdu` has a corresponding `CanIf` PDU (match by handle/id), and flag mismatches. A real, high-value project check.
4. **Round-trip fuzzer.** Randomly mutate a valid config (rename a target, drop a param, dup a name), run `07_validate.py`, and confirm every mutation is caught — a test of your validator's coverage.
5. **HTML dashboard.** Turn `02_report.py`'s data into a single self-contained HTML page with sortable signal/PDU tables (mirrors the `../Concept_Maps` approach).
