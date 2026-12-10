/* legacy_sbc_spc58.c - LSBC: a lab system basis chip (a wire partner of the SPC58 DSPI test only; see legacy_chips.h).
 * Frame (MSB first): R/W (1 = write) | 7-bit address | 8-bit data, plus a CRC-8 byte in CRC variants.
 * The reply is ONE FRAME LATE: MISO in frame N carries the status byte and the data of frame N-1.
 * A frame with the wrong length, a bad CRC, too short a CS-high time before it or any SCLK/CS timing
 * violation (overclocking, short lead or trail) is ignored and flagged SPIERR (frame length or timing).
 * Window watchdog: from INIT -> NORMAL on, WD_TRIG writes must land inside [open, close] after the
 * previous trigger; after wdFailLimit fails the SBC resets the ECU. */
#include "legacy_chips.h"
#include <stdio.h>
#include <string.h>

#define NEVER UINT64_MAX

static Vmcu_SbcParams s_p;
static uint8_t  s_mode, s_wdCfg, s_status, s_rstCnt, s_lastData, s_fails;
static uint32_t s_reply;          /* word shifted out in this window */
static uint32_t s_in;             /* bits shifted in */
static uint32_t s_inBits, s_outBits;
static uint8_t  s_badWindow;      /* CS idle too short: ignore this window */
static uint8_t  s_timingBad;      /* the window broke the chip's SCLK or CS timing */
static uint64_t s_lastTrig;       /* start of the current watchdog window */
static uint8_t  s_wdRunning;
static uint8_t  s_wdMissed;       /* the window closed untriggered: the next trigger starts a fresh window */
static SpiWire_Slave s_slave;

uint8_t DevSbc_Crc8(uint8_t hi, uint8_t lo)
{
    uint8_t c = s_p.crcInit, bytes[2], i, k;
    bytes[0] = hi;
    bytes[1] = lo;
    for (i = 0u; i < 2u; i++) {
        c ^= bytes[i];
        for (k = 0u; k < 8u; k++) c = (uint8_t)((c & 0x80u) ? (uint8_t)(c << 1) ^ s_p.crcPoly : (uint8_t)(c << 1));
    }
    return c;
}

uint8_t DevSbc_Reg(uint8_t addr)
{
    switch (addr) {
    case SBC_REG_DEV_ID:  return s_p.devId;
    case SBC_REG_MODE:    return s_mode;
    case SBC_REG_WD_CFG:  return s_wdCfg;
    case SBC_REG_STATUS:  return s_status;
    case SBC_REG_RST_CNT: return s_rstCnt;
    default:              return 0u;
    }
}

static void wd_fail(const char *why)
{
    char text[128];
    s_status |= SBC_ST_WDFAIL;
    s_fails++;
    Vmcu_Warn("SBC watchdog %s (fail %u of %u)", why, (unsigned)s_fails, (unsigned)s_p.wdFailLimit);
    if (s_fails >= s_p.wdFailLimit) {
        snprintf(text, sizeof text, "ECU reset by SBC watchdog after %u fails", (unsigned)s_fails);
        s_mode = SBC_MODE_INIT;
        s_wdRunning = 0u;
        s_fails = 0u;
        s_rstCnt++;
        Vmcu_ExternalReset("SBC", text);
    }
}

static void write_reg(uint8_t addr, uint8_t v)
{
    uint64_t now = Vmcu_Now();
    switch (addr) {
    case SBC_REG_MODE:
        /* The watchdog starts only on INIT -> NORMAL. Going to STANDBY or SLEEP stops it, and a later
         * return to NORMAL does NOT restart it (a simplification of the real part: only a reset re-arms it). */
        if (v < SBC_MODE_NORMAL || v > SBC_MODE_SLEEP) { s_status |= SBC_ST_SPIERR; return; }
        if (s_mode == SBC_MODE_INIT && v == SBC_MODE_NORMAL && (s_wdCfg & SBC_WD_CFG_EN)) {
            s_wdRunning = 1u;
            s_wdMissed = 0u;
            s_lastTrig = now;
        }
        if (v != SBC_MODE_NORMAL) s_wdRunning = 0u;
        s_mode = v;
        return;
    case SBC_REG_WD_CFG:
        if (s_mode != SBC_MODE_INIT) { s_status |= SBC_ST_SPIERR; return; }   /* locked after INIT */
        s_wdCfg = v & SBC_WD_CFG_EN;
        return;
    case SBC_REG_WD_TRIG:
        if (!s_wdRunning) return;
        if (!s_wdMissed && now - s_lastTrig < (uint64_t)s_p.wdOpenUs * 1000u) wd_fail("triggered too early");
        s_wdMissed = 0u;                /* a late trigger was already counted when its window closed */
        s_lastTrig = now;
        return;
    default:
        s_status |= SBC_ST_SPIERR;   /* read-only or unknown register */
        return;
    }
}

static void frame_done(void)
{
    uint32_t payload;
    uint8_t addr, data;
    if (s_badWindow || s_timingBad || s_inBits != s_p.frameBits) {
        s_status |= SBC_ST_SPIERR;
        s_lastData = 0u;
        return;
    }
    payload = s_p.crc ? s_in >> 8 : s_in;
    if (s_p.crc && DevSbc_Crc8((uint8_t)(payload >> 8), (uint8_t)payload) != (uint8_t)s_in) {
        s_status |= SBC_ST_CRCERR;
        s_lastData = 0u;
        return;
    }
    addr = (uint8_t)((payload >> 8) & 0x7Fu);
    data = (uint8_t)payload;
    if (payload & 0x8000u) {
        write_reg(addr, data);
        s_lastData = DevSbc_Reg(addr);
    } else {
        s_lastData = DevSbc_Reg(addr);
        if (addr == SBC_REG_STATUS) s_status = 0u;   /* read clears */
    }
}

static void sel(void *ctx, int selected, uint32_t flags)
{
    (void)ctx;
    if (selected) {
        uint32_t w = ((uint32_t)s_status << 8) | s_lastData;
        s_reply = s_p.crc ? (w << 8) | DevSbc_Crc8(s_status, s_lastData) : w;
        s_in = 0u;
        s_inBits = s_outBits = 0u;
        s_badWindow = (flags & SPIWIRE_SEL_IDLE_SHORT) ? 1u : 0u;
        s_timingBad = 0u;
        return;
    }
    s_timingBad = (flags & (SPIWIRE_VIOL_OVERCLOCK | SPIWIRE_VIOL_LEAD_SHORT | SPIWIRE_VIOL_TRAIL_SHORT)) ? 1u : 0u;
    frame_done();
}

static void rx(void *ctx, int bit)
{
    (void)ctx;
    s_in = (s_in << 1) | (uint32_t)(bit & 1);
    s_inBits++;
}

static int tx(void *ctx)
{
    uint32_t n = s_outBits++;
    (void)ctx;
    if (n >= s_p.frameBits) return 0;
    return (int)((s_reply >> (s_p.frameBits - 1u - n)) & 1u);
}

static uint64_t next_event(void *ctx)
{
    (void)ctx;
    return s_wdRunning ? s_lastTrig + (uint64_t)s_p.wdCloseUs * 1000u : NEVER;
}

static void process_event(void *ctx, uint64_t t)
{
    (void)ctx;
    s_lastTrig = t;                 /* the next window starts where the missed one closed */
    s_wdMissed = 1u;
    wd_fail("not triggered before the window closed");
}

const SpiWire_Slave *DevSbc_Init(const Vmcu_SbcParams *p)
{
    s_p = *p;
    if (s_p.wdCloseUs == 0u) {
        s_p.wdCloseUs = s_p.wdOpenUs + 1000u;
        Vmcu_Warn("LSBC: wdCloseUs 0 is invalid, using %u", (unsigned)s_p.wdCloseUs);
    }
    if (s_p.frameBits != 16u && s_p.frameBits != 24u) {
        s_p.frameBits = s_p.crc ? 24u : 16u;
        Vmcu_Warn("LSBC: frameBits must be 16 or 24, using %u", (unsigned)s_p.frameBits);
    }
    s_mode = SBC_MODE_INIT;
    s_wdCfg = SBC_WD_CFG_EN;
    s_status = 0u;
    s_rstCnt = 0u;
    s_lastData = 0u;
    s_fails = 0u;
    s_wdRunning = 0u;
    s_wdMissed = 0u;
    memset(&s_slave, 0, sizeof s_slave);
    s_slave.name = "SBC";
    s_slave.cpol = p->cpol;
    s_slave.cpha = p->cpha;
    s_slave.sclkMaxHz = p->sclkMaxHz;
    s_slave.leadMinNs = p->leadMinNs;
    s_slave.trailMinNs = p->trailMinNs;
    s_slave.idleMinNs = p->idleMinNs;
    s_slave.select = sel;
    s_slave.rx = rx;
    s_slave.tx = tx;
    s_slave.nextEvent = next_event;
    s_slave.processEvent = process_event;
    return &s_slave;
}

/* the DSPI test's fixture chips: SBC-A (mode 1, 16 bits, no CRC, DEV_ID 0xA1) and EE-A (2 address bytes, 32-byte pages, 8 KiB) */
const Vmcu_SbcParams Legacy_SbcA = { 0u, 1u, 16u, 0u, 0u, 0u, 0xA1u, 3u, 4000000u, 250u, 250u, 1000u, 10000u, 30000u };
const Vmcu_EepromParams Legacy_EeA = { 2u, 32u, 8192u, 5000000u, 5000000u, 100u, 100u, 100u };

void Legacy_Attach(const Vmcu_SbcParams *sbc, const Vmcu_EepromParams *ee)
{
    SpiWire_Attach(0u, DevSbc_Init(sbc));
    SpiWire_Attach(1u, DevEeprom_Init(ee));
}
