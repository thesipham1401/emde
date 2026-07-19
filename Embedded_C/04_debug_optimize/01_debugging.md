# Debug 01 — Debugging Embedded C

## 1. First five steps when the board misbehaves
1. **Is it running at all?** Toggle a GPIO or LED at a known point. No blink → stuck before `main()` (clock config, startup, stack), or in a fault handler.
2. **Attach a debugger and halt.** Where is the PC? In a `HardFault_Handler`? In a `while(1)`? Waiting on a peripheral flag?
3. **Check the clock.** Wrong PLL config = everything is wrong (UART garbage, timers off, peripherals dead). Output the system clock on an MCO pin and measure it.
4. **Check peripheral clock gating.** Silent no-ops on register writes are almost always a disabled peripheral clock.
5. **Check stack and RAM usage.** `arm-none-eabi-size`, stack painting. Overflow presents as impossible symptoms.

## 2. Reading a Cortex-M hard fault
A hard fault means the CPU couldn't continue. To diagnose, recover the **stacked frame** — the CPU pushed R0–R3, R12, LR, **PC**, xPSR before entering the handler. The stacked PC is the faulting instruction.

```c
void HardFault_Handler(void)
{
    __asm volatile (
        "tst lr, #4        \n"   /* which stack was in use? */
        "ite eq            \n"
        "mrseq r0, msp     \n"
        "mrsne r0, psp     \n"
        "b hard_fault_c    \n"
    );
}

void hard_fault_c(uint32_t *sp)
{
    uint32_t stacked_pc  = sp[6];   /* address of the faulting instruction */
    uint32_t stacked_lr  = sp[5];
    uint32_t cfsr = SCB->CFSR;      /* Configurable Fault Status Register */
    uint32_t hfsr = SCB->HFSR;
    uint32_t mmar = SCB->MMFAR;     /* faulting address (if MMARVALID)    */
    uint32_t bfar = SCB->BFAR;      /* faulting address (if BFARVALID)    */
    (void)stacked_pc; (void)stacked_lr; (void)cfsr; (void)hfsr; (void)mmar; (void)bfar;
    for (;;) { }                    /* break here and inspect in the debugger */
}
```
Then look up `stacked_pc` in the map/disassembly (`arm-none-eabi-addr2line -e firmware.elf 0x0800xxxx`) to get file:line.

**Decoding CFSR** — the common bits:
| Bit | Name | Meaning |
|-----|------|---------|
| IACCVIOL | MemManage | Instruction fetch from a no-execute region |
| DACCVIOL | MemManage | Data access violated MPU permissions |
| IBUSERR | BusFault | Instruction bus error (bad PC — often a corrupted function pointer) |
| PRECISERR | BusFault | Precise data bus error — **BFAR holds the bad address** |
| IMPRECISERR | BusFault | Imprecise (write buffered) — BFAR invalid, harder; disable write buffering to make precise |
| UNALIGNED | UsageFault | Misaligned access |
| DIVBYZERO | UsageFault | Division by zero (when trapping enabled) |
| UNDEFINSTR | UsageFault | Undefined instruction — often a call into non-code memory |
| NOCP | UsageFault | Coprocessor absent — **classic: FPU used without enabling it** |

Top causes in practice: null/wild pointer dereference, stack overflow, calling through an uninitialized function pointer, misaligned access, FPU used before enabling, and a peripheral accessed with its clock off.

## 3. Debugging techniques ranked by intrusiveness
| Technique | Cost | Best for |
|-----------|------|----------|
| **GPIO toggle + scope/logic analyzer** | Nearly free, non-intrusive | Timing, ISR latency, "did it get here?" |
| **Hardware breakpoint/watchpoint** | Free (limited count) | Catch a variable being corrupted — a watchpoint on the address is the fastest route |
| **SWO/ITM trace** | Low | `printf`-style output without a UART; instruction/event trace |
| **RTT (Segger)** | Low | Fast bidirectional console over the debug probe |
| **UART printf** | High (slow, may block, changes timing) | Last resort; never inside an ISR |
| **Trace buffer in RAM** | Low | Log events to a circular RAM buffer, dump on fault — great for Heisenbugs |

The RAM trace-buffer pattern is worth building once and reusing:
```c
static volatile uint32_t trace[64];
static volatile uint8_t  ti;
#define TRACE(x) do { trace[ti] = (uint32_t)(x); ti = (uint8_t)((ti + 1U) & 63U); } while (0)
```
Cheap, non-blocking, ISR-safe enough for single-writer use, and readable in the debugger after a fault.

## 4. Heisenbugs — when adding a print fixes it
That's a timing or memory-corruption bug. Suspects, in order:
- **Race** with an ISR (see Bare Metal 02) — the print changed the timing window.
- **Stack overflow** — the extra locals shifted the layout.
- **Uninitialized variable** — the print changed what garbage was on the stack.
- **UB exposed by optimization** — compare `-O0` vs `-O2`; if behavior differs, suspect UB first.
- **Missing `volatile`** — the compiler cached a value the print forced it to reload.

Approach: don't chase it with more prints. Use a watchpoint, a RAM trace buffer, and a build with `-fsanitize=undefined` on the host for any logic you can run off-target.

## 5. Test the logic on the host
The highest-leverage habit: separate hardware access behind a thin interface so the *logic* compiles and runs on your PC.
```c
/* protocol.c — no hardware includes; pure logic, unit-testable */
size_t protocol_encode(const msg_t *m, uint8_t *out, size_t cap);
```
Then unit test with Unity/CMock, Ceedling, or plain assertions, under `-fsanitize=undefined,address`. Bugs found on the host cost minutes; bugs found on target cost hours. Everything in `06_exercises/code/` is built this way.

## 6. Essential tools
```bash
arm-none-eabi-gdb firmware.elf        # + OpenOCD / pyOCD / J-Link GDB server
arm-none-eabi-objdump -d firmware.elf # disassembly — verify what the compiler emitted
arm-none-eabi-addr2line -e firmware.elf 0x08001234
arm-none-eabi-size firmware.elf
arm-none-eabi-nm --size-sort -S firmware.elf | tail -20
```
Also: a **logic analyzer** (inexpensive ones work well with PulseView/sigrok) is the single best hardware-debug purchase — it makes timing and bus traffic visible in a way no debugger can.

## Self-check
1. What are your first five checks on a misbehaving board?
2. Where does the faulting PC live after a Cortex-M fault, and how do you turn it into a line of code?
3. Which CFSR bit indicates FPU-used-without-enabling, and which gives a valid faulting address?
4. Name three causes of a Heisenbug and the right tool for each.
5. Why is a RAM trace buffer often better than `printf` debugging?
