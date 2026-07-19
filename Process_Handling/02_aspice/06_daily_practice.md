# ASPICE 06 — ASPICE in Daily Practice

The model can feel abstract. This file is what it means for an engineer actually doing the work — the habits that produce a good capability rating as a by-product of working well.

## 1. The engineer's daily ASPICE checklist
For any feature you work on:
- **Requirement first.** Is there a written, reviewed requirement for what you're building? If not, that's a SWE.1 gap before you type a line.
- **Trace as you go.** Link your design element to its requirement, your code to its design, your test to its requirement — *while* you create them, not reconstructed later. Broken traceability is the #1 finding.
- **Review and record.** Get your requirement/design/code reviewed, and make sure the review leaves evidence (a record, comments, an approval). An unrecorded review didn't happen, as far as an assessor is concerned.
- **Baseline and version.** Everything under configuration management (SUP.8): your specs, design, code, tests. You should be able to rebuild any past version.
- **Change nothing silently.** A change to a requirement or interface goes through change management (SUP.10) and its impact is traced. 
- **Log problems properly.** Defects go into problem resolution (SUP.9) with status, not fixed quietly.
- **Keep the plan honest.** If your task slips, the project plan (MAN.3) should reflect it — plans that don't track reality hurt CL2.

Do these habitually and CL2 evidence exists automatically. Skip them and no amount of pre-assessment cleanup will convincingly fake it.

## 2. Work products you personally touch
Mapping the abstract "output work products" to real files you create (per V-level):
- SWE.1 → a software requirements specification + its traceability to system requirements.
- SWE.2 → software architecture (component/interface design) + traceability to SW requirements.
- SWE.3 → detailed design + source code + traceability to architecture.
- SWE.4 → unit test specs, results, and coverage; unit review records.
- SWE.5 → integration test specs and results.
- SWE.6 → software qualification/verification test specs and results vs. SW requirements.
- Across all → review records, change requests, problem reports, baselines.

Notice how much of it is *test and trace*, not just code. In an ASPICE project the code is maybe a third of what you're accountable for.

## 3. Tools you'll meet
ASPICE work is tool-supported (though tools don't confer capability — process does):
- **Requirements management:** IBM DOORS / DOORS Next, Polarion, Jama, codeBeamer — hold requirements and, crucially, the traceability links.
- **Configuration/version control:** Git, SVN, plus baselining/CM tooling.
- **Change & problem management:** Jira, Polarion, ClearQuest — change requests and defect tracking.
- **Test management:** Polarion, Jama, vTESTstudio/CANoe for execution, coverage tools.
- **ALM suites** (Polarion, codeBeamer) try to hold requirements, changes, tests, and traceability in one linked model — which is exactly what ASPICE traceability wants.

The recurring theme: the tools exist mainly to *maintain the links* between work products, because those links are what assessments scrutinize.

## 4. Preparing for an assessment (without panic)
If you keep the daily habits, preparation is light. Otherwise:
- **Gap analysis** first — an internal self-assessment against the PAM to find weaknesses early.
- **Fix the systemic gaps** (traceability, review evidence, CM), not just the sampled items — assessors sample, so patching a few examples doesn't help.
- **Prepare people, not just paper** — engineers are interviewed and must be able to explain how they work. Capability is demonstrated by the team living the process, not by a binder.
- **Keep evidence current** — evidence assembled retroactively is obvious to an experienced assessor and undermines credibility.

## 5. The mindset that makes it bearable
ASPICE feels like overhead when treated as a checklist bolted onto "real work." It feels natural when you internalize *why* each habit exists (mostly: so mistakes are caught early and anyone can understand and safely change the system later). The traceability that an assessor loves is the same traceability that lets *you* answer "if I change this, what breaks?" at 2am before a release. Good process and good engineering are, mostly, the same habits — the assessment just checks you actually have them.

## 6. Connection to your other workspaces
- The **AUTOSAR methodology** (system → SWC → RTE → BSW → generate) is the SYS/SWE engineering flow ASPICE assesses. The AUTOSAR "ECU extract → configure → generate" steps are SWE.2/SWE.3 work products.
- **MISRA C** compliance (Embedded C workspace) is evidence for SWE.3/SWE.4 (coding standards, unit verification).
- The **BSW config scripting** validation-in-CI you built is exactly the kind of automated evidence that supports SUP.1 (QA) and SWE.4/SWE.6 — a linter gate is a recorded, repeatable check.
- **ISO 26262** (next section) runs its safety lifecycle *through* these same processes.

## Self-check
1. List the daily habits that generate CL2 evidence as a by-product.
2. Roughly what fraction of an ASPICE engineer's accountable work products is code versus test/trace?
3. What is the recurring purpose of the tool categories used in ASPICE projects?
4. Why doesn't patching only the sampled items help before an assessment?
5. Give the mindset that reconciles ASPICE discipline with good engineering, in one sentence.
