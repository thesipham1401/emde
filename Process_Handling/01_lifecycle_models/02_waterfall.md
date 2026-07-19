# Lifecycle 02 — The Waterfall Model

## 1. The shape
Waterfall is the original, sequential lifecycle: each phase completes and is signed off before the next begins, and the output of one phase is the input to the next — like water flowing down a series of steps.

```
Requirements
     └──► Design
             └──► Implementation
                     └──► Verification (test)
                             └──► Maintenance
```
The defining property is **phase-gating**: you don't start design until requirements are done and approved, you don't code until design is approved, and so on. Each gate produces a baselined document.

## 2. Where it came from
The sequential model was described by Winston Royce in 1970 — though, famously, Royce presented the pure sequential form as a *straw man* and immediately argued for iteration and feedback. The rigid, no-feedback caricature that got named "waterfall" is partly a misreading of his paper. Worth knowing, because interviewers sometimes probe it.

## 3. Strengths
- **Simple and disciplined.** Clear phases, clear deliverables, easy to manage and to explain to non-engineers.
- **Documentation-driven.** Each phase leaves a baselined artifact — exactly the auditable evidence automotive needs.
- **Works when requirements are stable and well-understood.** If you truly know what to build up front and it won't change, doing it in order is efficient.
- **Good for fixed-scope, fixed-contract work** where the deliverable is defined before work starts.

## 4. Weaknesses
- **No early feedback.** Integration and test come last, so fundamental mistakes (a wrong requirement, an infeasible architecture) surface late, when they're most expensive to fix. The cost-of-change curve rises steeply across the phases.
- **Assumes stable requirements.** Real requirements change; pure Waterfall has no graceful way to absorb that mid-stream.
- **Big-bang integration.** Everything comes together at the end — the riskiest possible moment to discover the pieces don't fit.
- **Late working software.** The customer sees nothing runnable until near the end.

## 5. Waterfall in modern automotive
Nobody runs *pure* Waterfall on a serious program anymore, but its DNA is everywhere:
- The **V-model** (next file) is Waterfall bent into a V so that verification is planned alongside each definition phase — it keeps the phase discipline while fixing the "test comes last" flaw.
- **Phase gates / milestones** (an OEM's quality gates, sample builds A/B/C) are Waterfall-style checkpoints, even on otherwise iterative projects.
- **Documentation baselines** at each stage are inherited directly from Waterfall thinking.

So the honest framing: Waterfall is the ancestor. Its sequential discipline and document baselines are valuable and survive; its lack of feedback and late integration are the flaws that every later model exists to fix.

## 6. When sequential *is* the right call
Even today, a strongly sequential approach fits when:
- requirements are genuinely fixed and understood (e.g. implementing a fully-specified standard or a well-defined hardware interface),
- the work is small and low-risk enough that iteration overhead isn't worth it,
- a contract or regulator demands defined, signed-off phase deliverables.

The skill is recognizing that most real work *doesn't* meet those conditions — which is why the field moved to the V-model and iterative approaches.

## Self-check
1. What is the defining property of Waterfall, and what does each gate produce?
2. What's the historical irony about Royce's 1970 paper?
3. Give two genuine strengths and the single most damaging weakness.
4. How does the V-model inherit from Waterfall while fixing its worst flaw?
5. Name two conditions under which a sequential approach is still appropriate.
