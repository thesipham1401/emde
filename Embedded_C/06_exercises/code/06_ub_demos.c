/* 06_ub_demos.c - undefined behavior: recognize it, and see tools catch it
 *
 * Build (safe demos only):
 *   gcc -std=c99 -Wall -Wextra -o 06_ub 06_ub_demos.c
 *
 * Build WITH the actual UB triggers, under the sanitizer:
 *   gcc -std=c99 -Wall -Wextra -DTRIGGER_UB -fsanitize=undefined -g -o 06_ub_bad 06_ub_demos.c
 *   ./06_ub_bad          <- UBSan prints exactly which UB you hit
 *
 * Companion notes: 01_core_language/06_undefined_behavior.md
 */
#include <stdio.h>
#include <stdint.h>
#include <limits.h>
#include <string.h>
#include <stdbool.h>

int main(void)
{
    puts("=== 1. Unsigned overflow is DEFINED (wraps); signed is UB ===");
    {
        uint8_t u = 255U;
        u = (uint8_t)(u + 1U);
        printf("  uint8_t 255 + 1 = %u   (defined: wraps modulo 256)\n", u);
        printf("  int INT_MAX + 1  = UNDEFINED - compiler may assume it never happens\n");
        printf("  (INT_MAX = %d)\n", INT_MAX);
    }

    puts("\n=== 2. Wrap-safe timeout arithmetic ===");
    {
        /* Tick counter near the 32-bit wrap point */
        uint32_t start   = 0xFFFFFFF0UL;
        uint32_t now     = 0x00000010UL;   /* wrapped past zero */
        uint32_t timeout = 0x20UL;

        /* WRONG: start + timeout overflows, comparison is nonsense */
        bool wrong = (now >= (start + timeout));
        /* RIGHT: subtraction wraps correctly in unsigned arithmetic */
        bool right = ((uint32_t)(now - start) >= timeout);

        printf("  start=0x%08X now=0x%08X timeout=0x%X\n", start, now, timeout);
        printf("  elapsed = (uint32_t)(now - start) = %u\n", (uint32_t)(now - start));
        printf("  WRONG  (now >= start + timeout)      : %s\n", wrong ? "expired" : "not expired");
        printf("  RIGHT  ((now - start) >= timeout)    : %s\n", right ? "expired" : "not expired");
        puts("  -> Only the subtraction form survives the wrap.");
    }

    puts("\n=== 3. Shift rules ===");
    {
        uint32_t ok = 1UL << 31;
        printf("  1UL << 31 = 0x%08X   (defined, unsigned)\n", ok);
        puts("  1 << 31    -> UB: shifts into the sign bit of int");
        puts("  x << 32    -> UB: shift count >= width of the type");
        puts("  x << -1    -> UB: negative shift count");
    }

    puts("\n=== 4. Strict aliasing: memcpy, not a pointer cast ===");
    {
        float f = 3.14159f;
        uint32_t bits = 0U;
        memcpy(&bits, &f, sizeof bits);          /* legal */
        printf("  3.14159f bits via memcpy = 0x%08X\n", bits);
        puts("  *(uint32_t*)&f is UB - the optimizer assumes it cannot happen.");
    }

    puts("\n=== 5. Sequence points ===");
    puts("  i = i++ + 1;   -> UB (i modified twice, unsequenced)");
    puts("  a[i] = i++;    -> UB");
    puts("  f(i++, i++);   -> UB");
    puts("  Split them into separate statements. Always.");

    puts("\n=== 6. Implementation-defined items to pin down ===");
    printf("  sizeof(int)         = %zu  (2 on some 16-bit targets)\n", sizeof(int));
    printf("  plain char is       = %s\n", (CHAR_MIN < 0) ? "SIGNED (x86)" : "UNSIGNED (ARM)");
    printf("  -7 / 2              = %d   (C99: truncates toward zero)\n", -7 / 2);
    printf("  -7 %% 2              = %d\n", -7 % 2);
    puts("  MISRA Dir 1.1: document all of these per project.");

#ifdef TRIGGER_UB
    puts("\n=== TRIGGER_UB defined: deliberately invoking UB ===");
    puts("  (build with -fsanitize=undefined to see each one reported)");
    {
        /* (a) signed overflow */
        int x = INT_MAX;
        x = x + 1;
        printf("  signed overflow result: %d\n", x);

        /* (b) shift into the sign bit */
        int s = 1;
        s = s << 31;
        printf("  1 << 31 as signed: %d\n", s);

        /* (c) out-of-bounds read */
        int arr[4] = {0, 1, 2, 3};
        int idx = 4;                    /* one past the end */
        printf("  arr[4] (out of bounds): %d\n", arr[idx]);
    }
#else
    puts("\n=== Safe build ===");
    puts("  Rebuild with -DTRIGGER_UB -fsanitize=undefined to watch UBSan");
    puts("  report signed overflow, a bad shift, and an out-of-bounds read.");
#endif

    puts("\n=== Habits that eliminate whole UB classes ===");
    puts("  * initialize every variable at declaration");
    puts("  * unsigned for anything that counts or wraps");
    puts("  * bounds-check every index derived from input");
    puts("  * memmove unless you KNOW buffers don't overlap");
    puts("  * default: on every switch, else on every if/else-if chain");
    puts("  * -Wall -Wextra -Wconversion -Werror, kept clean");

    return 0;
}
