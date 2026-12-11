/* aurix/regs.h - AURIX TC3xx-style register model (simplified).
 * Register and field NAMES and the PCx/OMR/STM encodings follow the TC3xx User Manual.
 * Items marked "lab layout" use the lab's own bit positions. Addresses are not real. */
#ifndef VMCU_AURIX_REGS_H
#define VMCU_AURIX_REGS_H

#include <stdint.h>

#define VMCU_FLAVOR_NAME "aurix"

/* ---------------- PORT module: P00, P02, P10, P11, P12, P13, P14, P15, P20, P21, P22, P23, P32, P33, P34 ----------------
 * (16 pin slots each; which pins a port has depends on the chip, see Vmcu_AurixChip) */
typedef struct {
    volatile uint32_t OUT;      /* output latch, bits 0..15 */
    volatile uint32_t OMR;      /* output modification: bits 0..15 PSx (set), 16..31 PCLx (clear); both = toggle; reads 0 */
    volatile uint32_t IOCR[4];  /* IOCR0, IOCR4, IOCR8, IOCR12: 5-bit PCx code per pin */
    volatile uint32_t IN;       /* pad levels, read-only */
} Vmcu_PortRegs;

#define VMCU_NUM_PORTS 15u
extern Vmcu_PortRegs Vmcu_AurixPorts[VMCU_NUM_PORTS];
extern const uint8_t Vmcu_AurixPortNumbers[VMCU_NUM_PORTS];
Vmcu_PortRegs *Vmcu_AurixPort(uint8_t portNumber);   /* NULL if the port is not modelled */

/* The pins and alternate functions of the chip on the board (generated Chip_Cfg.c, from the MCU variant:
 * the chip's pin table, or the lab's own limits for a variant without a chip). A pin the package does not
 * have reads 0 and ignores writes; an output function ALTn the pin does not have drives nothing; an
 * input-only pin (no O0 in the data sheet) drives nothing in any output mode. */
typedef struct {
    const char *name;                        /* "tc36x", "tc33x", or "lab" */
    uint16_t    pins[VMCU_NUM_PORTS];        /* bit i: pin i of the port exists */
    uint8_t     alts[VMCU_NUM_PORTS][16];    /* bit n: the pin has the output function ALTn (n = 1..7) */
    uint16_t    inputOnly[VMCU_NUM_PORTS];   /* bit i: pin i of the port has no output at all */
} Vmcu_AurixChip;
extern const Vmcu_AurixChip Vmcu_AurixChipPins;

#define P00 (&Vmcu_AurixPorts[0])
#define P02 (&Vmcu_AurixPorts[1])
#define P10 (&Vmcu_AurixPorts[2])
#define P11 (&Vmcu_AurixPorts[3])
#define P12 (&Vmcu_AurixPorts[4])
#define P13 (&Vmcu_AurixPorts[5])
#define P14 (&Vmcu_AurixPorts[6])
#define P15 (&Vmcu_AurixPorts[7])
#define P20 (&Vmcu_AurixPorts[8])
#define P21 (&Vmcu_AurixPorts[9])
#define P22 (&Vmcu_AurixPorts[10])
#define P23 (&Vmcu_AurixPorts[11])
#define P32 (&Vmcu_AurixPorts[12])
#define P33 (&Vmcu_AurixPorts[13])
#define P34 (&Vmcu_AurixPorts[14])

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

/* ---------------- SRC: service request nodes (lab layout, see the MCU page "Interrupts") ---------------- */
typedef struct {
    volatile uint32_t STMSR[2][2];    /* [stm][compare]: SRC_STM0SR0, SRC_STM0SR1, SRC_STM1SR0, SRC_STM1SR1 */
    volatile uint32_t QSPISR[4][4];   /* [module][QSPI_SR_TX..QSPI_SR_ERR]: SRC_QSPInTX, RX, PT, ERR */
    volatile uint32_t DMACH[16];      /* SRC_DMACHn: channel n's interrupt */
} Vmcu_SrcRegs;
extern Vmcu_SrcRegs Vmcu_AurixSrc;
#define SRC (&Vmcu_AurixSrc)
#define SRC_SRPN_MASK   0xFFu         /* service request priority, 0..255; higher wins */
#define SRC_SRE         (1u << 10)    /* service request enable */
#define SRC_TOS_SHIFT   11u           /* type of service: 0 = CPU0, 1 = DMA channel SRPN (TC3xx fact, unverified, see MCU §4) */
#define SRC_TOS_MASK    0x3u
#define SRC_SRR         (1u << 24)    /* request pending (read-only; cleared when the CPU takes it or by CLRR) */
#define SRC_CLRR        (1u << 25)    /* write 1: clear SRR */
#define QSPI_SR_TX  0u                /* the TX FIFO became empty */
#define QSPI_SR_RX  1u                /* a frame's reply entered the RX FIFO */
#define QSPI_SR_PT  2u                /* a frame with BACON.LAST ended */
#define QSPI_SR_ERR 3u                /* an ERRORFLAGS bit was set */

/* ---------------- QSPI0..QSPI3: SPI units, master mode only ----------------
 * Only the board's module (Vmcu_SpiBenchMcu.module) is on the wire; the others keep their registers.
 * Positions follow the TC3xx manual except where marked lab layout. The lab drops the BACON
 * prescalers (IPRE, LPRE, TPRE): one delay unit is (TQ + 1) x (Q + 1) module clocks. */
typedef struct {
    volatile uint32_t GLOBALCON;     /* TQ, EN, MS */
    volatile uint32_t GLOBALCON1;    /* lab layout: request enables */
    volatile uint32_t ECON[8];       /* per channel (= CS line): Q, A, B, C, CPH, CPOL, BE */
    volatile uint32_t STATUS;        /* ERRORFLAGS, TXF, RXF, PT1F, FIFO levels; read-only */
    volatile uint32_t SSOC;          /* AOL (active level) and OEN (output enable) per CS */
    volatile uint32_t PISEL;         /* MRIS: MISO input select */
    volatile uint32_t FLAGSCLEAR;    /* write 1 to clear the STATUS flag at the same position; reads 0 */
    volatile uint32_t BACONENTRY;    /* the frame format for the next DATAENTRY writes */
    volatile uint32_t DATAENTRY;     /* TX FIFO push, with the current BACON */
    volatile uint32_t RXEXIT;        /* RX FIFO pop, read-only */
} Vmcu_QspiRegs;
#define VMCU_QSPI_MODULES 4u
extern Vmcu_QspiRegs Vmcu_AurixQspi[VMCU_QSPI_MODULES];
#define QSPI(n) (&Vmcu_AurixQspi[(n)])
#define QSPI0   QSPI(0u)
#define QSPI1   QSPI(1u)
#define QSPI2   QSPI(2u)
#define QSPI3   QSPI(3u)

#define QSPI_GLOBALCON_TQ_SHIFT   0u      /* time quantum: module clock / (TQ + 1) */
#define QSPI_GLOBALCON_TQ_MASK    0xFFu
#define QSPI_GLOBALCON_EN         (1u << 24)
#define QSPI_GLOBALCON_MS_SHIFT   25u     /* 0 = master; slave modes are not modelled */
#define QSPI_GLOBALCON_MS_MASK    0x3u

#define QSPI_GLOBALCON1_TXEN   (1u << 0)
#define QSPI_GLOBALCON1_RXEN   (1u << 1)
#define QSPI_GLOBALCON1_PT1EN  (1u << 2)
#define QSPI_GLOBALCON1_ERREN  (1u << 3)

#define QSPI_ECON_Q_SHIFT   0u            /* bit quantum: SCLK = fQSPI / ((TQ + 1)(Q + 1)(A + B + C + 1)) */
#define QSPI_ECON_Q_MASK    0x3Fu
#define QSPI_ECON_A_SHIFT   6u
#define QSPI_ECON_B_SHIFT   8u
#define QSPI_ECON_C_SHIFT   10u
#define QSPI_ECON_ABC_MASK  0x3u
#define QSPI_ECON_CPH       (1u << 12)    /* 1 = latch on the LEADING edge (SPI CPHA 0), 0 = latch on the trailing edge (CPHA 1) */
#define QSPI_ECON_CPOL      (1u << 13)    /* 1 = SCLK idles high */
#define QSPI_ECON_BE_SHIFT  15u

#define QSPI_BACON_LAST         (1u << 0)     /* last frame of the transfer: CS rises after it */
#define QSPI_BACON_IDLE_SHIFT   4u            /* CS high time after the frame = (IDLE + 1) units */
#define QSPI_BACON_LEAD_SHIFT   10u           /* CS to first edge = (LEAD + 1) units */
#define QSPI_BACON_TRAIL_SHIFT  16u           /* last edge to CS = (TRAIL + 1) units */
#define QSPI_BACON_DELAY_MASK   0x7u
#define QSPI_BACON_MSB          (1u << 21)    /* 1 = MSB first */
#define QSPI_BACON_BYTE         (1u << 22)    /* 1 = DL counts bytes, 0 = bits */
#define QSPI_BACON_DL_SHIFT     23u           /* data length - 1 */
#define QSPI_BACON_DL_MASK      0x1Fu
#define QSPI_BACON_CS_SHIFT     28u           /* channel = CS line */
#define QSPI_BACON_CS_MASK      0xFu

#define QSPI_STATUS_ERR_TXOVF   (1u << 3)     /* lab layout inside ERRORFLAGS: TX FIFO overflow */
#define QSPI_STATUS_ERR_RXOVF   (1u << 5)     /* lab layout inside ERRORFLAGS: RX FIFO overflow */
#define QSPI_STATUS_ERR_RXUDF   (1u << 6)     /* lab layout inside ERRORFLAGS: RX FIFO underflow */
#define QSPI_STATUS_ERRORFLAGS  0x1FFu
#define QSPI_STATUS_TXF         (1u << 9)     /* a frame left the TX FIFO */
#define QSPI_STATUS_RXF         (1u << 10)    /* a frame entered the RX FIFO */
#define QSPI_STATUS_PT1F        (1u << 11)    /* lab: phase transition 1 = end of a LAST frame */
#define QSPI_STATUS_RXFIFOLEVEL_SHIFT 18u
#define QSPI_STATUS_TXFIFOLEVEL_SHIFT 24u
#define QSPI_STATUS_LEVEL_MASK  0x7u
#define QSPI_STATUS_FLAGS       (QSPI_STATUS_ERRORFLAGS | QSPI_STATUS_TXF | QSPI_STATUS_RXF | QSPI_STATUS_PT1F)

#define QSPI_SSOC_AOL(cs)       (1u << (cs))         /* active level: 0 = low */
#define QSPI_SSOC_OEN(cs)       (1u << (16u + (cs))) /* the QSPI drives SLSOcs */
#define QSPI_PISEL_MRIS_MASK    0x7u
#define QSPI_FIFO_MAX           8u

/* ---------------- lab DMA RAM: 64 KB of CPU0 DSPR the DMA can reach (lab, see the MCU page "DMA") ---------------- */
#define VMCU_DMA_RAM_SIZE     0x10000u
#define VMCU_DMA_RAM_LOCAL    0xD0000000u   /* what (uint32)&x gives on CPU0 */
#define VMCU_DMA_RAM_GLOBAL   0x70000000u   /* the same RAM as every bus master (the DMA) sees it */
#define VMCU_QSPI_BASE(n)     (0xF0001C00u + 0x100u * (n))   /* lab: register n at base + 4 * its index in Vmcu_QspiRegs */

/* a named buffer in lab DMA RAM: the same name gives the same block for the whole run (allocated on the first call,
 * 8-byte aligned, contents zeroed by Vmcu_Reset); NULL and a warning when the RAM is full. On silicon this is a
 * linker section placement. */
void    *Vmcu_DmaBuf(const char *name, uint32_t bytes);
/* the 32-bit address the CPU sees for p: lab DMA RAM -> its LOCAL alias; a Vmcu_QspiRegs register -> its peripheral
 * address; anything else -> 0 */
uint32_t Vmcu_Addr(const volatile void *p);

/* ---------------- DMA: 16 channels (lab layout; TC3xx names, see the MCU page "DMA") ---------------- */
typedef struct {
    volatile uint32_t SADR;    /* source address */
    volatile uint32_t DADR;    /* destination address */
    volatile uint32_t ADICR;   /* address and interrupt control */
    volatile uint32_t CHCFGR;  /* channel configuration; a write loads CHCSR.TCOUNT from TREL */
    volatile uint32_t CHCSR;   /* channel control and status */
    volatile uint32_t TSR;     /* transaction state: hardware request enable */
} Vmcu_DmaChRegs;
typedef struct {
    volatile uint32_t ERRSR;   /* bus error status (lab layout) */
    volatile uint32_t CLRE;    /* write 1: clear the ERRSR bit at the same position; reads 0 */
    Vmcu_DmaChRegs    CH[16];
} Vmcu_DmaRegs;
#define VMCU_DMA_CHANNELS 16u
extern Vmcu_DmaRegs Vmcu_AurixDma;
#define DMA (&Vmcu_AurixDma)

#define DMA_ADICR_SMF_SHIFT    0u     /* source offset = 4 << SMF bytes per transfer */
#define DMA_ADICR_xMF_MASK     0x7u
#define DMA_ADICR_INCS         (1u << 3)    /* 1: source address increments, 0: decrements */
#define DMA_ADICR_DMF_SHIFT    4u
#define DMA_ADICR_INCD         (1u << 7)
#define DMA_ADICR_CBLS_SHIFT   8u     /* source circular buffer: 2^CBLS bytes, used when SCBE = 1 */
#define DMA_ADICR_CBLD_SHIFT   12u
#define DMA_ADICR_CBL_MASK     0xFu
#define DMA_ADICR_SCBE         (1u << 20)
#define DMA_ADICR_DCBE         (1u << 21)
#define DMA_ADICR_INTCT_SHIFT  26u    /* lab: 2 = channel interrupt when TCOUNT reaches 0; other values: none */
#define DMA_ADICR_INTCT_MASK   0x3u
#define DMA_INTCT_END          2u
#define DMA_CHCFGR_TREL_SHIFT  0u     /* moves per transaction, 1..16383 */
#define DMA_CHCFGR_TREL_MASK   0x3FFFu
#define DMA_CHCFGR_BLKM_SHIFT  16u    /* lab: 0 = 1 transfer per move, 1 = 2 transfers per move; others warn, act as 0 */
#define DMA_CHCFGR_BLKM_MASK   0x7u
#define DMA_CHCFGR_RROAT       (1u << 19)   /* lab: must be 0 (one move per request); 1 warns and acts as 0 */
#define DMA_CHCFGR_CHDW_SHIFT  21u    /* lab: 2 = 32-bit transfers; others warn, act as 2 */
#define DMA_CHCFGR_CHDW_MASK   0x7u
#define DMA_CHDW_32            2u
#define DMA_CHCSR_TCOUNT_MASK  0x3FFFu      /* [13:0] moves left, read-only */
#define DMA_CHCSR_ICH          (1u << 18)   /* transaction ended (TCOUNT reached 0), read-only */
#define DMA_CHCSR_CICH         (1u << 26)   /* write 1: clear ICH */
#define DMA_CHCSR_SCH          (1u << 31)   /* write 1: software request, one move; reads 0 */
#define DMA_TSR_HTRE           (1u << 1)    /* hardware requests enabled, read-only */
#define DMA_TSR_ECH            (1u << 16)   /* write 1: set HTRE */
#define DMA_TSR_DCH            (1u << 17)   /* write 1: clear HTRE */
#define DMA_ERRSR_SER          (1u << 0)    /* source bus error */
#define DMA_ERRSR_DER          (1u << 1)    /* destination bus error */
#define DMA_ERRSR_ERRCH_SHIFT  8u           /* channel of the last error */
#define DMA_ERRSR_ERRCH_MASK   0xFu
#define SRC_TOS_DMA            1u           /* SRC.TOS value that routes a request to DMA channel SRPN (TC3xx fact, unverified, see MCU §4) */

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
    IRQ_QSPI0_TX, IRQ_QSPI0_RX, IRQ_QSPI0_PT, IRQ_QSPI0_ERR,   /* IRQ_QSPI0_TX + 4 * module + QSPI_SR_x */
    IRQ_QSPI1_TX, IRQ_QSPI1_RX, IRQ_QSPI1_PT, IRQ_QSPI1_ERR,
    IRQ_QSPI2_TX, IRQ_QSPI2_RX, IRQ_QSPI2_PT, IRQ_QSPI2_ERR,
    IRQ_QSPI3_TX, IRQ_QSPI3_RX, IRQ_QSPI3_PT, IRQ_QSPI3_ERR,
    IRQ_DMA_CH0, IRQ_DMA_CH1, IRQ_DMA_CH2, IRQ_DMA_CH3, IRQ_DMA_CH4, IRQ_DMA_CH5, IRQ_DMA_CH6, IRQ_DMA_CH7,   /* IRQ_DMA_CH0 + n */
    IRQ_DMA_CH8, IRQ_DMA_CH9, IRQ_DMA_CH10, IRQ_DMA_CH11, IRQ_DMA_CH12, IRQ_DMA_CH13, IRQ_DMA_CH14, IRQ_DMA_CH15,
    IRQ_COUNT
} Irq_SourceType;

/* provided by aurix.c: a peripheral raises a service request: SRR is set; the request takes part in dispatch while
 * SRR = 1, SRE = 1 and TOS = 0 (a request raised with SRE = 0 waits in SRR until SRE is set); with TOS = 1 it goes to
 * DMA channel SRPN when that channel's HTRE = 1 (the move runs after the peripheral's handler has returned).
 * TC3xx fact, unverified (no user manual in the repo; see MCU §4) */
void Aurix_RaiseSrc(Irq_SourceType src);

#endif /* VMCU_AURIX_REGS_H */
