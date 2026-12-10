/* dev_tcan2451.h - vmcu-internal: the TI TCAN2451-Q1 system basis chip (datasheet SLLSFO8C).
 * Register addresses and bits used by the model and its tests; section numbers are the datasheet's. */
#ifndef DEV_TCAN2451_H
#define DEV_TCAN2451_H
#include "spi_wire.h"

/* registers (section 9.1, Table 9-1) */
#define TCAN_REG_DEVICE_ID      0x00u   /* 00h..07h: "C2451" */
#define TCAN_REG_REV_ID         0x08u
#define TCAN_REG_SPI_CONFIG     0x09u
#define TCAN_REG_CRC_CNTL       0x0Au
#define TCAN_REG_CRC_POLY_SET   0x0Bu
#define TCAN_REG_SBC_CONFIG     0x0Cu
#define TCAN_REG_VREG_CONFIG1   0x0Du
#define TCAN_REG_SCRATCH_PAD    0x0Fu
#define TCAN_REG_WD_CONFIG_1    0x13u
#define TCAN_REG_WD_CONFIG_2    0x14u
#define TCAN_REG_WD_INPUT_TRIG  0x15u
#define TCAN_REG_WD_RST_PULSE   0x16u
#define TCAN_REG_RSRT_CNTR      0x28u
#define TCAN_REG_INT_GLOBAL     0x50u
#define TCAN_REG_INT_1          0x51u
#define TCAN_REG_INT_2          0x52u
#define TCAN_REG_INT_3          0x53u
#define TCAN_REG_INT_EN_1       0x56u
#define TCAN_REG_INT_EN_2       0x57u
#define TCAN_REG_INT_EN_3       0x58u

/* SPI_CONFIG (9.1.3) */
#define TCAN_SPI_BYTE_CNT       0x08u
#define TCAN_SPI_MODE_MASK      0x03u
/* CRC_CNTL, CRC_POLY_SET (9.1.4, 9.1.5) */
#define TCAN_CRC_EN             0x01u
#define TCAN_CRC_POLY_J1850     0x01u
/* SBC_CONFIG.SBC_MODE_SEL [3:2] (9.1.6) */
#define TCAN_MODE_SEL_SHIFT     2u
#define TCAN_MODE_SEL_MASK      0x0Cu
#define TCAN_MODE_SEL_SLEEP     0u
#define TCAN_MODE_SEL_STANDBY   1u
#define TCAN_MODE_SEL_NORMAL    2u
/* VREG_CONFIG1.VCC1_CFG [7:6] (9.1.7) */
#define TCAN_VCC1_CFG_MASK      0xC0u
#define TCAN_VCC1_ON_IN_SLEEP   0x40u   /* 01b; 10b (reset) = off in Sleep */
/* WD_CONFIG_1 (9.1.13) */
#define TCAN_WD_CONFIG_SHIFT    6u      /* 00 off, 01 timeout, 10 window, 11 Q&A */
#define TCAN_WD_PRE_SHIFT       4u
#define TCAN_WD_STBY_TYPE       0x04u
#define TCAN_WD_LW_SEL_MASK     0x03u
/* WD_CONFIG_2 (9.1.14) */
#define TCAN_WD_TIMER_SHIFT     5u
#define TCAN_WD_ERR_CNT_MASK    0x1Eu
#define TCAN_WD_STBY_DIS        0x01u
#define TCAN_WD_TRIGGER         0xFFu
/* interrupt flags (9.1.63..9.1.66) */
#define TCAN_INT1_WD            0x80u
#define TCAN_INT1_CANINT        0x40u
#define TCAN_INT1_LWU           0x20u
#define TCAN_INT2_SMS           0x80u
#define TCAN_INT2_PWRON         0x40u
#define TCAN_INT3_SPIERR        0x80u
#define TCAN_INT3_CRCERR        0x10u
#define TCAN_INT3_RSRT_CNT      0x04u
#define TCAN_GLOBAL_INT_1       0x40u
#define TCAN_GLOBAL_INT_2       0x20u
#define TCAN_GLOBAL_INT_3       0x10u

/* the chip's state for tests (Restart is not an SBC_MODE_SEL value) */
#define TCAN_MODE_SLEEP         0u
#define TCAN_MODE_STANDBY       1u
#define TCAN_MODE_NORMAL        2u
#define TCAN_MODE_RESTART       3u

#define TCAN_WAKE_LOCAL         1u      /* local wake: INT_1.LWU (a CAN wake comes from a wake-up pattern on the bus) */

/* CAN wake-up pattern in Sleep (8.3.12.1, PDF page 52, Figure 8-16, PDF page 53): a filtered dominant, a filtered
 * recessive and a filtered dominant bus, each at least tWK_FILTER, the whole pattern within tWK_TIMEOUT.
 * Limits from 6.8 Timing Requirements (PDF page 21): tWK_FILTER 0.5 us min, 0.95 us max; tWK_TIMEOUT 0.8 ms min, 2 ms max.
 * Below the min a phase is never detected, above the max always, between them it may be (8.3.12.1). The model
 * takes the guaranteed side: a phase counts from the MAX filter time, and the pattern may last the MIN timeout. */
#define TCAN_T_WK_FILTER_MIN_NS  500ull        /* 6.8: phases shorter than this are never part of a WUP */
#define TCAN_T_WK_FILTER_MAX_NS  950ull        /* 6.8: phases longer than this always are; the model's filter time */
#define TCAN_T_WK_TIMEOUT_MIN_NS 800000ull     /* 6.8: a WUP within this is always valid; the model's timeout */
#define TCAN_T_WK_TIMEOUT_MAX_NS 2000000ull    /* 6.8: a WUP longer than this is never valid */

/* power-up: Standby, PWRON set, initial long window. wdHeldOff = 1: the lab board's watchdog jumper holds the
 * watchdog off (it runs in no mode and WD_CONFIG_1.WD_CONFIG reads 00b, off, whatever is written); 0: as the chip. */
const SpiWire_Slave *DevTcan_Init(int wdHeldOff);
uint8_t DevTcan_Reg(uint8_t addr);           /* register as an SPI read would return it */
uint8_t DevTcan_Mode(void);                  /* TCAN_MODE_... */
int     DevTcan_Vcc1On(void);
int     DevTcan_Nrst(void);                  /* level of nRST: 0 while in Restart (and after the restart counter ran out) */
const char *DevTcan_NrstCause(void);         /* text for the ECU reset a falling nRST causes; NULL after a wake (no ECU reset) */
int     DevTcan_Nint(void);                  /* level of nINT: 0 = an enabled interrupt is pending */
uint8_t DevTcan_Crc8(uint8_t poly, const uint8_t *data, unsigned n);   /* init FFh, final XOR FFh (Tables 8-5, 8-6) */
void    DevTcan_InjectWake(uint8_t source);  /* R1 test hook: a local wake event (TCAN_WAKE_LOCAL) while in Sleep */
void    DevTcan_RaiseFlag(uint8_t addr, uint8_t bits);   /* test hook: set interrupt flag bits (INT_1..INT_3) as an event would, in any mode */
void    DevTcan_CanEdge(uint64_t t, int level);   /* the CAN bus changed level (a CanBus_Listener; the board adds it); Sleep checks for a WUP */

#endif /* DEV_TCAN2451_H */
