# Core 06 — Undefined Behavior & the Behavior Categories

## 1. The four categories
| Category | Meaning | Example |
|----------|---------|---------|
| **Undefined (UB)** | No requirements at all. Anything may happen, including "works fine until `-O2`". | Signed overflow, out-of-bounds access, null deref |
| **Unspecified** | Several behaviors allowed, compiler needn't document or be consistent | Order of evaluation of function arguments |
| **Implementation-defined** | Compiler must choose *and document* | `sizeof(int)`, signedness of plain `char`, `>>` on negative values |
| **Locally unspecified / well-defined** | Fully specified | Unsigned overflow wraps modulo 2ⁿ |

Safety standards care about all four: UB must be eliminated, and implementation-defined behavior must be *documented and justified* (MISRA Dir 1.1).

## 2. Why UB is worse than a crash
The optimizer assumes UB never happens and deletes code accordingly.
```c
int f(int *p) {
    int v = *p;              /* compiler now assumes p != NULL... */
    if (p == NULL) return 0; /* ...so it deletes this check entirely */
    return v;
}
```
This is why "it worked in debug, it fails at `-O2`" is the classic UB signature. The bug was always there; optimization exposed it.

## 3. The UB list you must recognize on sight
**Arithmetic**
```c
int x = INT_MAX; x++;            /* signed overflow — UB (unsigned wraps, signed does not) */
int y = x / 0;                   /* division by zero — UB */
int z = 1 << 31;                 /* shifting into the sign bit — UB */
int w = x << 32;                 /* shift >= width — UB */
int n = INT_MIN / -1;            /* overflow — UB */
```
**Memory**
```c
int a[10]; a[10] = 0;            /* out of bounds — UB */
int *p; *p = 1;                  /* uninitialized pointer — UB */
free(p); *p = 1;                 /* use after free — UB */
int *f(void){int x=0; return &x;}/* dangling — UB */
*(float*)&some_int;              /* strict aliasing — UB */
memcpy(d, s, n);                 /* overlapping regions — UB (use memmove) */
```
**Sequencing**
```c
i = i++ + 1;                     /* multiple unsequenced modifications — UB */
a[i] = i++;                      /* UB */
f(i++, i++);                     /* UB */
```
**Other**
```c
/* falling off the end of a non-void function */
/* modifying a string literal:  char *s = "abc"; s[0]='X';  */
/* passing the wrong type to a variadic function (printf %d with a long) */
```

## 4. Signed vs unsigned overflow — the practical rule
- **Unsigned** overflow is *defined*: wraps modulo 2ⁿ. Safe to rely on.
- **Signed** overflow is *UB*. The compiler may assume `x + 1 > x` always.

Consequence — this loop can become infinite at `-O2`:
```c
for (int i = 1; i > 0; i += i) { ... }   /* compiler assumes i never overflows */
```
**Use unsigned types for counters, sizes, bitmasks, and anything that may wrap.** For timer tick arithmetic, unsigned wraparound is exactly what you want:
```c
/* correct even across a 32-bit tick wrap */
if ((uint32_t)(now - start) >= timeout) { ... }
```
Never write `if (now >= start + timeout)` — that breaks at wrap.

## 5. Implementation-defined items to pin down per project
- Size of `int`, `long`, pointers.
- Signedness of plain `char`.
- `>>` on a negative signed value (arithmetic vs logical shift — usually arithmetic).
- Conversion of an out-of-range value to a signed type.
- Struct padding and bitfield allocation order.
- Behavior of `%` with negative operands (C99: truncates toward zero).

Document these in a project "compiler assumptions" note — MISRA requires it, and it makes porting tractable.

## 6. Finding UB — tooling
```bash
# Warnings: turn them up and treat them as errors
gcc -std=c99 -Wall -Wextra -Wpedantic -Wconversion -Wshadow \
    -Wstrict-prototypes -Wcast-align -Werror  file.c

# Sanitizers (host builds/unit tests — not on target)
gcc -fsanitize=undefined,address -g file.c && ./a.out

# Static analysis
gcc -fanalyzer file.c
cppcheck --enable=all --std=c99 file.c
clang-tidy file.c --
```
`-fsanitize=undefined` catches signed overflow, bad shifts, misaligned access, and OOB at runtime. Run your host-side unit tests under it — that's the highest-value habit in this file. `code/06_ub_demos.c` demonstrates several UB cases you can trigger under UBSan.

## 7. Defensive habits that prevent whole UB classes
- Initialize every variable at declaration.
- Use unsigned types for anything that counts or wraps.
- Bounds-check every array index derived from input.
- Never index with a signed value that could be negative.
- Prefer `memmove` unless you *know* buffers don't overlap.
- Give every `switch` a `default`; end every `if/else if` chain with `else`.
- Compile clean at `-Wall -Wextra -Wconversion`, and keep it clean.

## Self-check
1. Difference between undefined, unspecified, and implementation-defined — one example each.
2. Why can UB cause `-O2` to delete a null check?
3. Is `unsigned` overflow UB? Is `signed`? What follows for loop counters?
4. Write the wrap-safe way to test a timeout against a 32-bit tick.
5. Name three tools/flags that find UB and what each catches.
