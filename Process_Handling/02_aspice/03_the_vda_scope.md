# ASPICE 03 — Assessment Scope & the VDA Scope

## 1. Why scope exists
The full process model has 30-plus processes. Assessing all of them, at depth, on every project would be impractical and mostly pointless — a project that buys no sub-components doesn't need ACQ processes assessed. So every assessment fixes a **scope**: the specific set of processes examined, and the target capability level for each. Scope is agreed before the assessment starts, driven by what the OEM requires and what's relevant to the project.

## 2. The classic VDA scope (ASPICE 3.1 era)
Under 3.1, OEMs converged on a common **VDA scope** of 16 processes — the set considered essential for a software-developing supplier. It's worth knowing because a huge amount of deployed work was assessed against exactly this list:

**Engineering (11):** SYS.1, SYS.2, SYS.3, SYS.4, SYS.5, SWE.1, SWE.2, SWE.3, SWE.4, SWE.5, SWE.6
**Supporting (3):** SUP.1 (QA), SUP.8 (Configuration Management), SUP.9 (Problem Resolution), SUP.10 (Change Request Management) — commonly all four
**Management (1–2):** MAN.3 (Project Management), MAN.5 (Risk Management)
**Acquisition/Supply:** ACQ.4 (Supplier Monitoring), SPL.2 (Product Release)

(Different sources count "16" slightly differently depending on whether all four SUP processes and MAN.5 are included; the *idea* — engineering V plus the project/support spine plus supplier/release — is what matters.)

The shape is memorable: **the whole engineering V, plus the disciplines that hold a project together (plan, QA, configuration, problems, changes), plus the two supply-chain touchpoints (monitor sub-suppliers, release to customer).**

## 3. What changed in ASPICE 4.0
Version 4.0 revised the assessment scope and introduced a new **basic scope**. Key differences to be aware of:
- **Engineering broadened.** With HWE (hardware) and MLE (machine learning) added as process groups, the assessable engineering scope can now cover the whole mechatronic/AI system, not just software. A project including custom hardware or an ML component can have those processes in scope.
- **Validation added.** VAL.1 (Validation) is a distinct process, formalizing the top of the V (does the product meet real-world needs, not just its spec).
- **Consolidation.** Several legacy processes were removed and others added/renamed; the total set was rebalanced (~10 removed, ~10 added).
- **Scope philosophy.** Rather than a single fixed 16-process list, 4.0 frames a basic scope plus extensions, chosen by what the project actually contains.

For an engineer, the practical takeaway: the engineering backbone (SYS.1–5, SWE.1–6) is stable across versions; what's new in 4.0 is *breadth* (hardware, ML, validation) and cleaner scoping.

## 4. Target capability levels — what OEMs demand
Scope isn't only *which* processes but *to what level*:
- Most OEMs require **Capability Level 2** on the scoped processes as a baseline for awarding business.
- Many require **Capability Level 3** on the core engineering and management processes for higher-stakes or safety-relevant programs.
- **Capability Level 1** alone (you do the work but don't manage or standardize it) is generally *not* sufficient to win automotive business — it's the floor, not the target.

So a typical demand reads: "VDA-scope processes at CL2, core engineering at CL3." A supplier's assessment produces a capability profile showing where it actually lands against that.

## 5. What "in scope" means for your evidence
If SWE.1 is in scope at CL2, an assessor will, for a sampled set of your work:
- confirm you performed SWE.1's base practices (CL1) — software requirements exist, are analysed, are traced;
- confirm CL2 process attributes — the work was *planned and tracked*, and the *work products were managed* (reviewed, version-controlled, baselined).
They do this by sampling real artifacts and interviewing the people who produced them. Which is why "the process" lives or dies on your everyday habits, not on a binder assembled the week before the assessment.

## 6. Interview-ready summary
If asked "what's the ASPICE scope on a typical project?": *the engineering V (SYS.1–5, SWE.1–6) plus the project spine (MAN.3, SUP.1, SUP.8, SUP.9, SUP.10) plus supplier monitoring and product release (ACQ.4, SPL.2) — the 3.1 "VDA scope" of ~16 processes — usually targeted at Capability Level 2, with core engineering at Level 3. ASPICE 4.0 broadens this to include hardware (HWE), machine learning (MLE), and a dedicated validation process (VAL.1).*

## Self-check
1. Why does every assessment fix a scope rather than assessing all processes?
2. Reconstruct the ~16-process VDA scope by its three functional clusters.
3. What did ASPICE 4.0 change about scope?
4. What capability level do OEMs typically require to award business, and why isn't CL1 enough?
5. If SWE.1 is in scope at CL2, what two kinds of thing does the assessor check?
