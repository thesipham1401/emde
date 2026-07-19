# Exercise Answers & Explanations

> Attempt first. These are model answers; yours may be phrased differently and still be right.

## Set A — Lifecycle models
**A1.** Left arm top→bottom: stakeholder needs → system requirements → system architecture → software requirements → software architecture → detailed design → code. Right arm bottom→top: unit test → integration test → software qualification → system verification → validation. Pairs: detailed design↔unit test, architecture↔integration test, system requirements↔system verification. (See `visual/vmodel_aspice.html`.)

**A2.** Defining property: strict sequential phase-gating — each phase completes and is signed off before the next starts. Most damaging weakness: no early feedback / late (big-bang) integration, so fundamental errors surface at the end when they're most expensive.

**A3.** Verification = "built it right" (meets its specification). Validation = "built the right thing" (meets the real need). You can verify perfectly against a wrong requirement — passes verification, fails validation (e.g. a flawlessly implemented spec that misreads what the customer wanted).

**A4.** Incremental = build in usable slices (feature A, then A+B). Iterative = refine the whole repeatedly (rough version, then improve each pass). Most real work is both.

**A5.** Pure Waterfall can't absorb change and integrates too late for a modern program. Survivals: the V-model (Waterfall bent so verification is planned up front), phase gates / sample builds (A/B/C), and document baselines at each stage.

**A6.** Requirements stability, safety/assessment demands (ASIL, target CL), and hardware coupling (lead times). Volatile reqs / low ASIL → adaptive; stable reqs / high ASIL / tight hardware → plan-driven.

## Set B — ASPICE model
**B1.** Automotive SPICE is a framework for assessing and improving the *capability of the processes* used to develop automotive embedded systems. SPICE = Software Process Improvement and Capability dEtermination.

**B2.** Not a lifecycle model (that's Waterfall/V/Agile); not a safety standard (ISO 26262); not a pass/fail company certificate (it produces a capability profile per project). (Also: not a direct guarantee of product quality.)

**B3.** Process dimension (which processes: SYS.2, SWE.1…) and capability dimension (how well: CL0–5). A result is a grid — a capability level per assessed process ("SWE.1 at CL3, MAN.5 at CL2").

**B4.** SYS.1 Elicitation (gather needs), SYS.2 System Req. Analysis (needs→system reqs), SYS.3 System Arch. Design, SYS.4 System Integration & Integration Verification, SYS.5 System Verification. SWE.1 SW Req. Analysis, SWE.2 SW Arch. Design, SWE.3 Detailed Design & Unit Construction (code), SWE.4 Unit Verification, SWE.5 Component/Integration Verification, SWE.6 Software Verification.

**B5.** MAN.3, SUP.1, SUP.8, SUP.9, SUP.10 (and often MAN.5). SUP.8/9/10 (configuration, problem, change management) are singled out because they're the CL2 "work product management / control" spine required by *every* process — without them, other processes can't get past CL1.

**B6.** Engineering: SYS.1–5 + SWE.1–6 (11). Project spine: SUP.1, SUP.8, SUP.9, SUP.10, MAN.3, MAN.5. Supply-chain: ACQ.4 (supplier monitoring), SPL.2 (product release).

**B7.** Added HWE (hardware) and MLE (machine learning) process groups; added VAL.1 validation; revised/basic assessment scope; measurement framework aligned to ISO/IEC 33020:2015; strategy/plan requirements consolidated at CL2; terminology aligned; ~10 processes removed and ~10 added; SWE.5/SWE.6 renamed around "verification." Published Dec 2023.

## Set C — Capability & assessment
**C1.** 0 Incomplete (not done), 1 Performed (done, achieves purpose), 2 Managed (planned/monitored, work products controlled), 3 Established (org's standard process, tailored), 4 Predictable (quantitatively controlled), 5 Innovating (continuously improved).

**C2.** CL1 = the work is done and achieves its purpose. CL2 = *additionally* the work is planned, tracked, adjusted, and its work products are reviewed/versioned/baselined (PA 2.1 + 2.2). CL3 = *additionally* it follows the organization's defined standard process, tailored to the project (PA 3.1 + 3.2). 1="did it", 2="under control on this project", 3="the org's standard way across projects."

**C3.** N Not (0–15%), P Partially (>15–50%), L Largely (>50–85%), F Fully (>85–100%).

**C4.** CL3 ⇒ PA 1.1, PA 2.1, PA 2.2 all rated **F (Fully)**, and PA 3.1, PA 3.2 each rated **L or F**.

**C5.** Levels are cumulative and require lower PAs Fully achieved; a PA rated P (partial) at, say, level 2 means level 2 isn't fully met, so the process can't be credited above CL1 regardless of higher attributes. Weakest link governs.

**C6.** Beyond CL1 (SW requirements specified, analysed, traced): a plan for the SWE.1 work with responsibilities and schedule; tracked progress and handled deviations (PA 2.1); the requirements spec reviewed, version-controlled, and baselined (PA 2.2).

**C7.** Capability is rated per process, not per company; different processes score differently. A capability profile is the set of per-process levels (a bar-per-process chart) for the assessed scope. "We're Level 2" is shorthand for "our scoped processes met CL2."

## Set D — Safety lifecycle
**D1.** ISO 26262 asks "is the item acceptably safe (and can we argue it)?"; ASPICE asks "is the process capable and disciplined?" One grades safety (ASIL, safety case), the other process capability (CL, profile).

**D2.** Severity × Exposure × Controllability (S0–3, E0–4, C0–3), yielding QM, ASIL A, B, C, D — D most stringent, QM = no safety requirement beyond normal quality.

**D3.** More/stronger analyses (FMEA, FTA, DFA); stricter coding and verification (more MISRA rigour, MC/DC coverage highly recommended at ASIL D); greater independence of reviewers/confirmers; often redundancy and ASIL decomposition.

**D4.** Safety goal = top-level safety requirement per hazardous event, carrying an ASIL. Safe state = the condition entered on fault detection to avoid harm. FTTI = max time from fault to safe state before harm. ASIL decomposition = splitting a high-ASIL requirement into redundant lower-ASIL ones on independent elements. Freedom from interference = ensuring lower-ASIL software can't corrupt higher-ASIL software (partitioning). Safety case = the argument + evidence that the item is acceptably safe.

**D5.** The safety V (ISO 26262) overlays the development V (ASPICE) on one project. Shared: the same requirements, architecture, code, tests (a requirement carries an ASIL attribute; a test serves both). Differs: acceptance criteria — ASPICE grades process capability, ISO 26262 builds the safety case; ASIL vs CL scale the two.

**D6.** Confirmation review, functional safety audit (process followed), functional safety assessment (item achieves safety). Required independence rises with ASIL (from a different person up to a different department/organization).

## Set E — Agile & hybrid
**E1.** Individuals & interactions over processes/tools; working software over comprehensive documentation; customer collaboration over contract negotiation; responding to change over following a plan. "Over" = prioritize the left when they conflict, not discard the right.

**E2.** Documentation/traceability/safety case are *required* (can't ship safety on a demo); safety analyses need stable analysed requirements (clashes with constant change); hardware lead times don't fit sprints; assessments need defined traceable artifacts; emergent architecture is risky for hazard-analysed systems.

**E3.** Bake the process requirements into the **Definition of Done**, so a story isn't "done" until its requirement, design, code, reviews, tests, coverage, and traceability are complete. Then every sprint produces assessment-ready increments. The key mechanism is the Definition of Done.

**E4.** e.g.: requirement written/reviewed/traced to parent; code MISRA-compliant and peer-reviewed; unit tests passing with ASIL-appropriate coverage; bidirectional traceability complete; change/config management updated. (Any four.)

**E5.** Plan-driven: item definition/HARA/safety goals, system architecture, hardware definition, safety analyses, homologation specs. Iterative: feature requirements refinement, detailed design & code, test development, bug fixing. Higher ASIL / tighter hardware coupling pulls an item toward plan-driven.

**E6.** ASPICE is method-agnostic — it assesses outcomes and evidence, not whether you sprint. Backlog+stories → requirements (SWE.1) with traceability; DoD → process discipline; increments → verification evidence; retrospectives → process improvement (PIM.3).

## Set F — Scenarios
**F1.** At risk: SWE.1 (no requirement), SWE.4 (no recorded unit test), and traceability. For CL1 you at least need the requirement to exist, be analysed and traced, and the unit verified — "it demos" doesn't satisfy CL1 because the base practices and work products are missing. For CL2 you'd additionally need the work planned/tracked and the artifacts reviewed/baselined. Right now it's arguably CL0/CL1-incomplete for those processes.

**F2.** Raise a change request (SUP.10) with rationale; do impact analysis using traceability to find affected design, code, and tests; get it reviewed/approved; update the requirement *and* every downstream work product and their trace links; re-verify affected units/integration/qualification (SWE.4–6); update baselines (SUP.8); if safety-relevant, reassess the safety impact and update the safety case. The trap is updating the requirement but leaving downstream links stale.

**F3.** End to end: the requirement (uniquely IDed, reviewed, baselined); its trace up to the system requirement/stakeholder need; its trace down to architecture, detailed design, and code; its trace across to the qualification test, with results; the review records and any change requests/problem reports touching it. All consistent and bidirectional.

**F4.** Strong engineering front-end (reqs/design/code at CL3 = uses the org standard), verification at CL2 (managed but perhaps not fully standardized), and risk management weak — MAN.5 capped at CL1 because PA 2.1 is only Partially achieved (e.g. the risk register isn't maintained/tracked), so it can't reach CL2. Improvement: make risk management planned and tracked (maintain and review the risk register, assign responsibility) to lift PA 2.1 to L/F. Also close the SWE.4–6 gap to CL3 if the target is CL3 across engineering.

**F5.** vs QM: a HARA-derived safety goal and safety requirements with ASIL D attributes; stricter coding measures (more MISRA rules highly recommended) and MC/DC coverage; more analyses (FMEA/FTA/DFA); redundancy and possibly ASIL decomposition with freedom-from-interference; independent confirmation reviews/assessment; and a rigorous safety case. (Any five.)

**F6.** A plan-driven, traceable backbone (V-model shape, ASPICE-assessed, ISO 26262 for ASIL items) with Agile execution inside: sprints implementing analysed backlog items; a Definition of Done that enforces requirement/design/code/review/test/traceability so each increment is assessment-ready; safety analyses and architecture handled up front (dual-track/discovery); OEM quality gates kept as milestones; retrospectives feeding PIM.3. Justification: keeps ISO 26262's up-front analysis and ASPICE's traceable evidence while gaining Agile's feedback and change response for the feature layer.

## Set G — Interview answers (crisp forms)
**G1.** "The V-model bends Waterfall into a V. Down the left you decompose — stakeholder needs, system requirements, system architecture, software requirements, software design, code. Up the right you integrate and verify — unit, integration, system, validation. The key idea is each left level has a matching right-level test defined *with* it, so verification isn't an afterthought, and everything is traceable both ways. In automotive it's the backbone of the ASPICE engineering processes."

**G2.** "Verification is 'did we build it right' — does it meet its specification. Validation is 'did we build the right thing' — does it meet the real need. You can verify a wrong requirement perfectly; validation catches that."

**G3.** "It's a framework for assessing how capable and disciplined a development process is, on a 0–5 scale. OEMs care because they integrate software from many suppliers and can't inspect all the code, so they require suppliers to demonstrate ASPICE capability — usually Level 2 or 3 — before awarding business. It's a procurement gate as much as an engineering framework."

**G4.** "Levels 0–5: Incomplete, Performed, Managed, Established, Predictable, Innovating. CL1 means the work gets done and achieves its purpose. CL2 adds that it's planned, monitored, and its work products are reviewed, versioned, and baselined — repeatable on this project. CL3 adds that it follows the organization's standard defined process."

**G5.** "They're complementary layers on one project. ASPICE assesses process capability (capability levels, capability profile); ISO 26262 governs functional safety (ASIL, safety case). The same requirements, code, and tests carry both — an item's ASIL scales the safety rigour, the target capability level scales the process discipline, and traceability serves both."

**G6.** "ASPICE is method-agnostic — it assesses outcomes and evidence, not whether you use sprints. You bake the process requirements into the Definition of Done, so every increment ships with its requirement, review, tests, and traceability. Safety analysis and architecture stay more up-front; features iterate. That hybrid is what most real programs do."

**G7.** "It's the documented linking of work products across the V — need to requirement to design to code to test — navigable in both directions. It lets you prove every requirement is implemented and verified, find orphan code or untested requirements, and do impact analysis when something changes. It's the most-assessed part of ASPICE and where projects most often lose points, usually through one-way links or links left stale after a change."

**G8.** "ASIL is the Automotive Safety Integrity Level — how much safety rigour a requirement needs, from QM up through A, B, C, to D. It's determined in the hazard analysis from Severity, Exposure, and Controllability of the hazardous event. Higher ASIL means more analysis, stricter coding and coverage, more independence, and often redundancy."

## Reflection
**R1/R2.** No single answer — a good R1 shows a requirement tracing *up* to a system requirement/stakeholder need (and, if safety-relevant, to a safety goal with an ASIL) and *down* to architecture, design, code, and the tests that verify it, with review/change records. A good R2 makes the point that impact analysis ("if I change this, what breaks?") is the same traceability query whether an assessor asks it or you do before a release — the discipline serves the engineer, not just the audit.
