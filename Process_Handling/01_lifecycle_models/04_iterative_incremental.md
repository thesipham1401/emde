# Lifecycle 04 — Iterative & Incremental Models

Waterfall and the V are *plan-driven* and largely sequential. A second family builds the product in repeated cycles. Understanding these makes the Agile discussion (Phase 5) and the "hybrid reality" of modern automotive make sense.

## 1. Iterative vs. incremental (they're different)
The words are often used together but mean distinct things:
- **Incremental** — build the product in *slices*, each adding functionality. Deliver feature A, then A+B, then A+B+C. Each increment is a usable subset.
- **Iterative** — *refine* the product over repeated passes. Build a rough version of the whole, then improve it each cycle. Each iteration revisits and enhances what's there.

Most real approaches are **both**: each cycle adds a slice *and* refines earlier ones. The painting analogy: incremental is painting the sky, then the hills, then the trees; iterative is sketching the whole scene lightly, then adding detail everywhere each pass.

## 2. Why cycles beat one big pass
- **Early feedback.** You learn whether the architecture and requirements are right after weeks, not at final integration.
- **Risk reduction.** Tackle the riskiest parts first, in an early iteration, while there's time to react.
- **Absorbs change.** Requirements that shift between cycles are handled at the next cycle boundary rather than derailing a monolithic plan.
- **Continuous integration.** The pieces come together repeatedly, so "big-bang integration" — Waterfall's riskiest moment — never happens.

The cost: more overhead per cycle (planning, integration, test each time) and a need for strong configuration management and automation to make frequent integration cheap.

## 3. The classic iterative models (context)
- **Spiral (Boehm, 1988)** — risk-driven iteration. Each loop: determine objectives, evaluate risks (often via prototypes), develop and verify, then plan the next loop. The point is that *risk* decides what you do next. Influential in safety-critical and large-system work.
- **Rational Unified Process (RUP)** — iterative, with four phases (Inception, Elaboration, Construction, Transition) and disciplines running across them. Heavyweight but explicitly iterative; a bridge between plan-driven and Agile.
- **Incremental delivery** — plain repeated releases of growing scope, common in embedded via "sample builds."

You won't run these by name in automotive, but their idea — *repeat, learn, reduce risk* — is what modern practice inherits.

## 4. How this shows up in embedded/automotive
Automotive is more plan-driven than web software (safety, hardware lead times, and homologation force up-front definition), but iteration is everywhere in practice:
- **Sample builds (A/B/C-samples).** The ECU matures over defined builds: A-sample (early, partial function, maybe breadboard hardware), B-sample (closer to production, most functions), C-sample (production-intent). That's incremental delivery against hardware milestones.
- **Iterative trips down the V.** Rather than one giant V, teams run many small V's — each feature or each sprint is its own decompose-build-verify loop, integrated into the growing product.
- **The "W-model" idea** — each downward (definition) step is paired with its verification activity *as you go*, so testing and test-design happen throughout, not only on the way back up.
- **Model-based development** with rapid prototyping (Simulink → auto-code → hardware-in-the-loop) is inherently iterative: you refine the model over many runs.

## 5. Plan-driven vs. adaptive — the spectrum, not a war
It's tempting to frame this as Waterfall/V versus iterative/Agile, but it's a spectrum, and where a project sits depends on:
- **How stable the requirements are** — volatile → more adaptive; fixed → more plan-driven.
- **Safety and assessment demands** — higher ASIL and stricter ASPICE targets pull toward defined, traceable, plan-driven structure.
- **Hardware coupling** — long hardware lead times force up-front decisions software alone wouldn't need.

The modern automotive answer is a **hybrid**: a plan-driven V-model *backbone* (for traceability, safety, and assessment) with *iterative/Agile execution* inside it (for feedback and change). Phase 5 is entirely about how that hybrid works in practice. Getting there requires understanding both ends of the spectrum, which is why this file sits before it.

## Self-check
1. Distinguish incremental from iterative, with an example of each.
2. Give three advantages of cyclic development and its main cost.
3. What is the core idea of the Spiral model, and what drives each loop?
4. How do A/B/C sample builds embody incremental delivery?
5. Why is plan-driven vs. adaptive a spectrum rather than a binary, and what three factors position a project on it?
