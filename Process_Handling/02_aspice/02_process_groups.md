# ASPICE 02 — The Process Dimension: Process Groups

The process dimension is a catalogue of processes, each with an ID, grouped into **process groups** by a two- or three-letter prefix. You don't memorize all of them; you learn the engineering ones cold (they're the V-model) and recognize the rest.

## 1. The process groups (ASPICE 4.0)
| Group | Prefix | What it covers |
|-------|--------|----------------|
| Acquisition | ACQ | Managing suppliers you buy from |
| Supply | SPL | Delivering to your customer |
| System Engineering | SYS | System-level requirements, architecture, integration, verification |
| Software Engineering | SWE | Software requirements, design, construction, verification |
| **Hardware Engineering** | **HWE** | Hardware requirements, design, verification *(new in 4.0)* |
| **Machine Learning Engineering** | **MLE** | ML requirements, training, model testing *(new in 4.0)* |
| Validation | VAL | Validating the product against real needs *(VAL.1 new in 4.0)* |
| Supporting | SUP | Quality assurance, configuration & change management, problem resolution — used by all others |
| Management | MAN | Project, risk, and measurement management |
| Process Improvement | PIM | Improving the organization's processes |
| Reuse | REU | Managing systematic reuse |

The 4.0 addition of HWE and MLE is the big structural change — ASPICE now spans the whole mechatronic and AI-enabled system, not just software.

## 2. The engineering processes — memorize these
These are the V-model made assessable. This is the part you must know fluently.

**System engineering (SYS) — the top of the V:**
| ID | Name | V-model role |
|----|------|--------------|
| SYS.1 | Requirements Elicitation | Gather & agree stakeholder needs |
| SYS.2 | System Requirements Analysis | Turn needs into system requirements (left) |
| SYS.3 | System Architectural Design | Define system architecture (left) |
| SYS.4 | System Integration and Integration Verification | Integrate & verify system elements (right) |
| SYS.5 | System Verification | Verify the system vs. system requirements (right) |

**Software engineering (SWE) — the software V:**
| ID | Name | V-model role |
|----|------|--------------|
| SWE.1 | Software Requirements Analysis | System reqs → software requirements (left) |
| SWE.2 | Software Architectural Design | Define software architecture (left) |
| SWE.3 | Software Detailed Design and Unit Construction | Detailed design + write the code (bottom) |
| SWE.4 | Software Unit Verification | Verify units vs. detailed design (right) |
| SWE.5 | Software Component Verification and Integration Verification | Integrate & verify vs. architecture (right) |
| SWE.6 | Software Verification | Verify software vs. software requirements (right) |

(3.1 names differ slightly: 3.1's SWE.5 was "Software Integration and Integration Test" and SWE.6 "Software Qualification Test". 4.0 renamed them around *verification*. The V-model roles are the same.)

Read those two tables top-to-bottom on the left, bottom, then bottom-to-top on the right and you have traced the entire V. That correspondence — left defines, right verifies the matching left level — *is* ASPICE engineering.

## 3. The supporting and management processes you'll meet
Even outside engineering, a handful appear in almost every assessment scope because engineering can't be capable without them:

| ID | Name | Why it's always there |
|----|------|----------------------|
| MAN.3 | Project Management | Plan, track, and control the project |
| MAN.5 | Risk Management | Identify and mitigate project/technical risk |
| MAN.6 | Measurement | Collect and use process/product metrics |
| SUP.1 | Quality Assurance | Independently check process & product conformance |
| SUP.8 | Configuration Management | Baseline and control all work products |
| SUP.9 | Problem Resolution Management | Handle defects/problems systematically |
| SUP.10 | Change Request Management | Control changes — nothing changes silently |
| ACQ.4 | Supplier Monitoring | Oversee sub-suppliers |
| SPL.2 | Product Release | Package and release the product to the customer |

SUP.8/9/10 (configuration, problems, changes) plus MAN.3 are the "spine" that holds a disciplined project together — they show up at Capability Level 2 requirements for *every* process, which is why they're assessed in their own right too.

## 4. Anatomy of a process definition
Each process in the PAM is described the same way — knowing the anatomy tells you what an assessor looks for:
- **Process ID and name** (e.g. SWE.1 Software Requirements Analysis).
- **Process purpose** — the outcome the process exists to achieve.
- **Process outcomes** — the specific results that show the purpose was met.
- **Base Practices (BPs)** — the activities you perform (e.g. "specify software requirements," "establish bidirectional traceability," "evaluate and communicate"). Base practices are the *Capability Level 1* content — doing the work.
- **Output Work Products (WPs)** — the artifacts produced (a software requirements specification, a traceability record, a review record).

So "achieving SWE.1 at CL1" means: you perform its base practices and produce its work products. Higher levels add *how well* you manage and standardize that work (Capability dimension, file 04).

## 5. How much scope is assessed — the "scope"
No project is assessed on all ~30+ processes. An assessment defines a **scope** — the subset of processes examined, chosen to reflect what matters for that project and what the OEM demands. Historically the common set was the **VDA scope** (see next file). ASPICE 4.0 introduced a revised/basic scope. The engineering processes (SYS.1–5, SWE.1–6) plus the always-present management and support processes (MAN.3, SUP.1, SUP.8–10, ACQ.4, SPL.2) are the backbone of almost any scope.

## Self-check
1. List the ASPICE 4.0 process groups by prefix, and name the two added in 4.0.
2. Recite SYS.1–SYS.5 and SWE.1–SWE.6 with their V-model role.
3. Which supporting/management processes appear in nearly every assessment, and why SUP.8/9/10 specifically?
4. What are the five parts of a process definition, and which part corresponds to Capability Level 1?
5. What does "achieving SWE.1 at CL1" concretely require?
