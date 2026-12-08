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
    volatile uint32_t IMCR[64];             /* input mux: which pad feeds a peripheral input, SSS in bits 3:0 */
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

#define SIUL2_IMCR_SSS_MASK   0xFu
#define SIUL2_IMCR_DSPI0_SIN  40u          /* lab layout: IMCR index of the DSPI_0 SIN (MISO) input */

/* ---------------- DSPI_0: SPI unit, master mode only (bit positions as in the manual, LSB = 0) ---------------- */
typedef struct {
    volatile uint32_t MCR;       /* module configuration */
    volatile uint32_t TCR;       /* transfer count (not modelled) */
    volatile uint32_t CTAR[2];   /* clock and transfer attributes */
    volatile uint32_t SR;        /* status, write 1 to clear */
    volatile uint32_t RSER;      /* interrupt and DMA request select and enable */
    volatile uint32_t PUSHR;     /* TX FIFO push: command bits 31:16, data 15:0 */
    volatile uint32_t POPR;      /* RX FIFO pop, read-only */
} Vmcu_DspiRegs;
extern Vmcu_DspiRegs Vmcu_Spc58Dspi0;
#define DSPI_0 (&Vmcu_Spc58Dspi0)

#define DSPI_MCR_MSTR        (1u << 31)
#define DSPI_MCR_CONT_SCKE   (1u << 30)
#define DSPI_MCR_ROOE        (1u << 24)   /* RX FIFO overflow: 1 = overwrite the newest entry, 0 = drop the new frame */
#define DSPI_MCR_PCSIS_SHIFT 16u          /* PCSISn = bit 16 + n: inactive level of CSn, 1 = high */
#define DSPI_MCR_PCSIS(n)    (1u << (16u + (n)))
#define DSPI_MCR_MDIS        (1u << 14)
#define DSPI_MCR_CLR_TXF     (1u << 11)
#define DSPI_MCR_CLR_RXF     (1u << 10)
#define DSPI_MCR_HALT        (1u << 0)
#define DSPI_MCR_RESET       (DSPI_MCR_MDIS | DSPI_MCR_HALT)

#define DSPI_CTAR_DBR        (1u << 31)
#define DSPI_CTAR_FMSZ_SHIFT 27u          /* frame size - 1, 3..15 */
#define DSPI_CTAR_FMSZ_MASK  0xFu
#define DSPI_CTAR_CPOL       (1u << 26)
#define DSPI_CTAR_CPHA       (1u << 25)
#define DSPI_CTAR_LSBFE      (1u << 24)
#define DSPI_CTAR_PCSSCK_SHIFT 22u        /* CS-to-SCK prescaler 1, 3, 5, 7 */
#define DSPI_CTAR_PASC_SHIFT   20u        /* after-SCK prescaler 1, 3, 5, 7 */
#define DSPI_CTAR_PDT_SHIFT    18u        /* delay-after-transfer prescaler 1, 3, 5, 7 */
#define DSPI_CTAR_PBR_SHIFT    16u        /* baud prescaler 2, 3, 5, 7 */
#define DSPI_CTAR_CSSCK_SHIFT  12u        /* CS-to-SCK scaler 2^(n+1) */
#define DSPI_CTAR_ASC_SHIFT    8u         /* after-SCK scaler 2^(n+1) */
#define DSPI_CTAR_DT_SHIFT     4u         /* delay-after-transfer scaler 2^(n+1) */
#define DSPI_CTAR_BR_SHIFT     0u         /* baud scaler 2, 4, 6, 8, 16 ... 32768 */
#define DSPI_CTAR_P_MASK       0x3u
#define DSPI_CTAR_S_MASK       0xFu
#define DSPI_CTAR_RESET        (15u << DSPI_CTAR_FMSZ_SHIFT)   /* 16-bit frames */

#define DSPI_PUSHR_CONT        (1u << 31)
#define DSPI_PUSHR_CTAS_SHIFT  28u        /* which CTAR, 0..1 in the lab */
#define DSPI_PUSHR_CTAS_MASK   0x7u
#define DSPI_PUSHR_EOQ         (1u << 27)
#define DSPI_PUSHR_PCS_SHIFT   16u        /* PCSn = bit 16 + n: 1 = assert CSn for this frame */
#define DSPI_PUSHR_PCS(n)      (1u << (16u + (n)))
#define DSPI_PUSHR_TXDATA_MASK 0xFFFFu

#define DSPI_SR_TCF          (1u << 31)
#define DSPI_SR_TXRXS        (1u << 30)
#define DSPI_SR_EOQF         (1u << 28)
#define DSPI_SR_TFUF         (1u << 27)
#define DSPI_SR_TFFF         (1u << 25)
#define DSPI_SR_RFOF         (1u << 19)
#define DSPI_SR_RFDF         (1u << 17)
#define DSPI_SR_TXCTR_SHIFT  12u
#define DSPI_SR_RXCTR_SHIFT  4u
#define DSPI_SR_CTR_MASK     0xFu
#define DSPI_SR_W1C          (DSPI_SR_TCF | DSPI_SR_EOQF | DSPI_SR_TFUF | DSPI_SR_TFFF | DSPI_SR_RFOF | DSPI_SR_RFDF)

#define DSPI_RSER_TCF_RE     (1u << 31)
#define DSPI_RSER_EOQF_RE    (1u << 28)
#define DSPI_RSER_TFUF_RE    (1u << 27)
#define DSPI_RSER_TFFF_RE    (1u << 25)
#define DSPI_RSER_TFFF_DIRS  (1u << 24)
#define DSPI_RSER_RFOF_RE    (1u << 19)
#define DSPI_RSER_RFDF_RE    (1u << 17)
#define DSPI_RSER_RFDF_DIRS  (1u << 16)

#define DSPI_FIFO_MAX        16u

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
