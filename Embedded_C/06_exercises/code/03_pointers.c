/* 03_pointers.c - pointer arithmetic, decay, function pointers, opaque handles
 *
 * Build: gcc -std=c99 -Wall -Wextra -o 03_pointers 03_pointers.c
 * Companion notes: 01_core_language/02_pointers.md
 */
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdbool.h>

#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))

/* ---------- function pointers / dispatch table ---------- */
typedef int32_t (*op_fn)(int32_t, int32_t);

static int32_t op_add(int32_t a, int32_t b) { return a + b; }
static int32_t op_sub(int32_t a, int32_t b) { return a - b; }
static int32_t op_mul(int32_t a, int32_t b) { return a * b; }

/* const -> lives in .rodata (Flash on a target), not RAM */
static const op_fn op_table[] = { op_add, op_sub, op_mul };
static const char *const op_name[] = { "add", "sub", "mul" };

/* ---------- opaque handle over static storage (no malloc) ---------- */
typedef struct uart_s uart_t;                 /* incomplete type to callers */

struct uart_s {                                /* definition stays private  */
    uint8_t  id;
    uint32_t baud;
    bool     open;
};

#define UART_COUNT 3U
static uart_t uart_instances[UART_COUNT];

static uart_t *uart_get(uint8_t idx)
{
    return (idx < UART_COUNT) ? &uart_instances[idx] : NULL;
}

/* ---------- callback with context ---------- */
typedef void (*evt_cb)(void *ctx, uint8_t evt);

static void on_event(void *ctx, uint8_t evt)
{
    uint32_t *counter = (uint32_t *)ctx;
    (*counter) += evt;
}

/* ---------- array parameter loses its size ----------
 * The '10' in the parameter is decoration: buf is really a pointer.
 * GCC warns about this (-Wsizeof-array-argument); we silence it here only
 * so the demo builds clean. In real code, LISTEN to that warning. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsizeof-array-argument"
static size_t wrong_len(const uint8_t buf[10])
{
    return sizeof(buf) / sizeof(buf[0]);   /* sizeof a POINTER, not 10 */
}
#pragma GCC diagnostic pop

int main(void)
{
    puts("=== Pointer arithmetic is in units of the pointed-to type ===");
    {
        uint8_t  base8[8]  = {0};
        uint32_t base32[8] = {0};
        printf("  uint8_t*  p; p+1 advances %td byte(s)\n",
               (char *)(base8 + 1) - (char *)base8);
        printf("  uint32_t* p; p+1 advances %td byte(s)\n",
               (char *)(base32 + 1) - (char *)base32);
    }

    puts("\n=== Array decay: sizeof differs inside and outside ===");
    {
        uint8_t arr[10] = {0};
        printf("  In scope as an array: sizeof(arr) = %zu, ARRAY_SIZE = %zu\n",
               sizeof(arr), ARRAY_SIZE(arr));
        printf("  Passed to a function: sizeof(param)/sizeof(param[0]) = %zu  <- WRONG\n",
               wrong_len(arr));
        puts("  -> Always pass the length explicitly: f(const uint8_t *p, size_t n)");
    }

    puts("\n=== const placement ===");
    {
        char storage[] = "hello";
        const char *p1       = storage;   /* *p1 read-only, p1 movable */
        char *const p2       = storage;   /* p2 fixed, *p2 writable    */
        p1++;                              /* legal */
        *p2 = 'H';                         /* legal */
        printf("  const char *p    -> can move p, cannot write *p (now at '%c')\n", *p1);
        printf("  char *const p    -> cannot move p, can write *p  (\"%s\")\n", p2);
    }

    puts("\n=== Function pointer dispatch table ===");
    for (size_t i = 0U; i < ARRAY_SIZE(op_table); i++) {
        printf("  op_table[%zu] (%s): 10 op 3 = %d\n",
               i, op_name[i], op_table[i](10, 3));
    }
    puts("  -> const table => Flash, not RAM. Constant-time dispatch.");

    puts("\n=== Opaque handle over static instances (no malloc) ===");
    {
        uart_t *u0 = uart_get(0U);
        uart_t *bad = uart_get(9U);
        if (u0 != NULL) {
            u0->id = 0U; u0->baud = 115200UL; u0->open = true;
            printf("  uart_get(0) -> id=%u baud=%u open=%s\n",
                   u0->id, u0->baud, u0->open ? "yes" : "no");
        }
        printf("  uart_get(9) -> %s (bounds-checked)\n",
               (bad == NULL) ? "NULL" : "non-NULL (BUG)");
    }

    puts("\n=== Callback with void* context ===");
    {
        uint32_t counter = 0U;
        evt_cb cb = on_event;
        cb(&counter, 5U);
        cb(&counter, 7U);
        printf("  after two callbacks, counter = %u (expect 12)\n", counter);
    }

    puts("\n=== Safe type punning: memcpy, not a pointer cast ===");
    {
        float f = 1.0f;
        uint32_t bits = 0U;
        memcpy(&bits, &f, sizeof bits);   /* legal; optimizes to a move */
        printf("  1.0f has bit pattern 0x%08X (expect 0x3F800000)\n", bits);
        puts("  -> *(uint32_t*)&f would violate strict aliasing (UB at -O2).");
    }

    return 0;
}
