# Safety Lifecycle 02 — The Safety V and How It Meets ASPICE

## 1. ISO 26262 is also a V
The ISO 26262 development lifecycle has the same V shape as ASPICE — decomposition down the left, integration and verification up the right — but its content is *safety*. Roughly:

```
 Item definition, HARA, Safety Goals (concept)
   \                                              /
   Functional Safety Concept ───► Safety validation (vehicle level)
     \                                          /
   Technical Safety Concept ──► System safety integration & test
       \  (system, Part 4)                    /
     HW safety reqs / SW safety reqs ──► HW/SW safety verification
         \  (Parts 5 & 6)                   /
       HW & SW safety design ──► unit/integration verification
              \                          /
               Implementation with safety mechanisms
```

Each left-side safety artifact (safety goal → functional safety concept → technical safety requirements → software safety requirements → safety design) has a right-side verification that it was correctly realized, culminating in **safety validation** at vehicle level (does the item actually achieve its safety goals in the real vehicle?).

## 2. Two V's, one project — the crucial mental model
On a real safety-relevant program you don't run a separate "safety project." The **safety V overlays the development V**: the same requirements, architecture, code, and tests carry *both* functional content (ASPICE's concern) and safety content (ISO 26262's concern).

```
        ASPICE development V                 ISO 26262 safety V
        SYS.2 system requirements   <—————>  system + safety requirements (with ASIL)
        SWE.1 software requirements  <—————>  software safety requirements
        SWE.2 architecture           <—————>  safety architecture, FFI, ASIL decomposition
        SWE.3 design + code          <—————>  safety mechanisms, MISRA, coding measures
        SWE.4/5/6 verification       <—————>  safety verification, coverage per ASIL
        SYS.5 / VAL.1                <—————>  safety validation, safety case
```

Practically: a requirement in your requirements tool carries an **ASIL attribute**; a review is both an ASPICE work-product review and (for safety items) an ISO 26262 confirmation review; a unit test contributes to both SWE.4 evidence and safety verification coverage. The artifacts are shared; the two frameworks impose different *acceptance criteria* on them.

## 3. How they differ in what they demand
| Aspect | ASPICE | ISO 26262 |
|--------|--------|-----------|
| Core question | Is the process capable & disciplined? | Is the item acceptably safe? |
| Unit of grading | Capability Level (0–5) per process | ASIL (QM–D) per safety requirement |
| What scales the rigour | Target capability level | ASIL |
| Key output | Capability profile | Safety case |
| Nature | Assessment framework | Safety standard / lifecycle |
| Traceability | Required for process capability | Required for the safety argument |

They reinforce each other: ASPICE's traceability and configuration discipline are exactly what a safety case needs as evidence, and ISO 26262's rigour produces the kind of well-managed work products ASPICE rewards. A team strong in one is usually strong in the other — but a project can be ASPICE CL3 and still have a safety gap, or safety-diligent but process-messy, which is why both are assessed.

## 4. ASIL as the rigour dial
The single most useful integration point: **ASIL tailors how much of everything you apply.** Higher ASIL means, across the same V:
- more thorough analyses (FMEA, FTA, DFA — Part 9),
- stricter coding rules and more of the MISRA/coverage measures (Part 6 tables specify methods "recommended"/"highly recommended" per ASIL),
- more verification (e.g. MC/DC coverage highly recommended at ASIL D),
- more **independence** of reviewers/confirmers,
- often redundancy and ASIL decomposition in the architecture.

So when someone asks "how much process do we need here?", the honest answer is usually "what's the ASIL?" — it sets the dial for both the safety work and, indirectly, the depth of the engineering evidence.

## 5. Confirmation measures and independence
ISO 26262 adds an independent-oversight layer on top of ordinary reviews, scaled by ASIL:
- **Confirmation reviews** — independent review of key safety work products.
- **Functional safety audit** — checks the *process* was followed (note the overlap with ASPICE's concern).
- **Functional safety assessment** — judges whether the item *achieves* functional safety, feeding the safety case.
The required *independence* of the people doing these rises with ASIL (from "different person" up to "different department/organization"). This is a place where safety and process assessment visibly intersect — the functional-safety audit is essentially asking an ASPICE-like question about the safety lifecycle.

## 6. The takeaway picture
One project, one set of engineering work products, **two overlaid V's**: the ASPICE V grades process capability; the ISO 26262 V builds the safety case. **ASIL** sets how much rigour; **capability level** sets how disciplined. Traceability serves both. The technical safety mechanisms are the AUTOSAR/Embedded-C material you already know. Hold that and you can place almost any automotive process question correctly.

## Self-check
1. Sketch the ISO 26262 V and name what sits at the top-left and top-right.
2. Explain "two V's, one project" — what's shared and what differs?
3. Give three concrete ways higher ASIL changes what you do on the same V.
4. Contrast ASPICE and ISO 26262 on: core question, grading unit, rigour driver, key output.
5. What are the three confirmation measures, and what scales their required independence?
