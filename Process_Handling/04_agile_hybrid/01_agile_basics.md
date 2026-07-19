# Agile & Hybrid 01 — Agile Basics

To understand how modern automotive teams really work, you need the Agile vocabulary — then the next file shows how it's reconciled with the V-model and ASPICE.

## 1. What Agile is
Agile is a family of **iterative, adaptive** development approaches emphasizing short cycles, working software, close collaboration, and responsiveness to change over up-front completeness. It's codified in the **Agile Manifesto (2001)** and its four value statements:

- **Individuals and interactions** over processes and tools
- **Working software** over comprehensive documentation
- **Customer collaboration** over contract negotiation
- **Responding to change** over following a plan

The manifesto is careful: "over" doesn't mean "instead of." It values the right-hand items too, but prioritizes the left when they conflict. That nuance is exactly where automotive tension lives — a domain that *needs* comprehensive documentation and plans.

## 2. Scrum in one page (the common framework)
Most "Agile" in industry means **Scrum**:
- **Sprint** — a fixed short cycle (1–4 weeks, often 2) producing a potentially shippable increment.
- **Product Backlog** — the ordered list of everything that might be built, expressed as **user stories** ("As a driver, I want… so that…").
- **Sprint Backlog** — the stories selected for the current sprint.
- **Roles:** *Product Owner* (owns the backlog and priorities), *Scrum Master* (facilitates the process, removes blockers), *Development Team* (builds it).
- **Events:** *Sprint Planning* (pick and plan the work), *Daily Scrum/Standup* (15-min sync), *Sprint Review* (demo the increment), *Sprint Retrospective* (improve the process).
- **Definition of Done (DoD)** — the agreed checklist a story must meet to count as complete. *This is the hook for automotive rigour* — see next file.

## 3. Kanban and SAFe (also common)
- **Kanban** — visualize work on a board, limit work-in-progress, optimize flow. Less prescriptive than Scrum; often used for maintenance and continuous-flow work.
- **SAFe (Scaled Agile Framework)** — a framework for coordinating *many* Agile teams on a large program, with cross-team planning ("PI planning"), which is why big automotive organizations reach for it — a car function involves dozens of teams, not one.

## 4. Why Agile appealed to automotive
The classic V/Waterfall pain points that Agile addresses:
- **Late feedback** — Agile's short cycles surface problems in weeks.
- **Poor change absorption** — priorities can shift at each sprint boundary.
- **Big-bang integration** — continuous integration replaces it.
- **Long time to working software** — every sprint yields something runnable.

For fast-moving domains (infotainment, connected services, ADAS feature iteration) these benefits are compelling, and software-defined vehicles push more of the car toward frequent, over-the-air-updatable software where Agile's cadence fits.

## 5. Why pure Agile doesn't fit automotive as-is
The friction is real and worth stating plainly:
- **"Working software over documentation"** collides with ASPICE and ISO 26262, which *require* documentation, traceability, and a safety case. You can't ship a safety function on "it demoed fine."
- **"Responding to change over following a plan"** collides with safety analyses and homologation that need stable, analysed requirements.
- **Hardware lead times** don't fit two-week sprints — you can't re-spin an ECU every sprint.
- **Assessment and audit** need defined, traceable artifacts that pure Agile deprioritizes.
- **Emergent architecture** (deciding design as you go) is risky for safety-critical systems that need up-front hazard analysis.

So automotive neither rejects Agile nor adopts it raw. It **blends** — a plan-driven, traceable, safety-oriented backbone with Agile execution inside it. That hybrid is the actual state of practice, and the subject of the next file.

## Self-check
1. State the four Agile Manifesto values, and explain what "over" does and doesn't mean.
2. Define sprint, product backlog, user story, and Definition of Done.
3. What do the Scrum roles Product Owner, Scrum Master, and Development Team do?
4. Give three reasons Agile appealed to automotive and three reasons pure Agile doesn't fit.
5. Why is "Definition of Done" the key hook for reconciling Agile with automotive rigour?
