# Bare Metal 02 — `volatile`, Atomicity & Race Conditions

This is the highest-value file in the workspace. Most hard-to-reproduce embedded bugs live here.

## 1. What `volatile` actually promises
**Promise:** every read/write in the source produces a corresponding memory access; the compiler will not cache the value in a register, eliminate the access, or reorder it relative to *other volatile accesses*.

**Does NOT promise:**
- **Atomicity.** `x++` on a volatile is still load-modify-store.
- **Ordering vs non-volatile accesses**, or vs the CPU's own reordering/write buffering.
- **Cache coherency** between cores.
- **Thread/ISR safety** of anything larger than a single naturally-aligned word.

So: `volatile` solves *compiler* problems. Concurrency needs *separate* mechanisms.

## 2. The classic race: read-modify-write vs ISR
```c
volatile uint32_t g_count;

void main_loop(void) { g_count++; }             /* load, add, store */
void ISR_Handler(void) { g_count += 10U; }      /* preempts anywhere */
```
If the ISR fires between the load and the store, its `+10` is overwritten. `volatile` does not help — the operation is three instructions either way.

**Fix 1 — critical section (disable interrupts briefly):**
```c
uint32_t primask = __get_PRIMASK();   /* save current state — do NOT blindly re-enable */
__disable_irq();
g_count++;                            /* keep this as short as possible */
__set_PRIMASK(primask);               /* restore, preserving nested-critical-section safety */
```
Saving and restoring (rather than `__enable_irq()`) is essential — otherwise a nested critical section re-enables interrupts too early. Keep the region to a few instructions: every cycle inside adds to worst-case interrupt latency.

**Fix 2 — atomic primitives.** C11 `<stdatomic.h>` where the toolchain supports it, or architecture intrinsics (`__LDREXW`/`__STREXW` on Cortex-M3+):
```c
atomic_uint g_count;
atomic_fetch_add(&g_count, 1U);
```

**Fix 3 — design the race away.** Single-writer patterns are best: only the ISR writes, only main reads (or vice versa). No shared RMW, no lock needed for word-sized data.

## 3. What *is* atomic without help
On a 32-bit MCU, a **single aligned load or store of a word-sized (or smaller) object** is atomic — it's one instruction. So:
```c
volatile bool     g_flag;    /* ISR writes true, main reads/clears — mostly OK, see below */
volatile uint32_t g_tick;    /* ISR writes, main reads — atomic on 32-bit */
```
But **not**:
```c
volatile uint64_t g_us;      /* 64-bit on a 32-bit MCU = two stores — TEARING possible */
volatile struct { uint32_t a, b; } g_pair;   /* multi-word — not atomic */
```
**Tearing:** main reads the low word, the ISR updates both words, main reads the new high word → a value that never existed. Fixes: critical section, or the seqlock/double-read pattern:
```c
uint32_t hi, lo;
do { hi = g_us_hi; lo = g_us_lo; } while (hi != g_us_hi);   /* retry if hi changed */
```

Also note `flag = true; ... if (flag) { flag = false; }` is a test-and-clear RMW — still racy if the ISR can set it in between. Prefer a counting semaphore or clear-before-processing.

## 4. Sharing a *buffer* with an ISR
A lock-free single-producer/single-consumer ring buffer is the standard solution — no interrupt disabling needed if exactly one side writes each index:
```c
#define RB_SIZE 64U                      /* power of two */
static volatile uint8_t  rb[RB_SIZE];
static volatile uint16_t head;           /* written ONLY by producer (ISR) */
static volatile uint16_t tail;           /* written ONLY by consumer (main) */

/* producer (ISR) */
static inline bool rb_put(uint8_t c) {
    uint16_t next = (uint16_t)((head + 1U) & (RB_SIZE - 1U));
    if (next == tail) { return false; }  /* full */
    rb[head] = c;
    /* ensure the data write is visible before the index update */
    __DMB();
    head = next;
    return true;
}
```
The barrier matters on cores that reorder writes: the consumer must never see an advanced `head` before the data it refers to. `code/08_ring_buffer.c` implements and tests this.

## 5. Memory barriers (Cortex-M)
| Barrier | Meaning | Typical use |
|---|---|---|
| `__DMB()` | Data Memory Barrier — orders memory accesses | Before publishing an index/flag that guards data |
| `__DSB()` | Data Synchronization Barrier — waits for completion | Before `__WFI()`, before enabling an IRQ that depends on a config write |
| `__ISB()` | Instruction Sync Barrier — flushes the pipeline | After changing the vector table, MPU config, or `CONTROL` |

Cortex-M0/M3/M4 are largely in-order with limited buffering, so omissions often "work" — until a part with a write buffer or a different core exposes them. Use them where the reference manual says to.

## 6. Compiler barriers vs memory barriers
```c
__asm volatile ("" ::: "memory");   /* compiler barrier: stops reordering by the COMPILER only */
__DMB();                            /* hardware barrier: also constrains the CPU/bus */
```
Both are sometimes needed; they solve different halves of the same problem.

## 7. Checklist for any variable shared with an ISR
1. Is it `volatile`? (necessary, never sufficient)
2. Is access **word-sized and aligned**? If not → tearing risk.
3. Is there a **read-modify-write**? If yes → critical section or atomic.
4. Is there more than one writer? If yes → redesign toward single-writer.
5. Does a flag **publish** data? If yes → barrier before setting the flag.
6. Is the critical section as short as possible?

## Self-check
1. State one thing `volatile` guarantees and three it does not.
2. Why is `g_count++` unsafe even when `g_count` is `volatile`?
3. Why save/restore PRIMASK instead of calling `__enable_irq()`?
4. What is tearing, and which variable types are at risk on a 32-bit MCU?
5. In an SPSC ring buffer, why does each index have exactly one writer, and where does the barrier go?
