# Safety Lifecycle 01 — ISO 26262 Overview

## 1. What it is
**ISO 26262** ("Road vehicles — Functional safety") is the automotive functional-safety standard: the agreed way to develop electrical/electronic systems so that **malfunctions don't cause unreasonable risk of harm**. It's an adaptation of the generic industrial safety standard IEC 61508 to road vehicles. The current edition is **ISO 26262:2018** (2nd edition, which extended scope beyond passenger cars to trucks, buses, motorcycles).

Where ASPICE asks "is your process capable?", ISO 26262 asks "have you done what's necessary to make this *safe*, and can you argue it?" They're complementary, and on a safety-relevant project you do both at once.

## 2. Functional safety in one idea
**Functional safety** = the part of overall safety that depends on a system *functioning correctly in response to its inputs*, including safe handling of failures. A brake-by-wire system is functionally safe if it does the right thing not only when healthy but when a sensor dies, a wire shorts, or software faults — it detects the fault and reaches a **safe state** rather than doing something dangerous. ISO 26262 is the discipline for engineering that behaviour and proving you did.

## 3. The structure (the "parts")
ISO 26262:2018 has 12 parts. The ones you must recognize:
| Part | Topic |
|------|-------|
| 1 | Vocabulary |
| 2 | Management of functional safety |
| 3 | Concept phase (item definition, HARA, safety goals) |
| 4 | Product development at the **system** level |
| 5 | Product development at the **hardware** level |
| 6 | Product development at the **software** level ← where embedded engineers live |
| 7 | Production, operation, service, decommissioning |
| 8 | Supporting processes (change, config, documentation, tool qualification…) |
| 9 | ASIL-oriented and safety-oriented analyses |
| 10 | Guidelines (informative) |
| 11 | Guidance for semiconductors |
| 12 | Adaptation for motorcycles |

Parts 3→4→5/6 are a lifecycle in sequence; Parts 2, 8, 9 run across all of it.

## 4. ASIL — the risk classification
The central concept. **ASIL** (Automotive Safety Integrity Level) grades how much rigour a safety requirement needs. It's derived in the **HARA** (Hazard Analysis and Risk Assessment) during the concept phase, from three factors of each hazardous event:
- **Severity (S0–S3)** — how badly people could be hurt.
- **Exposure (E0–E4)** — how likely the operating situation is.
- **Controllability (C0–C3)** — how well a driver/others can control the situation to avoid harm.

Combining S × E × C yields **QM, ASIL A, B, C, or D**:
- **QM** ("Quality Management") — no safety requirement beyond normal quality; the hazard is low enough.
- **ASIL A** → lowest safety integrity, **ASIL D** → highest.

Higher ASIL ⇒ more stringent requirements: more analysis, more redundancy, stricter coding rules, more verification, independence of reviewers. An electric power steering or airbag deployment is typically ASIL D; a rear-light might be QM or A. **ASIL drives how much process you apply** — it's the "tailoring" dial.

## 5. Key concepts and artifacts
- **Item** — the system or function being developed to which ISO 26262 is applied (e.g. "the electric power steering").
- **Safety goal** — the top-level safety requirement for the item, one per hazardous event, carrying an ASIL. ("The system shall not apply unintended steering torque above X.")
- **Functional Safety Concept (FSC)** — how safety goals are met at the functional level (safety mechanisms, fault detection, safe states).
- **Technical Safety Concept / Requirements (TSC/TSR)** — the FSC realized in system architecture.
- **Safe state** — the condition the system moves to on detecting a fault (steering assist off, motor disabled).
- **FTTI** (Fault Tolerant Time Interval) — the maximum time from a fault occurring to reaching the safe state before harm can result.
- **Safety mechanism** — a technical measure that detects/handles faults (watchdog, E2E protection, range checks, redundancy). *These are exactly the AUTOSAR/Embedded-C mechanisms you already studied.*
- **ASIL decomposition** — splitting a high-ASIL requirement into redundant lower-ASIL requirements on independent elements (e.g. ASIL D → ASIL B(D) + ASIL B(D)), valid only with genuine independence.
- **Freedom From Interference (FFI)** — ensuring lower-ASIL software can't corrupt higher-ASIL software (memory/timing partitioning — the AUTOSAR OS-Application + MPU story).
- **Safety case** — the *argument plus evidence* that the item is acceptably safe. The whole lifecycle exists to build this.
- **Confirmation measures** — confirmation reviews, functional safety audit, functional safety assessment; independence of these scales with ASIL.

## 6. Links to your other workspaces
This is where the earlier technical material lands in a safety context:
- **E2E protection, SecOC, memory partitioning, watchdog supervision** (AUTOSAR safety notes) are *safety mechanisms* realizing an ISO 26262 technical safety concept.
- **MISRA C** (Embedded C notes) is a mandated coding-guideline measure in Part 6 for achieving freedom from interference and reducing systematic faults; required rigour rises with ASIL.
- **ASIL** and the S×E×C derivation appeared in both technical workspaces — here you see where the number comes from and what it controls.

## Self-check
1. What does ISO 26262 govern, and how does its question differ from ASPICE's?
2. Define functional safety and the role of a safe state.
3. What three factors determine ASIL, and what is the range from QM to D?
4. What does a higher ASIL cause you to do differently?
5. Define: safety goal, safe state, FTTI, ASIL decomposition, freedom from interference, safety case.
