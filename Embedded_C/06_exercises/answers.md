# Exercise Answers & Explanations

> Attempt first. The explanations matter more than the one-liners.

## Set A — Types, sizes & memory layout
**A1.** `int` has only a *minimum* width (16 bits); it's 2 bytes on AVR, 4 on ARM. A register field needs an exact, known width. Use `<stdint.h>` fixed-width types (`uint32_t` etc.).

**A2.** **True.** Both operands promote to `int` before the addition, so the expression evaluates as `300 > 255`. Only assigning back to a `uint8_t` truncates (to 44). This is why the comparison and the stored value disagree.

**A3.** `y == 0xFF00`. `x` promotes to `int` (`0x000000FF`), `~` gives `0xFFFFFF00`, and the conversion to `uint16_t` keeps the low 16 bits: `0xFF00`. Fix: `(uint16_t)~(uint16_t)x`, or do the complement at the intended width.

**A4.** (a) `.bss` — 1 KB RAM, 0 Flash. (b) `.data` — 1 KB RAM **and** 1 KB Flash. (c) `.rodata` — 0 RAM, 1 KB Flash. Marking tables `const` is often the cheapest RAM saving available.

**A5.** `.data` holds initialized globals: the initial values must survive power-off, so they live in Flash, and the working (writable) copy lives in RAM. Startup code copies Flash→RAM. `.bss` is all zeros, so there's nothing to store — startup just zeroes the RAM.

**A6.** `memcpy(&v, &buf[1], sizeof v);`. The cast version `*(uint32_t*)&buf[1]` is wrong twice: (1) offset 1 is **misaligned** — a hard fault on Cortex-M0; (2) accessing `uint8_t` storage through a `uint32_t*` violates **strict aliasing** (UB, miscompiles at `-O2`).

**A7.** On x86 GCC plain `char` is signed; on ARM GCC it is **unsigned**. Code doing `char c = buf[i]; if (c < 0)` behaves differently after porting. Always write `int8_t`/`uint8_t` when the signedness matters.

**A8.**
```c
out[0]=(uint8_t)(v>>24); out[1]=(uint8_t)(v>>16);
out[2]=(uint8_t)(v>>8);  out[3]=(uint8_t)(v);
```
Shifts operate on the *value*, not on its memory image, so the byte order produced is defined by the code rather than by the host — identical output on big- and little-endian machines.

## Set B — Pointers & aggregates
**B1.** `const char *p` — the char is read-only, `p` may move. `char *const p` — `p` is fixed, the char is writable. `const char *const p` — both fixed. `const` binds to what's immediately left of it; if nothing is left, it binds right.

**B2.** `int16_t (*fp)(uint8_t, uint8_t);`

**B3.** An array parameter *decays* to a pointer — the size is not part of the parameter type, so `sizeof` yields the pointer size. `void f(const uint8_t *p, size_t n)` — pass the length explicitly. (`03_pointers.c` demonstrates it; GCC's `-Wsizeof-array-argument` catches the mistake.)

**B4.** `0x200C`. Pointer arithmetic scales by `sizeof(uint32_t)` = 4, so `+3` adds 12 bytes.

**B5.** `const` puts the table in `.rodata` → Flash instead of RAM, and prevents accidental modification of what are effectively code addresses (a corrupted entry means jumping to garbage).

**B6.**
```
bad:  [a][pad][pad][pad][b b b b][c][pad][pad][pad]   = 12
good: [b b b b][a][c][pad][pad]                        =  8
```
Trailing padding exists so successive array elements stay aligned.

**B7.** (1) Non-standard — `__attribute__` is a GCC/Clang extension. (2) Members may be misaligned: access becomes slower byte-wise code, and taking the address of a member yields a misaligned pointer that hard-faults on Cortex-M0 when dereferenced.

**B8.** A **tag** recording which member is currently valid. The compiler can't check it because all members share the same storage — reading the wrong one is type-correct C, just semantically meaningless.

**B9.** Bit allocation order (LSB- vs MSB-first), whether storage units are straddled, alignment/padding, and the signedness of a plain `int` bitfield. Since two compilers may lay out the same declaration differently, bitfields can't reliably describe a fixed hardware register map.

**B10.** `reg = (reg & ~CTRL_MODE_Msk) | ((2UL << CTRL_MODE_Pos) & CTRL_MODE_Msk);` — the trailing `& Msk` stops an oversized value from corrupting neighbouring fields.

## Set C — Bit manipulation & UB
**C1.** `reg |= BIT(5);` / `reg &= ~BIT(5);` / `reg ^= BIT(5);` / `if ((reg & BIT(5)) != 0UL)`.

**C2.** `1` is `int`; `1 << 31` shifts into the sign bit → UB. `1UL` is unsigned, where the bit pattern is defined. Other shift UB: shift count ≥ the type's width, and negative shift counts.

**C3.** `reg = (reg & ~MSK) | ((v << POS) & MSK);` The trailing mask guards against `v` being larger than the field, which would otherwise overwrite adjacent bits.

**C4.** `|=` **reads** the register first. Other pending flags read back as 1 and get written back as 1 — which, on a W1C register, *clears* them. An interrupt event you never handled disappears silently. Correct: `SR = BIT(3);` — write only the bit you mean to clear. (`05_bit_ops.c` and `07_register_sim.c` both demonstrate the lost flag.)

**C5.** Clears the lowest set bit. Uses: iterating over set bits, and `popcount` (loop once per set bit).

**C6.** Unsigned overflow is **defined** (wraps modulo 2ⁿ). Signed overflow is **UB** — the compiler may assume `x + 1 > x`, which can turn a bounded loop into an infinite one. Use unsigned for counters, sizes, masks, and tick arithmetic.

**C7.** `if ((uint32_t)(now - start) >= timeout)`. The naive `now >= start + timeout` breaks when `start + timeout` overflows past the wrap point; the subtraction form wraps correctly because unsigned arithmetic is modular.

**C8.** `i = i++ + 1` and `a[i] = i++` — unsequenced multiple modification. `*(float*)&n` — strict aliasing. `memcpy` with overlapping regions — UB (use `memmove`). `s[0]='X'` on a string literal — modifying a literal.

**C9.** UBSan reports: signed integer overflow (`INT_MAX + 1`), left shift of 1 by 31 into an `int` sign bit, and an out-of-bounds array index (`arr[4]` on `int[4]`). Line numbers are printed with the diagnostic.

## Set D — Bare metal
**D1.** Guarantees: every source-level read/write produces an actual memory access (no caching in a register, no elision, no reordering *relative to other volatile accesses*). Does not guarantee: atomicity, ordering versus non-volatile accesses or CPU/bus reordering, cache coherency across cores, or thread/ISR safety.

**D2.** `count++` is load-modify-store — three operations. An ISR firing between the load and the store has its update overwritten. Fixes: (1) short critical section with PRIMASK save/restore; (2) atomic primitives (`atomic_fetch_add`, or LDREX/STREX); (3) redesign to single-writer so no RMW is shared.

**D3.** Because the critical section may be **nested**. `__enable_irq()` unconditionally re-enables, so an inner section would re-enable interrupts while an outer one still expects them disabled. Saving and restoring preserves the caller's state.

**D4.** Tearing is reading a multi-word value while a writer is midway through updating it, yielding a mix of old and new — a value that never existed. At risk on a 32-bit MCU: anything larger than a word (`uint64_t`, multi-field structs). Mitigations: a critical section, or the double-read/seqlock retry pattern.

**D5.** (1) enable the peripheral clock, (2) configure pins/mux, (3) configure the peripheral while disabled, (4) enable interrupts (peripheral + NVIC), (5) enable the peripheral. Most common cause of a dead peripheral: **the clock is still gated**, so register writes silently do nothing.

**D6.** Member offsets must match the hardware map exactly; an undeclared gap shifts every subsequent register to the wrong address. Verify with `_Static_assert(offsetof(T, REG) == 0xNN, "...")` — free, at compile time. (`07_register_sim.c` includes these assertions.)

**D7.** `BSRR` is a **single atomic write** — no read, so it cannot race with an ISR. `ODR |= BIT(5)` is a read-modify-write and can lose a concurrent change to another pin in the same port.

**D8.** Single writer per index means neither side can lose the other's update, so no lock is needed. Power-of-two size lets the wrap be a cheap mask (`& (SIZE-1)`) instead of a modulo. The barrier goes **between writing the data and advancing the index**, so the consumer can never see an index that exposes data not yet written.

**D9.** With `head == tail` meaning empty, a completely full buffer would also have `head == tail` — indistinguishable. Sacrificing one slot keeps the two states distinct. (Alternative: keep a separate count, which then needs protection.)

**D10.** Reset → the core reads the initial SP from 0x0 and the reset vector from 0x4 → `Reset_Handler` **copies `.data` from Flash to RAM** and **zeroes `.bss`**, then calls `main()`. Both jobs are necessary because globals are not magically initialized — that loop *is* the initialization; skip it and every initialized global holds garbage.

**D11.** `.data` has a **run address (VMA)** in RAM and a **load address (LMA)** in Flash, expressed with `AT(...)`/`LOADADDR()`. Startup takes the *address* of `_sdata` because linker symbols have no value — the linker places the *symbol itself* at the interesting address, so `&_sdata` is the boundary you want.

**D12.** Stack painting (fill with a pattern, scan for the high-water mark); `-fstack-usage` plus call-graph analysis; an MPU guard region below the stack that faults on overflow. (Also: a filled guard band checked periodically.)

**D13.** Vector-table entries are **weak aliases** to `Default_Handler`. A misspelled handler is simply a new, unrelated function; the weak default is never overridden, so the interrupt silently goes to an infinite loop. No compiler or linker error is produced.

**D14.** Fragmentation; non-deterministic (unbounded) timing; allocation failure at an unacceptable moment; and unverifiability — you can't statically prove worst-case memory use. Static replacements: fixed-size block pool with a free list, caller-provides-storage, opaque handle over a static instance array (and init-only arena allocation).

## Set E — MISRA & defensive coding
**E1.** Violations planted in `09_misra_fixme.c`:
- `bad_contains_nonzero`: `int` instead of fixed-width (Dir 4.6); missing braces (15.6); non-Boolean condition `if (data[i])` (14.4); multiple exits (15.5, advisory); **off-by-one** `i <= len`; parameter not `const` (8.13); no NULL check.
- `bad_scale`: signed/unsigned mixing (10.4); implicit narrowing to `uint8_t` (10.3); missing `U` suffix (7.2); precedence not parenthesized (12.1); silent wraparound instead of saturation.
- `bad_state_name`: no `default` clause (16.4); relies on returns rather than a well-formed switch (16.3 in the general case).
- `BAD_MAX`: unparenthesized macro parameters (20.7); function-like macro where a function suffices (4.9); **double evaluation** of arguments.
- `bad_transmit`: return value ignored (17.7); **uninitialized variable read** (9.1, UB); unbounded polling in the general pattern (Dir 4.1).

**E2.** `if (ptr != NULL)` · `while (count != 0U)` · `uint8_t c = (uint8_t)(a + b);` · `if ((x & MASK) != 0U)`

**E3.** Mandatory, Required, Advisory. **Mandatory** permits no deviation. A deviation record must state the rule, the specific instance, why compliance is impractical, the risk, the mitigation, and carry review/approval.

**E4.** A **Directive** can't be checked from source alone and needs process evidence (Dir 1.1: document implementation-defined behavior). A **Rule** is checkable from the code (Rule 14.4: controlling expressions must be essentially Boolean).

**E5.** It constrains C's implicit conversions, which silently change values and signedness. Violating: `uint8_t c = a + b;` (implicit narrowing) or `if (u32 > i32)` (mixed signedness). Fixes: explicit cast at the narrowing point; make both operands the same essential type deliberately.

**E6.** Recursion's depth — and therefore stack usage — cannot be bounded by static analysis, so worst-case RAM can't be proven. Unbounded stack growth is a hard fault waiting to happen.

**E7.** Rule 15.7. It forces you to *consider and document* the residual case rather than falling through silently; in safety code the final `else` is often where corruption is detected.

**E8.** Typically Rule 11.4 (pointer↔integer, unavoidable for memory-mapped registers), 11.6 (`void*` conversions for callback context), and 21.3 (dynamic memory, if an RTOS demands it). Manage by **isolating** the violations into a small hardware-abstraction layer with a documented, approved deviation, keeping the rest of the codebase clean.

**E9.** Because memory corruption, a single-event upset, or a bug elsewhere can put the variable in a state the enum doesn't define. The `default:` is the detector that routes to a safe state — it's reachable precisely when something has already gone wrong.

**E10.**
```c
uint32_t timeout = TIMEOUT_CYCLES;
while (((UART->SR & TXE) == 0U) && (timeout > 0U)) { timeout--; }
if (timeout == 0U) { return ERR_TIMEOUT; }
```

**E11.** A hung *task* still gets petted as long as the loop itself spins, so the watchdog proves nothing about application health. Correct: each critical task sets its own check-in bit; a supervisor pets the watchdog only when **all** required bits are set, then clears them. (Same idea as AUTOSAR WdgM alive supervision.) Never pet from a free-running timer ISR.

**E12.** Put the **physical system** into a safe condition first — outputs off, actuators neutral — *then* log the fault and decide on recovery. Bookkeeping before safing wastes the time that matters.

## Set F — Debug & optimization
**F1.** (1) Is it running at all (toggle a GPIO)? (2) Halt in the debugger — where's the PC? (3) Verify the clock/PLL config. (4) Verify peripheral clock gating. (5) Check stack and RAM usage.

**F2.** The CPU stacks R0–R3, R12, LR, PC, xPSR on entry; the faulting PC is at **offset 6** in that frame (`sp[6]`). Recover the stack pointer with `tst lr,#4` (MSP vs PSP), then `arm-none-eabi-addr2line -e firmware.elf <PC>` gives file:line.

**F3.** **NOCP** = coprocessor absent — the classic "used the FPU without enabling it." **PRECISERR** means the bus fault is precise and **BFAR** holds a valid faulting address (MMFAR for MemManage, gated by MMARVALID).

**F4.** A race with an ISR (fix: watchpoint / RAM trace buffer / review the sharing discipline); stack overflow (fix: painting, `-fstack-usage`, MPU guard); an uninitialized variable or UB exposed by optimization (fix: host build under `-fsanitize=undefined,address`). A missing `volatile` is a fourth common cause.

**F5.** `printf` is slow, non-reentrant, may block, and perturbs the timing you're trying to observe — often making the bug disappear. A RAM trace buffer is a few cycles and non-blocking:
```c
static volatile uint32_t trace[64]; static volatile uint8_t ti;
#define TRACE(x) do { trace[ti] = (uint32_t)(x); ti = (uint8_t)((ti+1U) & 63U); } while (0)
```
Read it in the debugger after the fault.

**F6.** Optimization doesn't create bugs, it **reveals** latent ones — missing `volatile`, UB, aliasing violations. Code validated only at `-O0` is untested against the compiler settings you actually ship.

**F7.** (1) `-ffunction-sections -fdata-sections -Wl,--gc-sections`; (2) eliminate full `printf`/float formatting (newlib-nano or a custom formatter); (3) `const`-qualify all constant tables so they leave RAM — plus `-Os` and `-flto`.

**F8.** It moves the table from `.data` (RAM **and** Flash) to `.rodata` (Flash only). **RAM** is usually the scarcer resource on an MCU.

**F9.** Missing `volatile`; undefined behavior (signed overflow, strict aliasing, uninitialized reads); reliance on a delay loop or on evaluation order that optimization changes.

**F10.** **Sleeping** — using `__WFI()` so the core is idle most of the time, with interrupt-driven rather than polled I/O. "Race to idle" (run fast, then sleep) usually beats running slowly.

**F11.** ASan reports a **stack-buffer-overflow**: a write to index 7 of a 4-byte `uint8_t` array, with the faulting address, the offending line, and a full stack trace. UBSan additionally flags the out-of-bounds index.

## Set G — Synthesis (model answers)
**G1.**
```c
int32_t uart_send(const uint8_t *data, size_t len)
{
    int32_t err = ERR_OK;

    if ((data == NULL) || (len == 0U)) { return ERR_PARAM; }

    for (size_t i = 0U; (i < len) && (err == ERR_OK); i++)
    {
        uint32_t timeout = UART_TIMEOUT_CYCLES;
        while (((UART->SR & SR_TXE_Msk) == 0U) && (timeout > 0U)) { timeout--; }
        if (timeout == 0U) { err = ERR_TIMEOUT; }
        else               { UART->DR = data[i]; }
    }
    return err;
}
```
Note: `const` input, sized length, validated parameters, bounded wait, single exit, explicit comparisons.

**G2.** SPSC ring buffer, power-of-two size. At 115200 baud ≈ 11.5 KB/s ≈ one byte per 87 µs; size it for the worst-case latency between main-loop drains (e.g. 256 bytes covers ~22 ms) plus margin. `head` written only by the ISR, `tail` only by main, both `volatile`. `__DMB()` between writing the byte and advancing `head`. On overrun: drop the byte and increment a `volatile` overrun counter that the application reports — never block in the ISR, and never silently discard without recording it.

**G3.** In order: (1) `const`-qualify every lookup table to move it out of RAM; (2) find the biggest `.bss`/`.data` symbols with `nm --size-sort -S` and shrink oversized buffers to measured worst case; (3) reduce stack reservation after measuring the true high-water mark; (4) shrink types where a `uint32_t` array only needs `uint16_t`; (5) drop any heap; (6) share/overlay buffers whose lifetimes don't overlap. Measure after each step.

**G4.** Add a fault handler that captures the stacked PC/LR, CFSR/HFSR, and BFAR/MMFAR into a `.noinit` RAM region that survives reset; log it after reboot. Add a RAM trace buffer around suspect paths. Check stack high-water mark with painting. Review every ISR-shared variable against the six-point checklist. Run all host-testable logic under UBSan/ASan. Add an MPU guard below the stack so overflow faults immediately rather than corrupting silently. Correlate occurrences with load to identify which subsystem is involved.

**G5.** `volatile` tells the *compiler* not to optimize away accesses; it says nothing about what the *CPU* does between instructions. `volatile uint32_t count; count++;` still compiles to load, add, store. If an ISR does `count += 10` between the load and the store, that update is silently overwritten — the value is simply wrong, and no amount of `volatile` changes it. You need a critical section, an atomic operation, or a single-writer design.
