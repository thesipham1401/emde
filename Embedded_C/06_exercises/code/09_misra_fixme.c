/* 09_misra_fixme.c - EXERCISE SET E: find and fix the MISRA violations
 *
 * Each 'bad_*' function below contains deliberate violations. Study it, list
 * the problems, then compare with the 'good_*' version underneath.
 *
 * Build: gcc -std=c99 -Wall -Wextra -o 09_misra 09_misra_fixme.c
 * Stricter (recommended - watch the extra warnings appear):
 *   gcc -std=c99 -Wall -Wextra -Wconversion -Wsign-compare -o 09_misra 09_misra_fixme.c
 *
 * Companion notes: 03_misra_safety/02_key_rules.md
 */
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* ================================================================== */
/* EXERCISE 1                                                          */
/* ================================================================== */
/* VIOLATIONS (find them before reading the fixed version):
 *   1. Dir 4.6  - 'int' instead of a fixed-width type
 *   2. 15.6     - loop body without braces
 *   3. 14.4     - controlling expression not essentially Boolean: if (data[i])
 *   4. 15.5     - multiple exit points (advisory)
 *   5. off-by-one - i <= len reads one past the end
 *   6. 8.13     - parameter should point to const
 *   7. missing NULL check on a pointer parameter
 */
static int bad_contains_nonzero(char *data, int len)
{
    int i;
    for (i = 0; i <= len; i++)
        if (data[i])
            return 1;
    return 0;
}

static bool good_contains_nonzero(const uint8_t *data, size_t len)
{
    bool found = false;                       /* single exit                */

    if (data != NULL)                         /* defensive parameter check  */
    {
        for (size_t i = 0U; i < len; i++)     /* correct bound, unsigned    */
        {                                     /* braces always              */
            if (data[i] != 0U)                /* explicit comparison        */
            {
                found = true;
                break;                        /* bounded exit               */
            }
        }
    }
    return found;
}

/* ================================================================== */
/* EXERCISE 2                                                          */
/* ================================================================== */
/* VIOLATIONS:
 *   1. 10.4  - mixing signed and unsigned operands
 *   2. 10.3  - implicit narrowing assignment to uint8_t
 *   3. 7.2   - unsigned literal without a U suffix
 *   4. 12.1  - operator precedence not made explicit by parentheses
 */
static uint8_t bad_scale(uint8_t value, int8_t offset)
{
    uint8_t result = value + offset * 2 + 1;
    return result;
}

static uint8_t good_scale(uint8_t value, int8_t offset)
{
    /* Do the arithmetic in a type wide enough to hold it, then convert
     * deliberately, with the intent visible at the point of narrowing. */
    int32_t wide = (int32_t)value + (((int32_t)offset * 2) + 1);

    if (wide < 0)          { wide = 0; }             /* saturate, don't wrap */
    else if (wide > 255)   { wide = 255; }
    else                   { /* in range - MISRA 15.7 requires this else */ }

    return (uint8_t)wide;
}

/* ================================================================== */
/* EXERCISE 3                                                          */
/* ================================================================== */
/* VIOLATIONS:
 *   1. 16.3 - missing break (unintended fall-through)
 *   2. 16.4 - no default clause
 *   3. 14.4 - if (state) is not essentially Boolean
 */
typedef enum { ST_IDLE = 0, ST_RUN, ST_FAULT } state_t;

static const char *bad_state_name(state_t state)
{
    switch (state) {
        case ST_IDLE:  return "idle";
        case ST_RUN:   return "run";
        case ST_FAULT: return "fault";
    }
    return "?";
}

static const char *good_state_name(state_t state)
{
    const char *name;

    switch (state)
    {
        case ST_IDLE:  name = "idle";  break;
        case ST_RUN:   name = "run";   break;
        case ST_FAULT: name = "fault"; break;
        default:
            /* Unreachable by design - but corruption or an SEU makes it
             * reachable. In safety code this is the corruption detector. */
            name = "INVALID";
            break;
    }
    return name;
}

/* ================================================================== */
/* EXERCISE 4                                                          */
/* ================================================================== */
/* VIOLATIONS:
 *   1. 20.7 - macro parameters not parenthesised
 *   2. 4.9  - function-like macro where a function would do (advisory)
 *   3. double evaluation of arguments -> side effects happen twice
 */
#define BAD_MAX(a, b)  a > b ? a : b

static inline int32_t good_max(int32_t a, int32_t b)
{
    return (a > b) ? a : b;          /* typed, single evaluation, debuggable */
}

/* ================================================================== */
/* EXERCISE 5                                                          */
/* ================================================================== */
/* VIOLATIONS:
 *   1. 17.7 - return value not used
 *   2. 9.1  - reading a variable before it is set
 *   3. unbounded hardware poll (Dir 4.1: minimise run-time failures)
 */
static int32_t hw_send(uint8_t byte) { return (byte == 0U) ? -1 : 0; }

static void bad_transmit(void)
{
    uint32_t status;                 /* never initialised... */
    hw_send('A');                    /* return value ignored silently */
    if (status == 0U) { }            /* ...then read: UB */
}

static int32_t good_transmit(void)
{
    int32_t err = hw_send((uint8_t)'A');

    if (err != 0) { return err; }    /* propagate, don't swallow */

    (void)hw_send((uint8_t)'B');     /* deliberately ignored - say so (17.7) */
    return 0;
}

/* ================================================================== */
int main(void)
{
    const uint8_t zeros[4]   = {0U, 0U, 0U, 0U};
    const uint8_t has_one[4] = {0U, 0U, 7U, 0U};

    puts("=== Ex 1: bounds, braces, Boolean conditions ===");
    printf("  good_contains_nonzero(zeros,4)   = %s\n",
           good_contains_nonzero(zeros, 4U) ? "true" : "false");
    printf("  good_contains_nonzero(has_one,4) = %s\n",
           good_contains_nonzero(has_one, 4U) ? "true" : "false");
    printf("  good_contains_nonzero(NULL,4)    = %s (no crash)\n",
           good_contains_nonzero(NULL, 4U) ? "true" : "false");
    /* The bad version reads data[len] - one past the end. */
    printf("  bad version still 'works' here: %d  <- luck, not correctness\n",
           bad_contains_nonzero((char *)(uintptr_t)(const void *)zeros, 3));

    puts("\n=== Ex 2: signed/unsigned mixing and narrowing ===");
    printf("  good_scale(200, 50)   = %u  (saturated, not wrapped)\n", good_scale(200U, 50));
    printf("  good_scale(10, -100)  = %u  (clamped at 0)\n",           good_scale(10U, -100));
    printf("  bad_scale(200, 50)    = %u  (silently wrapped!)\n",      bad_scale(200U, 50));

    puts("\n=== Ex 3: switch completeness ===");
    printf("  good_state_name(ST_RUN)      = %s\n", good_state_name(ST_RUN));
    printf("  good_state_name((state_t)99) = %s  <- default caught corruption\n",
           good_state_name((state_t)99));
    printf("  bad_state_name((state_t)99)  = %s\n", bad_state_name((state_t)99));

    puts("\n=== Ex 4: macro double evaluation ===");
    {
        int32_t i = 5;
        int32_t r = BAD_MAX(i++, 3);     /* i incremented more than once */
        printf("  BAD_MAX(i++, 3): result=%d, i=%d  <- i moved twice\n", r, i);

        i = 5;
        r = good_max(i++, 3);
        printf("  good_max(i++, 3): result=%d, i=%d  <- i moved once\n", r, i);
    }

    puts("\n=== Ex 5: return values and initialisation ===");
    printf("  good_transmit() = %d\n", good_transmit());
    bad_transmit();   /* reads an uninitialised variable - UB */
    puts("  bad_transmit() read an uninitialised variable (try -fsanitize=undefined)");

    puts("\n=== Your turn ===");
    puts("  Re-read each bad_* function and write out the violation list");
    puts("  BEFORE looking at the comments. Then check 06_exercises/answers.md.");

    return 0;
}
