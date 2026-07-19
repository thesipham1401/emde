# Process Handling — Learning Roadmap

**Goal:** Understand how automotive embedded software is *developed as a process* — the lifecycle models (Waterfall, V-model, iterative), the assessment framework that governs them (Automotive SPICE), the safety lifecycle that runs alongside (ISO 26262), and how real teams blend all of this with Agile. Enough to work confidently on an ASPICE project, contribute to an assessment, and answer process questions in an interview.

**Why an embedded engineer needs this.** In automotive, *how* you build is assessed as rigorously as *what* you build. OEMs require suppliers to demonstrate Automotive SPICE capability (usually Level 2 or 3) before awarding business, and safety-relevant work must follow the ISO 26262 lifecycle. You can be an excellent coder and still fail an audit if requirements aren't traced, reviews aren't recorded, or the process isn't followed. This workspace is the "paperwork and process" half of the job that the technical workspaces don't cover.

**Relationship to your other workspaces.** AUTOSAR and Embedded C are the *what* and *how-technical*; this is the *how-organized*. ISO 26262's ASIL and E2E concepts appeared in the AUTOSAR safety notes and the Embedded C MISRA notes — here you see the full lifecycle those live inside.

Track completion in `../progress/progress.md`.

---

## Phase 1 — Lifecycle models (3–4 days)
**Goal:** Know the shapes and when each applies.

- Read: `01_lifecycle_models/01_why_process.md`
- Read: `01_lifecycle_models/02_waterfall.md`
- Read: `01_lifecycle_models/03_v_model.md`
- Read: `01_lifecycle_models/04_iterative_incremental.md`
- Open: `visual/vmodel_aspice.html` — the interactive V-model
- **Checkpoint:** Draw the V-model from memory, label both arms, and explain how each left-side activity pairs with a right-side test. State one situation where Waterfall is appropriate and one where it isn't.

## Phase 2 — Automotive SPICE, part 1: the model (1 week)
**Goal:** The process reference model and its structure.

- Read: `02_aspice/01_what_is_aspice.md`
- Read: `02_aspice/02_process_groups.md`
- Read: `02_aspice/03_the_vda_scope.md`
- **Checkpoint:** Name the engineering process groups (SYS, SWE, HWE), list SYS.1–SYS.5 and SWE.1–SWE.6, and explain how they map onto the V-model.

## Phase 3 — Automotive SPICE, part 2: capability & assessment (1 week)
**Goal:** Capability levels, process attributes, and how an assessment works.

- Read: `02_aspice/04_capability_levels.md`
- Read: `02_aspice/05_assessment_and_ratings.md`
- Read: `02_aspice/06_daily_practice.md`
- **Checkpoint:** Explain capability levels 0–3, the N/P/L/F rating scale, and what "the project achieved CL2 for SWE.1" actually requires in evidence.

## Phase 4 — Safety lifecycle (4–5 days)
**Goal:** How ISO 26262 overlays the development V.

- Read: `03_safety_lifecycle/01_iso26262_overview.md`
- Read: `03_safety_lifecycle/02_safety_v_and_aspice.md`
- **Checkpoint:** Sketch the ISO 26262 safety lifecycle as a V, place ASIL determination and the safety case, and explain how the safety V and the ASPICE V run together on one project.

## Phase 5 — Agile & the hybrid reality (3–4 days)
**Goal:** What actually happens versus the textbook V.

- Read: `04_agile_hybrid/01_agile_basics.md`
- Read: `04_agile_hybrid/02_hybrid_in_automotive.md`
- **Checkpoint:** Explain how a team can run two-week sprints and still satisfy ASPICE, and what "Automotive SPICE for Agile" addresses.

## Phase 6 — Traceability & work products (4–5 days)
**Goal:** The artifacts and links that make or break an assessment.

- Read: `05_traceability/01_traceability.md`
- Read: `05_traceability/02_work_products.md`
- Practice: `07_exercises/exercises.md` — all sets
- **Checkpoint:** Given a requirement, name every downstream work product it must trace to and every upstream source it traces from, in both the ASPICE and ISO 26262 senses.

---

## The one picture to internalize
The **V-model with bidirectional traceability** is the spine of everything here. Left arm = decomposition (needs → system reqs → architecture → software reqs → design → code). Right arm = integration and verification (unit → integration → system → validation). Every left item traces down to code and across to its test; every defect traces back up. ASPICE assesses whether you *do* this and can *prove* it; ISO 26262 adds the safety argument on top. Open `visual/vmodel_aspice.html` and keep it open.

## Reading the primary sources
- Automotive SPICE PAM v4.0 (VDA QMC, free PDF) — the actual model.
- ISO 26262:2018 (paid standard) — the safety lifecycle.
- Your project's own process handbook / tailoring — what your employer actually requires.

These notes are a scaffold to make those navigable, and to give you the working vocabulary before you meet the 300-page originals.

## Weekly rhythm
This is a reading-and-understanding subject, not a coding one. Two short reading sessions plus one session doing the exercises (scenario and interview questions) per week. Teaching each concept back — especially the V-model traceability and the capability levels — is the fastest way to make it stick.
