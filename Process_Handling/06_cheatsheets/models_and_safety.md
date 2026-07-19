# Cheat Sheet — Lifecycle Models, Safety & Acronyms

## Lifecycle models at a glance
| Model | Shape | Strength | Weakness | Use when |
|-------|-------|----------|----------|----------|
| Waterfall | sequential ↓ | simple, documented, gated | no feedback, late integration | reqs fixed & understood |
| V-model | V (define ↔ verify) | verification planned up front, traceable | rigid in pure form | automotive default backbone |
| Iterative | repeated refinement | early feedback, risk down | more overhead | evolving understanding |
| Incremental | slices added | usable subsets early | needs strong CM | staged delivery |
| Agile/Scrum | short sprints | change-friendly, fast feedback | light on docs/traceability | features, low ASIL |
| Hybrid | V backbone + Agile inside | discipline **and** feedback | needs strong DoD | real automotive |

## The V-model pairs (define ↔ verify)
```
Stakeholder need        ↔  Validation (VAL.1)
System requirements     ↔  System verification (SYS.5)
System architecture     ↔  System integration verif. (SYS.4)
Software requirements   ↔  Software verification (SWE.6)
Software architecture   ↔  SW comp/integration verif. (SWE.5)
Detailed design         ↔  Unit verification (SWE.4)
        ↓ code (SWE.3) ↑
```
**Verification** = built it right (vs spec). **Validation** = built the right thing (vs need).

## The three frameworks — keep them distinct
| | Question | Grades | Rigour driver | Output |
|--|----------|--------|---------------|--------|
| Lifecycle model | what order/shape? | — | — | a plan |
| Automotive SPICE | process capable? | Capability Level 0–5 | target CL | capability profile |
| ISO 26262 | acceptably safe? | ASIL QM–D | ASIL | safety case |
They **stack** on one project; they are not alternatives.

## ISO 26262 essentials
- **ASIL** = Automotive Safety Integrity Level: **QM < A < B < C < D**.
- Derived in **HARA** from **S**everity × **E**xposure × **C**ontrollability.
- Parts you cite: **3** concept (HARA, safety goals) · **4** system · **5** hardware · **6** software · **8** supporting · **9** analyses.
- Key terms: safety goal · Functional/Technical Safety Concept · safe state · **FTTI** (fault-tolerant time interval) · safety mechanism · **ASIL decomposition** · **freedom from interference** · **safety case** · confirmation measures.
- Higher ASIL ⇒ more analysis, stricter coding (MISRA), more coverage (MC/DC at D), more reviewer independence, more redundancy.

## Safety mechanisms (link to your tech workspaces)
E2E protection · SecOC · watchdog/alive supervision · memory partitioning (MPU/OS-Application) · range/plausibility checks · redundancy. All realize an ISO 26262 technical safety concept.

## Agile ↔ ASPICE mapping
backlog + stories → requirements (SWE.1) · **Definition of Done** → process discipline (reviews, tests, CM, traceability) · sprint increments → verification evidence · retrospectives → PIM.3. ASPICE is **method-agnostic**: it assesses outcomes, not sprints.

## Traceability (most-assessed topic)
- **Bidirectional**: forward (need→req→design→code→test) AND backward (test→req, code→need).
- **Consistency**: linked items must agree in content, not just be linked.
- Answers: requirements coverage · test coverage · orphans · impact analysis.
- Dies on **change** — maintain via change management (SUP.10).

## Acronyms
ASPICE Automotive SPICE · SPICE Software Process Improvement & Capability dEtermination · PAM/PRM Process Assessment/Reference Model · VDA German auto association · QMC Quality Mgmt Center · intacs assessor cert body · CL Capability Level · PA Process Attribute · BP Base Practice · GP Generic Practice · WP Work Product · N/P/L/F rating scale · SYS/SWE/HWE/MLE/SUP/MAN/ACQ/SPL/VAL/PIM/REU process groups · ASIL Automotive Safety Integrity Level · HARA Hazard Analysis & Risk Assessment · FTTI Fault-Tolerant Time Interval · FFI Freedom From Interference · FMEA/FTA failure analyses · FSC/TSC Functional/Technical Safety Concept · DoD Definition of Done · SAFe Scaled Agile Framework · ALM Application Lifecycle Management · MC/DC Modified Condition/Decision Coverage.
