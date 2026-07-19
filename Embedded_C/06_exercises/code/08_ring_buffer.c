/* 08_ring_buffer.c - lock-free SPSC ring buffer (the ISR<->main workhorse)
 *
 * Single Producer / Single Consumer: the producer owns 'head', the consumer
 * owns 'tail'. Because each index has exactly ONE writer, no locking and no
 * interrupt disabling is required.
 *
 * Build: gcc -std=c99 -Wall -Wextra -o 08_ring 08_ring_buffer.c
 * Companion notes: 02_bare_metal/05_no_malloc_patterns.md, 02_bare_metal/02_volatile_and_atomicity.md
 */
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

/* Power-of-two size lets us mask instead of using modulo (cheap on an MCU) */
#define RB_SIZE 8U
_Static_assert((RB_SIZE & (RB_SIZE - 1U)) == 0U, "RB_SIZE must be a power of two");

typedef struct {
    uint8_t  buf[RB_SIZE];
    volatile uint16_t head;    /* written ONLY by the producer (ISR)      */
    volatile uint16_t tail;    /* written ONLY by the consumer (main)     */
} ring_t;

/* On a real Cortex-M these would be __DMB(); on the host, a compiler barrier
 * is enough to show where the real barrier belongs. */
#define BARRIER() __asm__ __volatile__("" ::: "memory")

static void rb_init(ring_t *r)
{
    memset(r, 0, sizeof(*r));
}

static bool rb_empty(const ring_t *r)
{
    return r->head == r->tail;
}

/* One slot is sacrificed so that "full" is distinguishable from "empty" */
static bool rb_full(const ring_t *r)
{
    return (uint16_t)((r->head + 1U) & (RB_SIZE - 1U)) == r->tail;
}

static uint16_t rb_count(const ring_t *r)
{
    return (uint16_t)((r->head - r->tail) & (RB_SIZE - 1U));
}

/* PRODUCER side (call from the ISR) */
static bool rb_put(ring_t *r, uint8_t c)
{
    uint16_t next = (uint16_t)((r->head + 1U) & (RB_SIZE - 1U));
    if (next == r->tail) { return false; }      /* full - drop, or count an overrun */
    r->buf[r->head] = c;
    BARRIER();              /* publish the DATA before the INDEX that exposes it */
    r->head = next;
    return true;
}

/* CONSUMER side (call from main) */
static bool rb_get(ring_t *r, uint8_t *out)
{
    if (r->head == r->tail) { return false; }   /* empty */
    *out = r->buf[r->tail];
    BARRIER();
    r->tail = (uint16_t)((r->tail + 1U) & (RB_SIZE - 1U));
    return true;
}

/* ------------------------------- tests ------------------------------- */
static uint32_t g_pass = 0U, g_fail = 0U;

static void check(const char *what, bool cond)
{
    if (cond) { g_pass++; printf("  [ok]   %s\n", what); }
    else      { g_fail++; printf("  [FAIL] %s\n", what); }
}

int main(void)
{
    ring_t rb;
    uint8_t v = 0U;

    puts("=== Basic put/get ===");
    rb_init(&rb);
    check("starts empty", rb_empty(&rb));
    check("put 'A'", rb_put(&rb, 'A'));
    check("not empty after put", !rb_empty(&rb));
    check("count == 1", rb_count(&rb) == 1U);
    check("get returns data", rb_get(&rb, &v));
    check("got 'A'", v == 'A');
    check("empty again", rb_empty(&rb));

    puts("\n=== Fill to capacity (SIZE-1 usable slots) ===");
    rb_init(&rb);
    {
        uint16_t written = 0U;
        while (rb_put(&rb, (uint8_t)('0' + written))) { written++; }
        printf("  wrote %u bytes into a %u-byte buffer\n", written, RB_SIZE);
        check("capacity is RB_SIZE-1", written == (RB_SIZE - 1U));
        check("reports full", rb_full(&rb));
        check("put on full fails (no overwrite)", !rb_put(&rb, 'X'));
    }

    puts("\n=== Drain preserves FIFO order ===");
    {
        bool order_ok = true;
        uint16_t read = 0U;
        while (rb_get(&rb, &v)) {
            if (v != (uint8_t)('0' + read)) { order_ok = false; }
            read++;
        }
        printf("  read back %u bytes\n", read);
        check("FIFO order preserved", order_ok);
        check("empty after drain", rb_empty(&rb));
        check("get on empty fails", !rb_get(&rb, &v));
    }

    puts("\n=== Wraparound works (indices roll past the end) ===");
    {
        bool ok = true;
        rb_init(&rb);
        /* Push and pop far more than RB_SIZE to force many wraps */
        for (uint16_t i = 0U; i < 100U; i++) {
            if (!rb_put(&rb, (uint8_t)i)) { ok = false; break; }
            uint8_t got = 0U;
            if (!rb_get(&rb, &got)) { ok = false; break; }
            if (got != (uint8_t)i)  { ok = false; break; }
        }
        check("100 put/get cycles across wraps", ok);
        printf("  final head=%u tail=%u (masked into 0..%u)\n",
               rb.head, rb.tail, RB_SIZE - 1U);
    }

    puts("\n=== Interleaved producer/consumer ===");
    {
        bool ok = true;
        uint16_t produced = 0U, consumed = 0U;
        rb_init(&rb);
        for (uint16_t step = 0U; step < 50U; step++) {
            /* produce two, consume one - buffer fills, then blocks */
            for (uint8_t k = 0U; k < 2U; k++) {
                if (rb_put(&rb, (uint8_t)produced)) { produced++; }
            }
            if (rb_get(&rb, &v)) {
                if (v != (uint8_t)consumed) { ok = false; }
                consumed++;
            }
        }
        printf("  produced=%u consumed=%u still queued=%u\n",
               produced, consumed, rb_count(&rb));
        check("data integrity under interleaving", ok);
        check("nothing lost or duplicated",
              (uint16_t)(produced - consumed) == rb_count(&rb));
    }

    puts("\n=== Why this is ISR-safe without disabling interrupts ===");
    puts("  * producer writes ONLY head; consumer writes ONLY tail");
    puts("  * each index is a single aligned word -> no tearing");
    puts("  * barrier publishes the data BEFORE the index that exposes it");
    puts("  * no read-modify-write on shared state -> no lost update");
    puts("  Add a critical section only if you need multiple producers.");

    printf("\n=== %u passed, %u failed ===\n", g_pass, g_fail);
    return (g_fail == 0U) ? 0 : 1;
}
