# Core 04 — Structs, Unions & Bitfields

## 1. Padding and alignment
The compiler inserts **padding** so each member sits at its natural alignment. Member order therefore changes the size:

```c
struct bad  { uint8_t a; uint32_t b; uint8_t c; };   // 12 bytes on a 32-bit target
/* layout: a(1) pad(3) b(4) c(1) pad(3)  */

struct good { uint32_t b; uint8_t a; uint8_t c; };   // 8 bytes
/* layout: b(4) a(1) c(1) pad(2)  */
```
Trailing padding exists so that arrays of the struct keep every element aligned.

**Rule:** order members **largest to smallest**. On RAM-tight parts this alone can save meaningful memory across many instances. Run `code/04_struct_packing.c` to see it.

Useful tools: `offsetof(type, member)` from `<stddef.h>`, and a compile-time assert:
```c
_Static_assert(sizeof(struct good) == 8, "unexpected layout");   // C11
```

## 2. Packed structs — use with care
```c
struct __attribute__((packed)) wire_fmt { uint8_t  id; uint32_t value; };  // 5 bytes, GCC/Clang
```
Removes padding so the layout matches a protocol/register exactly. Costs:
- **Non-standard** (`__attribute__` is a GCC/Clang extension; `#pragma pack` on others).
- Members may be misaligned → the compiler emits slower byte-by-byte access, and **taking the address of a packed member yields a misaligned pointer** (hard fault on Cortex-M0 when dereferenced).

Safer alternative for wire formats: keep a normal struct and serialize explicitly with shifts (see endianness in Core 01). Explicit serialization is portable, endian-safe, and MISRA-friendly.

## 3. Unions
All members share the same storage; size = largest member.

**Legitimate uses:**
```c
/* (a) Type punning — allowed in C (unlike C++) */
union f32_bits { float f; uint32_t u; };

/* (b) Tagged/variant message — saves RAM when only one variant is live */
typedef struct {
    uint8_t type;
    union {
        struct { uint16_t rpm; }        engine;
        struct { int16_t  temp_c; }     thermal;
        uint8_t raw[4];
    } payload;
} msg_t;

/* (c) Register views: whole word vs. named bits */
typedef union {
    uint32_t word;
    struct { uint32_t enable:1; uint32_t mode:2; uint32_t rsvd:29; } bits;
} ctrl_reg_t;
```
Always carry a **tag** (like `type` above) telling you which member is valid — reading the wrong member is a bug the compiler cannot catch. (b) is common in message queues; (c) is common in vendor headers but inherits all the bitfield caveats below.

## 4. Bitfields — convenient but non-portable
```c
struct flags { uint8_t ready:1; uint8_t error:1; uint8_t count:4; };
```
**Implementation-defined:** bit *allocation order* (LSB-first vs MSB-first), whether storage units are straddled, alignment/padding, and whether a plain `int` bitfield is signed. Two compilers can lay the same declaration out differently.

Consequences:
- **Never** map bitfields onto a hardware register or a wire protocol if you need portability. MISRA restricts them heavily (bitfields should be `unsigned` or `_Bool`, never plain `int`).
- Read-modify-write on a bitfield touches the whole storage unit — dangerous with concurrent ISR access and with registers that have write-1-to-clear or read-clears semantics.

**Portable alternative — explicit masks and shifts:**
```c
#define CTRL_ENABLE_Pos   0U
#define CTRL_ENABLE_Msk   (1UL << CTRL_ENABLE_Pos)
#define CTRL_MODE_Pos     1U
#define CTRL_MODE_Msk     (3UL << CTRL_MODE_Pos)

reg = (reg & ~CTRL_MODE_Msk) | ((mode << CTRL_MODE_Pos) & CTRL_MODE_Msk);
```
Verbose, but exact, portable, and reviewable. This is the style CMSIS device headers use.

## 5. `typedef` conventions
```c
typedef struct sensor_s {
    uint32_t timestamp;
    int16_t  value;
    uint8_t  status;
} sensor_t;
```
Keeping the struct tag (`sensor_s`) lets the type refer to itself (linked lists) and allows forward declaration. MISRA asks that typedef names be unique and not hide pointer-ness — avoid `typedef struct {...} *sensor_ptr_t;`, since a hidden pointer behind a typedef makes `const` placement unreadable.

## 6. Designated initializers (C99) and zeroing
```c
sensor_t s = { .timestamp = 0u, .value = 0, .status = 0u };
sensor_t z = {0};    // zero-initializes everything, including padding? — NOT guaranteed for padding
```
Designated initializers are robust against member reordering and self-documenting. If padding bytes matter (e.g. you will CRC or transmit the struct), explicitly `memset` to zero first — padding contents are indeterminate.

## 7. Flexible array members (C99)
```c
typedef struct { uint16_t len; uint8_t data[]; } packet_t;   // 'data' has no size
```
Useful for variable-length messages carved out of a static pool. Must be the last member; `sizeof(packet_t)` excludes it.

## Self-check
1. Why is `struct {uint8_t; uint32_t; uint8_t;}` bigger than the same members reordered?
2. Give two costs of `__attribute__((packed))`.
3. What must accompany a union to make it safe to read?
4. List three implementation-defined aspects of bitfields.
5. Rewrite `reg.bits.mode = 2;` using explicit mask/shift.
