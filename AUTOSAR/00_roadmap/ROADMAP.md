# AUTOSAR Learning Roadmap

**Level:** Some exposure → solidify fundamentals, then go broad across Classic, Adaptive, and Methodology.
**Latest standard:** R25-11 (Nov 2025). Older but widely deployed: R22-11, R20-11, R19-11. Classic 4.x is what you'll meet in most production ECUs.

Work through the phases in order. Each phase lists what to read in this workspace, what to practice, and a checkpoint you should be able to pass before moving on. Track completion in `../progress/progress.md`.

---

## Phase 0 — Orientation (½ day)
**Goal:** Know what AUTOSAR is, why it exists, and the three platforms.

- Read: `01_classic_platform/01_intro_and_layers.md` (sections 1–2 only)
- Read: `04_cheatsheets/acronyms.md` — skim, don't memorize yet
- Practice: `05_exercises/exercises.md` → Set A
- **Checkpoint:** In two sentences, explain what problem AUTOSAR solves and name the three platforms (Classic, Adaptive, Foundation).

## Phase 1 — Classic Platform architecture (1 week)
**Goal:** Understand the layered stack and how a signal travels from hardware to application.

- Read: `01_classic_platform/01_intro_and_layers.md` (full)
- Read: `01_classic_platform/02_bsw_layers.md`
- Read: `01_classic_platform/03_rte_and_swc.md`
- Practice: `05_exercises/exercises.md` → Set B (trace a signal path), Set C (VFB/ports)
- **Checkpoint:** Draw the 5-layer stack from memory and place COM, PDU Router, CanIf, CanDrv, RTE, OS in it. Explain sender-receiver vs client-server ports.

## Phase 2 — Communication & OS internals (1 week)
**Goal:** COM stack, PDU flow, AUTOSAR OS (OSEK), and timing.

- Read: `01_classic_platform/04_com_stack.md`
- Read: `01_classic_platform/05_os_and_timing.md`
- Practice: `05_exercises/exercises.md` → Set D
- **Checkpoint:** Explain the difference between a signal, an I-PDU, and an N-PDU; describe what the OS scheduler and a task/ISR do in AUTOSAR OS.

## Phase 3 — Methodology, ARXML & tools (1 week)
**Goal:** How real projects are configured — the workflow, ARXML, and toolchains.

- Read: `03_methodology_tools/01_methodology.md`
- Read: `03_methodology_tools/02_arxml.md`
- Read: `03_methodology_tools/03_toolchains.md`
- Practice: `05_exercises/exercises.md` → Set E (read/interpret a small ARXML)
- **Checkpoint:** Describe the flow from system description → ECU extract → BSW config → RTE generation → compile. Name two config tools and one MCAL-vendor context.

## Phase 4 — Adaptive Platform (1–2 weeks)
**Goal:** Service-oriented, POSIX/C++ world for high-performance ECUs.

- Read: `02_adaptive_platform/01_intro.md`
- Read: `02_adaptive_platform/02_functional_clusters.md`
- Read: `02_adaptive_platform/03_communication_ara_com.md`
- Practice: `05_exercises/exercises.md` → Set F
- **Checkpoint:** Contrast Classic vs Adaptive on OS, language, communication model, and deployment. Explain what `ara::com` and SOME/IP provide.

## Phase 5 — Safety, security & consolidation (ongoing)
**Goal:** Cross-cutting concerns and interview-readiness.

- Read: `01_classic_platform/06_safety_security.md`
- Practice: `05_exercises/exercises.md` → Set G (mixed quiz)
- **Checkpoint:** Explain E2E protection, memory partitioning, and where ISO 26262 (ASIL) intersects AUTOSAR.

---

## Suggested weekly rhythm
- 3 short reading sessions (30–45 min) + 1 exercise session (60 min) per week.
- End each week by updating `progress/progress.md` and writing one paragraph in your own words on the hardest concept — teaching it back is the fastest way to lock it in.

## Where to get the primary sources (free)
- Official specs & release overviews: https://www.autosar.org/standards
- Classic Platform: https://www.autosar.org/standards/classic-platform
- Adaptive Platform: https://www.autosar.org/standards/adaptive-platform

The official PDFs are the ground truth — these notes are a scaffold to make them navigable.
