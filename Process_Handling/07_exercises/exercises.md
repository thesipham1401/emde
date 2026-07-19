# Process Handling — Exercises

Answer from memory first, then check `answers.md`. This is a conceptual subject, so most exercises are "explain," "map," or "decide" — the skills you'll actually use in a project or interview. Sets F and G are interview-style.

---

## Set A — Lifecycle models
A1. Draw the V-model from memory. Label both arms and three define↔verify pairs.
A2. What is the defining property of Waterfall, and what is its single most damaging weakness?
A3. Distinguish verification from validation. Give an example of passing verification but failing validation.
A4. Distinguish iterative from incremental development, with an example of each.
A5. Why does no serious automotive program run pure Waterfall, yet Waterfall's DNA is "everywhere"? Name two survivals.
A6. Give three factors that position a project on the plan-driven ↔ adaptive spectrum.

## Set B — ASPICE model
B1. Define Automotive SPICE in one sentence. What does "SPICE" stand for?
B2. Name three things ASPICE is *not*, and the correct framework for each.
B3. List the two dimensions of ASPICE and what a single assessment result looks like.
B4. Recite SYS.1–SYS.5 and SWE.1–SWE.6 with each one's V-model role.
B5. Which support/management processes appear in nearly every scope, and why are SUP.8/9/10 singled out?
B6. Reconstruct the ~16-process VDA scope by its three functional clusters.
B7. What are the headline changes in ASPICE 4.0 vs 3.1?

## Set C — Capability & assessment
C1. Name capability levels 0–5 with a one-line meaning each.
C2. State precisely what distinguishes CL1 from CL2 from CL3.
C3. Give the N/P/L/F ratings and their percentage bands.
C4. State the exact rule for a process to achieve CL3 in terms of PA ratings.
C5. Why can a single PA rated "P" cap an otherwise strong process below target?
C6. For SWE.1 at CL2, list the concrete evidence an assessor expects beyond CL1.
C7. Why is there no single "company ASPICE level"? What is a capability profile?

## Set D — Safety lifecycle
D1. How does ISO 26262's core question differ from ASPICE's?
D2. What three factors determine ASIL, and what is the range from QM to D?
D3. Give three concrete ways a higher ASIL changes what you do on the same V.
D4. Define: safety goal, safe state, FTTI, ASIL decomposition, freedom from interference, safety case.
D5. Explain "two V's, one project." What is shared and what differs?
D6. Name the three ISO 26262 confirmation measures and what scales their required independence.

## Set E — Agile & hybrid
E1. State the four Agile Manifesto values. What does "over" mean and not mean?
E2. Give three reasons pure Agile doesn't fit safety-critical automotive.
E3. Explain how a team can run two-week sprints and still satisfy ASPICE. What is the key mechanism?
E4. Write four Definition-of-Done items for a safety-relevant user story that make the increment assessment-ready.
E5. Which activities tend to stay plan-driven and which iterate? What pulls an item toward plan-driven?
E6. What is ASPICE's stance on Agile, and how do backlog/DoD/retrospectives map to ASPICE expectations?

## Set F — Scenario questions (apply it)
F1. Your team finished a feature: code works and demos fine, but there's no written requirement and no unit test recorded. Which ASPICE processes are at risk, and what's missing for CL1 vs CL2?
F2. A requirement changes late in the project. Walk through everything that must happen for the change to be handled correctly (name the processes and the traceability impact).
F3. An assessor samples a software requirement and asks you to show its lifecycle. What must you be able to produce, end to end?
F4. A project is rated: SWE.1–3 at CL3, SWE.4–6 at CL2, MAN.5 at CL1 (PA 2.1 = P). Interpret this profile and say what improvement is needed and why MAN.5 is capped at CL1.
F5. A new function is classified ASIL D. Name five things that become more stringent versus a QM function, across both the safety and engineering work.
F6. Your company wants to "go Agile" but must keep its ASPICE CL3 and ISO 26262 compliance. Sketch a hybrid approach and justify each choice.

## Set G — Interview questions (explain crisply)
G1. "Walk me through the V-model." (Aim for 60–90 seconds.)
G2. "What's the difference between verification and validation?"
G3. "What is ASPICE and why do OEMs care about it?"
G4. "Explain capability levels. What does CL2 require that CL1 doesn't?"
G5. "How do ASPICE and ISO 26262 relate?"
G6. "How can you be Agile and still ASPICE-compliant?"
G7. "What is bidirectional traceability and why does it matter?"
G8. "What does ASIL mean and how is it determined?"

## Reflection
R1. Pick one requirement from your own experience (or invent one) and write its full traceability chain — upstream sources and downstream work products — in both the ASPICE and ISO 26262 senses. This is the Phase 6 checkpoint.
R2. Explain to an imagined junior engineer why the traceability that assessors love is the same traceability that helps them personally at 2am before a release.
