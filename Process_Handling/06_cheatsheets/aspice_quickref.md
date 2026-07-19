# Cheat Sheet — ASPICE Quick Reference

## Capability levels (0–5)
| L | Name | One line |
|---|------|----------|
| 0 | Incomplete | not performed / fails purpose |
| 1 | Performed | it gets done, achieves purpose |
| 2 | Managed | planned, monitored; work products controlled |
| 3 | Established | uses the org's standard, tailored process |
| 4 | Predictable | quantitatively measured & controlled |
| 5 | Innovating | continuously improved (was "Optimizing") |

Mnemonic: **I-P-M-E-P-I**. Automotive targets: **CL2** baseline, **CL3** core. CL4/5 rare.

## Process attributes per level
| L | PAs |
|---|-----|
| 1 | PA 1.1 Process Performance |
| 2 | PA 2.1 Performance Management · PA 2.2 Work Product Management |
| 3 | PA 3.1 Process Definition · PA 3.2 Process Deployment |
| 4 | PA 4.1 Process Measurement · PA 4.2 Process Control |
| 5 | PA 5.1 Process Innovation · PA 5.2 Innovation Implementation |

## Rating scale (ISO/IEC 33020)
| R | Name | Range |
|---|------|-------|
| N | Not achieved | 0–15% |
| P | Partially | >15–50% |
| L | Largely | >50–85% |
| F | Fully | >85–100% |

**Level rule:** reach CLn ⇒ all PAs ≤ n are **L or F**, and all PAs below n are **F**. One low PA caps the whole process (weakest link).

## Engineering processes = the V-model
| ID | Name |
|----|------|
| SYS.1 | Requirements Elicitation |
| SYS.2 | System Requirements Analysis |
| SYS.3 | System Architectural Design |
| SYS.4 | System Integration & Integration Verification |
| SYS.5 | System Verification |
| SWE.1 | Software Requirements Analysis |
| SWE.2 | Software Architectural Design |
| SWE.3 | Software Detailed Design & Unit Construction |
| SWE.4 | Software Unit Verification |
| SWE.5 | Software Component & Integration Verification |
| SWE.6 | Software Verification |
| VAL.1 | Validation *(new in 4.0)* |

Left arm: SYS.1→SYS.2→SYS.3→SWE.1→SWE.2→SWE.3(code)
Right arm: SWE.4→SWE.5→SWE.6→SYS.4→SYS.5→VAL.1

## Support / management (the project spine)
MAN.3 Project Mgmt · MAN.5 Risk Mgmt · MAN.6 Measurement
SUP.1 Quality Assurance · SUP.8 Configuration Mgmt · SUP.9 Problem Resolution · SUP.10 Change Request Mgmt
ACQ.4 Supplier Monitoring · SPL.2 Product Release

## Process groups (4.0)
ACQ · SPL · SYS · SWE · **HWE** · **MLE** · VAL · SUP · MAN · PIM · REU
(**HWE, MLE new in 4.0**; VAL.1 new; measurement framework → ISO/IEC 33020:2015; strategy → CL2)

## The classic VDA scope (~16, 3.1 era)
SYS.1–5 (5) + SWE.1–6 (6) + SUP.1, SUP.8, SUP.9, SUP.10 + MAN.3, MAN.5 + ACQ.4 + SPL.2
= engineering V + project spine + supply-chain touchpoints.

## Process definition anatomy
Purpose → Outcomes → **Base Practices** (CL1 activities) → **Output Work Products**.
CL2+ evidence = **Generic Practices** (apply to every process).

## Assessment facts
- Assessors certified by **intacs** (Provisional / Competent / Principal).
- Method: **sample** work products + interview engineers vs. PAM.
- Types: 1st-party (internal), 2nd-party (OEM→supplier), 3rd-party.
- Output: **capability profile** + findings + improvement plan. No company-wide "level."

## Top findings (where points are lost)
traceability gaps · one-way (not bidirectional) links · consistency gaps ·
reviews not recorded · weak config/change mgmt · plans not tracked · stale links after change.

## Versions
3.1 (2017, still common) · **4.0 (Dec 2023, current)**. First question on a project: *which version, which target level?*
