# Lifecycle 03 — The V-Model

The V-model is *the* mental model of automotive development. If you internalize one diagram from this workspace, make it this one. Open `../visual/vmodel_aspice.html` alongside.

## 1. The shape and the core idea
Take Waterfall's sequence and bend it into a V. The **left arm** goes down through progressive *decomposition* (from customer needs to code). The **right arm** goes up through progressive *integration and verification* (from unit test to acceptance). The bottom is implementation. The crucial insight: **each level on the left has a matching level on the right that verifies it.**

```
 Customer / System needs ─────────────────────────► Acceptance / Validation
    \                                                        /
  System requirements ───────────────────────► System verification
      \                                                  /
   System architecture ─────────────────► Integration verification
         \                                            /
     Software requirements ─────────► Software qualification test
            \                                     /
        Software architecture ───► Integration test
               \                              /
           Detailed design ───► Unit test
                    \                  /
                     \                /
                     Implementation (code)
```

## 2. The two things the V adds over Waterfall
1. **Verification is planned when the corresponding definition is written, not at the end.** When you write the system requirements (left), you simultaneously define how you'll verify them (right, system verification). The test isn't an afterthought; it's designed with the requirement. This kills Waterfall's "test comes last" flaw.
2. **Every horizontal pair is a defined relationship.** Unit tests verify the detailed design. Integration tests verify the architecture. System verification checks the system requirements. Acceptance/validation checks that you built what the customer actually needed. Each right-side activity has a *specific* left-side counterpart it answers to.

## 3. Verification vs. validation (the classic exam question)
The V makes the distinction concrete:
- **Verification** — "did we build the product *right*?" Does the output meet its *specification*? Unit, integration, and system verification are all verification against the corresponding left-side spec.
- **Validation** — "did we build the *right* product?" Does it meet the *actual need* in the real operating context? This is the top-right of the V, against the top-left (stakeholder needs).
You can verify perfectly against a wrong requirement — that passes verification but fails validation. The V-model's top edge is exactly where that gap is caught.

## 4. Traceability: the horizontal *and* vertical links
The V only works if the links are real and maintained:
- **Vertical (left arm):** each level decomposes into the next. A system requirement traces down to one or more software requirements, which trace to design elements, which trace to code. Downward = decomposition; upward = "why does this code exist?"
- **Horizontal:** each left item traces across to the test that verifies it. A software requirement with no qualification test is an untested requirement; a test tracing to no requirement is a test with no purpose.
- **Bidirectional:** you can go requirement→test *and* test→requirement, code→requirement *and* requirement→code.

This traceability is not decoration — it's the mechanism that lets you answer "if this requirement changes, what's affected?" and "is every requirement tested?" It's also the single most-scrutinized thing in an ASPICE assessment (see `../05_traceability/`).

## 5. The V-model *is* the ASPICE engineering processes
This is the key connection for automotive. The ASPICE engineering process groups map directly onto the V (detailed in `../02_aspice/`):

| V-model level | ASPICE process |
|---------------|----------------|
| System requirements | SYS.2 System Requirements Analysis |
| System architecture | SYS.3 System Architectural Design |
| Software requirements | SWE.1 Software Requirements Analysis |
| Software architecture | SWE.2 Software Architectural Design |
| Detailed design + code | SWE.3 Software Detailed Design and Unit Construction |
| Unit verification | SWE.4 Software Unit Verification |
| SW integration verification | SWE.5 Software Component/Integration Verification |
| SW qualification | SWE.6 Software Verification |
| System integration verification | SYS.4 System Integration and Integration Verification |
| System verification | SYS.5 System Verification |
| Validation | VAL.1 Validation (added in ASPICE 4.0) |

So when someone says "we work to the V-model" in automotive, they usually mean "our engineering follows the ASPICE process structure." The V is the picture; ASPICE is the assessable formalization of it.

## 6. Strengths and limits
**Strengths:** verification designed up front; clear traceability; well-suited to safety and to assessment; maps cleanly onto both ASPICE and the ISO 26262 lifecycle (which is itself a V).

**Limits:** in its pure form it inherits Waterfall's rigidity — it assumes you can define the whole left arm before building. Real programs handle this by running the V *iteratively* (many small V's, or the "W-model" where each V-step has its own build-test loop) and by blending in Agile (Phase 5). The V is the reference structure; how you *schedule* trips down and up it is where iteration and Agile come in.

## Self-check
1. What does each left-arm level pair with on the right arm? Give three specific pairs.
2. State the two things the V adds over Waterfall.
3. Verification vs. validation — define each with the "right/right" phrasing and give an example of passing one but failing the other.
4. What three directions of traceability must the V maintain, and what question does each answer?
5. Map system requirements, software architecture, and unit verification to their ASPICE process IDs.
6. What's the V-model's main limitation, and how do real projects work around it?
