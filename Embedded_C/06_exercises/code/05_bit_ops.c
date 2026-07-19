/* 05_bit_ops.c - bit manipulation idioms with self-checking tests
 *
 * Build: gcc -std=c99 -Wall -Wextra -o 05_bits 05_bit_ops.c
 * Companion notes: 01_core_language/05_bit_manipulation.md
 */
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

#define BIT(n)  (1UL << (n))

/* Field defined by position + mask, CMSIS style */
#define MODE_Pos  4U
#define MODE_Msk  (0x0FUL << MODE_Pos)

static uint32_t g_pass = 0U, g_fail = 0U;

static void check(const char *what, uint32_t got, uint32_t want)
{
    if (got == want) { g_pass++; printf("  [ok]   %-38s 0x%08X\n", what, got); }
    else { g_fail++;  printf("  [FAIL] %-38s got 0x%08X want 0x%08X\n", what, got, want); }
}

/* ---- safe helpers: typed, no double evaluation ---- */
static inline uint32_t field_write(uint32_t reg, uint32_t msk, uint32_t pos, uint32_t v)
{
    return (reg & ~msk) | ((v << pos) & msk);   /* trailing mask = overflow guard */
}
static inline uint32_t field_read(uint32_t reg, uint32_t msk, uint32_t pos)
{
    return (reg & msk) >> pos;
}
static inline bool is_pow2(uint32_t x)
{
    return (x != 0UL) && ((x & (x - 1UL)) == 0UL);
}
static inline uint8_t popcount32(uint32_t x)
{
    uint8_t c = 0U;
    while (x != 0UL) { x &= (x - 1UL); c++; }    /* one iteration per set bit */
    return c;
}
static inline uint32_t round_up_pow2(uint32_t v, uint32_t a)
{
    return (v + (a - 1UL)) & ~(a - 1UL);
}

/* ---- simulated write-1-to-clear status register ---- */
static uint32_t sr_read(uint32_t sr) { return sr; }
static uint32_t sr_write_w1c(uint32_t sr, uint32_t written)
{
    return sr & ~written;    /* bits written as 1 are cleared */
}

int main(void)
{
    puts("=== The four fundamental operations ===");
    {
        uint32_t reg = 0UL;
        reg |=  BIT(3);                 check("set bit 3",    reg, 0x00000008UL);
        reg |=  BIT(5);                 check("set bit 5",    reg, 0x00000028UL);
        reg &= ~BIT(3);                 check("clear bit 3",  reg, 0x00000020UL);
        reg ^=  BIT(5);                 check("toggle bit 5", reg, 0x00000000UL);
        reg ^=  BIT(5);                 check("toggle back",  reg, 0x00000020UL);
        printf("  test  bit 5 set? %s\n", ((reg & BIT(5)) != 0UL) ? "yes" : "no");
        printf("  test  bit 3 set? %s\n", ((reg & BIT(3)) != 0UL) ? "yes" : "no");
    }

    puts("\n=== Multi-bit field read/modify/write ===");
    {
        uint32_t reg = 0xFFFFFFFFUL;
        reg = field_write(reg, MODE_Msk, MODE_Pos, 0x5UL);
        check("write MODE=5 into 0xFFFFFFFF", reg, 0xFFFFFF5FUL);
        check("read MODE back", field_read(reg, MODE_Msk, MODE_Pos), 0x5UL);
        /* oversized value is clamped by the trailing mask, neighbours safe */
        reg = field_write(reg, MODE_Msk, MODE_Pos, 0xFFUL);
        check("oversized value is masked", field_read(reg, MODE_Msk, MODE_Pos), 0x0FUL);
    }

    puts("\n=== Why 1UL, not 1 ===");
    {
        uint32_t ok = 1UL << 31;
        check("1UL << 31 (defined)", ok, 0x80000000UL);
        puts("  1 << 31 shifts into the sign bit of an int == UNDEFINED BEHAVIOR.");
        puts("  Shifting by >= the type width is also UB.");
    }

    puts("\n=== Idioms ===");
    {
        check("clear lowest set bit of 0b1100", 0x0CUL & (0x0CUL - 1UL), 0x08UL);
        check("isolate lowest set bit of 0b1100", 0x0CUL & (~0x0CUL + 1UL), 0x04UL);
        printf("  is_pow2(64)  = %s\n", is_pow2(64UL)  ? "true" : "false");
        printf("  is_pow2(63)  = %s\n", is_pow2(63UL)  ? "true" : "false");
        printf("  is_pow2(0)   = %s  (0 excluded deliberately)\n", is_pow2(0UL) ? "true" : "false");
        printf("  popcount32(0xF0F0F0F0) = %u\n", popcount32(0xF0F0F0F0UL));
        check("round_up_pow2(17, 8)", round_up_pow2(17UL, 8UL), 24UL);
        check("round_up_pow2(16, 8)", round_up_pow2(16UL, 8UL), 16UL);
    }

    puts("\n=== GOTCHA: read-modify-write on a W1C status register ===");
    {
        /* Hardware has bit0 (handled) and bit2 (NOT yet handled) pending. */
        uint32_t sr = BIT(0) | BIT(2);

        /* WRONG: |= reads both pending bits and writes them back -> clears bit2 */
        uint32_t rmw = sr_read(sr) | BIT(0);
        uint32_t after_wrong = sr_write_w1c(sr, rmw);
        check("WRONG sr |= BIT(0) -> lost bit2", after_wrong, 0x00000000UL);

        /* RIGHT: write only the bit you intend to clear */
        uint32_t after_right = sr_write_w1c(sr, BIT(0));
        check("RIGHT sr = BIT(0)  -> bit2 kept", after_right, BIT(2));
        puts("  -> An unhandled interrupt flag silently vanished in the WRONG case.");
    }

    printf("\n=== %u passed, %u failed ===\n", g_pass, g_fail);
    return (g_fail == 0U) ? 0 : 1;
}
