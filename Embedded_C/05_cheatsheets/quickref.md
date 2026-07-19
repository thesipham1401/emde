# Cheat Sheet — Embedded C Quick Reference

## Fixed-width types (`<stdint.h>`)
```c
int8_t  int16_t  int32_t  int64_t      uint8_t uint16_t uint32_t uint64_t
int_least8_t   /* smallest with >= 8 bits */
int_fast8_t    /* fastest with >= 8 bits  */
intptr_t uintptr_t   /* integer that can hold a pointer */
size_t ptrdiff_t     /* <stddef.h> */
bool true false      /* <stdbool.h> */
INT32_MAX UINT8_MAX ... /* limits */
UINT32_C(x)          /* literal with the right suffix */
```

## Declaration decoder (right-left rule)
```c
int *p;              // ptr to int
int *a[10];          // array of 10 ptrs to int
int (*a)[10];        // ptr to array of 10 int
int (*f)(void);      // ptr to function returning int
int *f(void);        // function returning ptr to int
volatile uint32_t *const R;   // const ptr to volatile uint32 (a register)
```

## const placement
```c
const char *p;        // *p read-only, p movable
char *const p;        // p fixed, *p writable
const char *const p;  // both fixed
```

## Bit operations
```c
#define BIT(n) (1UL << (n))
reg |=  BIT(n);                     // set
reg &= ~BIT(n);                     // clear
reg ^=  BIT(n);                     // toggle
if ((reg & BIT(n)) != 0UL) {}       // test
reg = (reg & ~MSK) | ((v << POS) & MSK);   // field write (RMW)
val = (reg & MSK) >> POS;                  // field read
x &= (x - 1U);                      // clear lowest set bit
((x & (x-1U)) == 0U)                // power of two (x != 0)
(v + (a-1U)) & ~(a-1U)              // round up to power-of-two 'a'
```

## Storage & qualifiers
| Keyword | Meaning |
|---|---|
| `static` (file scope) | internal linkage — private to this .c |
| `static` (in function) | persists across calls; in .bss/.data |
| `extern` | declared here, defined elsewhere |
| `const` | not modifiable via this name; → .rodata (Flash) |
| `volatile` | may change externally; don't cache/reorder/elide |
| `restrict` | no aliasing through other pointers |
| `static inline` | header-safe small function (prefer over macros) |

## Memory sections
| Section | Contents | Cost |
|---|---|---|
| `.text` | code | Flash |
| `.rodata` | `const` data, literals | Flash |
| `.data` | initialized globals | **Flash + RAM** |
| `.bss` | zero/uninit globals | RAM |
| stack | locals, call frames | RAM (grows down) |
| heap | `malloc` | RAM (usually unused) |

Flash used = text + data · RAM used = data + bss + stack (+heap)

## Register access
```c
#define REG (*(volatile uint32_t *)0x40000000UL)

typedef struct {                    // CMSIS-style overlay (preferred)
    volatile uint32_t CR;
    uint32_t RESERVED0[2];          // declare gaps!
    volatile const uint32_t SR;     // read-only
} PERIPH_t;
#define PERIPH ((PERIPH_t *)0x40000000UL)
```
Bring-up order: **clock → pins → config (disabled) → interrupts → enable**

W1C status register: `SR = BIT(3);`  ← assign, never `|=`

## ISR-shared data checklist
1. `volatile`? 2. word-sized & aligned? 3. any read-modify-write? 4. one writer only? 5. barrier before publishing a flag? 6. critical section short?

```c
uint32_t pm = __get_PRIMASK();
__disable_irq();
/* short critical section */
__set_PRIMASK(pm);                 // restore, don't blindly __enable_irq()
```

## Barriers (Cortex-M)
`__DMB()` order accesses · `__DSB()` wait for completion · `__ISB()` flush pipeline

## Common UB
signed overflow · `1 << 31` · shift ≥ width · out-of-bounds · uninitialized read · use-after-free · strict aliasing · `i = i++ + 1` · overlapping `memcpy` · modifying a string literal

Wrap-safe timeout: `if ((uint32_t)(now - start) >= timeout)`

## MISRA quick hits
```c
if (x)          → if (x != 0U)
while (n)       → while (n != 0U)
uint8_t c=a+b;  → uint8_t c=(uint8_t)(a+b);
1 << 31         → 1UL << 31
int x;          → int32_t x;
if/else if      → must end with else
switch          → every case breaks; must have default
no recursion · no malloc · no VLA · no <stdio.h> in production
unused return   → (void)func();
```

## Build flags
```bash
# Development
-std=c99 -Og -g -Wall -Wextra -Wpedantic -Wconversion -Wshadow \
-Wstrict-prototypes -Wcast-align -Wundef -Werror

# Host testing
-fsanitize=undefined,address -g

# Production size
-Os -ffunction-sections -fdata-sections -Wl,--gc-sections -flto
```

## Toolchain commands
```bash
arm-none-eabi-size firmware.elf
arm-none-eabi-nm --size-sort -S firmware.elf | tail -20
arm-none-eabi-objdump -d firmware.elf
arm-none-eabi-addr2line -e firmware.elf 0x08001234
-Wl,-Map=firmware.map          # where did my flash go?
-fstack-usage                  # per-function stack usage
```

## Static allocation patterns
fixed-size pool + free list · caller-provides-storage · opaque handle over a static instance array · init-only arena · SPSC ring buffer (power-of-two size, one writer per index)

## Safe string/buffer
```c
(void)snprintf(buf, sizeof buf, "%u", v);   // always bounded
memcpy(d, s, n);        // non-overlapping only
memmove(d, s, n);       // overlapping OK
// never: strcpy strcat sprintf gets
// strncpy does NOT guarantee NUL termination
```
