/* spi_wire.h - vmcu-internal: the SPI wire and the chips on it.
 * The AURIX QSPI model hands each frame to SpiWire_Transfer; the wire clocks it bit by bit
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
/* the "viol" mask of a frame's spi event: the OR over the chips on its line of SPIWIRE_SEL_IDLE_SHORT and SPIWIRE_VIOL_* (idle and
 * lead on the window's first frame, trail on its last, overclock on every frame), and this (dashboard only: the chips handle it) */
#define SPIWIRE_FRAME_MODE      16u   /* the master's CPOL/CPHA differs from a chip's mode */

typedef struct {
    const char *name;
    uint8_t     cpol, cpha;          /* the chip's sampling mode */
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
    uint8_t  csIdleHigh;             /* level the unit drives while CS is inactive (AURIX !SSOC.AOL) */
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
void     SpiWire_ReleaseAll(uint64_t t);             /* the MCU lost its supply or was reset: every CS line floats high, open windows end at t */
void     SpiBench_Reset(void);                       /* empties the wire (the chips attach in Board_Reset) */

#endif /* SPI_WIRE_H */
