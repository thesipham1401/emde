/* spi_wire.c - the SPI bus between the MCU's SPI unit and the chips on the board.
 * Each frame is clocked edge by edge: the master and the chip each sample and shift on the edges
 * their OWN SPI mode names, so a mode, bit-order or length mismatch corrupts data as on real hardware.
 * The pads decide what reaches the wire: a pin not in its SPI function carries its GPIO level instead. */
#include "spi_wire.h"
#include <string.h>

#define NEVER UINT64_MAX

/* warnings, once per line and kind until the next reset */
#define W_IDLE  1u
#define W_LEAD  2u
#define W_TRAIL 4u
#define W_FAST  8u

static const SpiWire_Slave *s_slave[VMCU_SPI_CS_LINES];
static uint8_t  s_inWindow[VMCU_SPI_CS_LINES];   /* chip was told it is selected */
static uint8_t  s_unitOpen[VMCU_SPI_CS_LINES];   /* the unit's last frame on this line kept CS asserted */
static uint64_t s_releasedAt[VMCU_SPI_CS_LINES]; /* when CS last rose, NEVER since reset */
static uint8_t  s_cpolS[VMCU_SPI_CS_LINES], s_cphaS[VMCU_SPI_CS_LINES];   /* chip mode in this window */
static int      s_misoLine[VMCU_SPI_CS_LINES];   /* bit the chip drives on MISO, -1 = not driving */
static uint8_t  s_dropFirst[VMCU_SPI_CS_LINES];  /* lead too short: the chip misses its first sample */
static uint8_t  s_warned[VMCU_SPI_CS_LINES];
static uint32_t s_viol[VMCU_SPI_CS_LINES];       /* SPIWIRE_VIOL_* seen in this window */
static uint32_t s_rng;

static uint32_t rnd(void)
{
    s_rng = s_rng * 1103515245u + 12345u;
    return s_rng >> 16;
}

void SpiWire_Reset(void)
{
    uint8_t i;
    memset(s_slave, 0, sizeof s_slave);
    memset(s_inWindow, 0, sizeof s_inWindow);
    memset(s_unitOpen, 0, sizeof s_unitOpen);
    memset(s_dropFirst, 0, sizeof s_dropFirst);
    memset(s_warned, 0, sizeof s_warned);
    memset(s_viol, 0, sizeof s_viol);
    for (i = 0u; i < VMCU_SPI_CS_LINES; i++) {
        s_releasedAt[i] = NEVER;
        s_misoLine[i] = -1;
    }
    s_rng = 0xC0FFEEu;
}

void SpiWire_Attach(uint8_t cs, const SpiWire_Slave *slave)
{
    if (cs < VMCU_SPI_CS_LINES) s_slave[cs] = slave;
}

int SpiWire_Selected(uint8_t cs)
{
    return cs < VMCU_SPI_CS_LINES && s_inWindow[cs];
}

uint64_t SpiWire_NextEvent(void)
{
    uint64_t e = NEVER, x;
    uint8_t i;
    for (i = 0u; i < VMCU_SPI_CS_LINES; i++) {
        if (s_slave[i] == NULL || s_slave[i]->nextEvent == NULL) continue;
        x = s_slave[i]->nextEvent(s_slave[i]->ctx);
        if (x < e) e = x;
    }
    return e;
}

void SpiWire_ProcessEvent(uint64_t t)
{
    uint8_t i;
    for (i = 0u; i < VMCU_SPI_CS_LINES; i++) {
        if (s_slave[i] == NULL || s_slave[i]->nextEvent == NULL) continue;
        if (s_slave[i]->nextEvent(s_slave[i]->ctx) <= t) s_slave[i]->processEvent(s_slave[i]->ctx, t);
    }
}

void SpiBench_Reset(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    SpiWire_Reset();
    if (b == NULL) return;
    SpiWire_Attach(b->sbcCs, DevSbc_Init(&b->sbc));
    SpiWire_Attach(b->eepromCs, DevEeprom_Init(&b->eeprom));
}

uint64_t SpiWire_Duration(const SpiWire_Frame *f)
{
    uint64_t d = (uint64_t)f->bits * 2u * f->halfPeriodNs;
    if (f->cs >= VMCU_SPI_CS_LINES || !s_unitOpen[f->cs]) d += f->leadNs;
    if (!f->cont) d += f->trailNs;
    return d;
}

/* ---------------------------------------------------------------- pads */
static int pin_in_function(uint16_t pin, uint8_t alt)
{
    Vmcu_PinCfg c;
    return VmcuF_PinInfo(pin, &c) && c.isOutput && c.mode == alt;
}

static int miso_undriven_level(const Vmcu_SpiBench *b)
{
    Vmcu_PinCfg c;
    if (b->mcu.misoBoardPull == VMCU_PULL_UP) return 1;
    if (b->mcu.misoBoardPull == VMCU_PULL_DOWN) return 0;
    if (VmcuF_PinInfo(b->mcu.miso, &c) && c.pull == VMCU_PULL_UP) return 1;
    if (VmcuF_PinInfo(b->mcu.miso, &c) && c.pull == VMCU_PULL_DOWN) return 0;
    return (int)(rnd() & 1u);   /* floating */
}

/* what the master's MISO input reads for one sample */
static int miso_sample(const Vmcu_SpiBench *b, const SpiWire_Frame *f, int driven)
{
    Vmcu_PinCfg c;
    if (!f->misoRouted || !VmcuF_PinInfo(b->mcu.miso, &c) || !c.inputEnabled) return 0;
    if (c.isOutput) return c.outLevel;   /* the pin drives the net itself */
    return driven >= 0 ? driven : miso_undriven_level(b);
}

static void warn_once(uint8_t cs, uint8_t kind, const char *fmt, unsigned long a, unsigned long b2)
{
    if (s_warned[cs] & kind) return;
    s_warned[cs] |= kind;
    Vmcu_Warn(fmt, (unsigned)cs, s_slave[cs]->name, a, b2);
}

/* ---------------------------------------------------------------- one frame */
uint32_t SpiWire_Transfer(const SpiWire_Frame *f)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    const SpiWire_Slave *sl = NULL;
    uint64_t end = f->startNs + SpiWire_Duration(f);
    uint32_t w = 0u, mask = f->bits >= 32u ? 0xFFFFFFFFu : ((1u << f->bits) - 1u), slaveRx = 0u;
    unsigned slaveRxBits = 0u, slaveSamples = 0u, slaveSeen = 0u, e, nEdges;
    int lowDuring = 0, lowAfter = 0, active = 0, fast = 0, mosiFn, trailShort = 0;
    int mIdx, clk;
    uint8_t cs = f->cs, cpolS = 0u, cphaS = 0u;

    if (b == NULL) return 0u;
    for (e = 0u; e < VMCU_SPI_CS_LINES; e++) {         /* one unit drives every CS line: a new line releases the old one */
        if (e == cs || !s_unitOpen[e] || !pin_in_function(b->mcu.cs[e], b->mcu.csAlt[e])) continue;   /* only a line the unit drives */
        if (s_slave[e] != NULL && s_inWindow[e]) {
            s_slave[e]->select(s_slave[e]->ctx, 0, s_viol[e]);
            s_inWindow[e] = 0u;
        }
        s_unitOpen[e] = 0u;
        s_releasedAt[e] = f->startNs;
    }
    if (cs < VMCU_SPI_CS_LINES) {
        sl = s_slave[cs];
        if (pin_in_function(b->mcu.cs[cs], b->mcu.csAlt[cs])) {
            if (f->csDriven) {
                lowDuring = f->csIdleHigh ? 1 : 0;         /* chips are active low */
                lowAfter = f->cont ? lowDuring : !f->csIdleHigh;
            }                                              /* else the unit's CS output stays passive (high) */
        } else {
            lowDuring = lowAfter = Vmcu_PinLevel(b->mcu.cs[cs]) == 0;   /* GPIO level, pull or floating */
        }
    }
    if (sl != NULL) {
        if (s_inWindow[cs] && !lowDuring) {                /* CS went high between frames */
            sl->select(sl->ctx, 0, s_viol[cs]);
            s_inWindow[cs] = 0u;
            s_releasedAt[cs] = f->startNs;
        }
        if (lowDuring && !s_inWindow[cs]) {                /* CS falls: a new window */
            uint32_t flags = 0u;
            if (s_releasedAt[cs] != NEVER && f->startNs - s_releasedAt[cs] < sl->idleMinNs) {
                flags |= SPIWIRE_SEL_IDLE_SHORT;
                warn_once(cs, W_IDLE, "SPI CS%u (%s): CS high for %lu ns before this frame, the chip needs %lu ns (datasheet section 3)",
                          (unsigned long)(f->startNs - s_releasedAt[cs]), (unsigned long)sl->idleMinNs);
            }
            s_cpolS[cs] = sl->autoMode ? f->cpol : sl->cpol;
            s_cphaS[cs] = sl->autoMode ? f->cpol : sl->cpha;
            s_dropFirst[cs] = 0u;
            s_viol[cs] = 0u;
            if (f->leadNs < sl->leadMinNs) {
                s_dropFirst[cs] = 1u;
                s_viol[cs] |= SPIWIRE_VIOL_LEAD_SHORT;
                warn_once(cs, W_LEAD, "SPI CS%u (%s): CS lead time %lu ns is below the chip's minimum %lu ns (datasheet section 3): its first bit is lost",
                          (unsigned long)f->leadNs, (unsigned long)sl->leadMinNs);
            }
            sl->select(sl->ctx, 1, flags);
            s_inWindow[cs] = 1u;
            s_misoLine[cs] = -1;
            if (s_cphaS[cs] == 0u) s_misoLine[cs] = sl->tx(sl->ctx);   /* CPHA 0: first bit valid at CS fall */
        }
        active = s_inWindow[cs];
        cpolS = s_cpolS[cs];
        cphaS = s_cphaS[cs];
        if (active && f->halfPeriodNs > 0u && 1000000000ull > (uint64_t)sl->sclkMaxHz * 2u * f->halfPeriodNs) {
            fast = 1;
            s_viol[cs] |= SPIWIRE_VIOL_OVERCLOCK;
            warn_once(cs, W_FAST, "SPI CS%u (%s): SCLK %lu Hz is above the chip's maximum %lu Hz (datasheet section 3): bits are corrupted",
                      (unsigned long)(1000000000ull / (2ull * f->halfPeriodNs)), (unsigned long)sl->sclkMaxHz);
        }
        if (active && !lowAfter && f->trailNs < sl->trailMinNs) {
            trailShort = 1;
            s_viol[cs] |= SPIWIRE_VIOL_TRAIL_SHORT;
            warn_once(cs, W_TRAIL, "SPI CS%u (%s): CS trail time %lu ns is below the chip's minimum %lu ns (datasheet section 3): its last bit is lost",
                      (unsigned long)f->trailNs, (unsigned long)sl->trailMinNs);
        }
    }

    nEdges = pin_in_function(b->mcu.sclk, b->mcu.sclkAlt) ? 2u * f->bits : 0u;
    mosiFn = pin_in_function(b->mcu.mosi, b->mcu.mosiAlt);
    if (active && trailShort) {                          /* count the chip's samples to know which is last */
        int c = f->cpol;
        for (e = 0u; e < nEdges; e++) {
            c ^= 1;
            if ((cphaS == 0u) == ((uint8_t)c != cpolS)) slaveSamples++;
        }
    }

    mIdx = f->cpha == 0u ? 0 : -1;                       /* CPHA 0: the master presents bit 0 before the first edge */
    clk = f->cpol;
    for (e = 0u; e < nEdges; e++) {
        int mosiNow, misoNow, mLead, sLead;
        clk ^= 1;
        mLead = (uint8_t)clk != f->cpol;                 /* edge away from the master's idle level */
        sLead = (uint8_t)clk != cpolS;
        if (!mosiFn) mosiNow = Vmcu_PinLevel(b->mcu.mosi);
        else if (mIdx < 0) mosiNow = 0;
        else {
            unsigned k = (unsigned)mIdx < f->bits ? (unsigned)mIdx : f->bits - 1u;
            mosiNow = (int)((f->lsbFirst ? f->mosi >> k : f->mosi >> (f->bits - 1u - k)) & 1u);
        }
        misoNow = miso_sample(b, f, active ? s_misoLine[cs] : -1);
        /* sample first (the value before this edge's shift), then shift */
        if (active && ((cphaS == 0u) == sLead)) {
            int bit = mosiNow ^ (fast && (rnd() & 7u) == 0u);
            slaveSeen++;
            if (s_dropFirst[cs]) s_dropFirst[cs] = 0u;
            else if (!(trailShort && slaveSeen == slaveSamples)) {
                sl->rx(sl->ctx, bit);
                slaveRx = (slaveRx << 1) | (uint32_t)bit;
                slaveRxBits++;
            }
        }
        if ((f->cpha == 0u) == mLead) {
            int bit = misoNow ^ (fast && (rnd() & 7u) == 0u);
            if (f->lsbFirst) w = (w >> 1) | ((uint32_t)bit << (f->bits - 1u));
            else w = (w << 1) | (uint32_t)bit;
        }
        if ((f->cpha == 0u) != mLead) mIdx++;            /* the master shifts on its other edge */
        if (active && ((cphaS == 0u) != sLead)) s_misoLine[cs] = sl->tx(sl->ctx);
    }
    w &= mask;

    if (cs < VMCU_SPI_CS_LINES) {
        s_unitOpen[cs] = f->cont;
        if (sl != NULL && s_inWindow[cs] && !lowAfter) {
            sl->select(sl->ctx, 0, s_viol[cs]);
            s_inWindow[cs] = 0u;
            s_releasedAt[cs] = end;
        } else if (sl == NULL && !lowAfter) {
            s_releasedAt[cs] = end;
        }
    }
    Vmcu_Emitf("{\"type\":\"spi\",\"t\":%llu,\"t0\":%llu,\"cs\":%d,\"slave\":\"%s\",\"bits\":%u,\"cpol\":%u,\"cpha\":%u,\"lsb\":%u,"
               "\"halfPeriodNs\":%lu,\"tLeadNs\":%lu,\"tTrailNs\":%lu,\"cont\":%u,\"mosi\":%lu,\"miso\":%lu,\"slaveRx\":%lu,\"slaveRxBits\":%u}",
               (unsigned long long)end, (unsigned long long)f->startNs, cs < VMCU_SPI_CS_LINES ? (int)cs : -1,
               sl != NULL ? sl->name : "none", (unsigned)f->bits, (unsigned)f->cpol, (unsigned)f->cpha, (unsigned)f->lsbFirst,
               (unsigned long)f->halfPeriodNs, (unsigned long)f->leadNs, (unsigned long)f->trailNs, (unsigned)f->cont,
               (unsigned long)(f->mosi & mask), (unsigned long)w, (unsigned long)slaveRx, slaveRxBits);
    return w;
}
