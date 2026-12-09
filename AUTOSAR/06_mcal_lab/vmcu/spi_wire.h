/* spi_wire.h - vmcu-internal: the SPI wire and the chips on it.
 * The flavour models (DSPI, QSPI) hand each frame to SpiWire_Transfer; the wire clocks it bit by bit
 * into the selected chip as that chip's own SPI mode samples it. Tests include this header too. */
#ifndef SPI_WIRE_H
#define SPI_WIRE_H

#include "vmcu.h"

/* ---------- a chip on the bus ---------- */
#define SPIWIRE_SEL_IDLE_SHORT 1u   /* select: CS was high for less than the chip's minimum before this window */
/* timing violations seen in the window, passed with the deselect call (a chip that checks its frames drops them) */
#define SPIWIRE_VIOL_OVERCLOCK   2u   /* a frame ran SCLK above the chip's maximum */
#define SPIWIRE_VIOL_LEAD_SHORT  4u   /* CS-to-first-edge was below the chip's minimum */
#define SPIWIRE_VIOL_TRAIL_SHORT 8u   /* last-edge-to-CS was below the chip's minimum */

typedef struct {
    const char *name;
    uint8_t     cpol, cpha;          /* the chip's sampling mode */
    uint8_t     autoMode;            /* 1: mode 0 or 3, from the SCLK level when CS falls (25xx EEPROMs) */
    uint32_t    sclkMaxHz, leadMinNs, trailMinNs, idleMinNs;
    void      (*select)(void *ctx, int selected, uint32_t flags);   /* CS fell (1) or rose (0) */
    void      (*rx)(void *ctx, int bit);                            /* a bit sampled on MOSI */
    int       (*tx)(void *ctx);                                     /* next bit on MISO, -1 = not driving */
    uint64_t  (*nextEvent)(void *ctx);                              /* UINT64_MAX if none */
    void      (*processEvent)(void *ctx, uint64_t t);
    void       *ctx;
} SpiWire_Slave;

/* ---------- one frame as the SPI unit clocks it ---------- */
typedef struct {
    uint8_t  cs;                     /* CS line 0..VMCU_SPI_CS_LINES-1, 0xFF = none */
    uint8_t  cpol, cpha, lsbFirst;   /* master format (SPI mode numbering: CPHA 0 = sample on leading edge) */
    uint8_t  bits;                   /* 1..32 */
    uint8_t  cont;                   /* keep CS asserted after this frame */
    uint8_t  csDriven;               /* the unit drives the CS output (AURIX SSOC.OEN) */
    uint8_t  csIdleHigh;             /* level the unit drives while CS is inactive (SPC58 MCR.PCSIS, AURIX !SSOC.AOL) */
    uint8_t  misoRouted;             /* the unit's MISO input selects the board's MISO pin */
    uint32_t halfPeriodNs;           /* half an SCLK period */
    uint32_t leadNs, trailNs;        /* CS to first edge, last edge to CS */
    uint64_t startNs;                /* when CS (or, inside a window, the frame) starts */
    uint32_t mosi;
} SpiWire_Frame;

uint64_t SpiWire_Duration(const SpiWire_Frame *f);   /* lead (new window) + bits x 2 x half + trail (unless cont) */
uint32_t SpiWire_Transfer(const SpiWire_Frame *f);   /* clocks the frame; returns MISO as the master sampled it */
int      SpiWire_Selected(uint8_t cs);               /* CS line currently inside a window */

/* ---------- bench lifecycle (vmcu.c) ---------- */
void     SpiWire_Reset(void);
#define SPIWIRE_MAX_PER_CS 4u                        /* chips that can share one CS line */
void     SpiWire_Attach(uint8_t cs, const SpiWire_Slave *slave);   /* the line's only chip; NULL empties the line */
void     SpiWire_Add(uint8_t cs, const SpiWire_Slave *slave);      /* one more chip on the line */
void     SpiWire_Detach(uint8_t cs, const SpiWire_Slave *slave);   /* removes one chip */
uint64_t SpiWire_NextEvent(void);
void     SpiWire_ProcessEvent(uint64_t t);
void     SpiBench_Reset(void);                       /* wire + chips from the bench set with Vmcu_SetSpiBench */

/* ---------- the chips ---------- */
const SpiWire_Slave *DevEeprom_Init(const Vmcu_EepromParams *p);
const SpiWire_Slave *DevSbc_Init(const Vmcu_SbcParams *p);

/* test access to chip state */
uint8_t  DevEeprom_Peek(uint32_t addr);
void     DevEeprom_Poke(uint32_t addr, uint8_t v);
uint8_t  DevEeprom_Status(void);
uint8_t  DevSbc_Reg(uint8_t addr);
uint8_t  DevSbc_Crc8(uint8_t hi, uint8_t lo);

/* SBC register map (LSBC datasheet section 5) */
#define SBC_REG_DEV_ID  0x00u
#define SBC_REG_MODE    0x01u
#define SBC_REG_WD_CFG  0x02u
#define SBC_REG_WD_TRIG 0x03u
#define SBC_REG_STATUS  0x04u
#define SBC_REG_RST_CNT 0x05u
#define SBC_MODE_INIT    0u
#define SBC_MODE_NORMAL  1u
#define SBC_MODE_STANDBY 2u
#define SBC_MODE_SLEEP   3u
#define SBC_WD_CFG_EN    0x01u
#define SBC_ST_SPIERR    0x01u
#define SBC_ST_CRCERR    0x02u
#define SBC_ST_WDFAIL    0x04u
#define SBC_ST_WAKE      0x08u

/* EEPROM commands and status (LEE25 datasheet sections 5 and 6) */
#define EE_CMD_WRSR 0x01u
#define EE_CMD_WRITE 0x02u
#define EE_CMD_READ 0x03u
#define EE_CMD_WRDI 0x04u
#define EE_CMD_RDSR 0x05u
#define EE_CMD_WREN 0x06u
#define EE_ST_WIP 0x01u
#define EE_ST_WEL 0x02u
#define EE_ST_BP_SHIFT 2u
#define EE_ST_BP_MASK  0x0Cu

#endif /* SPI_WIRE_H */
