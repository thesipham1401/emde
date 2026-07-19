# Core 03 — Storage Classes, Scope & Qualifiers

## 1. `static` — one keyword, two unrelated meanings
This confuses nearly everyone, so be precise:

**(a) At file scope → internal linkage** (visibility). The symbol is private to this translation unit:
```c
static uint32_t counter;             // not visible to other .c files
static void helper(void) { }         // private function
```
This is the embedded default for anything not in a header. It prevents name collisions and lets the compiler optimize/inline more aggressively (it knows all callers).

**(b) Inside a function → static storage duration** (lifetime). The variable persists across calls and lives in `.data`/`.bss`, not on the stack:
```c
uint32_t next_id(void) {
    static uint32_t id = 0;   // initialized once, retains value
    return ++id;
}
```
Caveat: function-local `static` is **not reentrant or thread-safe** — if an ISR and main both call this, you have a race. Safety standards often restrict it.

## 2. The storage classes
| Keyword | Effect |
|---------|--------|
| (none) at file scope | External linkage, static duration — visible everywhere |
| `static` | See above |
| `extern` | Declares something defined elsewhere (no storage allocated) |
| `auto` | Default for locals; the keyword is vestigial |
| `register` | Hint to keep in a register; ignored by modern compilers; **MISRA discourages** |

**Globals across files** — declare in the header, define in exactly one .c:
```c
/* sensor.h */  extern volatile uint32_t g_tick;
/* sensor.c */  volatile uint32_t g_tick = 0u;
```
Defining a variable in a header (without `extern`) causes multiple-definition errors or, worse, silently duplicated storage under some toolchains.

## 3. `const`
Means "this identifier may not be used to modify the object" — a *compile-time* contract, not a memory guarantee.
```c
const uint8_t table[] = {1,2,3};   // placed in .rodata (Flash) — saves RAM
void f(const uint8_t *p);          // promise: f won't modify the buffer
```
Two big wins in embedded: it moves data to Flash, and it documents/enforces API intent. Casting away `const` and then writing is UB (and may fault if the object really is in Flash).

Note `const` ≠ "constant expression": `const int n = 10; int a[n];` is a VLA in C99, not a fixed array. Use `#define` or an `enum` for array sizes.

## 4. `volatile` — the embedded keyword
Tells the compiler: **this object may change outside the visible flow of control, so do not cache it in a register, do not reorder or eliminate accesses to it.**

Required for three situations:
1. **Memory-mapped hardware registers** — the peripheral changes them.
2. **Variables shared with an ISR** — the ISR changes them asynchronously.
3. **Variables modified across a `setjmp`/`longjmp`** (rare).

```c
volatile uint32_t *const STATUS = (volatile uint32_t *)0x40000000U;
while ((*STATUS & 0x1U) == 0U) { }   // without volatile this may become an infinite loop
                                     // (compiler reads once, caches, spins forever)

static volatile bool g_flag = false; // set by ISR, polled by main
```

**What `volatile` does NOT give you:** atomicity, memory barriers across cores, or thread safety. It is about *this* compiler not optimizing away accesses — nothing more. See `02_bare_metal/02_volatile_and_atomicity.md`; this distinction is a classic interview question.

Placement matters (see pointer `const` rules):
```c
volatile uint32_t *p;        // pointer to volatile data     ← what you usually want for registers
uint32_t * volatile p;       // volatile pointer to plain data
volatile uint32_t * volatile p;  // both
```

## 5. `restrict` (C99)
A promise that, within the pointer's lifetime, the object it points to is accessed *only* through that pointer. Lets the compiler skip defensive reloads:
```c
void copy(uint8_t *restrict dst, const uint8_t *restrict src, size_t n);
```
If the buffers actually overlap, behavior is undefined — this is exactly why `memcpy` (restrict-qualified) must not be used on overlapping regions and `memmove` exists.

## 6. `inline` and macros
`inline` (C99) is a hint; `static inline` in a header is the common, portable idiom for small helpers:
```c
static inline uint32_t min_u32(uint32_t a, uint32_t b) { return (a < b) ? a : b; }
```
Prefer `static inline` over function-like macros: real types, real scoping, no double-evaluation. Compare:
```c
#define MIN(a,b) ((a) < (b) ? (a) : (b))
MIN(i++, j)      // i++ evaluated twice — bug
```
If you must write a function-like macro: parenthesize every parameter and the whole body, and wrap multi-statement macros in `do { ... } while (0)`.

## 7. `enum`, `#define`, and named constants
```c
#define MAX_LEN 32U          // no type, no scope, no debugger symbol
enum { MAX_LEN = 32 };       // typed as int, visible in the debugger, usable as array size
static const uint8_t k = 32; // typed, in .rodata; not a constant expression in C
```
For array dimensions and `case` labels you need `#define` or `enum`. Enums also group related constants:
```c
typedef enum { STATE_IDLE = 0, STATE_RUN, STATE_FAULT, STATE_COUNT } state_t;
```
Keeping a trailing `..._COUNT` gives you a compile-time size for tables indexed by the enum.

## Self-check
1. Give the two meanings of `static` and an example of each.
2. Where do you `extern`-declare and where do you define a shared global?
3. Name the three situations that require `volatile`.
4. Does `volatile` make `count++` atomic? Explain.
5. Why is `static inline` usually better than a function-like macro?
