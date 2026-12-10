/* spc58/regs.h - ST SPC58-style register model (simplified).
 * Register and field NAMES follow the SPC58 reference manual, with bit positions converted to
 * LSB = 0 numbering (the manual numbers bits PowerPC-style, bit 0 = MSB).
 * Items marked "lab layout" use the lab's own bit positions. Addresses are not real. */
#ifndef VMCU_SPC58_REGS_H
#define VMCU_SPC58_REGS_H

#include <stdint.h>

#define VMCU_FLAVOR_NAME "spc58"

/* ---------------- SIUL2: 128 pins PA0..PH15, lab pin ID = MSCR index ---------------- */
#define VMCU_NUM_PINS 128u

typedef struct {
    volatile uint32_t MSCR[VMCU_NUM_PINS];  /* pad configuration, one per pin */
    volatile uint8_t  GPDO[VMCU_NUM_PINS];  /* lab layout: one byte per pin, PDO in bit 0 */
    volatile uint8_t  GPDI[VMCU_NUM_PINS];  /* lab layout: one byte per pin, PDI in bit 0, read-only */
} Vmcu_Siul2Regs;
extern Vmcu_Siul2Regs Vmcu_Spc58Siul2;
#define SIUL2 (&Vmcu_Spc58Siul2)

/* lab pin ID = port * 16 + pin, port A = 0 ... H = 7, e.g. PA5 = 5, PB1 = 17 */
#define VMCU_PIN_ID(port, pin)  ((uint16_t)((port) * 16u + (pin)))
#define VMCU_PIN_PORT(id)       ((uint8_t)((id) / 16u))
#define VMCU_PIN_INDEX(id)      ((uint8_t)((id) % 16u))

#define SIUL2_MSCR_OBE        (1u << 25)   /* output buffer enable */
#define SIUL2_MSCR_ODE        (1u << 24)   /* open-drain enable */
#define SIUL2_MSCR_IBE        (1u << 19)   /* input buffer enable */
#define SIUL2_MSCR_PUS        (1u << 17)   /* pull select: 1 = up, 0 = down */
#define SIUL2_MSCR_PUE        (1u << 16)   /* pull enable */
#define SIUL2_MSCR_SSS_SHIFT  0u           /* source signal select: 0 = GPIO (GPDO), 1..15 = alternate */
#define SIUL2_MSCR_SSS_MASK   0xFu

/* ---------------- PIT: periodic interrupt timer, 4 channels ---------------- */
typedef struct {
    volatile uint32_t LDVAL;   /* load value: period = LDVAL + 1 ticks */
    volatile uint32_t CVAL;    /* current value, counts down, read-only */
    volatile uint32_t TCTRL;   /* TEN, TIE */
    volatile uint32_t TFLG;    /* TIF, write 1 to clear */
} Vmcu_PitChRegs;

typedef struct {
    volatile uint32_t MCR;     /* MDIS: 1 = module disabled (reset value) */
    Vmcu_PitChRegs    CH[4];
} Vmcu_PitRegs;
extern Vmcu_PitRegs Vmcu_Spc58Pit;
#define PIT (&Vmcu_Spc58Pit)

#define PIT_MCR_MDIS    (1u << 1)
#define PIT_TCTRL_TEN   (1u << 0)
#define PIT_TCTRL_TIE   (1u << 1)
#define PIT_TFLG_TIF    (1u << 0)

/* ---------------- INTC: priority per interrupt source (lab: only the PIT sources) ---------------- */
typedef struct {
    volatile uint32_t PSR[4];  /* lab layout: 32-bit, PRIN bits 3:0; 0 = source disabled */
} Vmcu_IntcRegs;
extern Vmcu_IntcRegs Vmcu_Spc58Intc;
#define INTC (&Vmcu_Spc58Intc)
#define INTC_PSR_PRIN_MASK 0xFu

/* ---------------- clocks: PLLDIG, MC_ME, MC_CGM (lab layout for bit positions) ---------------- */
typedef struct {
    volatile uint32_t PLL0DV;  /* PREDIV, MFD, RFDPHI */
    volatile uint32_t PLL0SR;  /* LOCK, read-only */
} Vmcu_PllRegs;
extern Vmcu_PllRegs Vmcu_Spc58Pll;
#define PLLDIG (&Vmcu_Spc58Pll)

#define PLLDIG_PLL0DV_MFD_SHIFT     0u    /* lab layout: MFD [6:0], 8..127 */
#define PLLDIG_PLL0DV_MFD_MASK      0x7Fu
#define PLLDIG_PLL0DV_PREDIV_SHIFT  12u   /* lab layout: PREDIV [14:12], 1..7 */
#define PLLDIG_PLL0DV_PREDIV_MASK   0x7u
#define PLLDIG_PLL0DV_RFDPHI_SHIFT  16u   /* lab layout: RFDPHI [21:16], 1..63 */
#define PLLDIG_PLL0DV_RFDPHI_MASK   0x3Fu
#define PLLDIG_PLL0SR_LOCK          (1u << 2)

typedef struct {
    volatile uint32_t GS;       /* global status: S_CURRENT_MODE, S_MTRANS, S_SYSCLK; read-only */
    volatile uint32_t MCTL;     /* mode control: TARGET_MODE, KEY */
    volatile uint32_t DRUN_MC;  /* DRUN mode configuration: SYSCLK */
} Vmcu_MeRegs;
extern Vmcu_MeRegs Vmcu_Spc58Me;
#define MC_ME (&Vmcu_Spc58Me)

#define MC_ME_GS_S_CURRENT_MODE_SHIFT 28u
#define MC_ME_GS_S_MTRANS             (1u << 27)
#define MC_ME_GS_S_SYSCLK_MASK        0xFu         /* bits 3:0 */
#define MC_ME_MCTL_TARGET_MODE_SHIFT  28u
#define MC_ME_MCTL_KEY_MASK           0xFFFFu
#define MC_ME_MCTL_KEY                0x5AF0u
#define MC_ME_MCTL_INVKEY             0xA50Fu
#define MC_ME_MODE_DRUN               3u
#define MC_ME_MC_SYSCLK_MASK          0xFu         /* bits 3:0 */
#define MC_ME_SYSCLK_IRC              0u           /* 16 MHz internal RC */
#define MC_ME_SYSCLK_PLL_PHI          2u

typedef struct {
    volatile uint32_t SC_DC0;   /* system clock divider 0: peripheral clock fPER */
} Vmcu_CgmRegs;
extern Vmcu_CgmRegs Vmcu_Spc58Cgm;
#define MC_CGM (&Vmcu_Spc58Cgm)

#define MC_CGM_DC_DE         (1u << 31)    /* divider enable */
#define MC_CGM_DC_DIV_SHIFT  16u           /* lab layout: DIV [19:16], divide by DIV + 1 */
#define MC_CGM_DC_DIV_MASK   0xFu

#define VMCU_XOSC_HZ        40000000u
#define VMCU_IRC_HZ         16000000u
#define VMCU_PLL_LOCK_NS    50000u
#define VMCU_MTRANS_NS      10000u
#define VMCU_VCO_MIN_HZ     600000000u
#define VMCU_VCO_MAX_HZ     1200000000u

/* ---------------- interrupt sources ---------------- */
typedef enum {
    IRQ_PIT_CH0 = 0,
    IRQ_PIT_CH1,
    IRQ_PIT_CH2,
    IRQ_PIT_CH3,
    IRQ_COUNT
} Irq_SourceType;

#endif /* VMCU_SPC58_REGS_H */
