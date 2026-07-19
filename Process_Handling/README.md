# Process Handling Workspace

How automotive embedded software is developed *as a process* — the lifecycle models (Waterfall, V-model, iterative), the assessment framework that governs them (**Automotive SPICE**), the functional-safety lifecycle that runs alongside (**ISO 26262**), and how real teams blend all of it with **Agile**. Practitioner depth, aimed at working on an ASPICE project, contributing to an assessment, and answering process questions in an interview.

> **Why an embedded engineer needs this.** In automotive, *how* you build is assessed as rigorously as *what* you build. OEMs require suppliers to demonstrate ASPICE capability (usually Level 2 or 3) before awarding business, and safety-relevant work must follow the ISO 26262 lifecycle. You can be an excellent coder and still fail an audit if requirements aren't traced, reviews aren't recorded, or the process isn't followed. This is the "process" half of the job the technical workspaces don't cover.

## How to use this
1. Open `00_roadmap/ROADMAP.md` — six phases with checkpoints.
2. Open `visual/vmodel_aspice.html` in a browser and keep it beside the notes — it's the spine of everything here.
3. Read each phase, then do the matching exercise set.
4. Track yourself in `progress/progress.md`. This is a teach-it-back subject: explaining a concept out loud is the real test.

## Folder map
```
Process_Handling/
├── README.md                         ← you are here
├── 00_roadmap/ROADMAP.md             6-phase plan with checkpoints
├── 01_lifecycle_models/
│   ├── 01_why_process.md             why process exists; the 3 frameworks
│   ├── 02_waterfall.md               sequential model, strengths & flaws
│   ├── 03_v_model.md                 THE core model; verification↔definition
│   └── 04_iterative_incremental.md   spiral, RUP, sample builds, the spectrum
├── 02_aspice/
│   ├── 01_what_is_aspice.md          what it is / isn't; the two dimensions
│   ├── 02_process_groups.md          SYS/SWE/HWE/MLE…; the engineering V
│   ├── 03_the_vda_scope.md           assessment scope; the ~16-process VDA set
│   ├── 04_capability_levels.md       CL0–5, process attributes
│   ├── 05_assessment_and_ratings.md  N/P/L/F, how assessments work, findings
│   └── 06_daily_practice.md          what ASPICE means for a working engineer
├── 03_safety_lifecycle/
│   ├── 01_iso26262_overview.md       functional safety, ASIL, parts, artifacts
│   └── 02_safety_v_and_aspice.md     the safety V; two V's on one project
├── 04_agile_hybrid/
│   ├── 01_agile_basics.md            manifesto, Scrum, why it fits/doesn't
│   └── 02_hybrid_in_automotive.md    the real hybrid; Definition of Done as the hook
├── 05_traceability/
│   ├── 01_traceability.md            bidirectional, consistency, coverage, impact
│   └── 02_work_products.md           the artifacts per V-level; the linked model
├── 06_cheatsheets/
│   ├── aspice_quickref.md            levels, ratings, process IDs, scope
│   └── models_and_safety.md          model comparison, ISO 26262, acronyms
├── 07_exercises/
│   ├── exercises.md                  Sets A–G (incl. scenario + interview) + reflection
│   └── answers.md                    worked answers, including crisp interview scripts
├── visual/
│   └── vmodel_aspice.html            interactive V-model, ASPICE & ISO 26262 overlay
└── progress/progress.md              your checklist and log
```

## The interactive V-model
`visual/vmodel_aspice.html` — a single self-contained HTML file (no install, opens in any browser). It draws the V with the left arm (define/decompose) and right arm (integrate/verify), the dashed "verified-by" ties between each pair, and each box labelled with its ASPICE process. Toggle **Overlay ISO 26262** to see the same V in safety-lifecycle terms; click any box for its process, work products, and its define/verify partner. Structurally verified (JS parses, layout maths checked); if anything looks off when you open it, tell me and I'll fix it.

## The one thing to internalize
The **V-model with bidirectional traceability**. Left arm decomposes needs → system reqs → architecture → software reqs → design → code; right arm integrates and verifies unit → integration → system → validation; every left item pairs with the right-side test that verifies it, and every link is navigable both ways. **ASPICE** assesses whether you do this and can prove it (capability level 0–5); **ISO 26262** adds the safety argument on top (ASIL QM–D). Traceability is what ties it together and what assessments scrutinise most.

## Currency of the material
- **Automotive SPICE 4.0** (December 2023) is the reference used here, with **3.1** differences flagged since many deployed projects still use it. 4.0 added Hardware (HWE) and Machine Learning (MLE) engineering process groups, a dedicated Validation process (VAL.1), aligned the measurement framework to ISO/IEC 33020:2015, and consolidated strategy requirements at Capability Level 2.
- **ISO 26262:2018** (2nd edition) is the functional-safety reference.

## Relationship to your other workspaces
This is the *how-organized* layer over the technical ones:
- **AUTOSAR** — the system→SWC→RTE→BSW methodology *is* the SYS/SWE engineering flow ASPICE assesses; its safety mechanisms (E2E, WdgM, partitioning) realise ISO 26262 safety concepts.
- **Embedded C** — MISRA compliance and unit-test coverage are SWE.3/SWE.4 evidence, and mandated measures whose rigour scales with ASIL.
- **BSW Config Scripting** — the validate-in-CI discipline you built is exactly the recorded, repeatable QA evidence (SUP.1) and change control (SUP.10) ASPICE wants.
- **Concept_Maps** — the AUTOSAR map's Methodology nodes sit inside this process framework.

## Suggested next additions (ask me to build any of these)
- A **traceability linter** (Python) that checks a requirements/tests dataset for orphans and one-way links — the process analogue of your ARXML validator.
- A **cybersecurity process** note set (ISO/SAE 21434 + ASPICE for Cybersecurity), which now runs alongside safety.
- A worked **assessment simulation**: a sample project's evidence and a capability-profile scoring exercise.
- Extending the interactive concept map with a Process/ASPICE map alongside the AUTOSAR and Embedded C ones.
