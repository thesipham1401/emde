# Cheat Sheet — Top Embedded C Gotchas

Ranked roughly by how often they cost real debugging hours.

## 1. Missing `volatile` → infinite loop
```c
uint32_t *SR = (uint32_t*)0x40000000;
while ((*SR & BUSY) != 0U) { }        // reads once, spins forever at -O2
```
**Fix:** `volatile uint32_t *SR`. Applies to registers *and* ISR-shared variables.

## 2. `volatile` mistaken for atomic
```c
volatile uint32_t count;
count++;            // load, add, store — an ISR between them loses its update
```
**Fix:** critical section, atomic intrinsic, or single-writer design. `volatile` is a compiler directive, not a concurrency tool.

## 3. Integer promotion surprises
```c
uint8_t a = 200, b = 100;
if (a + b > 255) { }            // TRUE: computed as int 300
uint16_t y = ~x;                // ~ promotes to int → upper bits set
```
**Fix:** explicit casts; `-Wconversion`.

## 4. Signed/unsigned comparison
```c
int i = -1; unsigned u = 1;
if (i < u) { }                  // FALSE: i converts to a huge unsigned
```
**Fix:** consistent signedness; `-Wsign-compare`.

## 5. Read-modify-write on a W1C register
```c
UART->SR |= BIT(3);             // reads other pending flags as 1, writes back, clears them
```
**Fix:** `UART->SR = BIT(3);` — write only the bit you mean.

## 6. Peripheral clock not enabled
Writes to registers silently do nothing; reads return 0. **The #1 "my driver does nothing."**
**Fix:** enable the clock first, then read the enable register back.

## 7. Stack overflow
Corrupted globals, faults that move when you add a local, "impossible" values.
**Fix:** stack painting, `-fstack-usage`, MPU guard region, budget ISR nesting.

## 8. Misspelled ISR name
```c
void TIM2_IRQHander(void) { }   // typo → weak default handler runs instead
```
No compiler error. **Fix:** copy names from the vendor startup file; `-Wmissing-prototypes` helps a little.

## 9. Struct padding assumptions
```c
struct { uint8_t a; uint32_t b; } s;   // 8 bytes, not 5
memcpy(wire, &s, 5);                    // wrong bytes on the wire
```
**Fix:** serialize field by field; `_Static_assert` on `sizeof`.

## 10. Endianness on the wire
`memcpy`ing a multi-byte value onto a bus assumes both ends agree.
**Fix:** explicit shift-based serialization.

## 11. Array parameter loses its size
```c
void f(uint8_t buf[10]) { sizeof(buf); }   // sizeof a pointer, not 10
```
**Fix:** always pass length explicitly.

## 12. Timer/tick wraparound
```c
if (now >= start + timeout) { }     // breaks when start+timeout overflows
if ((uint32_t)(now - start) >= timeout) { }   // correct, wrap-safe
```

## 13. Macro double-evaluation
```c
#define MIN(a,b) ((a)<(b)?(a):(b))
MIN(i++, j)                        // i incremented twice
```
**Fix:** `static inline` functions.

## 14. Signed overflow is UB
```c
for (int i = 1; i > 0; i += i) { }  // may become infinite at -O2
```
**Fix:** unsigned for anything that counts or wraps.

## 15. `1 << 31` on a signed int
UB (shifts into the sign bit). **Fix:** `1UL << 31`.

## 16. Strict aliasing
```c
float f = *(float*)&int_var;        // UB — wrong results at -O2
```
**Fix:** `memcpy`, or a `union` (legal in C).

## 17. `printf` in an ISR
Non-reentrant, slow, may block, huge. Also pulls kilobytes of formatter into flash.
**Fix:** set a flag; format in the main loop. Or a RAM trace buffer.

## 18. `.data` costing double
```c
static uint8_t tbl[1024] = {1,2,3,...};        // 1 KB RAM + 1 KB Flash
static const uint8_t tbl[1024] = {1,2,3,...};  // 1 KB Flash only
```
**Fix:** `const` on every table you don't modify.

## 19. Misaligned access
```c
uint32_t v = *(uint32_t*)&byte_buf[1];   // hard fault on Cortex-M0
```
**Fix:** `memcpy(&v, &byte_buf[1], sizeof v);`

## 20. `strncpy` doesn't NUL-terminate
If the source fills the buffer, no terminator is written.
**Fix:** `snprintf`, or terminate manually.

## 21. Local `static` isn't reentrant
```c
uint32_t next(void) { static uint32_t n; return ++n; }   // racy if called from ISR + main
```

## 22. Uninitialized variable read
Works in debug (stack happened to be zero), fails in release.
**Fix:** initialize at declaration, always.

## 23. Comparing floats for equality
```c
if (x == 0.1f) { }                 // almost never true
if (fabsf(x - 0.1f) < EPS) { }     // compare with tolerance
```
Better still: avoid float; use fixed point.

## 24. Unbounded hardware poll
```c
while ((SR & TXE) == 0U) { }       // hangs forever if the peripheral dies
```
**Fix:** add a timeout and an error path.

## 25. Watchdog petted unconditionally
A hung task still gets fed if the pet lives in a free-running ISR or the top of the main loop.
**Fix:** require every critical task to check in before petting.

---

## The meta-lesson
Most of these share one root: **C will happily compile something whose meaning depends on the compiler, the optimization level, or timing.** The defenses are always the same four things — maximum warnings as errors, fixed-width types with explicit casts, `volatile` plus real concurrency discipline, and testing your logic on the host under sanitizers.
