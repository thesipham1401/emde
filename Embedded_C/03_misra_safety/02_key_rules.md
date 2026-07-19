# MISRA 02 — Key Rules in Practice

A working subset of the rules you'll hit most often. Rule numbers follow MISRA C:2012/2023 numbering. This is a learning aid, not a substitute for the official document.

## Types & conversions
| Rule | Requirement | Bad → Good |
|------|-------------|-----------|
| Dir 4.6 | Use typedefs with explicit size/signedness | `int x;` → `int32_t x;` |
| 10.1 | Operands shall not be inappropriate essential types | `if (flag_u32)` → `if (flag_u32 != 0U)` |
| 10.3 | No assignment to a narrower/different essential type | `uint8_t c = a + b;` → `uint8_t c = (uint8_t)(a + b);` |
| 10.4 | Both operands of an arithmetic op shall have the same essential type category | `u32 + i32` → cast one deliberately |
| 11.3 | No cast between pointers to different object types | `(uint32_t*)byte_ptr` → use `memcpy` |
| 11.4 | Avoid conversion between pointer and integer | needed for registers → **deviate, documented** |
| 11.8 | Do not cast away `const`/`volatile` | never |
| 7.2 | Unsigned integer literals need a `U` suffix | `1 << 31` → `1UL << 31` |

## Control flow
| Rule | Requirement | Note |
|------|-------------|------|
| 14.4 | `if`/`while` controlling expression shall be essentially Boolean | `while (n)` → `while (n != 0U)` |
| 15.5 | A function should have a single point of exit at the end | **Advisory** — many projects deviate; early-return guard clauses are often clearer |
| 15.6 | Loop/selection bodies shall be compound statements (braces) | always brace, even one-liners |
| 15.7 | `if ... else if` chains shall end with `else` | forces you to consider the residual case |
| 16.1–16.7 | `switch` shall be well-formed: every clause ends with `break`, a `default` is present, no fallthrough | |
| 17.2 | No recursion (direct or indirect) | unbounded stack — banned outright |
| 14.2 | `for` loops shall be well-formed | no mutating the counter in the body |

## Functions
| Rule | Requirement |
|------|-------------|
| 8.2 | Function types shall be in prototype form with named parameters |
| 8.4 | A compatible declaration shall be visible when an object/function with external linkage is defined |
| 8.7 | Objects/functions used in only one translation unit shall be `static` |
| 8.13 | Pointer parameters should point to `const`-qualified types where possible |
| 17.7 | The return value of a non-void function shall be used — or explicitly discarded with `(void)` |
| 17.8 | A function parameter shall not be modified |

## Memory & the standard library
| Rule | Requirement |
|------|-------------|
| 21.3 | `malloc`/`calloc`/`realloc`/`free` shall not be used |
| 18.8 | Variable-length arrays shall not be used |
| 21.6 | Standard I/O (`<stdio.h>`) shall not be used in production code |
| 21.7/21.8 | `atoi`/`atof`/`abort`/`exit`/`getenv`/`system` shall not be used |
| 21.10 | Do not use `<time.h>` date/time functions |
| 18.1 | Pointer arithmetic shall stay within bounds of the same object |
| 22.x | Resources (files, streams) shall be properly managed |

## Preprocessor
| Rule | Requirement |
|------|-------------|
| 20.7 | Macro parameters shall be enclosed in parentheses |
| 20.9 | `#if` expressions shall have all identifiers defined |
| 20.10 | The `#`/`##` operators should not be used |
| 4.9 | A function should be used in preference to a function-like macro (**advisory**) |
| 2.5 | A project should not contain unused macro definitions |

## Declarations
| Rule | Requirement |
|------|-------------|
| 8.9 | An object should be defined at block scope if its identifier only appears in a single function |
| 9.1 | The value of an object with automatic storage shall not be read before it has been set |
| 5.x | Identifiers shall be distinct (within specified character limits) |
| 2.x | No unreachable code, no dead code, no unused parameters/variables |

## Worked before/after
```c
/* ---------- BEFORE: multiple violations ---------- */
int process(char *data, int len) {
    int i;
    for (i = 0; i <= len; i++)          /* off-by-one; signed index      */
        if (data[i])                    /* 14.4 non-Boolean; 15.6 braces  */
            return 1;                   /* 15.5 multiple exits            */
    return 0;
}

/* ---------- AFTER: compliant ---------- */
bool process(const uint8_t *data, size_t len)   /* const, sized, unsigned, bool */
{
    bool found = false;                          /* single exit               */
    if (data != NULL)                            /* defensive null check      */
    {
        for (size_t i = 0U; i < len; i++)        /* correct bound, unsigned   */
        {
            if (data[i] != 0U)                   /* explicit comparison       */
            {
                found = true;
                break;                           /* bounded loop exit         */
            }
        }
    }
    return found;
}
```

## Rules that clash with bare-metal reality
Some rules cannot be met when talking to hardware. These are the standard, expected deviations:
- **Rule 11.4** (pointer↔integer conversion) — unavoidable for memory-mapped registers. Deviate, and confine the casts to a single hardware-abstraction header rather than scattering them.
- **Rule 11.6** (cast to/from `void*`) — needed for generic callback context.
- **Rule 21.3** (no dynamic memory) — if an RTOS requires it, deviate with init-only allocation.
- **Dir 4.9 / Rule 4.9** (prefer functions to macros) — some register macros are clearer; advisory anyway.

The right pattern: **isolate** necessary violations into a small, well-reviewed layer with a documented deviation, so the other 99% of the codebase stays clean.

## Self-check
1. Rewrite `while (count)` and `if (ptr)` compliantly.
2. Why is recursion banned outright?
3. What does Rule 17.7 require, and how do you comply when ignoring a return value deliberately?
4. Which rule forces an `else` on an `if/else if` chain, and what's the rationale?
5. Name three rules that bare-metal register code typically must deviate from, and the recommended way to manage that.
