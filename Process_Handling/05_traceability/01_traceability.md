# Traceability 01 — The Thing Assessments Are Won and Lost On

Traceability is the connective tissue of the whole V-model, and the single most-scrutinized topic in an ASPICE assessment. If you master one operational skill from this workspace, make it this.

## 1. What traceability is
**Traceability** is the set of documented links between related work products across the lifecycle, so you can follow any item to its sources and its consequences. Concretely: a stakeholder need links to a system requirement, which links to a software requirement, which links to an architectural element, which links to detailed design and code, which links to the tests that verify it.

```
Stakeholder need
   ↕ (SYS.1 ↔ SYS.5)
System requirement ───────────────► System test
   ↕ (SYS.2 ↔ SYS.4/5)
Software requirement ─────────────► SW qualification test (SWE.6)
   ↕ (SWE.1 ↔ SWE.6)
Software architecture ────────────► SW integration test (SWE.5)
   ↕ (SWE.2 ↔ SWE.5)
Detailed design / unit ───────────► Unit test (SWE.4)
   ↕ (SWE.3 ↔ SWE.4)
Source code
```
Vertical links = decomposition (why does this exist / what does it break into). Horizontal links = verification (what proves this is correct).

## 2. Bidirectional — both directions, genuinely
ASPICE (and ISO 26262) require **bidirectional** traceability: you must be able to navigate *both ways*.
- **Forward (top-down):** need → requirement → design → code → test. Answers "is everything implemented and tested?" and "what realizes this requirement?"
- **Backward (bottom-up):** test → requirement, code → design → requirement → need. Answers "why does this code exist?" and "what requirement does this test serve?"

A very common finding is **one-way traceability** — the tool shows requirement→test but not test→requirement, or nobody can explain what a given test verifies. "Bidirectional" is not automatic; the links must resolve both ways and be complete.

## 3. Consistency — traceability's twin
Traceability says the *links* exist; **consistency** says the *linked things agree in content*. A requirement that traces to a design which contradicts it is traced but inconsistent. Assessors check both: is there a link, *and* does the design actually satisfy the requirement, does the test actually verify what the requirement states? ASPICE's engineering base practices explicitly pair "establish traceability" with "ensure consistency." Broken consistency (design says A, code does B, test checks C) is as damaging as a missing link.

## 4. Coverage — the questions traceability answers
Good traceability lets you answer, mechanically, the questions that matter:
- **Requirements coverage:** does every requirement trace down to design/code *and* across to at least one test? A requirement with no test is unverified.
- **Test coverage (backward):** does every test trace to a requirement? A test tracing to nothing is either dead or hiding an undocumented requirement.
- **Orphans:** code with no requirement (why is it there? possible unrequested functionality — a real safety concern), requirements with no implementation (unbuilt), tests with no requirement.
- **Impact analysis:** if this requirement changes, which designs, code, and tests are affected? Without traceability this is guesswork; with it, it's a query.

The impact-analysis use is the one that benefits *you* directly, not just the assessor — it's the same "if I change this, what breaks?" question the AUTOSAR config diff and the Embedded-C header dependencies answered in your other workspaces.

## 5. Why changes are where traceability dies
Traceability is easy to create once and hard to keep true. The killer is **change**: a requirement is updated but its downstream design/code/test links aren't revisited, so the trace now points to stale or contradictory items. This is why:
- traceability must be maintained *as part of* change management (SUP.10), not periodically "fixed up";
- Definition of Done (Agile) and change-impact procedures both include "update traceability";
- assessors probe recently-changed items specifically, because that's where links rot.

A trace matrix that was perfect at project start and never maintained is worse than useless — it lies convincingly.

## 6. How it's actually done
- **Requirements/ALM tools** (DOORS/DOORS Next, Polarion, Jama, codeBeamer) hold requirements as linkable objects and store the trace links as first-class data, generating coverage/trace reports on demand.
- **Trace matrices** — tables mapping requirements to tests (and to design), showing gaps. Historically in spreadsheets; now generated from the ALM tool.
- **Link discipline** — every requirement gets a stable ID; design elements, code modules, and tests reference those IDs; the tool (or a script) verifies every link resolves both ways.
- **Automated checks** — CI can verify that every requirement has a linked test and every test a requirement, failing the build on orphans. (This is the process-level analogue of the ARXML validator you built — a linter for traceability.)

## 7. The interview-ready statement
*"Traceability is the bidirectional, consistent linking of work products across the V — need → system requirement → software requirement → architecture → design → code → test — maintained through change management. It lets you prove every requirement is implemented and verified, find orphans, and do impact analysis. It's the most-assessed part of ASPICE because it's the evidence that the process was actually followed, and it's usually where projects lose points — through one-way links, inconsistency, or links left stale after a change."*

## Self-check
1. Draw the traceability chain from stakeholder need to unit test, marking vertical vs. horizontal links.
2. What does "bidirectional" require, and what's the common one-way failure?
3. Distinguish traceability from consistency, with an example of traced-but-inconsistent.
4. What four coverage questions does traceability answer, and which one helps *you* most?
5. Why is change the main threat to traceability, and what practices keep it true?
