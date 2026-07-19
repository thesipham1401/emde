# Core 01 — Types, Sizes & Memory Layout

## 1. The problem with `int`
C guarantees only *minimum* sizes and that `sizeof(char) == 1`. Actual widths vary by target:

| Type | 8-bit AVR | 32-bit ARM Cortex-M | 64-bit Linux |
|------|-----------|---------------------|--------------|
| `char` | 1 | 1 | 1 |
| `short` | 2 | 2 | 2 |
| `int` | **2** | **4** | **4** |
| `long` | 4 | 4 | **8** |
| `long long` | 8 | 8 | 8 |
| pointer | 2 | 4 | 8 |

A driver that assumes `sizeof(int) == 4` silently breaks when ported to a 16-bit MCU. Also: **plain `char` has implementation-defined signedness** (signed on x86 GCC, *unsigned* on ARM GCC) — a classic porting bug.

## 2. Always use fixed-width types
`<stdint.h>` gives exact-width types. In embedded code these are the default:
```c
#include <stdint.h>
uint8_t   status;      // exactly 8 bits, unsigned
int16_t   temperature; // exactly 16 bits, signed
uint32_t  timestamp;   // exactly 32 bits, unsigned
uintptr_t addr;        // integer big enough to hold a pointer
```
Also available: `int_least8_t` (smallest type ≥8 bits), `int_fast8_t` (fastest type ≥8 bits — may be wider). Use `least`/`fast` when you care about a minimum range rather than an exact layout.

`<stdbool.h>` gives `bool`, `true`, `false`. Use it instead of `int` flags.

**Rule of thumb:** exact-width types for anything crossing a boundary (hardware registers, protocol buffers, persisted data, APIs). `int` is acceptable only for small local loop counters where width truly doesn't matter — and even then many projects ban it.

## 3. Integer promotion — the trap that bites everyone
In any arithmetic expression, operands narrower than `int` are **promoted to `int`** first. This surprises people constantly:

```c
uint8_t a = 200, b = 100;
uint8_t c = a + b;            // a+b computed as int (300), truncated to 44
if ((a + b) > 255) { ... }    // TRUE — the comparison sees int 300, not 44

uint8_t  x = 0xFF;
uint16_t y = ~x;              // ~x is int: ~0x000000FF = 0xFFFFFF00 -> y = 0xFF00, not 0x00!
```
The `~` case is a real driver bug: masking with `~mask` on a small type produces the wrong value. Fix by casting explicitly to the intended width:
```c
uint16_t y = (uint16_t)~(uint16_t)x;   // explicit, MISRA-friendly
```

Related trap — **signed/unsigned comparison**:
```c
int i = -1;
unsigned u = 1;
if (i < u) { /* NOT taken */ }   // i converts to a huge unsigned value
```
Compile with `-Wall -Wextra -Wconversion -Wsign-compare` to catch these.

## 4. Memory layout of an embedded program
A typical MCU image is split into regions, some in Flash, some in RAM:

```
 FLASH (non-volatile)                RAM (volatile)
┌───────────────────────┐          ┌───────────────────────┐
│ .isr_vector           │          │ .data  (initialized   │
│   reset & IRQ vectors │          │         globals)      │
├───────────────────────┤   copy   ├───────────────────────┤
│ .text  (code)         │ ───────► │ .bss   (zero-init     │
├───────────────────────┤ at boot  │         globals)      │
│ .rodata (const data,  │          ├───────────────────────┤
│   string literals)    │          │ heap  ↓ (often unused)│
├───────────────────────┤          │                       │
│ .data init values     │          │ stack ↑               │
└───────────────────────┘          └───────────────────────┘
```

- **`.text`** — executable code. Lives in Flash, executed in place.
- **`.rodata`** — `const` data and string literals. Flash. Writing here traps or is ignored.
- **`.data`** — globals/statics with a **non-zero initializer**. Occupies *both* Flash (the initial values) and RAM (the working copy). Startup code copies Flash→RAM. **Cost: double.**
- **`.bss`** — globals/statics initialized to zero (or uninitialized). RAM only; startup code zeroes it. Costs no Flash.
- **stack** — locals, parameters, return addresses, saved registers. Grows down on most architectures. Fixed size; overflow is a top-3 embedded bug.
- **heap** — `malloc` region. Usually **disabled or unused** in embedded/safety code (see `02_bare_metal/05_no_malloc_patterns.md`).

Practical consequences:
```c
int   buf[256];            // .bss  — 1 KB RAM, 0 Flash
int   tbl[256] = {1,2,3};  // .data — 1 KB RAM *and* 1 KB Flash
const int rom[256] = {...};// .rodata — 1 KB Flash, 0 RAM   ← prefer this for lookup tables
```
**Marking lookup tables `const` moves them out of RAM.** On a part with 20 KB of RAM that is a large win.

Inspect real usage with:
```bash
arm-none-eabi-size  firmware.elf     # text/data/bss totals
arm-none-eabi-nm --size-sort -S firmware.elf | tail -20   # biggest symbols
```

## 5. Alignment
Most 32-bit MCUs require (or strongly prefer) naturally aligned access: a `uint32_t` at an address divisible by 4. Misaligned access is a **hard fault** on Cortex-M0 and slow-or-faulting elsewhere. This is why structs contain padding (next file) and why casting a `uint8_t*` buffer to a `uint32_t*` is dangerous:

```c
uint8_t rx[10];
uint32_t v = *(uint32_t *)&rx[1];   // BAD: misaligned + strict-aliasing UB
memcpy(&v, &rx[1], sizeof v);       // GOOD: portable, compiles to the same thing when safe
```

## 6. Endianness
Byte order within a multi-byte value:
- **Little-endian** (ARM default, x86): least-significant byte at the lowest address. `0x12345678` → `78 56 34 12`.
- **Big-endian** ("network byte order"): `12 34 56 78`.

It matters whenever bytes cross a boundary — a CAN/Ethernet frame, a file, an EEPROM image. Never `memcpy` a struct onto a wire and assume the other end agrees; serialize field by field with explicit shifts:
```c
/* portable big-endian serialize — works on any host endianness */
buf[0] = (uint8_t)(v >> 24); buf[1] = (uint8_t)(v >> 16);
buf[2] = (uint8_t)(v >>  8); buf[3] = (uint8_t)(v      );
```
Run `code/02_endianness.c` to see your host's order.

## Self-check
1. Why is `int` a poor choice for a hardware register field?
2. `uint8_t a=200, b=100; if (a+b > 255)` — taken or not, and why?
3. Which section does `static const uint8_t tbl[100] = {...}` land in, and what does it cost?
4. Why does `.data` consume both Flash and RAM?
5. Give the safe way to read a `uint32_t` out of a byte buffer at an arbitrary offset.
