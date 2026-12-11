/* aurix/qspi.c - QSPI0..QSPI3 in master mode; only the bench's module (Vmcu_SpiBenchMcu.module) is on the wire.
 * A write to another module is stored and warns once: nothing is connected to it on this board.
 * A DATAENTRY write queues {current BACONENTRY, data} in the TX FIFO. While GLOBALCON.EN = 1 and MS = 0
 * the unit takes one entry at a time, clocks it on the wire as one frame (one step in virtual time) and,
 * at the frame's end, pushes what MISO carried into the RX FIFO. At the frame's end the unit also raises its service
 * requests (SRC_QSPInTX/RX/PT/ERR), each only if its GLOBALCON1 enable is set. */
#include "qspi.h"
#include "../spi_wire.h"
#include <string.h>

#define NEVER UINT64_MAX

Vmcu_QspiRegs Vmcu_AurixQspi[VMCU_QSPI_MODULES];

typedef struct { uint32_t bacon, data; } TxEntry;

static TxEntry  s_tx[QSPI_FIFO_MAX];
static uint32_t s_rx[QSPI_FIFO_MAX];
static uint8_t  s_txHead, s_txCount, s_rxHead, s_rxCount, s_depth;
static uint8_t  s_busy;
static SpiWire_Frame s_frame;
static uint32_t s_frameBacon;
static uint64_t s_endAt, s_idleUntil;
static uint32_t s_lastPop;
static uint8_t  s_warned;
static uint8_t  s_mod;                 /* the module on the wire */
static uint8_t  s_otherWarned;         /* bit n: QSPIn (not on the wire) has warned */
static uint32_t s_lastBacon[16];       /* the last BACONENTRY written for each CS (the register snapshot reads it) */
static uint16_t s_baconSeen;           /* bit n: BACONENTRY was written with CS = n */

#define Q QSPI(s_mod)

#define W_MS    1u
#define W_CLK   2u
#define W_DL    4u
#define W_POP   8u
#define W_FULL  16u

static void warn_once(uint8_t kind, const char *text)
{
    if (s_warned & kind) return;
    s_warned |= kind;
    Vmcu_Warn("QSPI%u %s", (unsigned)s_mod, text);
}

/* raise one of the module's four service requests if its GLOBALCON1 enable is set */
static void request(unsigned kind, uint32_t enable)
{
    if (Q->GLOBALCON1 & enable) Aurix_RaiseSrc((Irq_SourceType)((unsigned)IRQ_QSPI0_TX + 4u * s_mod + kind));
}

/* an ERRORFLAGS bit becomes set: the ERR request */
static void set_error(uint32_t bit)
{
    int fresh = !(Q->STATUS & bit);
    Q->STATUS |= bit;
    if (fresh) request(QSPI_SR_ERR, QSPI_GLOBALCON1_ERREN);
}

static uint32_t field(uint32_t v, unsigned shift, uint32_t mask) { return (v >> shift) & mask; }

static void update_status(void)
{
    uint32_t st = Q->STATUS & QSPI_STATUS_FLAGS;
    st |= (uint32_t)s_rxCount << QSPI_STATUS_RXFIFOLEVEL_SHIFT;
    st |= (uint32_t)s_txCount << QSPI_STATUS_TXFIFOLEVEL_SHIFT;
    Q->STATUS = st;
}

void Qspi_Reset(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    memset(Vmcu_AurixQspi, 0, sizeof Vmcu_AurixQspi);
    s_mod = (b != NULL && b->mcu.module < VMCU_QSPI_MODULES) ? b->mcu.module : 0u;
    s_otherWarned = 0u;
    memset(s_lastBacon, 0, sizeof s_lastBacon);
    s_baconSeen = 0u;
    s_depth = (b != NULL && b->mcu.fifoDepth > 0u) ? b->mcu.fifoDepth : 4u;
    if (s_depth > QSPI_STATUS_LEVEL_MASK) s_depth = QSPI_STATUS_LEVEL_MASK;
    s_txHead = s_txCount = s_rxHead = s_rxCount = 0u;
    s_busy = 0u;
    s_endAt = NEVER;
    s_idleUntil = 0u;
    s_lastPop = 0u;
    s_warned = 0u;
    update_status();
}

/* the module clock fQSPI: fixed by the MCU variant (lab); without one, the system clock */
static uint32_t module_hz(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    return (b != NULL && b->mcu.clockHz > 0u) ? b->mcu.clockHz : VmcuF_SysClockHz();
}

static uint32_t ns_of(uint64_t cycles, uint32_t hz) { return (uint32_t)((cycles * 1000000000ull + hz / 2u) / hz); }

static void kick(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    uint32_t g = Q->GLOBALCON, econ, bacon, hz, unit, abc, bits;
    uint8_t cs;
    if (s_busy || s_txCount == 0u || !(g & QSPI_GLOBALCON_EN)) return;
    if (field(g, QSPI_GLOBALCON_MS_SHIFT, QSPI_GLOBALCON_MS_MASK) != 0u) {
        warn_once(W_MS, "GLOBALCON.MS != 0: slave mode is not modelled, the TX FIFO is not sent");
        return;
    }
    hz = module_hz();
    if (hz == 0u) {
        warn_once(W_CLK, "has no clock: the TX FIFO is not sent");
        return;
    }
    bacon = s_tx[s_txHead].bacon;
    memset(&s_frame, 0, sizeof s_frame);
    s_frame.mosi = s_tx[s_txHead].data;
    s_txHead = (uint8_t)((s_txHead + 1u) % QSPI_FIFO_MAX);
    s_txCount--;
    Q->STATUS |= QSPI_STATUS_TXF;

    cs = (uint8_t)field(bacon, QSPI_BACON_CS_SHIFT, QSPI_BACON_CS_MASK);
    econ = Q->ECON[cs & 7u];
    bits = field(bacon, QSPI_BACON_DL_SHIFT, QSPI_BACON_DL_MASK) + 1u;
    if (bacon & QSPI_BACON_BYTE) bits *= 8u;
    if (bits < 2u || bits > 32u) {
        warn_once(W_DL, "BACON.DL gives a frame outside 2..32 bits: 32 bits are sent");
        bits = bits < 2u ? 2u : 32u;
    }
    unit = (field(g, QSPI_GLOBALCON_TQ_SHIFT, QSPI_GLOBALCON_TQ_MASK) + 1u) * (field(econ, QSPI_ECON_Q_SHIFT, QSPI_ECON_Q_MASK) + 1u);
    abc = field(econ, QSPI_ECON_A_SHIFT, QSPI_ECON_ABC_MASK) + field(econ, QSPI_ECON_B_SHIFT, QSPI_ECON_ABC_MASK) +
          field(econ, QSPI_ECON_C_SHIFT, QSPI_ECON_ABC_MASK) + 1u;

    s_frame.cs = cs < VMCU_SPI_CS_LINES ? cs : 0xFFu;
    s_frame.cpol = (econ & QSPI_ECON_CPOL) ? 1u : 0u;
    s_frame.cpha = (econ & QSPI_ECON_CPH) ? 0u : 1u;          /* CPH = 1 latches on the leading edge */
    s_frame.lsbFirst = (bacon & QSPI_BACON_MSB) ? 0u : 1u;
    s_frame.bits = (uint8_t)bits;
    s_frame.cont = (bacon & QSPI_BACON_LAST) ? 0u : 1u;
    s_frame.csDriven = (cs < VMCU_SPI_CS_LINES && (Q->SSOC & QSPI_SSOC_OEN(cs))) ? 1u : 0u;
    s_frame.csIdleHigh = (cs < VMCU_SPI_CS_LINES && (Q->SSOC & QSPI_SSOC_AOL(cs))) ? 0u : 1u;
    s_frame.misoRouted = (b != NULL && (Q->PISEL & QSPI_PISEL_MRIS_MASK) == b->mcu.misoSelect) ? 1u : 0u;
    s_frame.halfPeriodNs = ns_of((uint64_t)unit * abc, hz * 2u);
    s_frame.leadNs = ns_of((uint64_t)unit * (field(bacon, QSPI_BACON_LEAD_SHIFT, QSPI_BACON_DELAY_MASK) + 1u), hz);
    s_frame.trailNs = ns_of((uint64_t)unit * (field(bacon, QSPI_BACON_TRAIL_SHIFT, QSPI_BACON_DELAY_MASK) + 1u), hz);
    s_frame.startNs = Vmcu_Now();
    if (s_frame.cs == 0xFFu || !SpiWire_Selected(s_frame.cs)) {
        if (s_frame.startNs < s_idleUntil) s_frame.startNs = s_idleUntil;
    }
    if (bits < 32u) s_frame.mosi &= (1u << bits) - 1u;
    s_frameBacon = bacon;
    s_endAt = s_frame.startNs + SpiWire_Duration(&s_frame);
    /* the CS-active interval counts as bus load from the start: a window that closes while the frame is on the wire
     * must already have its share (SpiWire_Transfer registers the same interval at the end; the union counts it once) */
    Vmcu_LoadBusy(s_frame.cs < VMCU_SPI_CS_LINES ? (int)s_frame.cs : -1, s_frame.startNs, s_endAt);
    if (!s_frame.cont)
        s_idleUntil = s_endAt + ns_of((uint64_t)unit * (field(bacon, QSPI_BACON_IDLE_SHIFT, QSPI_BACON_DELAY_MASK) + 1u), hz);
    s_busy = 1u;
    update_status();
}

static void finish_frame(void)
{
    uint32_t w = SpiWire_Transfer(&s_frame);
    s_busy = 0u;
    s_endAt = NEVER;
    if (s_rxCount >= s_depth) {
        set_error(QSPI_STATUS_ERR_RXOVF);   /* the new frame is lost */
    } else {
        s_rx[(s_rxHead + s_rxCount) % QSPI_FIFO_MAX] = w;
        s_rxCount++;
        Q->STATUS |= QSPI_STATUS_RXF;
        request(QSPI_SR_RX, QSPI_GLOBALCON1_RXEN);
    }
    if (s_frameBacon & QSPI_BACON_LAST) {
        Q->STATUS |= QSPI_STATUS_PT1F;
        request(QSPI_SR_PT, QSPI_GLOBALCON1_PT1EN);
    }
    if (s_txCount == 0u) request(QSPI_SR_TX, QSPI_GLOBALCON1_TXEN);   /* nothing left to send */
    update_status();
}

uint64_t Qspi_NextEvent(void) { return s_busy ? s_endAt : NEVER; }

void Qspi_ProcessEvent(uint64_t t)
{
    if (!s_busy || s_endAt > t) return;
    finish_frame();
    kick();
}

int Qspi_OnRead(const volatile void *addr, uint32_t *value)
{
    if (addr == &Q->RXEXIT) {
        if (s_rxCount == 0u) {
            set_error(QSPI_STATUS_ERR_RXUDF);
            warn_once(W_POP, "RXEXIT read with the RX FIFO empty (STATUS.RXFIFOLEVEL = 0): the value is stale");
            *value = s_lastPop;
            return 1;
        }
        s_lastPop = s_rx[s_rxHead];
        s_rxHead = (uint8_t)((s_rxHead + 1u) % QSPI_FIFO_MAX);
        s_rxCount--;
        Q->RXEXIT = s_lastPop;
        update_status();
        *value = s_lastPop;
        return 1;
    }
    if (addr == &Q->FLAGSCLEAR) { *value = 0u; return 1; }
    return 0;
}

int Qspi_OnWrite(volatile void *addr, uint32_t v)
{
    if (addr == &Q->DATAENTRY) {
        Q->DATAENTRY = v;
        if (s_txCount >= s_depth) {
            set_error(QSPI_STATUS_ERR_TXOVF);
            warn_once(W_FULL, "DATAENTRY written with the TX FIFO full: the entry is lost");
            update_status();
            return 1;
        }
        s_tx[(s_txHead + s_txCount) % QSPI_FIFO_MAX].bacon = Q->BACONENTRY;
        s_tx[(s_txHead + s_txCount) % QSPI_FIFO_MAX].data = v;
        s_txCount++;
        update_status();
        kick();
        return 1;
    }
    if (addr == &Q->FLAGSCLEAR) {
        Q->STATUS &= ~(v & QSPI_STATUS_FLAGS);
        update_status();
        return 1;
    }
    if (addr == &Q->STATUS || addr == &Q->RXEXIT) {
        Vmcu_Warn("write to read-only QSPI%u %s ignored", (unsigned)s_mod, addr == &Q->STATUS ? "STATUS" : "RXEXIT");
        return 1;
    }
    {
        const volatile uint8_t *a = (const volatile uint8_t *)addr, *base = (const volatile uint8_t *)Vmcu_AurixQspi;
        uint8_t m;
        if (a < base || a >= base + sizeof Vmcu_AurixQspi) return 0;
        *(volatile uint32_t *)addr = v;
        m = (uint8_t)((size_t)(a - base) / sizeof(Vmcu_QspiRegs));
        if (m == s_mod && addr == &Q->BACONENTRY) {
            uint8_t line = (uint8_t)field(v, QSPI_BACON_CS_SHIFT, QSPI_BACON_CS_MASK);
            s_lastBacon[line] = v;
            s_baconSeen |= (uint16_t)(1u << line);
        }
        if (m != s_mod) {
            if (!(s_otherWarned & (1u << m))) {
                s_otherWarned |= (uint8_t)(1u << m);
                Vmcu_Warn("QSPI%u has nothing connected on this board (the board's SPI chips are on QSPI%u)", (unsigned)m, (unsigned)s_mod);
            }
            return 1;
        }
        if (addr == &Q->GLOBALCON) kick();
        return 1;
    }
}

int Qspi_LastBacon(uint8_t cs, uint32_t *value)
{
    if (cs >= 16u || !(s_baconSeen & (1u << cs))) return 0;
    *value = s_lastBacon[cs];
    return 1;
}
