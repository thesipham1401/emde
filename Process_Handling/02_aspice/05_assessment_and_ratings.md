# ASPICE 05 — Assessment & the Rating Scale

## 1. The N/P/L/F rating scale
Every process attribute is rated on a four-point scale (from ISO/IEC 33020) by how fully it's achieved:

| Rating | Meaning | Achievement |
|--------|---------|-------------|
| **N** | Not achieved | 0 – 15% |
| **P** | Partially achieved | >15 – 50% |
| **L** | Largely achieved | >50 – 85% |
| **F** | Fully achieved | >85 – 100% |

A finer split (**P-, P+, L-, L+**) is allowed for more granular results. The percentage bands are the standard anchor points — worth memorizing, because "largely" vs "fully" is exactly the line between hitting and missing a capability target.

## 2. How ratings roll up to a capability level
A process reaches a capability level only if:
- **all process attributes up to and including that level** are rated **L (Largely)** or **F (Fully)**, and
- **all attributes of *lower* levels** are rated **F (Fully)**.

So to be **CL2**, a process needs PA 1.1 = **F** and PA 2.1, PA 2.2 each **L or F**. To be **CL3**, it needs PA 1.1, PA 2.1, PA 2.2 all **F** and PA 3.1, PA 3.2 each **L or F**. The rule is strict and cumulative: one PA rated P at a lower level caps the whole process below that level, no matter how good the higher attributes look. This "weakest link" behaviour is why a single neglected area (say, poor configuration management, PA 2.2) can hold an otherwise strong process at CL1.

## 3. What an assessment actually is
An ASPICE assessment is a structured examination of a real project by qualified assessors:
- **Assessors** are certified through **intacs** (Provisional / Competent / Principal levels). A formal assessment is led by a Competent or Principal assessor. ASPICE 4.0 required assessors to take an upgrade course to assess against the 4.0 model.
- **Method:** the assessor samples work products and interviews the engineers who produced them, against the PAM's base practices, generic practices, and expected work products. Evidence is examined, not taken on trust — "show me the reviewed, baselined requirements spec and its traceability."
- **Types:** internal/first-party (self-assessment for improvement), second-party (an OEM assessing its supplier — the common commercial case), third-party (an independent body).
- **Output:** a **capability profile** (level per process), a list of **strengths and weaknesses / findings**, and usually an **improvement plan** for gaps.

## 4. The role of evidence and sampling
Assessors don't read everything; they **sample**. They pick a few representative features or components and follow them end-to-end: is this requirement traced to a design, to code, to a unit test, to an integration test? Was each artifact reviewed and baselined? Because they sample, you can't fake it selectively — the process has to be genuinely lived across the project, since any item might be the one pulled. This is the mechanism that makes "do it properly every day" the only workable strategy.

## 5. Common findings (where projects lose points)
The same weaknesses recur across assessments — knowing them tells you where to focus:
- **Traceability gaps** — requirements without tests, code without a requirement, broken links after changes. The single most common engineering-process finding.
- **Consistency gaps** — the design says one thing, the code does another, the test checks a third.
- **Reviews not recorded** — reviews happened but left no evidence, or weren't done at all.
- **Weak configuration/change management** — items not baselined, changes not controlled, no reproducible builds. Caps many processes at CL1→CL2.
- **Plans that don't match reality** — a project plan that isn't tracked or updated (hurts PA 2.1).
- **Bidirectional traceability only one-way** — you can go requirement→test but not test→requirement.

Almost all of these are *evidence and discipline* problems, not capability-of-engineers problems — which is the whole point of process assessment.

## 6. What a result looks like
A typical outcome statement: *"For the assessed scope, SYS.2, SWE.1–SWE.3 achieved CL3; SWE.4–SWE.6, MAN.3, SUP.8 achieved CL2; MAN.5 achieved CL1 (PA 2.1 rated P: risk register not maintained). Improvement actions defined for MAN.5 and SWE.6 traceability."* That mix — mostly at target, a couple of gaps with concrete actions — is normal; assessments drive improvement rather than hand out a pass/fail stamp.

## Self-check
1. Give the four ratings, their names, and their percentage bands.
2. State the exact rule for a process to reach CL2 and CL3 in terms of PA ratings.
3. Why can one PA rated "P" at a low level cap an otherwise strong process?
4. What does an assessor actually do — method, sampling, and output?
5. List four of the most common findings, and note what they have in common.
