# MISRA 01 — What MISRA C Is and How Compliance Works

## 1. What it is
**MISRA C** is a set of coding guidelines for using C in critical systems, published by the MISRA consortium (originally the Motor Industry Software Reliability Association). It restricts C to a safer subset by banning constructs that are undefined, unspecified, implementation-defined, or simply error-prone.

It is not a style guide about brace placement — it is about *eliminating classes of defect*.

**Version history:**
- MISRA C:1998 → C:2004 → **MISRA C:2012** (the big restructure: added Directives, rationale, decidability, and the Essential Type Model)
- **MISRA C:2023** — third edition, second revision (April 2023): consolidated C:2012 plus Amendments 1–4 and Technical Corrigenda into one document; supports C90, C99, C11, C18.
- **MISRA C:2025** — the current version, a less substantive update building on C:2023 with policy changes and new guidelines.

Many production projects still cite **MISRA C:2012** because certification artifacts were built against it. Know the lineage; check which edition your project mandates.

Related: **MISRA C++:2023** for C++, and AUTOSAR C++14 guidelines (now merged into the MISRA C++ effort).

## 2. Directives vs Rules
- **Directives (Dir)** — guidance where compliance can't be checked from source alone; needs process/documentation. *Example: Dir 1.1 — all implementation-defined behavior must be documented and understood. Dir 4.1 — run-time failures shall be minimized.*
- **Rules** — checkable from the source code itself. *Example: Rule 14.4 — the controlling expression of an `if` shall have essentially Boolean type.*

## 3. Categories — what you may and may not deviate from
| Category | Meaning | Deviation allowed? |
|----------|---------|--------------------|
| **Mandatory** | Must always be met | **No** — never |
| **Required** | Must be met | Yes, with a formal, documented, approved deviation |
| **Advisory** | Recommended | Yes, deviations still ought to be recorded |

A **deviation record** states the rule, the specific instance, why compliance is impractical, what the risk is, and what mitigates it — reviewed and signed off. "The tool complained so we suppressed it" is not a deviation.

## 4. Decidable vs undecidable
- **Decidable** — a tool can always determine compliance (e.g. "no `goto`").
- **Undecidable** — cannot be determined in general (e.g. "no use of uninitialized values" across all paths). Tools approximate, producing false positives/negatives.

Further split by analysis scope: **Single Translation Unit** vs **System** (whole-program). System-level rules need a tool that sees the entire build.

## 5. Compliance in practice
1. **Adopt an edition** and record it in the project plan.
2. **Write a compliance matrix** — every guideline mapped to how it's enforced (which tool, which check, or manual review).
3. **Configure a certified static analyser**: LDRA, Polyspace (MathWorks), PC-lint Plus, Parasoft C/C++test, Coverity, Helix QAC, Cppcheck (partial, free), clang-tidy (partial, free).
4. **Run it in CI** on every commit — MISRA debt is far cheaper to prevent than to retrofit.
5. **Record deviations** formally with approval.
6. **Produce a compliance summary** as a certification artifact.

Compliance is claimed against the *project*, not the tool. A tool helps; it doesn't confer compliance.

## 6. The Essential Type Model (the conceptual core of C:2012+)
C's implicit conversions are the source of many defects, so MISRA overlays its own type system. Every expression has an **essential type category**: Boolean, character, enum, signed, unsigned, floating.

Rules then forbid mixing categories inappropriately:
```c
uint8_t  a = 10U;
int8_t   b = -5;
if (a > b) { }          /* mixing essentially-signed and essentially-unsigned — violation */

uint32_t x = 5U;
if (x) { }              /* Rule 14.4: controlling expression must be essentially Boolean */
if (x != 0U) { }        /* compliant */

uint8_t c = a + b;      /* implicit narrowing of the int result — violation */
uint8_t d = (uint8_t)(a + (uint8_t)b);   /* explicit intent */
```
Practical effect: **be explicit**. Compare against zero rather than relying on truthiness, cast deliberately, don't mix signedness, and suffix unsigned literals with `U`.

## 7. What MISRA gives you even outside a safety project
Most rules are just good embedded practice: no UB, no implicit conversions, single exit points where it helps, bounded loops, no recursion, no dynamic memory. Adopting a subset voluntarily makes ordinary firmware measurably more robust. Start with the rules in the next file.

## Self-check
1. Difference between a Directive and a Rule; give an example of each.
2. Name the three categories; which permits no deviation?
3. What must a deviation record contain?
4. What is the Essential Type Model trying to prevent?
5. Rewrite `if (x)` and `uint8_t c = a + b;` to be MISRA-friendly.
