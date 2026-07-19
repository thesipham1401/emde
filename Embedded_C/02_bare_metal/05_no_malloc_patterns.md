# Bare Metal 05 — Life Without `malloc`

## 1. Why dynamic allocation is avoided
Safety-critical and most bare-metal embedded code bans or tightly restricts the heap. MISRA Rule 21.3 forbids `malloc`/`calloc`/`realloc`/`free`; AUTOSAR and ISO 26262 practice is similar. Reasons:

- **Fragmentation:** after enough alloc/free cycles, free memory exists but not contiguously → allocation fails at hour 300 of a 1000-hour test, or in the field.
- **Non-deterministic timing:** `malloc` has no bounded worst-case execution time. Hard real-time needs bounds.
- **Failure at the worst moment:** out-of-memory in a car at speed has no good handling story.
- **No MMU, no protection:** heap corruption silently destroys unrelated data.
- **Unverifiable:** you cannot statically prove memory usage if it's dynamic. Static allocation makes worst-case RAM a *compile-time* fact.

The core principle: **allocate everything statically; know your worst-case memory at build time.**

## 2. Static allocation patterns

**(a) Fixed-size static pool with a free list**
```c
#define POOL_N 16U

typedef struct msg_s { uint8_t data[32]; struct msg_s *next; } msg_t;

static msg_t  pool[POOL_N];
static msg_t *free_list;

void pool_init(void) {
    free_list = &pool[0];
    for (size_t i = 0U; i < (POOL_N - 1U); i++) { pool[i].next = &pool[i + 1U]; }
    pool[POOL_N - 1U].next = NULL;
}

msg_t *pool_alloc(void) {                 /* O(1), deterministic */
    msg_t *m = free_list;
    if (m != NULL) { free_list = m->next; m->next = NULL; }
    return m;                              /* NULL when exhausted — caller MUST check */
}

void pool_free(msg_t *m) {
    if (m != NULL) { m->next = free_list; free_list = m; }
}
```
Fixed-size blocks mean **no fragmentation** and constant-time alloc/free. Guard `pool_alloc`/`pool_free` with a critical section if used from both ISR and main.

**(b) Caller-provides-storage** — the cleanest API style:
```c
/* The module never allocates; the caller owns the memory. */
typedef struct { uint8_t *buf; size_t cap; size_t len; } fifo_t;

void fifo_init(fifo_t *f, uint8_t *storage, size_t cap);

/* usage */
static uint8_t rx_storage[128];
static fifo_t  rx_fifo;
fifo_init(&rx_fifo, rx_storage, sizeof rx_storage);
```

**(c) Static instance table behind an opaque handle** (see Core 02 §6) — the module owns a fixed array of instances and hands out pointers.

**(d) Arena/bump allocator for init-time only** — allocate during startup, never free:
```c
static uint8_t arena[4096];
static size_t  used;
void *arena_alloc(size_t n) {
    n = (n + 3U) & ~3U;                       /* align */
    if ((used + n) > sizeof arena) { return NULL; }
    void *p = &arena[used]; used += n; return p;
}
```
Deterministic and fragmentation-free *because nothing is ever freed*. Fine for building fixed structures at boot.

## 3. Ring buffer — the workhorse
For ISR↔main data flow. Power-of-two size makes the wrap a mask instead of a modulo:
```c
#define RB_SZ 64U                                  /* MUST be a power of two */
_Static_assert((RB_SZ & (RB_SZ - 1U)) == 0U, "RB_SZ must be power of two");

typedef struct {
    uint8_t  buf[RB_SZ];
    volatile uint16_t head;   /* producer writes */
    volatile uint16_t tail;   /* consumer writes */
} ring_t;

static inline bool rb_empty(const ring_t *r) { return r->head == r->tail; }
static inline bool rb_full (const ring_t *r) { return (uint16_t)((r->head + 1U) & (RB_SZ-1U)) == r->tail; }
```
Single-producer/single-consumer needs **no locking** — each index has exactly one writer (see Bare Metal 02 for the barrier placement). Note this design sacrifices one slot to distinguish full from empty; the alternative is a separate count, which then needs protection.

Full implementation with tests: `code/08_ring_buffer.c`.

## 4. Strings and buffers without `malloc`
```c
char line[64];
(void)snprintf(line, sizeof line, "v=%u", (unsigned)value);   /* always bounded */
```
Rules: never `strcpy`/`strcat`/`sprintf`/`gets`; always pass the destination size; always check truncation if it matters (`snprintf` returns the length it *wanted*). Prefer `memcpy` with an explicit length over string functions entirely. Note `strncpy` does **not** guarantee NUL termination — a classic trap; terminate manually.

## 5. If you must use a heap
Some systems allow a heap at init only, or use an RTOS pool allocator (FreeRTOS `heap_4`/`heap_5`, or `pvPortMalloc` with a static region). Discipline if so:
- Allocate **only during initialization**, never in steady state → no fragmentation.
- Never free (or free only at shutdown).
- Check every return for `NULL` and have a defined failure path.
- Bound total usage and verify it at build time.

## 6. Knowing your worst case
Static allocation only helps if you *measure*:
- RAM from `.data + .bss`: `arm-none-eabi-size firmware.elf`.
- Stack worst case: `-fstack-usage` + call-graph analysis, or stack painting (Bare Metal 04).
- Pool high-water marks: instrument `pool_alloc` with a `max_used` counter and report it in diagnostics.

The goal is a single number — worst-case RAM — that you can compare against the part's capacity with margin.

## Self-check
1. Give four reasons dynamic allocation is avoided in safety-critical embedded code.
2. Why does a fixed-size block pool avoid fragmentation, and what's its alloc complexity?
3. Describe the caller-provides-storage pattern and one advantage.
4. Why must a ring buffer's size be a power of two in the design shown?
5. Why does an SPSC ring buffer need no lock?
6. Name three things to measure to know your worst-case RAM.
