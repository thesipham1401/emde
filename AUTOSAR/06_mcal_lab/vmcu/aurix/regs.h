/* aurix/regs.h - AURIX TC3xx-style register model (simplified).
 * Register and field NAMES and the PCx/OMR/STM encodings follow the TC3xx User Manual.
 * Items marked "lab layout" use the lab's own bit positions. Addresses are not real. */
#ifndef VMCU_AURIX_REGS_H
#define VMCU_AURIX_REGS_H

#include <stdint.h>

#define VMCU_FLAVOR_NAME "aurix"

/* ---------------- PORT module: P00, P02, P10, P11, P13, P14, P15, P20, P21, P22, P23, P33 (16 pins each) ---------------- */
typedef struct {
    volatile uint32_t OUT;      /* output latch, bits 0..15 */
    volatile uint32_t OMR;      /* output modification: bits 0..15 PSx (set), 16..31 PCLx (clear); both = toggle; reads 0 */
    volatile uint32_t IOCR[4];  /* IOCR0, IOCR4, IOCR8, IOCR12: 5-bit PCx code per pin */
    volatile uint32_t IN;       /* pad levels, read-only */
} Vmcu_PortRegs;

#define VMCU_NUM_PORTS 12u
extern Vmcu_PortRegs Vmcu_AurixPorts[VMCU_NUM_PORTS];
extern const uint8_t Vmcu_AurixPortNumbers[VMCU_NUM_PORTS];
Vmcu_PortRegs *Vmcu_AurixPort(uint8_t portNumber);   /* NULL if the port is not modelled */

#define P00 (&Vmcu_AurixPorts[0])
#define P02 (&Vmcu_AurixPorts[1])
#define P10 (&Vmcu_AurixPorts[2])
#define P11 (&Vmcu_AurixPorts[3])
#define P13 (&Vmcu_AurixPorts[4])
#define P14 (&Vmcu_AurixPorts[5])
#define P15 (&Vmcu_AurixPorts[6])
#define P20 (&Vmcu_AurixPorts[7])
#define P21 (&Vmcu_AurixPorts[8])
#define P22 (&Vmcu_AurixPorts[9])
#define P23 (&Vmcu_AurixPorts[10])
#define P33 (&Vmcu_AurixPorts[11])

/* lab pin ID = port number * 16 + pin, e.g. P00.5 = 5, P33.4 = 532 */
#define VMCU_PIN_ID(port, pin)  ((uint16_t)((port) * 16u + (pin)))
#define VMCU_PIN_PORT(id)       ((uint8_t)((id) / 16u))
#define VMCU_PIN_INDEX(id)      ((uint8_t)((id) % 16u))

#define PORT_OMR_PS(pin)        (1u << (pin))
#define PORT_OMR_PCL(pin)       (1u << ((pin) + 16u))
#define PORT_IOCR_INDEX(pin)    ((pin) >> 2)                     /* IOCR[0] = IOCR0 holds pins 0..3 */
#define PORT_IOCR_PC_SHIFT(pin) (3u + 8u * ((pin) & 3u))         /* PCx in bits [7:3], [15:11], [23:19], [31:27] */
#define PORT_IOCR_PC_MASK(pin)  (0x1Fu << PORT_IOCR_PC_SHIFT(pin))

/* PCx codes (TC3xx User Manual, Ports chapter) */
#define PORT_PC_INPUT_NOPULL    0x00u
#define PORT_PC_INPUT_PULLDOWN  0x01u
#define PORT_PC_INPUT_PULLUP    0x02u
#define PORT_PC_OUTPUT          0x10u   /* output, push-pull; | ALT number (0 = GPIO) */
#define PORT_PC_OPENDRAIN       0x08u   /* add to an output code for open-drain */
#define PORT_PC_ALT_MASK        0x07u

/* ---------------- STM0, STM1: system timers ---------------- */
typedef struct {
    volatile uint32_t TIM0;     /* free-running counter, low 32 bits, read-only */
    volatile uint32_t CMP[2];   /* CMP0, CMP1 */
    volatile uint32_t CMCON;    /* compare match control */
    volatile uint32_t ICR;      /* interrupt control */
    volatile uint32_t ISCR;     /* interrupt set/clear, reads 0 */
} Vmcu_StmRegs;

extern Vmcu_StmRegs Vmcu_AurixStm[2];
#define STM0 (&Vmcu_AurixStm[0])
#define STM1 (&Vmcu_AurixStm[1])

#define STM_CMCON_MSIZE_SHIFT(x)  (16u * (x))          /* MSIZE0 [4:0], MSIZE1 [20:16] */
#define STM_CMCON_MSTART_SHIFT(x) (16u * (x) + 8u)     /* MSTART0 [12:8], MSTART1 [28:24] */
#define STM_CMCON_FIELD_MASK      0x1Fu
#define STM_ICR_CMPEN(x)          (1u << (4u * (x)))       /* CMP0EN bit 0, CMP1EN bit 4 */
#define STM_ICR_CMPIR(x)          (1u << (4u * (x) + 1u))  /* CMP0IR bit 1, CMP1IR bit 5 (status) */
#define STM_ISCR_CMPIRR(x)        (1u << (2u * (x)))       /* clear CMPxIR */
#define STM_ISCR_CMPIRS(x)        (1u << (2u * (x) + 1u))  /* set CMPxIR */

/* ---------------- SRC: service request control for the STM compares ---------------- */
typedef struct {
    volatile uint32_t STMSR[2][2];   /* [stm][compare]: SRC_STM0SR0, SRC_STM0SR1, SRC_STM1SR0, SRC_STM1SR1 */
} Vmcu_SrcRegs;
extern Vmcu_SrcRegs Vmcu_AurixSrc;
#define SRC (&Vmcu_AurixSrc)
#define SRC_SRE (1u << 10)            /* service request enable */

/* ---------------- SCU clock control (lab layout for bit positions) ---------------- */
typedef struct {
    volatile uint32_t OSCCON;      /* fixed 20 MHz crystal, read-only in the lab */
    volatile uint32_t SYSPLLCON0;  /* NDIV, PLLPWD, PDIV */
    volatile uint32_t SYSPLLCON1;  /* K2DIV */
    volatile uint32_t SYSPLLSTAT;  /* PLOCK, read-only */
    volatile uint32_t CCUCON0;     /* STMDIV, CLKSEL */
} Vmcu_ScuRegs;
extern Vmcu_ScuRegs Vmcu_AurixScu;
#define SCU (&Vmcu_AurixScu)

#define SCU_SYSPLLCON0_NDIV_SHIFT   9u    /* lab layout: NDIV [15:9] */
#define SCU_SYSPLLCON0_NDIV_MASK    0x7Fu
#define SCU_SYSPLLCON0_PLLPWD       (1u << 16)   /* lab layout: 1 = PLL powered */
#define SCU_SYSPLLCON0_PDIV_SHIFT   24u   /* lab layout: PDIV [26:24] */
#define SCU_SYSPLLCON0_PDIV_MASK    0x7u
#define SCU_SYSPLLCON1_K2DIV_SHIFT  0u    /* lab layout: K2DIV [2:0] */
#define SCU_SYSPLLCON1_K2DIV_MASK   0x7u
#define SCU_SYSPLLSTAT_PLOCK        (1u << 2)    /* lab layout */
#define SCU_CCUCON0_STMDIV_SHIFT    0u    /* lab layout: STMDIV [3:0], 1..15 */
#define SCU_CCUCON0_STMDIV_MASK     0xFu
#define SCU_CCUCON0_CLKSEL_SHIFT    28u   /* lab layout: CLKSEL [29:28]: 0 = back-up 100 MHz, 1 = PLL0 */
#define SCU_CCUCON0_CLKSEL_MASK     0x3u

#define VMCU_FOSC_HZ        20000000u
#define VMCU_BACKUP_HZ      100000000u
#define VMCU_PLL_LOCK_NS    50000u
#define VMCU_VCO_MIN_HZ     400000000u
#define VMCU_VCO_MAX_HZ     800000000u

/* ---------------- interrupt sources ---------------- */
typedef enum {
    IRQ_STM0_SR0 = 0,  /* STM0 compare 0 */
    IRQ_STM0_SR1,      /* STM0 compare 1 */
    IRQ_STM1_SR0,
    IRQ_STM1_SR1,
    IRQ_COUNT
} Irq_SourceType;

#endif /* VMCU_AURIX_REGS_H */
