# BSW Configuration Scripting Workspace

Automating AUTOSAR Basic Software configuration: reading, checking, editing, and generating ECU configuration (ARXML/EcuC) with scripts, so that a communication-matrix change is a script run rather than an afternoon of GUI clicks — and a bad configuration is caught in CI, not in the lab.

> **Prerequisite:** the `../AUTOSAR` workspace, especially `03_methodology_tools/02_arxml.md`. You need to know what a module, container, parameter, and reference are before you script them. The `../Embedded_C` workspace's MISRA notes also connect here, since generated config becomes C that must satisfy the same rules.

## Why this workspace exists
A Classic AUTOSAR ECU is mostly *configuration*, not hand code — thousands of parameters across BSW modules, authored in a tool (EB tresos, Vector DaVinci) that stores everything as ARXML. Much of that work is mechanical: transcribe a matrix, renumber IDs, check consistency, generate. Everything mechanical can be scripted, and scripting it is faster, repeatable, reviewable, and testable. This workspace teaches the **tool-independent core first** — Python + ARXML, the one thing every tool reads and writes — then shows how it maps onto the vendor tools and into CI.

## How to use this
1. Open `00_roadmap/ROADMAP.md` — six phases with checkpoints.
2. Read the notes for a phase, then **run and modify the scripts** in `07_exercises/code/`.
3. Track yourself in `progress/progress.md`.
4. The exercises are mostly "make the script do X" — configuration scripting is a doing skill.

## Folder map
```
BSW_Config_Scripting/
├── README.md                         ← you are here
├── 00_roadmap/ROADMAP.md             6-phase plan with checkpoints
├── 01_foundations/
│   ├── 01_where_scripting_fits.md    the role, the 3 levels, the golden rules
│   ├── 02_ecuc_structure.md          module → container → param → reference
│   └── 03_python_toolkit.md          ElementTree, lxml, namespaces, libraries
├── 02_read_query/
│   ├── 01_parsing_arxml.md           the 4 navigation moves
│   ├── 02_reporting.md               CSV/Markdown reports for review
│   └── 03_semantic_diff.md           why text diff fails; compare meaning
├── 03_modify_generate/
│   ├── 01_editing_safely.md          5 safety rules; the 3 kinds of edit
│   ├── 02_generating_config.md       config from a spec; validate the spec
│   └── 03_codegen.md                 template-driven C generation
├── 04_tool_automation/
│   ├── 01_eb_tresos_tcl.md           Tcl + CLI, batch generation
│   ├── 02_vector_davinci.md          Groovy Automation Interface + CLI
│   └── 03_choosing_an_approach.md    raw ARXML vs tool vs generator
├── 05_validation/
│   ├── 01_validation_rules.md        writing a linter; ERROR vs WARN
│   └── 02_ci_pipelines.md            configuration as source; the gate
├── 06_cheatsheets/
│   ├── python_arxml.md               ElementTree + helper library reference
│   └── lxml_xpath.md                 XPath & schema validation reference
├── 07_exercises/
│   ├── exercises.md                  Sets A–F + mini-projects
│   ├── answers.md                    worked answers with explanations
│   └── code/                         8 runnable scripts + library + tests + data
└── progress/progress.md              your checklist and log
```

## The code actually runs — and is verified
Standard-library Python only; no installs, no tool license. In `07_exercises/code/`:
```bash
python3 test_all.py     # 43 checks across the library and all 7 scripts
```
Verified: **43/43 tests pass**; `07_validate.py` passes the valid config (exit 0) and catches all three planted defects in the variant (exit 1); `06_codegen.py`'s generated `Com_Cfg.c/.h` **compiles clean** with `gcc -std=c99 -Wall -Wextra` and runs correctly.

## The one workflow to internalize
```
   spec (signals.csv)  --05_generate.py-->  config.arxml
                                                 |  07_validate.py  (fails build on any error)
                                                 v
                            06_codegen.py --> Com_Cfg.c/.h --> compiled into the ECU
```
Querying, reporting, diffing, and editing all support this spine. If you can build and defend this pipeline — spec, config, validation, code, compile, with an automated check between each stage — you understand BSW configuration scripting.

## Tool independence is the point
EB tresos scripts in **Tcl**; Vector DaVinci scripts in **Groovy**; both store the same EcuC ARXML underneath. Learn the shared model (this workspace) and the vendor APIs become a thin layer you pick up when a job requires them. Your Python tooling for analysis, validation, and CI works no matter which authoring tool the project uses — and runs where no tool license is available.

## Relationship to the other workspaces
- **AUTOSAR** — defines the configuration model you script (modules, RTE, Com stack, methodology, ARXML). This workspace automates its `03_methodology_tools` chapter.
- **Embedded C** — generated `*_Cfg.c/.h` must satisfy the same MISRA and correctness rules; `06_codegen.py`'s output is checked against them.
- **Concept_Maps** — the AUTOSAR map's Methodology & ARXML nodes are exactly what these scripts manipulate.

## Suggested next additions (ask me to build any of these)
- A **DBC importer** that generates Com config straight from a CAN network database.
- A **cross-module consistency checker** (Com PDU ↔ CanIf PDU ↔ PduR routing).
- A **schema-validation stage** using lxml against a real AUTOSAR XSD.
- A worked **CI pipeline** (GitHub Actions / GitLab CI) wired to these scripts.
- A **Jinja2 version** of the code generator, alongside the stdlib one, for comparison.
