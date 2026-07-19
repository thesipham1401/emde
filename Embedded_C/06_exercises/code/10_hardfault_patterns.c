/* 10_hardfault_patterns.c - the code patterns behind most embedded crashes
 *
 * Each pattern is shown broken and fixed. The broken versions are guarded so
 * the program runs safely by default; enable them one at a time to watch the
 * sanitizer (or, on target, the fault handler) catch them.
 *
 * Build: gcc -std=c99 -Wall -Wextra -o 10_fault 10_hardfault_patterns.c
 * With detection:
 *   gcc -std=c99 -Wall -Wextra -fsanitize=undefined,address -g -o 10_fault_bad \
 *       -DTRIGGER_FAULTS 10_hardfault_patterns.c
 *
 * Companion notes: 04_debug_optimize/01_debugging.md
 */
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stddef.h>

typedef enum { ERR_OK = 0, ERR_PARAM = -1, ERR_RANGE = -2 } err_t;

/* ================================================================== */
/* 1. NULL / wild pointer dereference                                  */
/* ================================================================== */
static err_t safe_write(uint8_t *dst, size_t cap, size_t idx, uint8_t v)
{
    if (dst == NULL)  { return ERR_PARAM; }   /* validate at the boundary */
    if (idx >= cap)   { return ERR_RANGE; }
    dst[idx] = v;
    return ERR_OK;
}

/* ================================================================== */
/* 2. Uninitialised function pointer -> jump into nowhere              */
/* ================================================================== */
typedef void (*cb_t)(void);
static cb_t g_callback = NULL;                /* explicitly NULL, not garbage */

static void real_callback(void) { puts("    callback ran"); }

static void invoke_callback(void)
{
    if (g_callback != NULL) { g_callback(); }  /* ALWAYS check before calling */
    else                    { puts("    no callback registered (safely skipped)"); }
}

/* ================================================================== */
/* 3. Misaligned access                                                */
/* ================================================================== */
static uint32_t read_u32_safe(const uint8_t *buf, size_t off)
{
    uint32_t v = 0U;
    memcpy(&v, &buf[off], sizeof v);      /* portable, no alignment fault */
    return v;
}

/* ================================================================== */
/* 4. Stack overflow: deep recursion / large frames                    */
/* ================================================================== */
/* Recursion is banned by MISRA 17.2 precisely because the depth - and so the
 * stack usage - cannot be bounded statically. Iterate instead. */
static uint32_t factorial_iterative(uint32_t n)
{
    uint32_t acc = 1U;
    for (uint32_t i = 2U; i <= n; i++) { acc *= i; }
    return acc;
}

/* ================================================================== */
/* 5. Buffer overflow via unsafe string handling                       */
/* ================================================================== */
/* GCC diagnoses the deliberate truncation below; that IS the demonstration.
 * snprintf truncating is safe - unlike sprintf, which would overflow. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-truncation"
static void format_safe(char *out, size_t cap, uint32_t value)
{
    (void)snprintf(out, cap, "value=%u", value);   /* always bounded */
}
#pragma GCC diagnostic pop

/* ================================================================== */
/* 6. Returning the address of a local                                 */
/* ================================================================== */
/* BAD:  char *f(void) { char buf[16]; return buf; }   <- dangling
 * GOOD: caller provides the storage.                                  */
static void build_message(char *out, size_t cap)
{
    (void)snprintf(out, cap, "ready");
}

int main(void)
{
    puts("=== 1. Bounds- and NULL-checked writes ===");
    {
        uint8_t buf[4] = {0};
        printf("  write idx 2       -> %d (ERR_OK)\n",    safe_write(buf, sizeof buf, 2U, 0xAAU));
        printf("  write idx 9       -> %d (ERR_RANGE)\n", safe_write(buf, sizeof buf, 9U, 0xAAU));
        printf("  write NULL dst    -> %d (ERR_PARAM)\n", safe_write(NULL, 4U, 0U, 0xAAU));
        printf("  buf = %02X %02X %02X %02X\n", buf[0], buf[1], buf[2], buf[3]);
    }

    puts("\n=== 2. Function pointer safety ===");
    invoke_callback();                     /* NULL - safely skipped */
    g_callback = real_callback;
    invoke_callback();
    puts("  -> An uninitialised fp jumps to garbage: IBUSERR / UNDEFINSTR on target.");

    puts("\n=== 3. Unaligned read ===");
    {
        uint8_t buf[8] = {0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88};
        printf("  read_u32_safe(buf, 1) = 0x%08X (via memcpy)\n", read_u32_safe(buf, 1U));
        puts("  *(uint32_t*)&buf[1] would hard-fault on Cortex-M0 (UNALIGNED).");
    }

    puts("\n=== 4. Bounded iteration instead of recursion ===");
    printf("  factorial_iterative(10) = %u\n", factorial_iterative(10U));
    puts("  -> Recursion has unbounded stack depth: MISRA 17.2 forbids it.");

    puts("\n=== 5. Bounded string formatting ===");
    {
        char small[8];
        /* Route through a volatile pointer so the compiler cannot see the
         * destination size and diagnose the truncation we are demonstrating
         * on purpose. snprintf truncates safely - that is the whole point. */
        char *volatile dst = small;
        format_safe(dst, sizeof small, 123456789UL);
        printf("  snprintf into 8 bytes -> \"%s\" (truncated, not overflowed)\n", small);
        puts("  strcpy/sprintf/strcat have no bound: they corrupt the stack.");
        puts("  Note: strncpy does NOT guarantee NUL termination either.");
    }

    puts("\n=== 6. Caller-provided storage ===");
    {
        char msg[16];
        build_message(msg, sizeof msg);
        printf("  build_message -> \"%s\"\n", msg);
        puts("  Returning &local would dangle the moment the function returns.");
    }

#ifdef TRIGGER_FAULTS
    puts("\n=== TRIGGER_FAULTS: deliberately breaking things ===");
    {
        uint8_t buf[4] = {0};
        volatile size_t idx = 7U;             /* volatile so it is not folded */
        buf[idx] = 1U;                        /* out of bounds - ASan reports */
        printf("  wrote out of bounds: %u\n", buf[0]);
    }
#else
    puts("\n=== Safe build ===");
    puts("  Rebuild with -DTRIGGER_FAULTS -fsanitize=undefined,address to see");
    puts("  the out-of-bounds write reported with a full stack trace.");
#endif

    puts("\n=== On-target fault triage (Cortex-M) ===");
    puts("  1. Recover the stacked PC in HardFault_Handler (sp[6])");
    puts("  2. addr2line -e firmware.elf <PC>  -> file:line");
    puts("  3. Decode SCB->CFSR:");
    puts("       PRECISERR  -> BFAR holds the faulting address");
    puts("       UNALIGNED  -> misaligned access");
    puts("       UNDEFINSTR -> jumped into non-code (bad function pointer)");
    puts("       NOCP       -> FPU used without enabling it");
    puts("  4. Still unclear? Suspect stack overflow: paint the stack and check.");

    return 0;
}
