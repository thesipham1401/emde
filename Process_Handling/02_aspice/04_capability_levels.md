# ASPICE 04 — The Capability Dimension: Levels & Attributes

This is the second axis: not *which* process, but *how well* it's performed. It's the part people quote ("we're Level 2") and the part most worth understanding precisely.

## 1. The six capability levels
Each process is rated 0–5. The levels are cumulative — you can't reach a level without fully satisfying the ones below.

| Level | Name | Plain meaning |
|-------|------|---------------|
| **0** | Incomplete | The process isn't performed, or fails to achieve its purpose. |
| **1** | Performed | The process is performed and achieves its purpose. The work gets done. |
| **2** | Managed | The performed process is *planned, monitored, and adjusted*; its work products are *controlled* (reviewed, versioned, baselined). |
| **3** | Established | A *standard* process is defined at the organization level and *tailored & deployed* on the project. You do it the org's proven way, not ad hoc. |
| **4** | Predictable | The process runs within *quantitative* (statistical) limits; you measure and control it numerically. |
| **5** | Innovating | The process is *continuously improved* using that quantitative understanding to meet changing business goals. |

Mnemonic for 0–5: **I**ncomplete, **P**erformed, **M**anaged, **E**stablished, **P**redictable, **I**nnovating. (ISO/IEC 33020 renamed the old level-5 "Optimizing" to "Innovating"; ASPICE 4.0 uses the 33020 names.)

The jump that matters most in practice is **1 → 2 → 3**:
- **CL1** = "we did it." (Right result, possibly heroically and un-repeatably.)
- **CL2** = "we did it, planned and under control, with managed work products." (Repeatable *on this project*.)
- **CL3** = "we did it the organization's standard, defined way." (Repeatable *across projects*.)

## 2. Process attributes (PAs) — what each level is built from
A level is achieved by satisfying its **process attributes**. Each PA is a specific capability characteristic, rated N/P/L/F (next file). To reach a level, its PAs must be Largely or Fully achieved *and* all lower PAs Fully achieved.

| Level | Process Attributes |
|-------|-------------------|
| 1 | **PA 1.1** Process Performance — the base practices are performed and outcomes achieved |
| 2 | **PA 2.1** Performance Management — the process is planned, monitored, adjusted; responsibilities defined <br> **PA 2.2** Work Product Management — work products are defined, reviewed, version-controlled, baselined |
| 3 | **PA 3.1** Process Definition — a standard process exists at org level <br> **PA 3.2** Process Deployment — that standard process is tailored and used on the project |
| 4 | **PA 4.1** Process Measurement (quantitative objectives & data) <br> **PA 4.2** Process Control (statistical control) |
| 5 | **PA 5.1** Process Innovation <br> **PA 5.2** Process Innovation Implementation |

For CL1 the evidence is the process's own **base practices** and **work products**. For CL2 and above, the evidence is the **Generic Practices (GPs)** — capability characteristics that apply to *every* process (e.g. GP 2.1.1 "define a strategy / plan the process", GP 2.2.x "manage the work products"). One notable 4.0 change: strategy/plan requirements were consolidated so that all such "strategy" evidence is required from **CL2** (GP 2.1.1), not scattered into CL1.

## 3. What each level demands, concretely (for SWE.1 as an example)
- **CL1:** software requirements are specified, analysed for correctness/feasibility, and traced to system requirements. The artifacts exist and are right.
- **CL2:** *additionally* — there's a plan for the SWE.1 work with responsibilities and schedule; progress is tracked; the requirements spec is reviewed, version-controlled, and baselined; deviations are handled. (PA 2.1 + PA 2.2.)
- **CL3:** *additionally* — the organization has a standard "how we do software requirements" process, and this project demonstrably tailored and followed it, feeding lessons back. (PA 3.1 + PA 3.2.)
- **CL4/5:** rarely targeted in automotive — you'd be statistically controlling and continuously innovating the requirements process itself.

Most automotive targets are CL2 or CL3. CL4/5 are uncommon; achieving them across a real project is a major, and rarely required, undertaking.

## 4. Capability is per-process, and the profile is the result
There's no single "company ASPICE level." Each process in scope gets its own level, producing a **capability profile** — a bar-per-process chart. A supplier might be CL3 on SWE.1–SWE.6 but CL2 on MAN.5 and CL1 on MAN.6. The OEM compares that profile against its target and negotiates improvement where it falls short. "We're ASPICE Level 2" is shorthand for "our scoped processes met CL2," never a company-wide certificate.

## 5. The consistency/traceability thread runs through all levels
Even at CL1, the engineering processes require **bidirectional traceability and consistency** between work products (requirement ↔ design ↔ code ↔ test). This is assessed hard and is the most common reason engineering processes score below target. It's not a higher-level nicety — it's baked into performing the process at all. `../05_traceability/` covers it in depth because it's where assessments are most often won or lost.

## Self-check
1. Name capability levels 0–5 and give the plain meaning of each.
2. What precisely distinguishes CL1 from CL2 from CL3?
3. List the process attributes for CL2 and CL3 and what each requires.
4. What evidence supports CL1 versus CL2+ (base practices/work products vs. generic practices)?
5. Why is there no single "company ASPICE level," and what is a capability profile?
