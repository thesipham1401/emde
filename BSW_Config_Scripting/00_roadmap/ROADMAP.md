# Scripting for BSW Configuration — Learning Roadmap

**Goal:** Automate the repetitive, error-prone parts of Basic Software configuration — reading, checking, editing, and generating ECU configuration — so that a communication matrix change becomes a script run rather than an afternoon of GUI clicks, and so a bad configuration is caught in CI rather than in the lab.

**Why this is a distinct skill.** A BSW integrator spends a large fraction of their time in a config tool (EB tresos, DaVinci Configurator, ETAS ISOLAR) setting thousands of parameters. Much of that work is mechanical: transcribe a signal matrix, renumber IDs, check consistency, regenerate. Everything mechanical can be scripted, and scripting it is faster, repeatable, reviewable, and testable. This workspace teaches the tool-independent core (Python + ARXML) first, because ARXML is the one thing every tool reads and writes, then shows how it maps onto the vendor tools.

**Prerequisite:** the `../AUTOSAR` workspace, especially `03_methodology_tools/02_arxml.md`. You must know what a module, container, parameter, and reference are before scripting them.

Track completion in `../progress/progress.md`. All code is runnable: `cd 07_exercises/code && python3 test_all.py`.

---

## Phase 1 — Foundations (2–3 days)
**Goal:** Understand where scripting fits, and the shape of the data you manipulate.

- Read: `01_foundations/01_where_scripting_fits.md`
- Read: `01_foundations/02_ecuc_structure.md`
- Read: `01_foundations/03_python_toolkit.md`
- Skim: `07_exercises/code/data/sample_ecu.arxml` — the config everything operates on
- **Checkpoint:** Explain the path from `ECUC-MODULE-CONFIGURATION-VALUES` down to a single parameter value, and why an ARXML reference is a short-name path rather than a pointer.

## Phase 2 — Read & query (3–4 days)
**Goal:** Reliably extract anything from a configuration.

- Read: `02_read_query/01_parsing_arxml.md`
- Read: `02_read_query/02_reporting.md`
- Run: `01_query.py`, `02_report.py`
- Practice: Exercise Set A
- **Checkpoint:** Write a script that lists every signal in a given I-PDU with its bit range, following the reference from signal to PDU.

## Phase 3 — Compare configurations (2 days)
**Goal:** Answer "what actually changed between these two releases?"

- Read: `02_read_query/03_semantic_diff.md`
- Run: `03_diff.py`
- Practice: Exercise Set B
- **Checkpoint:** Explain why a text diff of ARXML is nearly useless, and how flattening to `{path: {param: value}}` fixes it.

## Phase 4 — Modify & generate (1 week)
**Goal:** Change configuration safely, and generate it from a specification.

- Read: `03_modify_generate/01_editing_safely.md`
- Read: `03_modify_generate/02_generating_config.md`
- Read: `03_modify_generate/03_codegen.md`
- Run: `04_modify.py`, `05_generate.py`, `06_codegen.py`
- Practice: Exercise Sets C and D
- **Checkpoint:** Generate a Com configuration from `signals.csv`, then run the validator and the C code generator over your output — all three must pass.

## Phase 5 — Tool automation (3–4 days)
**Goal:** Drive the real tools, not just raw ARXML.

- Read: `04_tool_automation/01_eb_tresos_tcl.md`
- Read: `04_tool_automation/02_vector_davinci.md`
- Read: `04_tool_automation/03_choosing_an_approach.md`
- Practice: Exercise Set E (read-and-explain; these tools aren't installed here)
- **Checkpoint:** Given a task, decide whether to script raw ARXML, use the tool's automation API, or use the tool's code generator — and justify it.

## Phase 6 — Validate & automate in CI (1 week)
**Goal:** Turn checks into a pipeline gate.

- Read: `05_validation/01_validation_rules.md`
- Read: `05_validation/02_ci_pipelines.md`
- Run: `07_validate.py`, `test_all.py`
- Practice: Exercise Set F (add your own validation rule)
- **Checkpoint:** Add a project-specific rule to `07_validate.py`, prove it catches a defect you plant in the variant config, and describe where it runs in a merge pipeline.

---

## The one workflow to internalize
```
   spec (CSV / DBC / matrix)          <- single source of truth
        │  05_generate.py
        ▼
   ECU configuration (ARXML)
        │  07_validate.py  ── fails the build on any error
        ▼
   06_codegen.py  ──►  Com_Cfg.c / .h  ──►  compiled into the ECU
```
Everything else — querying, reporting, diffing, editing — supports this spine. If you can build and defend this pipeline, you understand BSW configuration scripting.

## Environment
Python 3 only; the scripts use the standard library so they run anywhere. Notes point out where `lxml` (XPath, schema validation) and `jinja2` (templating) are worth adding on a real project, and why. No AUTOSAR tool license is needed to learn any of this.

## Weekly rhythm
Two reading sessions plus one session where you actually run and modify the scripts. The exercises are deliberately "change this script to do X" rather than "read about X" — configuration scripting is a doing skill.
