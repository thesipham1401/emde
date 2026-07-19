# Exercise Code

Ten self-contained C programs. Everything runs on your PC — the hardware-specific
topics (registers, W1C semantics, ISR/main data sharing) are **simulated in RAM**
so you can experiment without a board.

## Build & run
```bash
make            # build all 10
make run        # build and run all 10 in sequence
make ub         # sanitizer builds of the two "break it on purpose" demos
make strict     # syntax-check with -Wconversion -Wpedantic etc.
make clean
```
Verified clean (zero warnings) with `gcc -std=c99 -Wall -Wextra -O2`. Any C99
compiler works; `clang` is fine too (`make CC=clang`).

## The programs
| File | Demonstrates | Notes |
|------|--------------|-------|
| `01_sizes_and_layout.c` | Type sizes, integer promotion traps, `.data`/`.bss`/`.rodata` cost, safe unaligned reads | Run `size ./01_sizes_and_layout` and compare the columns |
| `02_endianness.c` | Host byte order, portable shift-based serialization, byte swapping | Shows why `memcpy` onto a wire is a bug |
| `03_pointers.c` | Pointer arithmetic scaling, array decay, `const` placement, dispatch tables, opaque handles, safe type punning | |
| `04_struct_packing.c` | Padding, member ordering, packed structs, tagged unions, bitfield non-portability | Prints real `offsetof` values |
| `05_bit_ops.c` | Set/clear/toggle/test, field RMW, idioms, and the W1C hazard | **15 self-checking tests** |
| `06_ub_demos.c` | Overflow rules, wrap-safe timeouts, shift UB, aliasing, sequence points | `make ub` → UBSan reports 3 planted defects |
| `07_register_sim.c` | Memory-mapped I/O in RAM: clock gating, bring-up order, W1C, BSRR, bounded polling | `_Static_assert` guards the register layout |
| `08_ring_buffer.c` | Lock-free SPSC ring buffer with barrier placement | **16 self-checking tests** |
| `09_misra_fixme.c` | 5 exercises: broken vs compliant versions side by side | Exercise Set E — list violations before reading comments |
| `10_hardfault_patterns.c` | NULL/wild pointers, bad function pointers, misalignment, recursion, buffer overflow | `make ub` → ASan catches the planted overflow |

## Suggested order
Follow the roadmap phases: `01, 02` → `03, 04` → `05, 06` → `07, 08` → `09` → `10`.

## Get the most out of these
1. **Predict before you run.** Read the code, write down the expected output, then run it. The gaps are the lesson.
2. **Break them.** Remove a `volatile`, change a bound, reorder struct members — then rebuild and see what changes.
3. **Compare optimization levels.** `gcc -O0` vs `gcc -O2` on `06_ub_demos.c`; behavior that differs is UB.
4. **Read the assembly.** `gcc -O2 -S 05_bit_ops.c` — see what a bit operation actually costs.
5. **Run the sanitizers.** `make ub` then run both `*_bad` binaries. This is the highest-value habit in the whole workspace.

## A note on the two `#pragma GCC diagnostic` blocks
`03_pointers.c` and `10_hardfault_patterns.c` each silence one warning — in both
cases the warning is about the exact mistake being demonstrated (`sizeof` on an
array parameter; deliberate `snprintf` truncation). They're suppressed only so
the build is clean. **In your own code, those warnings are correct — listen to them.**
