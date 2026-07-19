# Traceability 02 — Work Products & the Paper Trail

"Work product" is ASPICE's term for any artifact a process produces or uses. They are what an assessment examines, what traceability links together, and what a safety case is built from. This file catalogues the ones you'll actually handle and how they connect.

## 1. What counts as a work product
Anything the process produces or consumes as evidence: specifications, designs, code, test cases and results, plans, review records, change requests, problem reports, baselines, meeting minutes, analyses. ASPICE lists **expected output work products** per process (with generic IDs like "17-xx requirements specification", "13-xx traceability record"), but you don't memorize the catalogue — you learn which artifacts each V-level produces and how they link.

## 2. Work products by V-level (the ones you create)
| Process | Primary work products | Traces to |
|---------|----------------------|-----------|
| SYS.1 Elicitation | Stakeholder requirements, agreed | → system requirements |
| SYS.2 System Req. Analysis | System requirements spec, analysis | stakeholder ↑ / SW req ↓ / system test ↔ |
| SYS.3 System Arch. Design | System architecture, interfaces | system req ↑ / integration test ↔ |
| SWE.1 SW Req. Analysis | Software requirements spec | system req ↑ / SW arch ↓ / SW qual test ↔ |
| SWE.2 SW Arch. Design | Software architecture, interfaces, resource/timing | SW req ↑ / detailed design ↓ / integration test ↔ |
| SWE.3 Detailed Design + Construction | Detailed design, **source code** | SW arch ↑ / unit test ↔ |
| SWE.4 Unit Verification | Unit test spec, results, coverage, review records | detailed design ↔ |
| SWE.5 Component/Integration Verification | Integration test spec, results | SW arch ↔ |
| SWE.6 Software Verification | SW qualification test spec, results | SW req ↔ |
| SYS.4 System Integration & Verification | System integration test spec, results | system arch ↔ |
| SYS.5 System Verification | System test spec, results | system req ↔ |
| VAL.1 Validation | Validation results vs. real need | stakeholder need ↔ |

Read down the left arm (specs and designs), across at each level (tests), and you have the full artifact set. Every one of these carries **traceability links** to its neighbours and is under **configuration management**.

## 3. The cross-cutting work products (every process)
Beyond the V-level artifacts, disciplined work generates a constant paper trail:
- **Review records** — who reviewed what, findings, resolution, approval. Evidence that reviews (required at CL1 for the work, and as work-product management at CL2) actually happened.
- **Change requests (SUP.10)** — every change to a baselined item, with rationale, impact analysis, approval, and the traceability updates it triggered.
- **Problem reports (SUP.9)** — defects with status, analysis, resolution, and verification.
- **Baselines (SUP.8)** — frozen, identified versions of sets of work products; you can reproduce any past state.
- **Plans (MAN.3)** — project plan, and process-specific strategies/plans (required from CL2).
- **Measurement data (MAN.6)** — metrics collected and used.
- **Analyses (ISO 26262 / MAN.5)** — HARA, FMEA, FTA, dependent-failure analysis, risk register.

These are the artifacts that turn "we did it well" into "here's the evidence we did it well."

## 4. Quality attributes of a good work product
Assessors (and safety assessors) judge not just presence but quality. A good requirement, for instance, is:
- **Uniquely identified** (a stable ID for traceability),
- **Atomic** (one requirement, not five bundled),
- **Unambiguous, verifiable, and complete** (you can write a test that objectively passes or fails it),
- **Consistent** (doesn't contradict other requirements),
- **Traced** (up and down and across),
- **Attributed** — status, ASIL (if safety-relevant), version.
The same "clear, testable, traceable, versioned" bar applies to designs and tests. A pile of prose that can't be individually verified or traced scores poorly no matter how much of it there is — the "comprehensive documentation" Agile warned about is bad documentation, not documentation per se.

## 5. The document set as a connected model, not a pile
The mistake beginners make is treating these as separate documents to be produced and filed. They're a **linked model**: change one and the links tell you what else must change. Modern ALM tools (Polarion, codeBeamer, DOORS Next, Jama) hold requirements, design references, tests, changes, and problems as inter-linked objects precisely so the "paper trail" is a queryable graph, not a folder of stale Word files. When an assessor samples a feature, they traverse this graph; when you do impact analysis, you traverse the same graph. The work products *are* the nodes; traceability *is* the edges.

## 6. Connecting to your technical workspaces
- An AUTOSAR **software architecture** (SWCs, ports, RTE) is the SWE.2 work product; the **ECU configuration** and generated code are SWE.3.
- A **MISRA compliance report** and **unit test coverage** are SWE.4 work products; your **BSW config validator run in CI** is recorded QA evidence (SUP.1) and verification evidence.
- The **semantic diff / change log** discipline you built for config scripting is exactly SUP.10 change management applied to a specific artifact type.
So the technical habits you already built produce ASPICE work products — the process framework just names them and demands their links.

## Self-check
1. What is a "work product," and give three examples that aren't code.
2. For SWE.1, name the primary work product and everything it traces to.
3. List four cross-cutting work products that every disciplined process generates.
4. Give five quality attributes of a good requirement.
5. Why should the document set be seen as a linked model rather than a pile of files, and what represents the nodes vs. edges?
