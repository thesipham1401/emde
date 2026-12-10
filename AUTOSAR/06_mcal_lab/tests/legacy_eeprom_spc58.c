/* legacy_eeprom_spc58.c - LEE25: a lab SPI EEPROM that behaves like the common 25xx parts (a wire partner of the SPC58 DSPI test only; see legacy_chips.h).
 * Mode 0 or 3 (it samples SI on rising SCLK edges, shifts SO on falling ones), MSB first, 8-bit words.
 * Command, address and data travel in one CS window. A WRITE is latched and programmed when CS rises
 * on a whole byte; the part is then busy for tWC and answers only RDSR. */
#include "legacy_chips.h"
#include <string.h>

#define EE_MAX_SIZE (128u * 1024u)
#define EE_MAX_PAGE 256u

typedef enum { PH_CMD, PH_ADDR, PH_DATA, PH_IGNORE } Phase;

static Vmcu_EepromParams s_p;
static uint8_t  s_mem[EE_MAX_SIZE];
static uint8_t  s_status;          /* WEL and BP bits; WIP is computed from s_busyUntil */
static uint64_t s_busyUntil;
static Phase    s_phase;
static uint8_t  s_cmd, s_byte, s_bitsIn, s_addrBytesIn;
static uint32_t s_addr, s_rxBits;
static uint8_t  s_out;             /* byte being shifted out */
static uint32_t s_txBits;          /* bits shifted out in this window */
static uint8_t  s_pend[EE_MAX_PAGE];
static uint8_t  s_pendSet[EE_MAX_PAGE];
static uint32_t s_pendCount;
static uint8_t  s_newSr;           /* value written by WRSR */
static SpiWire_Slave s_slave;

static uint8_t status_now(void)
{
    return (uint8_t)(s_status | (Vmcu_Now() < s_busyUntil ? EE_ST_WIP : 0u));
}

uint8_t DevEeprom_Status(void) { return status_now(); }
uint8_t DevEeprom_Peek(uint32_t addr) { return addr < s_p.sizeBytes ? s_mem[addr] : 0xFFu; }
void    DevEeprom_Poke(uint32_t addr, uint8_t v) { if (addr < s_p.sizeBytes) s_mem[addr] = v; }

/* BP1:BP0 protect none, the upper quarter, the upper half or all of the array */
static int protected_addr(uint32_t a)
{
    uint8_t bp = (uint8_t)((s_status & EE_ST_BP_MASK) >> EE_ST_BP_SHIFT);
    static const uint8_t quarters[4] = { 0u, 1u, 2u, 4u };
    return a >= s_p.sizeBytes - s_p.sizeBytes / 4u * quarters[bp];
}

static void sel(void *ctx, int selected, uint32_t flags)
{
    (void)ctx;
    if (selected) {
        s_phase = (flags & SPIWIRE_SEL_IDLE_SHORT) ? PH_IGNORE : PH_CMD;
        s_bitsIn = 0u;
        s_byte = 0u;
        s_rxBits = 0u;
        s_txBits = 0u;
        s_addrBytesIn = 0u;
        s_addr = 0u;
        s_pendCount = 0u;
        memset(s_pendSet, 0, sizeof s_pendSet);
        return;
    }
    /* CS rises: execute what needs a complete window */
    if (s_rxBits % 8u != 0u || s_phase == PH_IGNORE) return;   /* not on a byte boundary: aborted */
    if (s_cmd == EE_CMD_WREN && s_rxBits == 8u) s_status |= EE_ST_WEL;
    else if (s_cmd == EE_CMD_WRDI && s_rxBits == 8u) s_status &= (uint8_t)~EE_ST_WEL;
    else if (s_cmd == EE_CMD_WRSR && s_rxBits == 16u && (s_status & EE_ST_WEL)) {
        s_status = (uint8_t)(s_newSr & EE_ST_BP_MASK);         /* clears WEL */
        s_busyUntil = Vmcu_Now() + s_p.twcNs;
    } else if (s_cmd == EE_CMD_WRITE && s_phase == PH_DATA && s_pendCount > 0u && (s_status & EE_ST_WEL)) {
        uint32_t page = s_addr / s_p.pageSize * s_p.pageSize, i;
        for (i = 0u; i < s_p.pageSize; i++) {
            if (s_pendSet[i] && !protected_addr(page + i)) s_mem[page + i] = s_pend[i];
        }
        s_status &= (uint8_t)~EE_ST_WEL;
        s_busyUntil = Vmcu_Now() + s_p.twcNs;
    }
}

static void byte_in(uint8_t v)
{
    switch (s_phase) {
    case PH_CMD:
        s_cmd = v;
        if (Vmcu_Now() < s_busyUntil && v != EE_CMD_RDSR) { s_phase = PH_IGNORE; break; }   /* busy: only RDSR */
        if (v == EE_CMD_READ || v == EE_CMD_WRITE) s_phase = PH_ADDR;
        else if (v == EE_CMD_WRSR || v == EE_CMD_RDSR || v == EE_CMD_WREN || v == EE_CMD_WRDI) s_phase = PH_DATA;
        else s_phase = PH_IGNORE;
        break;
    case PH_ADDR:
        s_addr = (s_addr << 8) | v;
        if (++s_addrBytesIn == s_p.addrBytes) {
            s_addr %= s_p.sizeBytes;
            s_phase = PH_DATA;
        }
        break;
    case PH_DATA:
        if (s_cmd == EE_CMD_WRSR && s_rxBits == 16u) s_newSr = v;
        else if (s_cmd == EE_CMD_WRITE) {   /* latch into the page buffer; wraps at the page end */
            uint32_t off = (s_addr % s_p.pageSize + s_pendCount) % s_p.pageSize;
            s_pend[off] = v;
            s_pendSet[off] = 1u;
            s_pendCount++;
        }
        break;
    case PH_IGNORE:
        break;
    }
}

static void rx(void *ctx, int bit)
{
    (void)ctx;
    s_byte = (uint8_t)((s_byte << 1) | (bit & 1));
    s_rxBits++;
    if (++s_bitsIn == 8u) {
        s_bitsIn = 0u;
        byte_in(s_byte);
        s_byte = 0u;
    }
}

/* SO is driven only while the part has something to say: status after RDSR, data after READ's address */
static int tx(void *ctx)
{
    uint32_t n = s_txBits++;
    (void)ctx;
    if (n % 8u == 0u) {
        uint32_t byteIdx = n / 8u;
        if (s_phase == PH_DATA && s_cmd == EE_CMD_RDSR && byteIdx >= 1u) s_out = status_now();
        else if (s_phase == PH_DATA && s_cmd == EE_CMD_READ && byteIdx >= 1u + s_p.addrBytes) {
            s_out = s_mem[s_addr];
            s_addr = (s_addr + 1u) % s_p.sizeBytes;
        } else return -1;
    } else if (!(s_phase == PH_DATA && (s_cmd == EE_CMD_RDSR || s_cmd == EE_CMD_READ))) {
        return -1;
    }
    return (s_out >> (7u - n % 8u)) & 1u;
}

const SpiWire_Slave *DevEeprom_Init(const Vmcu_EepromParams *p)
{
    s_p = *p;
    if (s_p.sizeBytes == 0u) { Vmcu_Warn("LEE25: sizeBytes 0 is invalid, using 8192"); s_p.sizeBytes = 8192u; }
    if (s_p.pageSize == 0u) { Vmcu_Warn("LEE25: pageSize 0 is invalid, using 32"); s_p.pageSize = 32u; }
    if (s_p.addrBytes == 0u) { Vmcu_Warn("LEE25: addrBytes 0 is invalid, using 2"); s_p.addrBytes = 2u; }
    if (s_p.sizeBytes > EE_MAX_SIZE) s_p.sizeBytes = EE_MAX_SIZE;
    if (s_p.pageSize > EE_MAX_PAGE) s_p.pageSize = EE_MAX_PAGE;
    memset(s_mem, 0xFF, sizeof s_mem);    /* erased */
    s_status = 0u;
    s_busyUntil = 0u;
    s_phase = PH_IGNORE;
    memset(&s_slave, 0, sizeof s_slave);
    s_slave.name = "EEPROM";
    s_slave.autoMode = 1u;
    s_slave.sclkMaxHz = p->sclkMaxHz;
    s_slave.leadMinNs = p->leadMinNs;
    s_slave.trailMinNs = p->trailMinNs;
    s_slave.idleMinNs = p->idleMinNs;
    s_slave.select = sel;
    s_slave.rx = rx;
    s_slave.tx = tx;
    return &s_slave;
}
