# Core 05 — Bit Manipulation

Register work is bit work. These idioms should be automatic.

## 1. The four fundamental operations
```c
#define BIT(n)            (1UL << (n))

reg |=  BIT(3);                  /* SET   bit 3                        */
reg &= ~BIT(3);                  /* CLEAR bit 3                        */
reg ^=  BIT(3);                  /* TOGGLE bit 3                       */
if ((reg & BIT(3)) != 0UL) { }   /* TEST  bit 3                        */
```
Multi-bit field, the safe read-modify-write pattern:
```c
reg = (reg & ~FIELD_Msk) | ((value << FIELD_Pos) & FIELD_Msk);
```
The trailing `& FIELD_Msk` guards against an oversized `value` corrupting neighboring bits — cheap insurance, and required by defensive-coding rules.

## 2. Why `1UL` and not `1`
`1` is `int`. On a 32-bit target, `1 << 31` shifts into the sign bit — **undefined behavior** for signed types. Always shift an *unsigned* value:
```c
uint32_t m = 1UL << 31;     /* correct  */
uint32_t bad = 1 << 31;     /* UB       */
```
Also: shifting by an amount ≥ the operand's width is UB (`x << 32` on a 32-bit type). And remember integer promotion — `~mask` on a `uint8_t` promotes to `int` and sets the upper bits (see Core 01).

## 3. Safer macro hygiene
```c
/* Parenthesize everything; note the (n) and outer parens */
#define BIT(n)             (1UL << (n))
#define SET_BIT(r, m)      ((r) |=  (m))
#define CLR_BIT(r, m)      ((r) &= ~(m))
#define TOGGLE_BIT(r, m)   ((r) ^=  (m))
#define IS_SET(r, m)       (((r) & (m)) != 0UL)
```
Prefer `static inline` functions where types are known — you get type checking and no double-evaluation:
```c
static inline void reg_set(volatile uint32_t *r, uint32_t mask) { *r |= mask; }
```

## 4. Common idioms worth memorizing
```c
/* extract a field */
uint32_t val = (reg & FIELD_Msk) >> FIELD_Pos;

/* is power of two (x != 0) */
bool pow2 = ((x & (x - 1U)) == 0U);

/* clear the lowest set bit */
x &= (x - 1U);

/* isolate the lowest set bit */
uint32_t low = x & (~x + 1U);        /* == x & -x, but avoids unary minus on unsigned (MISRA) */

/* round up to a multiple of a power-of-two 'a' */
uint32_t up = (v + (a - 1U)) & ~(a - 1U);

/* swap 32-bit byte order (endianness) */
uint32_t sw = ((v & 0x000000FFUL) << 24) | ((v & 0x0000FF00UL) << 8) |
              ((v & 0x00FF0000UL) >>  8) | ((v & 0xFF000000UL) >> 24);

/* count set bits (portable) */
static inline uint8_t popcount32(uint32_t x) {
    uint8_t c = 0U;
    while (x != 0UL) { x &= (x - 1UL); c++; }   /* loops once per set bit */
    return c;
}
```
GCC/Clang also offer `__builtin_popcount`, `__builtin_clz` (count leading zeros — useful for log2), which map to single instructions where the hardware supports them. They're non-standard, so wrap them behind your own inline function.

## 5. Hardware register gotchas that break naive RMW
Read-modify-write (`reg |= x`) assumes reading returns what you wrote. Many peripheral registers violate that:

| Register behavior | Why `|=` breaks | Correct approach |
|---|---|---|
| **Write-1-to-clear (W1C)** status bits | RMW reads other pending flags as 1 and writes them back, clearing events you never handled | Write **only** the bit: `SR = BIT(3);` |
| **Read-clears** (`rc_r`) | The read itself discards flags | Read once into a local, then decode |
| **Write-only** | Read returns garbage/0 | Keep a RAM shadow copy of the register |
| **Reserved bits "must be written 0"** | RMW may write back 1s | Mask reserved bits explicitly |
| **Set/clear register pairs** (BSRR-style) | Not needed | Use the atomic set/clear register instead of RMW |

The BSRR pattern is worth knowing: on STM32, `GPIOA->BSRR = BIT(5)` sets pin 5 and `BSRR = BIT(5+16)` clears it — **a single atomic write, no read, ISR-safe**. Many MCUs have equivalent "set register / clear register" pairs precisely so you can avoid RMW races.

## 6. Bit manipulation and concurrency
`reg |= BIT(3);` is **three operations** (load, or, store), not one. If an ISR modifies the same register between the load and the store, its change is lost. See `02_bare_metal/02_volatile_and_atomicity.md` — this is the single most common embedded race.

## Self-check
1. Write set/clear/toggle/test for bit 5 of `uint32_t reg`.
2. Why `1UL << 31` rather than `1 << 31`?
3. Give the safe read-modify-write line for a multi-bit field, and say what the final mask protects against.
4. Why is `SR |= BIT(3);` wrong for a write-1-to-clear status register?
5. What does `x &= (x - 1)` do, and what's a use for it?
