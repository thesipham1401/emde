# Debug 02 — Optimization: Speed, Size & Power

## 1. Measure first
Never optimize on intuition. Establish where the cost actually is:
- **Speed:** toggle a GPIO around the region and measure with a scope/logic analyzer; or read a cycle counter (`DWT->CYCCNT` on Cortex-M3+); or sample the PC in a timer ISR for a poor man's profiler.
- **Size:** `arm-none-eabi-size`, the `.map` file, and `nm --size-sort -S` to find the biggest symbols.

Optimize the top item, re-measure, repeat. Most "slow" firmware has one dominant cost — often a `printf`, a division, or a busy-wait.

## 2. Compiler flags
| Flag | Effect |
|------|--------|
| `-O0` | No optimization. Debuggable, slow, large. |
| `-O1`/`-O2` | Standard optimization. `-O2` is the usual production choice. |
| `-O3` | Aggressive (more inlining/unrolling) — may *increase* size |
| `-Os` | Optimize for size — common default in flash-constrained firmware |
| `-Oz` | Even smaller (Clang / newer GCC) |
| `-Og` | Optimize but stay debuggable — good default during development |
| `-flto` | Link-time optimization: cross-file inlining and dead-code elimination. Big wins; can expose latent UB |
| `-ffunction-sections -fdata-sections` + `-Wl,--gc-sections` | Strip unused functions/data — usually the largest easy size win |

**Always test at your production optimization level.** Code that works at `-O0` and fails at `-O2` has UB or a missing `volatile` — the optimizer didn't break it, it revealed it.

## 3. Size reduction, in order of payoff
1. **`--gc-sections`** — removes unreferenced code/data. Often tens of percent.
2. **Avoid `printf`/`scanf`** — full `printf` with float support can be 10–20 KB. Use a minimal implementation, `-u _printf_float` control, `--specs=nano.specs` with newlib-nano, or a custom formatter.
3. **`const` everything constant** — moves tables from RAM to Flash (RAM is usually the scarcer resource).
4. **`-Os` / `-Oz`**.
5. **Kill floating point** where possible — soft-float libraries are big and slow. Use fixed-point.
6. **Deduplicate** — factor repeated code; check the map for surprise inclusions (a stray `sprintf` pulls in the whole formatter).
7. **`-flto`**.
8. **Shrink lookup tables** — smaller types, or compute instead of storing.

## 4. Speed techniques that matter on MCUs
```c
/* Avoid division and modulo — expensive or emulated in software on many MCUs */
x / 8U        →  x >> 3U          /* only valid for unsigned, power-of-two */
x % 8U        →  x & 7U           /* same caveat */

/* Fixed point instead of float (Q16.16 here) */
int32_t a = (int32_t)(1.5 * 65536);      /* 1.5 in Q16.16 */
int32_t r = (int32_t)(((int64_t)a * b) >> 16);

/* Lookup table instead of computation, when Flash is cheaper than cycles */
static const uint8_t sine_tbl[256] = { ... };   /* const → Flash */
```
Other levers:
- **Keep hot data in fast RAM** (TCM/CCM where available); keep hot code out of slow external Flash.
- **Use DMA** instead of CPU copies for bulk transfers — it's usually the single biggest throughput win.
- **Interrupt-driven, not polled**, so the CPU can sleep.
- **Align data** to avoid multi-cycle unaligned access.
- **Prefer `uint32_t` locals on 32-bit cores** — smaller types can force masking instructions after every operation.
- **Let the compiler do it.** Hand-unrolling and manual "clever" tricks usually lose to `-O2` and hurt readability. Verify with `objdump -d` before believing any micro-optimization.

## 5. Power optimization (often the real requirement)
On battery devices, energy dominates:
- **Sleep aggressively.** `__WFI()` in the idle loop; the CPU should be asleep most of the time. Use `__DSB()` before sleeping so pending writes complete.
- **Race to idle:** finishing fast at a high clock then sleeping often beats running slowly.
- **Clock-gate unused peripherals**; lower the system clock when idle.
- **Avoid busy-wait delays** — they burn full power doing nothing. Use a timer interrupt.
- **Watch pin leakage:** floating inputs and pull-ups on the wrong pins cost real current.
- Measure with a current probe or a power profiler — the same "measure first" rule applies.

## 6. Things that break under optimization
| Symptom | Cause |
|---------|-------|
| Loop polling a register never exits | Missing `volatile` |
| Variable shared with ISR reads stale | Missing `volatile` |
| Delay loop optimized away | Empty loop with no side effects — use a proper timer |
| Works at `-O0`, fails at `-O2` | UB (signed overflow, aliasing, uninitialized) |
| Struct written to hardware has wrong layout | Padding/alignment assumptions |
| `-flto` build fails or misbehaves | Latent UB, or a symbol relied on not being inlined |

`memset`/`memcpy` on `volatile` objects is another trap — those functions don't respect `volatile` semantics; write registers explicitly.

## 7. Discipline
1. Make it **correct**.
2. Make it **clear**.
3. **Measure**.
4. Optimize only the measured hotspot.
5. **Re-measure** and re-test — including at the production optimization level.

Readable code that meets its timing budget beats clever code that nobody can safely modify. In safety-critical work, clarity *is* a requirement, not a preference.

## Self-check
1. Why must you test at production optimization level rather than `-O0`?
2. Give the three highest-payoff flash-size reductions.
3. Why replace `x % 8` with `x & 7`, and what's the precondition?
4. What does `const` on a lookup table save, and which resource is usually scarcer?
5. Name three causes of "works at -O0, fails at -O2."
6. What's the single biggest lever for power consumption?
