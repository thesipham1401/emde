# Validation 01 — Writing a Configuration Linter

Companion script: `07_exercises/code/07_validate.py`.

## 1. Why validate outside the tool
The config tool checks its own rules — schema conformance, parameter ranges from the definition files, some consistency. But a real project has rules the tool doesn't know:
- **Naming conventions** (`ComSignal_<Name>`, task names, ID prefixes).
- **ID and address ranges** allocated to your ECU (CAN IDs, handle IDs, memory blocks).
- **Cross-module consistency** (a Com PDU has a matching CanIf PDU; a diagnostic event maps to a real DTC).
- **Budgets** (payload fits the frame; task load fits the schedule; RAM fits the part).
- **Company/OEM guidelines** and lessons learned ("we once shipped a config where X, never again").

Encoding these as automated checks turns "someone might notice in review" into "the pipeline blocks the merge." That's the difference between a guideline and a guarantee.

## 2. The linter shape: one function per rule
`07_validate.py` uses a pattern that scales cleanly:
```python
def check_dangling_refs(root, index):
    for c in arxml.containers(root):
        for name, target, _ in arxml.refs(c):
            if arxml.resolve(index, target) is None:
                yield Finding(ERROR, "DANGLING-REF", arxml.short_name(c),
                              f"{name} -> {target}")

CHECKS = [check_dangling_refs, check_duplicate_shortnames, ...]

def validate(root):
    index = arxml.build_path_index(root)
    return [f for check in CHECKS for f in check(root, index)]
```
Each rule is a small generator of `Finding`s. Adding a project rule = writing one function and appending it to `CHECKS`. That's the whole extension model — it's the Phase 6 exercise.

## 3. Levels: ERROR vs WARN
Separate "must fix" from "should look at":
- **ERROR** — the config is wrong; fail the build. Dangling reference, duplicate short-name, parameter out of range, non-dense handle IDs.
- **WARN** — suspicious but possibly intentional; report, don't block. Naming deviation, payload near the limit, an orphan signal.

The exit code keys off errors only:
```python
return 1 if any(f.level == ERROR for f in findings) else 0
```
So warnings inform review without blocking merges, while errors stop the line. Getting this split right is what makes a linter something the team keeps, rather than disables.

## 4. The rules in the sample linter
The seven checks in `07_validate.py`, and the class of bug each catches:
| Check | Catches |
|-------|---------|
| `DANGLING-REF` | a reference whose target was renamed or deleted |
| `DUPLICATE-NAME` | two containers sharing an identity path (breaks references + generation) |
| `SIZE-RANGE` | a `ComBitSize` outside 1..64 (bad transcription) |
| `HANDLE-IDS` | non-dense/duplicate handle IDs (generated arrays index by them) |
| `PAYLOAD-OVERFLOW` | a signal past bit 63 of a classic CAN frame |
| `NAMING` | a container off the project convention |
| `ORPHAN-SIGNAL` | a signal mapped to no PDU (never transmitted) |

Run against the *valid* sample it reports nothing; against the *variant* (with three planted defects) it flags exactly the dangling reference, the duplicate name, and the out-of-range size, and exits non-zero. That "clean passes, defective fails, exit code reflects it" behaviour is the contract a CI gate depends on.

## 5. Good findings are actionable
A finding must tell the engineer *what*, *where*, and ideally *how to fix*:
```
[ERROR] DANGLING-REF   ComSignal_OilPressure: ComSignalIPduRef -> /ActiveEcuC/Com/ComConfig/ComIPdu_DoesNotExist (target does not exist)
```
That names the offending container, the rule, and the exact broken path. Compare with a useless "validation failed." A linter people trust is one whose messages point straight at the fix.

## 6. Validate the spec *and* the config
Two places to check, both valuable:
- **Spec validation** (in `05_generate.py`) — catch bad *input* before generating anything. Cheapest possible point.
- **Config validation** (`07_validate.py`) — catch bad *output*, whether hand-authored or generated, before it reaches the build.
Belt and suspenders: the generator refuses bad specs, and the linter independently re-checks the resulting config. A defect has to slip past both.

## Self-check
1. Give three project rules a config tool typically doesn't enforce.
2. What's the one-function-per-rule pattern, and why does it scale?
3. How do ERROR and WARN differ, and how does the exit code use them?
4. What three properties make a finding actionable?
5. Why validate both the spec and the generated config rather than just one?
