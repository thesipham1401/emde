# Lifecycle 01 — Why Process Exists

## 1. The problem process solves
A software development *process* is the agreed answer to "who does what, in what order, producing what evidence, checked how?" On a hobby project you don't need one — you hold it all in your head. On a car program with 100+ engineers across an OEM and several suppliers, building software that can kill people if it's wrong, "hold it in your head" fails catastrophically. Process exists to make development:

- **Repeatable** — the next project doesn't rediscover everything.
- **Predictable** — you can estimate, plan, and track progress against a plan.
- **Verifiable** — you can show, with evidence, that the product meets its requirements.
- **Traceable** — every line of code connects back to a requirement and forward to a test.
- **Auditable** — a third party (OEM, assessor, regulator) can confirm you did what you claim.

The last two are what make automotive different from most software. It is not enough to build the right thing; you must be able to *prove* you built it correctly, months or years later, to someone who wasn't there.

## 2. Why automotive is process-heavy
Three forces converge:
- **Safety.** A braking or steering fault can be fatal. ISO 26262 makes a rigorous safety lifecycle mandatory for safety-relevant functions.
- **Liability and regulation.** When something fails in the field, the development record is legal evidence. Type approval and, increasingly, cybersecurity regulation (UNECE R155/R156) require demonstrable process.
- **The supply chain.** An OEM integrates software from many Tier-1 suppliers. It cannot inspect every line, so it assesses each supplier's *process* instead — via Automotive SPICE — and only awards business to those who demonstrate capability. Process maturity is a commercial gate, not just an engineering nicety.

So in automotive, "the process" isn't bureaucracy layered on top of the real work — it *is* part of the deliverable. A perfectly working ECU with no traceability, no reviews, and no test records can still lose the contract.

## 3. The three things this workspace ties together
Real automotive projects run three overlapping frameworks at once, and beginners conflate them. Keep them distinct:

| Framework | Question it answers | Nature |
|-----------|--------------------|--------|
| **Lifecycle model** (Waterfall, V-model, Agile) | In what *order* and *shape* do we do the work? | A development approach |
| **Automotive SPICE** | How *capable and disciplined* is our process, and can we prove it? | An assessment framework |
| **ISO 26262** | How do we develop *safety*-relevant parts so they're acceptably safe? | A safety standard/lifecycle |

A single project might use a **V-model shape**, be **assessed by ASPICE** at Capability Level 3, and follow the **ISO 26262 safety lifecycle** for its ASIL-rated functions. They are not alternatives to each other — they stack. Much of the confusion in this topic comes from treating them as competing choices when they are complementary layers.

## 4. Process vs. bureaucracy — the real tension
Good process reduces risk and rework; bad process adds cost without value. The difference:
- **Good:** a requirement review that catches an ambiguity before 10 engineers implement it three different ways.
- **Bad:** a document nobody reads, updated only to satisfy an audit checkbox.

The whole point of *tailoring* (choosing how much process a given project needs, by its ASIL and complexity) is to keep the value and cut the waste. Agile-in-automotive (Phase 5) is largely an attempt to get the discipline ASPICE wants without the heaviness Waterfall implied. Understanding *why* each activity exists is what lets you tell signal from ceremony — which is exactly what a good engineer, and a good assessor, does.

## 5. What "following the process" actually means day to day
For a working engineer it comes down to habits:
- Write down requirements before coding; get them reviewed.
- Trace your code and tests back to those requirements.
- Record your reviews, decisions, and test results as you go — not reconstructed at the end.
- Manage changes (nothing changes silently) and configuration (you can rebuild any past version).
- Keep the safety argument current if your work is safety-relevant.

Everything in the rest of this workspace is detail on those habits and the frameworks that formalize them.

## Self-check
1. Give the five things a process makes development, and why the last two matter most in automotive.
2. Why does an OEM assess a supplier's *process* rather than inspecting all its code?
3. Distinguish a lifecycle model, Automotive SPICE, and ISO 26262 — what question does each answer?
4. Are those three alternatives or layers? Give an example project using all three.
5. What separates valuable process from bureaucracy, and what mechanism keeps process proportionate?
