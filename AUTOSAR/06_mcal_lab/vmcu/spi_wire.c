/* spi_wire.c - the SPI bus between the MCU's SPI unit and the chips on the board.
 * Each frame is clocked edge by edge: the master and the chip each sample and shift on the edges
 * their OWN SPI mode names, so a mode, bit-order or length mismatch corrupts data as on real hardware.
 * The pads decide what reaches the wire: a pin not in its SPI function carries its GPIO level instead. */
#include "spi_wire.h"
#include "board.h"
#include <string.h>

#define NEVER UINT64_MAX

/* warnings, once per chip and kind until the next reset */
#define W_IDLE  1u
#define W_LEAD  2u
#define W_TRAIL 4u
#define W_FAST  8u
#define W_BUS   16u   /* per line: MISO contention, once per window */

#define L VMCU_SPI_CS_LINES
#define K SPIWIRE_MAX_PER_CS

static const SpiWire_Slave *s_slave[L][K];   /* the chips on each line, NULL = free slot */
static uint8_t  s_inWindow[L];               /* the line's chips were told they are selected */
static uint8_t  s_unitOpen[L];               /* the unit's last frame on this line kept CS asserted */
static uint64_t s_releasedAt[L];             /* when CS last rose, NEVER since reset */
static uint8_t  s_cpolS[L][K], s_cphaS[L][K];   /* each chip's mode in this window */
static int      s_misoBit[L][K];             /* bit each chip drives on MISO, -1 = not driving */
static uint8_t  s_dropFirst[L][K];           /* lead too short: the chip misses its first sample */
static uint8_t  s_warned[L][K];
static uint8_t  s_busWarned[L];
static uint32_t s_viol[L][K];                /* SPIWIRE_VIOL_* seen in this window */
static uint32_t s_rng;

/* the measurement behind Vmcu_SpiLastFrame (kept per line, whatever chips are on it) */
static Vmcu_SpiFrameInfo s_meas[L];
static uint8_t  s_measSeen[L];               /* a frame was seen */
static uint8_t  s_measOpen[L];               /* CS is low after the last frame */
static uint64_t s_measRelAt[L];              /* when CS last rose, NEVER since reset */

static uint32_t rnd(void)
{
    s_rng = s_rng * 1103515245u + 12345u;
    return s_rng >> 16;
}

void SpiWire_Reset(void)
{
    uint8_t i, k;
    memset(s_slave, 0, sizeof s_slave);
    memset(s_inWindow, 0, sizeof s_inWindow);
    memset(s_unitOpen, 0, sizeof s_unitOpen);
    memset(s_dropFirst, 0, sizeof s_dropFirst);
    memset(s_warned, 0, sizeof s_warned);
    memset(s_busWarned, 0, sizeof s_busWarned);
    memset(s_viol, 0, sizeof s_viol);
    for (i = 0u; i < L; i++) {
        s_releasedAt[i] = NEVER;
        for (k = 0u; k < K; k++) s_misoBit[i][k] = -1;
    }
    s_rng = 0xC0FFEEu;
    memset(s_meas, 0, sizeof s_meas);
    memset(s_measSeen, 0, sizeof s_measSeen);
    memset(s_measOpen, 0, sizeof s_measOpen);
    for (i = 0u; i < L; i++) s_measRelAt[i] = NEVER;
}

int Vmcu_SpiLastFrame(uint8_t cs, Vmcu_SpiFrameInfo *out)
{
    if (cs >= L || !s_measSeen[cs] || out == NULL) return 0;
    *out = s_meas[cs];
    return 1;
}

/* one frame on line cs with CS low during it (lowDuring) and after it (lowAfter) */
static void measure(const SpiWire_Frame *f, int lowAfter, int sclkEdges, int csFn, uint64_t end)
{
    uint8_t cs = f->cs;
    Vmcu_SpiFrameInfo *m = &s_meas[cs];
    if (!s_measOpen[cs]) {                             /* CS falls: a window opens */
        if (s_measRelAt[cs] != NEVER) {
            uint64_t gap = f->startNs - s_measRelAt[cs];
            uint32_t g32 = gap > 0xFFFFFFFFull ? 0xFFFFFFFFu : (uint32_t)gap;
            if (!m->idleValid || g32 < m->idleNs) m->idleNs = g32;
            m->idleValid = 1u;
        }
        m->leadNs = f->leadNs;
        m->windowBits = 0u;
        m->windows++;
    }
    s_measSeen[cs] = 1u;
    m->sclkHz = (sclkEdges && f->halfPeriodNs > 0u) ? (uint32_t)(500000000ull / f->halfPeriodNs) : 0u;
    m->cpol = f->cpol;
    m->cpha = f->cpha;
    m->lsbFirst = f->lsbFirst;
    m->csInFunction = csFn ? 1u : 0u;
    m->bits = f->bits;
    m->windowBits += f->bits;
    if (!lowAfter) {                                   /* CS rises after this frame */
        m->trailNs = f->trailNs;
        m->trailValid = 1u;
        s_measRelAt[cs] = end;
    }
    s_measOpen[cs] = lowAfter ? 1u : 0u;
}

void SpiWire_Attach(uint8_t cs, const SpiWire_Slave *slave)
{
    if (cs >= L) return;
    memset(s_slave[cs], 0, sizeof s_slave[cs]);
    s_slave[cs][0] = slave;
}

void SpiWire_Add(uint8_t cs, const SpiWire_Slave *slave)
{
    uint8_t k;
    if (cs >= L || slave == NULL) return;
    for (k = 0u; k < K; k++) if (s_slave[cs][k] == slave) return;
    for (k = 0u; k < K; k++) {
        if (s_slave[cs][k] == NULL) {
            s_slave[cs][k] = slave;
            s_misoBit[cs][k] = -1;
            s_warned[cs][k] = 0u;
            return;
        }
    }
}

void SpiWire_Detach(uint8_t cs, const SpiWire_Slave *slave)
{
    uint8_t k;
    if (cs >= L) return;
    for (k = 0u; k < K; k++) if (s_slave[cs][k] == slave) s_slave[cs][k] = NULL;
}

int SpiWire_Selected(uint8_t cs)
{
    return cs < L && s_inWindow[cs];
}

uint64_t SpiWire_NextEvent(void)
{
    uint64_t e = NEVER, x;
    uint8_t i, k;
    for (i = 0u; i < L; i++) {
        for (k = 0u; k < K; k++) {
            const SpiWire_Slave *sl = s_slave[i][k];
            if (sl == NULL || sl->nextEvent == NULL) continue;
            x = sl->nextEvent(sl->ctx);
            if (x < e) e = x;
        }
    }
    return e;
}

void SpiWire_ProcessEvent(uint64_t t)
{
    uint8_t i, k;
    for (i = 0u; i < L; i++) {
        for (k = 0u; k < K; k++) {
            const SpiWire_Slave *sl = s_slave[i][k];
            if (sl == NULL || sl->nextEvent == NULL) continue;
            if (sl->nextEvent(sl->ctx) <= t) sl->processEvent(sl->ctx, t);
        }
    }
}

void SpiWire_ReleaseAll(uint64_t t)
{
    uint8_t i, k;
    for (i = 0u; i < L; i++) {
        if (s_inWindow[i]) {
            for (k = 0u; k < K; k++) if (s_slave[i][k] != NULL) s_slave[i][k]->select(s_slave[i][k]->ctx, 0, s_viol[i][k]);
            s_inWindow[i] = 0u;
            s_releasedAt[i] = t;
        }
        s_unitOpen[i] = 0u;
    }
}

void SpiBench_Reset(void)
{
    SpiWire_Reset();   /* the chips of a real board attach in Board_Reset; a bare bench has none */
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

static void warn_once(uint8_t cs, uint8_t k, uint8_t kind, const char *fmt, unsigned long a, unsigned long b2)
{
    if (s_warned[cs][k] & kind) return;
    s_warned[cs][k] |= kind;
    Vmcu_Warn(fmt, (unsigned)cs, s_slave[cs][k]->name, a, b2);
}

/* the chips' names on a line for the event log, "none" if there is none */
static const char *line_names(uint8_t cs, char *buf, size_t n)
{
    uint8_t k;
    size_t len = 0u;
    buf[0] = '\0';
    if (cs < L) {
        for (k = 0u; k < K; k++) {
            const char *nm = s_slave[cs][k] != NULL ? s_slave[cs][k]->name : NULL;
            if (nm == NULL) continue;
            if (len > 0u && len + 1u < n) buf[len++] = '+';
            while (*nm != '\0' && len + 1u < n) buf[len++] = *nm++;
            buf[len] = '\0';
        }
    }
    return len > 0u ? buf : "none";
}

/* ---------------------------------------------------------------- one frame */
uint32_t SpiWire_Transfer(const SpiWire_Frame *f)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    const SpiWire_Slave *const *sl = NULL;            /* the chips on the frame's line */
    uint64_t end = f->startNs + SpiWire_Duration(f);
    uint32_t w = 0u, mask = f->bits >= 32u ? 0xFFFFFFFFu : ((1u << f->bits) - 1u), slaveRx = 0u;
    unsigned slaveRxBits = 0u, e, nEdges, maxDrivers = 0u;
    uint32_t viol = 0u;                               /* the frame's timing problems, for its spi event (SPIWIRE_FRAME_*) */
    unsigned slaveSamples[K], slaveSeen[K];
    int lowDuring = 0, lowAfter = 0, active = 0, fast = 0, mosiFn;
    int fastK[K], trailShort[K];
    int mIdx, clk, firstK = -1;
    uint8_t cs = f->cs, k;
    char names[64];

    if (b == NULL) return 0u;
    memset(slaveSamples, 0, sizeof slaveSamples);
    memset(slaveSeen, 0, sizeof slaveSeen);
    memset(fastK, 0, sizeof fastK);
    memset(trailShort, 0, sizeof trailShort);
    for (e = 0u; e < L; e++) {                        /* one unit drives every CS line: a new line releases the old one */
        if (e == cs || !s_unitOpen[e] || !pin_in_function(b->mcu.cs[e], b->mcu.csAlt[e])) continue;   /* only a line the unit drives */
        if (s_inWindow[e]) {
            for (k = 0u; k < K; k++) if (s_slave[e][k] != NULL) s_slave[e][k]->select(s_slave[e][k]->ctx, 0, s_viol[e][k]);
            s_inWindow[e] = 0u;
        }
        s_unitOpen[e] = 0u;
        s_releasedAt[e] = f->startNs;
        if (s_measOpen[e]) { s_measOpen[e] = 0u; s_measRelAt[e] = f->startNs; }
    }
    if (cs < L) {
        sl = s_slave[cs];
        for (k = 0u; k < K; k++) if (sl[k] != NULL && firstK < 0) firstK = (int)k;
        if (pin_in_function(b->mcu.cs[cs], b->mcu.csAlt[cs])) {
            if (f->csDriven) {
                lowDuring = f->csIdleHigh ? 1 : 0;         /* chips are active low */
                lowAfter = f->cont ? lowDuring : !f->csIdleHigh;
            }                                              /* else the unit's CS output stays passive (high) */
        } else {
            lowDuring = lowAfter = b->mcu.cs[cs] != VMCU_PIN_NONE && Vmcu_PinLevel(b->mcu.cs[cs]) == 0;   /* GPIO level, pull or floating; an unwired line stays high */
        }
    }
    if (firstK >= 0) {
        if (s_inWindow[cs] && !lowDuring) {                /* CS went high between frames */
            for (k = 0u; k < K; k++) if (sl[k] != NULL) sl[k]->select(sl[k]->ctx, 0, s_viol[cs][k]);
            s_inWindow[cs] = 0u;
            s_releasedAt[cs] = f->startNs;
        }
        if (lowDuring && !s_inWindow[cs]) {                /* CS falls: a new window for every chip on the line */
            s_busWarned[cs] = 0u;
            for (k = 0u; k < K; k++) {
                uint32_t flags = 0u;
                if (sl[k] == NULL) continue;
                if (s_releasedAt[cs] != NEVER && f->startNs - s_releasedAt[cs] < sl[k]->idleMinNs) {
                    flags |= SPIWIRE_SEL_IDLE_SHORT;
                    viol |= SPIWIRE_SEL_IDLE_SHORT;
                    warn_once(cs, k, W_IDLE, "SPI CS%u (%s): CS high for %lu ns before this frame, the chip needs %lu ns (datasheet section 3)",
                              (unsigned long)(f->startNs - s_releasedAt[cs]), (unsigned long)sl[k]->idleMinNs);
                }
                s_cpolS[cs][k] = sl[k]->cpol;
                s_cphaS[cs][k] = sl[k]->cpha;
                s_dropFirst[cs][k] = 0u;
                s_viol[cs][k] = 0u;
                if (f->leadNs < sl[k]->leadMinNs) {
                    s_dropFirst[cs][k] = 1u;
                    s_viol[cs][k] |= SPIWIRE_VIOL_LEAD_SHORT;
                    viol |= SPIWIRE_VIOL_LEAD_SHORT;
                    warn_once(cs, k, W_LEAD, "SPI CS%u (%s): CS lead time %lu ns is below the chip's minimum %lu ns (datasheet section 3): its first bit is lost",
                              (unsigned long)f->leadNs, (unsigned long)sl[k]->leadMinNs);
                }
                sl[k]->select(sl[k]->ctx, 1, flags);
                s_misoBit[cs][k] = -1;
                if (s_cphaS[cs][k] == 0u) s_misoBit[cs][k] = sl[k]->tx(sl[k]->ctx);   /* CPHA 0: first bit valid at CS fall */
            }
            s_inWindow[cs] = 1u;
        }
        active = s_inWindow[cs];
        for (k = 0u; active && k < K; k++) {
            if (sl[k] == NULL) continue;
            if (sl[k]->cpol != f->cpol || sl[k]->cpha != f->cpha) viol |= SPIWIRE_FRAME_MODE;
            if (f->halfPeriodNs > 0u && 1000000000ull > (uint64_t)sl[k]->sclkMaxHz * 2u * f->halfPeriodNs) {
                fastK[k] = fast = 1;
                s_viol[cs][k] |= SPIWIRE_VIOL_OVERCLOCK;
                viol |= SPIWIRE_VIOL_OVERCLOCK;
                warn_once(cs, k, W_FAST, "SPI CS%u (%s): SCLK %lu Hz is above the chip's maximum %lu Hz (datasheet section 3): bits are corrupted",
                          (unsigned long)(1000000000ull / (2ull * f->halfPeriodNs)), (unsigned long)sl[k]->sclkMaxHz);
            }
            if (!lowAfter && f->trailNs < sl[k]->trailMinNs) {
                trailShort[k] = 1;
                s_viol[cs][k] |= SPIWIRE_VIOL_TRAIL_SHORT;
                viol |= SPIWIRE_VIOL_TRAIL_SHORT;
                warn_once(cs, k, W_TRAIL, "SPI CS%u (%s): CS trail time %lu ns is below the chip's minimum %lu ns (datasheet section 3): its last bit is lost",
                          (unsigned long)f->trailNs, (unsigned long)sl[k]->trailMinNs);
            }
        }
    }

    nEdges = pin_in_function(b->mcu.sclk, b->mcu.sclkAlt) ? 2u * f->bits : 0u;
    mosiFn = pin_in_function(b->mcu.mosi, b->mcu.mosiAlt);
    for (k = 0u; active && k < K; k++) {               /* count each chip's samples to know which is its last */
        int c = f->cpol;
        if (sl[k] == NULL || !trailShort[k]) continue;
        for (e = 0u; e < nEdges; e++) {
            c ^= 1;
            if ((s_cphaS[cs][k] == 0u) == ((uint8_t)c != s_cpolS[cs][k])) slaveSamples[k]++;
        }
    }

    mIdx = f->cpha == 0u ? 0 : -1;                       /* CPHA 0: the master presents bit 0 before the first edge */
    clk = f->cpol;
    for (e = 0u; e < nEdges; e++) {
        int mosiNow, misoNow, mLead, driven = -1;
        unsigned drivers = 0u;
        clk ^= 1;
        mLead = (uint8_t)clk != f->cpol;                 /* edge away from the master's idle level */
        if (!mosiFn) mosiNow = Vmcu_PinLevel(b->mcu.mosi);
        else if (mIdx < 0) mosiNow = 0;
        else {
            unsigned j = (unsigned)mIdx < f->bits ? (unsigned)mIdx : f->bits - 1u;
            mosiNow = (int)((f->lsbFirst ? f->mosi >> j : f->mosi >> (f->bits - 1u - j)) & 1u);
        }
        for (k = 0u; active && k < K; k++) {             /* the MISO net: wired-AND of the chips that drive it */
            if (sl[k] == NULL || s_misoBit[cs][k] < 0) continue;
            driven = drivers == 0u ? s_misoBit[cs][k] : (driven & s_misoBit[cs][k]);
            drivers++;
        }
        if (drivers > maxDrivers) maxDrivers = drivers;
        if (drivers > 1u && !(s_busWarned[cs] & W_BUS)) {
            uint8_t a = 0xFFu, c2 = 0xFFu;
            for (k = 0u; k < K; k++) {
                if (sl[k] == NULL || s_misoBit[cs][k] < 0) continue;
                if (a == 0xFFu) a = k; else if (c2 == 0xFFu) c2 = k;
            }
            s_busWarned[cs] |= W_BUS;
            Vmcu_Warn("SPI CS%u: MISO contention: %s and %s drive the line at the same time", (unsigned)cs, sl[a]->name, sl[c2]->name);
        }
        misoNow = miso_sample(b, f, driven);
        /* sample first (the value before this edge's shift), then shift */
        for (k = 0u; active && k < K; k++) {
            int sLead;
            if (sl[k] == NULL) continue;
            sLead = (uint8_t)clk != s_cpolS[cs][k];
            if ((s_cphaS[cs][k] == 0u) == sLead) {
                int bit = mosiNow ^ (fastK[k] && (rnd() & 7u) == 0u);
                slaveSeen[k]++;
                if (s_dropFirst[cs][k]) s_dropFirst[cs][k] = 0u;
                else if (!(trailShort[k] && slaveSeen[k] == slaveSamples[k])) {
                    sl[k]->rx(sl[k]->ctx, bit);
                    if ((int)k == firstK) {
                        slaveRx = (slaveRx << 1) | (uint32_t)bit;
                        slaveRxBits++;
                    }
                }
            }
        }
        if ((f->cpha == 0u) == mLead) {
            int bit = misoNow ^ (fast && (rnd() & 7u) == 0u);
            if (f->lsbFirst) w = (w >> 1) | ((uint32_t)bit << (f->bits - 1u));
            else w = (w << 1) | (uint32_t)bit;
        }
        if ((f->cpha == 0u) != mLead) mIdx++;            /* the master shifts on its other edge */
        for (k = 0u; active && k < K; k++) {
            if (sl[k] == NULL) continue;
            if ((s_cphaS[cs][k] == 0u) != ((uint8_t)clk != s_cpolS[cs][k])) s_misoBit[cs][k] = sl[k]->tx(sl[k]->ctx);
        }
    }
    w &= mask;

    if (cs < L && lowDuring) measure(f, lowAfter, nEdges > 0u, pin_in_function(b->mcu.cs[cs], b->mcu.csAlt[cs]), end);
    if (cs < L) {
        s_unitOpen[cs] = f->cont;
        if (firstK >= 0 && s_inWindow[cs] && !lowAfter) {
            for (k = 0u; k < K; k++) if (sl[k] != NULL) sl[k]->select(sl[k]->ctx, 0, s_viol[cs][k]);
            s_inWindow[cs] = 0u;
            s_releasedAt[cs] = end;
        } else if (firstK < 0 && !lowAfter) {
            s_releasedAt[cs] = end;
        }
    }
    Board_CheckLevels();                            /* a frame can change a chip's interrupt output (W1C of a flag) */
    Vmcu_LoadBusy(cs < L ? (int)cs : -1, f->startNs, end);
    Vmcu_Emitf("{\"type\":\"spi\",\"t\":%llu,\"t0\":%llu,\"cs\":%d,\"slave\":\"%s\",\"bits\":%u,\"cpol\":%u,\"cpha\":%u,\"lsb\":%u,"
               "\"halfPeriodNs\":%lu,\"tLeadNs\":%lu,\"tTrailNs\":%lu,\"cont\":%u,\"mosi\":%lu,\"miso\":%lu,\"slaveRx\":%lu,\"slaveRxBits\":%u,"
               "\"misoDrivers\":%u,\"viol\":%lu}",
               (unsigned long long)end, (unsigned long long)f->startNs, cs < L ? (int)cs : -1,
               line_names(cs, names, sizeof names), (unsigned)f->bits, (unsigned)f->cpol, (unsigned)f->cpha, (unsigned)f->lsbFirst,
               (unsigned long)f->halfPeriodNs, (unsigned long)f->leadNs, (unsigned long)f->trailNs, (unsigned)f->cont,
               (unsigned long)(f->mosi & mask), (unsigned long)w, (unsigned long)slaveRx, slaveRxBits, maxDrivers, (unsigned long)viol);
    return w;
}
