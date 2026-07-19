# Embedded C Exercises

Attempt from memory first, then check `answers.md`. Where a program is listed, **build and run it** — several exercises ask you to predict output before seeing it.

```bash
cd code
make run          # build and run everything
make ub           # sanitizer builds of the UB/fault demos
make strict       # syntax-check with -Wconversion etc.
```

---

## Set A — Types, sizes & memory layout (Phase 1)
Program: `code/01_sizes_and_layout.c`, `code/02_endianness.c`

A1. Why is `int` a poor choice for a hardware register variable? What do you use instead?
A2. `uint8_t a = 200, b = 100;` — is `(a + b) > 255` true or false? Explain via integer promotion.
A3. `uint8_t x = 0xFF; uint16_t y = ~x;` — what is `y`, and why isn't it `0x0000`?
A4. Which section does each land in, and what does each cost in Flash and RAM?
   (a) `uint8_t buf[1024];` (b) `uint8_t t[1024] = {1,2};` (c) `const uint8_t r[1024] = {1,2};`
A5. Why does `.data` consume both Flash and RAM, while `.bss` consumes only RAM?
A6. Give the safe, portable way to read a `uint32_t` from `buf[1]` in a byte array. Why is the pointer-cast version wrong on two counts?
A7. Predict, then verify: on your machine, is plain `char` signed or unsigned? Why does this matter when porting to ARM?
A8. Write `store_be32()` from memory. Why does shift-based serialization work on any host?

## Set B — Pointers & aggregates (Phase 2)
Program: `code/03_pointers.c`, `code/04_struct_packing.c`

B1. Read aloud and explain: `const char *p`, `char *const p`, `const char *const p`.
B2. Declare: a pointer to a function taking `(uint8_t, uint8_t)` and returning `int16_t`.
B3. Why can't a function compute the length of an array it receives as a parameter? What's the fix?
B4. `uint32_t *p = (uint32_t*)0x2000; p += 3;` — what address?
B5. Why should a function-pointer dispatch table be declared `const`?
B6. `struct {uint8_t a; uint32_t b; uint8_t c;}` is 12 bytes; reordered it's 8. Draw both layouts with padding.
B7. Give two costs of `__attribute__((packed))`.
B8. What must always accompany a union, and why can't the compiler check it for you?
B9. List three implementation-defined aspects of bitfields. Why does that rule them out for register maps?
B10. Rewrite `reg.bits.mode = 2;` using explicit mask and shift, including the overflow guard.

## Set C — Bit manipulation & UB (Phase 3)
Program: `code/05_bit_ops.c`, `code/06_ub_demos.c`

C1. Write set / clear / toggle / test for bit 5 of `uint32_t reg`.
C2. Why `1UL << 31` and not `1 << 31`? Name the other shift-related UB.
C3. Write the safe read-modify-write for a multi-bit field. What does the trailing mask protect against?
C4. Why is `SR |= BIT(3);` wrong for a write-1-to-clear status register? What happens to an unhandled flag?
C5. What does `x &= (x - 1)` do? Give a use.
C6. Is unsigned overflow UB? Is signed? What follows for loop counters and tick arithmetic?
C7. Write the wrap-safe 32-bit timeout comparison and explain why the naive form fails.
C8. Identify the UB in each: `i = i++ + 1;` · `a[i] = i++;` · `*(float*)&n` · `memcpy(p, p+1, 4)` · `char *s = "ab"; s[0]='X';`
C9. Build `make ub` and run `./06_ub_demos_bad`. Which three defects does UBSan report, and at which lines?

## Set D — Bare metal (Phase 4)
Program: `code/07_register_sim.c`, `code/08_ring_buffer.c`

D1. State one thing `volatile` guarantees and three it does not.
D2. Why is `count++` unsafe with an ISR even when `count` is `volatile`? Give three different fixes.
D3. Why save and restore PRIMASK rather than calling `__enable_irq()` at the end of a critical section?
D4. What is tearing? Which variable types are at risk on a 32-bit MCU, and what are two mitigations?
D5. List the five steps of peripheral bring-up in order. What is the single most common reason a peripheral appears dead?
D6. Why must reserved gaps be declared in a register-overlay struct? How do you verify the layout at compile time?
D7. Why is `GPIOA->BSRR = BIT(5)` preferable to `GPIOA->ODR |= BIT(5)`?
D8. In an SPSC ring buffer: why does each index have exactly one writer, why must the size be a power of two, and where does the barrier go and why?
D9. Why does the ring buffer hold only `SIZE-1` elements?
D10. Walk from reset vector to `main()`. What two jobs must startup code do, and why is each necessary?
D11. Explain VMA vs LMA for `.data`. Why does startup code take the *address* of `_sdata` rather than its value?
D12. Name three ways to detect or prevent stack overflow.
D13. Why is a misspelled `TIM2_IRQHandler` a silent failure? What mechanism causes it?
D14. Give four reasons `malloc` is banned in safety-critical embedded code, and three static patterns that replace it.

## Set E — MISRA & defensive coding (Phase 5)
Program: `code/09_misra_fixme.c`

E1. For each `bad_*` function in `09_misra_fixme.c`, list every violation you can find **before** reading the comments. Then compare with the `good_*` version.
E2. Rewrite compliantly: `if (ptr)` · `while (count)` · `uint8_t c = a + b;` · `if (x & MASK)`
E3. Name the three MISRA categories. Which permits no deviation? What must a deviation record contain?
E4. Difference between a Directive and a Rule — one example of each.
E5. What is the Essential Type Model trying to prevent? Give a violating expression and its fix.
E6. Why is recursion banned outright (Rule 17.2)?
E7. Which rule requires `else` on an `if/else if` chain, and what's the safety rationale?
E8. Name three rules that bare-metal register code must typically deviate from, and the recommended way to manage those deviations.
E9. Why is a `default:` clause not dead code in safety-critical software?
E10. Rewrite this defensively: `while ((UART->SR & TXE) == 0U) { }`
E11. What's wrong with petting the watchdog at the top of the main loop? Sketch a correct scheme.
E12. When entering a safe state, what must happen first, and why?

## Set F — Debug & optimization (Phase 6)
Program: `code/10_hardfault_patterns.c`

F1. List your first five checks when a board misbehaves.
F2. After a Cortex-M hard fault, where is the faulting PC, and how do you turn it into a file and line?
F3. Which CFSR bit indicates FPU-used-without-enabling? Which one means BFAR holds a valid address?
F4. Name three causes of a Heisenbug (a bug that vanishes when you add a `printf`) and the right tool for each.
F5. Why is a RAM trace buffer usually better than `printf` debugging? Write the 4-line macro.
F6. Why must you test at production optimization level, not just `-O0`?
F7. Give the three highest-payoff ways to reduce flash usage.
F8. What does `const` on a lookup table save, and which resource is usually scarcer on an MCU?
F9. Name three causes of "works at `-O0`, fails at `-O2`."
F10. What is the single biggest lever for power consumption on a battery device?
F11. Build `make ub` and run `./10_hardfault_patterns_bad`. What exactly does AddressSanitizer report?

## Set G — Synthesis
G1. Write a complete, MISRA-friendly driver function `int32_t uart_send(const uint8_t *data, size_t len)` with parameter validation, a bounded wait, and error codes.
G2. Design an ISR-to-main data path for a UART receiving at 115200 baud. Specify the buffer type and size, which variables are `volatile`, where barriers go, and what happens on overrun.
G3. You have 20 KB RAM and are 3 KB over. List, in order, what you'd change and why.
G4. A board hard-faults roughly once an hour under load. Write your diagnostic plan.
G5. Explain to a new colleague why `volatile` is not a substitute for a critical section, using a concrete example.

---

## Mini-projects (high value)
1. **Fixed-point math library** — Q16.16 add/sub/mul/div with saturation, plus host unit tests. No floats anywhere.
2. **Static state machine** — table-driven, using a `const` array of function pointers; unit-test every transition including invalid ones.
3. **Byte-level protocol codec** — framing, escaping, CRC-16, endian-safe serialization. Test round-trips and fuzz with random input under ASan/UBSan.
4. **Stack painting** — fill a region with `0xDEADBEEF`, run a workload, scan for the high-water mark, report it.
5. **On hardware** (if you get a board): blink an LED using only register writes (no HAL) → UART TX → timer interrupt → ring-buffered UART RX in an ISR. That sequence exercises nearly everything in this workspace.
