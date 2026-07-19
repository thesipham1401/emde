# Agile & Hybrid 02 — The Hybrid Reality in Automotive

The textbook presents Waterfall, V, and Agile as choices. Real automotive projects run a **hybrid**: a V-model/ASPICE backbone with Agile execution inside. This file is what actually happens.

## 1. The core reconciliation: the V is structure, Agile is schedule
The insight that dissolves most of the apparent conflict: **the V-model describes the *relationships* between work products (requirement ↔ design ↔ code ↔ test); Agile describes the *cadence* in which you produce them.** They answer different questions, so they compose:
- The **V** says every requirement must trace to a design, code, and a test — regardless of *when* each is made.
- **Agile** says produce these in small increments with feedback each sprint.

You can build a small, complete slice of the V every sprint: for the stories in the sprint, write/refine their requirements, design, code, and tests, all traced. Over many sprints the full V fills in. The V isn't a schedule that forbids iteration; it's a structure that iteration populates.

## 2. Definition of Done as the rigour hook
The mechanism that makes Agile satisfy ASPICE/ISO 26262 is the **Definition of Done**. You bake the process requirements *into* what "done" means, so a story isn't complete until the discipline is met. A safety-project DoD for a story might require:
- requirement written, reviewed, and traced to its parent;
- design updated and traced;
- code implemented, MISRA-compliant, peer-reviewed;
- unit tests written, passing, coverage target met (per ASIL);
- traceability links complete and bidirectional;
- change/config management updated.

Now every sprint produces *assessment-ready* increments as a matter of definition. This is how a team runs two-week sprints and still walks into an ASPICE assessment with the evidence — the evidence is a precondition of "done," not a separate phase.

## 3. What typically stays plan-driven vs. iterative
Real programs partition the work:
| More plan-driven / up-front | More iterative / Agile |
|-----------------------------|------------------------|
| Item definition, HARA, safety goals (ISO 26262 concept) | Feature requirements refinement |
| System architecture decisions | Software detailed design & code |
| Hardware definition (long lead time) | Test development and automation |
| Safety concept & analyses | Bug fixing, incremental integration |
| Homologation-relevant specs | Infotainment / connected features |

The safety and hardware "spine" needs stability and up-front analysis; the software features on top can iterate. Higher ASIL pulls a given item toward the plan-driven column; QM/low-ASIL features can be more freely Agile.

## 4. "Automotive SPICE for Agile" / Agile compatibility
The community recognized this tension explicitly. Work such as the **VDA "Automotive SPICE Guidelines" for Agile** and various OEM adaptations address how to demonstrate ASPICE capability while working in sprints. The message is consistent: **ASPICE is method-agnostic** — it assesses *outcomes and evidence*, not whether you used sprints. Agile artifacts map onto ASPICE expectations:
- product backlog + refined stories → requirements (SWE.1) with traceability;
- Definition of Done → the process discipline (reviews, tests, CM);
- sprint reviews and increments → incremental verification evidence;
- retrospectives → process improvement (PIM.3);
- the backlog and its links in the ALM tool → the traceability an assessor samples.

An assessor doesn't fail you for using Scrum; they check whether the *outcomes* (traced, reviewed, verified requirements → code → tests) exist. If your DoD guarantees them, they do.

## 5. Common hybrid patterns you'll see
- **Agile-in-the-V / "many small V's":** each sprint or feature is a mini-V decompose-build-verify loop; the program-level V provides the traceability backbone and milestones.
- **Dual-track:** a "discovery" track (requirements/architecture/safety analysis, more plan-driven) feeds a "delivery" track (sprints implementing analysed items).
- **SAFe with ASPICE:** large programs use SAFe for multi-team coordination while each team's DoD carries ASPICE/ISO 26262 obligations.
- **Stage-gated Agile:** OEM quality gates / sample builds (A/B/C) remain as plan-driven milestones; between gates the teams sprint.

## 6. The honest summary
Nobody serious runs pure Waterfall, and nobody safety-critical runs pure Agile. The real answer is: **a plan-driven, traceable, safety-analysed backbone (V-model shape, ASPICE-assessed, ISO 26262 where ASIL demands) with iterative Agile execution filling it in, and a Definition of Done that makes each increment carry its own compliance evidence.** How far a given project leans Agile vs. plan-driven is set mostly by its ASIL, its hardware coupling, and its requirement volatility — the same spectrum from `../01_lifecycle_models/04_iterative_incremental.md`. Being able to explain *this* — rather than "we use the V-model" or "we're Agile" — is what marks someone who actually understands automotive process.

## Self-check
1. What different questions do the V-model and Agile answer, and why does that let them compose?
2. How does Definition of Done make sprints produce assessment-ready evidence? Give three DoD items for a safety story.
3. Which activities tend to stay plan-driven and which iterate, and what pulls an item toward plan-driven?
4. What is ASPICE's stance on Agile, and how do backlog/DoD/retrospectives map to ASPICE expectations?
5. Describe two common hybrid patterns.
