/* 07_register_sim.c - memory-mapped I/O idioms, simulated in RAM
 *
 * Practise register access, W1C semantics, and driver bring-up order with no
 * hardware. The "peripheral" is a struct in RAM; the idioms are identical to
 * real CMSIS-style code.
 *
 * Build: gcc -std=c99 -Wall -Wextra -o 07_reg 07_register_sim.c
 * Companion notes: 02_bare_metal/01_memory_mapped_io.md
 */
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* ------------------------------------------------------------------ */
/* A CMSIS-style register block. On target this would be at a fixed    */
/* address; here we point it at a RAM struct so it is host-testable.   */
/* ------------------------------------------------------------------ */
typedef struct {
    volatile uint32_t CR;         /* 0x00 control        (rw) */
    volatile uint32_t SR;         /* 0x04 status         (w1c) */
    uint32_t RESERVED0[2];        /* 0x08..0x0F reserved - declare the gap! */
    volatile uint32_t DR;         /* 0x10 data           (rw) */
    volatile uint32_t BSRR;       /* 0x14 atomic set/reset (wo) */
} PERIPH_TypeDef;

/* Verify the layout matches the datasheet - free, at compile time */
_Static_assert(offsetof(PERIPH_TypeDef, SR)   == 0x04U, "SR offset");
_Static_assert(offsetof(PERIPH_TypeDef, DR)   == 0x10U, "DR offset (reserved gap!)");
_Static_assert(offsetof(PERIPH_TypeDef, BSRR) == 0x14U, "BSRR offset");

static PERIPH_TypeDef sim_hw;                 /* the "hardware" */
#define PERIPH (&sim_hw)

/* Bit definitions, CMSIS naming convention */
#define CR_ENABLE_Pos    0U
#define CR_ENABLE_Msk    (1UL << CR_ENABLE_Pos)
#define CR_MODE_Pos      1U
#define CR_MODE_Msk      (3UL << CR_MODE_Pos)
#define CR_IE_Pos        3U
#define CR_IE_Msk        (1UL << CR_IE_Pos)

#define SR_TXE_Pos       0U
#define SR_TXE_Msk       (1UL << SR_TXE_Pos)
#define SR_RXNE_Pos      1U
#define SR_RXNE_Msk      (1UL << SR_RXNE_Pos)
#define SR_ERR_Pos       2U
#define SR_ERR_Msk       (1UL << SR_ERR_Pos)

/* Simulated clock gate: writes are ignored while the clock is off,
 * exactly like real hardware. This models the #1 bring-up mistake. */
static bool sim_clock_on = false;

static void hw_write_cr(uint32_t v)
{
    if (sim_clock_on) { PERIPH->CR = v; }
    /* else: silently dropped - the classic "my driver does nothing" */
}

/* Simulated W1C: writing a 1 clears that status bit */
static void hw_write_sr_w1c(uint32_t written)
{
    PERIPH->SR &= ~written;
}

/* --------------------------- error codes --------------------------- */
typedef enum { ERR_OK = 0, ERR_TIMEOUT = -1, ERR_PARAM = -2 } err_t;

/* Bounded poll - never spin forever on hardware */
static err_t wait_flag(volatile const uint32_t *reg, uint32_t mask, uint32_t tries)
{
    while (((*reg & mask) == 0UL) && (tries > 0U)) { tries--; }
    return (tries > 0U) ? ERR_OK : ERR_TIMEOUT;
}

int main(void)
{
    puts("=== 1. Clock gating: writes are dropped while the clock is off ===");
    sim_hw.CR = 0UL;
    hw_write_cr(CR_ENABLE_Msk);
    printf("  clock OFF, wrote CR=0x%08X -> CR reads 0x%08X  %s\n",
           (unsigned)CR_ENABLE_Msk, PERIPH->CR,
           (PERIPH->CR == 0UL) ? "(dropped, as on real HW)" : "");

    sim_clock_on = true;                      /* RCC->xxxENR |= ... */
    (void)sim_clock_on;                       /* read-back: let it take effect */
    puts("  -> clock enabled");

    puts("\n=== 2. Bring-up order: clock -> config (disabled) -> IE -> enable ===");
    {
        uint32_t cr = 0UL;
        cr = (cr & ~CR_MODE_Msk) | ((2UL << CR_MODE_Pos) & CR_MODE_Msk);  /* mode=2 */
        hw_write_cr(cr);
        printf("  configured MODE=2 while disabled : CR=0x%08X\n", PERIPH->CR);

        cr |= CR_IE_Msk;
        hw_write_cr(cr);
        printf("  interrupt enable                 : CR=0x%08X\n", PERIPH->CR);

        cr |= CR_ENABLE_Msk;
        hw_write_cr(cr);
        printf("  peripheral enabled LAST          : CR=0x%08X\n", PERIPH->CR);
        printf("  read MODE back                   : %u\n",
               (unsigned)((PERIPH->CR & CR_MODE_Msk) >> CR_MODE_Pos));
    }

    puts("\n=== 3. W1C status register: |= destroys unhandled flags ===");
    {
        /* Hardware raises TXE (we will handle) and ERR (not handled yet) */
        sim_hw.SR = SR_TXE_Msk | SR_ERR_Msk;
        printf("  initial SR = 0x%08X (TXE + ERR pending)\n", PERIPH->SR);

        /* WRONG: read-modify-write writes ERR back as 1 -> clears it */
        {
            uint32_t rmw = PERIPH->SR | SR_TXE_Msk;
            hw_write_sr_w1c(rmw);
            printf("  WRONG: SR |= TXE  -> SR = 0x%08X  ERR %s\n",
                   PERIPH->SR,
                   ((PERIPH->SR & SR_ERR_Msk) != 0UL) ? "kept" : "LOST (silent bug)");
        }

        /* RIGHT: assign only the bit being cleared */
        sim_hw.SR = SR_TXE_Msk | SR_ERR_Msk;      /* restore */
        hw_write_sr_w1c(SR_TXE_Msk);
        printf("  RIGHT: SR  = TXE  -> SR = 0x%08X  ERR %s\n",
               PERIPH->SR,
               ((PERIPH->SR & SR_ERR_Msk) != 0UL) ? "kept" : "lost");
    }

    puts("\n=== 4. Atomic set/reset (BSRR-style) beats read-modify-write ===");
    {
        sim_hw.DR = 0UL;
        /* One write, no read: cannot race with an ISR */
        sim_hw.DR |= (1UL << 5);          /* the RMW form, shown for contrast */
        printf("  DR |= BIT(5)      : 0x%08X  (load-or-store: 3 ops, racy)\n", PERIPH->DR);
        sim_hw.BSRR = (1UL << 5);
        printf("  BSRR = BIT(5)     : single atomic write, ISR-safe\n");
        sim_hw.BSRR = (1UL << (5U + 16U));
        printf("  BSRR = BIT(5+16)  : atomic clear of the same pin\n");
    }

    puts("\n=== 5. Bounded polling with a timeout ===");
    {
        sim_hw.SR = 0UL;                                  /* flag never sets */
        err_t e = wait_flag(&PERIPH->SR, SR_RXNE_Msk, 1000U);
        printf("  poll for RXNE (never set) -> %s\n",
               (e == ERR_TIMEOUT) ? "ERR_TIMEOUT (good: bounded)" : "ERR_OK");

        sim_hw.SR = SR_RXNE_Msk;                          /* now it is set  */
        e = wait_flag(&PERIPH->SR, SR_RXNE_Msk, 1000U);
        printf("  poll for RXNE (set)       -> %s\n",
               (e == ERR_OK) ? "ERR_OK" : "ERR_TIMEOUT");
        puts("  -> An unbounded while() here would hang the product forever.");
    }

    puts("\n=== 6. Read-only registers can be enforced by the type ===");
    puts("  volatile const uint32_t SR;  -> a stray SR = x; becomes a COMPILE ERROR");
    puts("  (CMSIS spells these __IM / __OM / __IOM)");

    return 0;
}
