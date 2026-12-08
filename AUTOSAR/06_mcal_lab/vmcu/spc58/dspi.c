/* spc58/dspi.c - DSPI_0 in master mode.
 * PUSHR entries queue in the TX FIFO. While MCR.MSTR = 1, HALT = 0, MDIS = 0 and EOQF = 0 the unit takes
 * one entry at a time, clocks it on the wire as one frame (one step in virtual time) and, at the frame's
 * end, pushes what MISO carried into the RX FIFO. Interrupt and DMA requests come with milestone 3. */
#include "dspi.h"
#include "../spi_wire.h"
#include <string.h>

#define NEVER UINT64_MAX

Vmcu_DspiRegs Vmcu_Spc58Dspi0;

static uint32_t s_tx[DSPI_FIFO_MAX], s_rx[DSPI_FIFO_MAX];
static uint8_t  s_txHead, s_txCount, s_rxHead, s_rxCount, s_depth;
static uint8_t  s_busy;
static SpiWire_Frame s_frame;      /* the frame on the wire */
static uint32_t s_framePushr;      /* its PUSHR command bits */
static uint64_t s_endAt;           /* when it ends */
static uint64_t s_idleUntil;       /* CS has been high since the last frame; the DT delay ends here */
static uint32_t s_lastPop;
static uint8_t  s_warned;

#define W_MSTR  1u
#define W_CLK   2u
#define W_FMSZ  4u
#define W_PCS   8u
#define W_POP   16u
#define W_FULL  32u
#define W_MDIS  64u

static void warn_once(uint8_t kind, const char *text)
{
    if (s_warned & kind) return;
    s_warned |= kind;
    Vmcu_Warn("%s", text);
}

static uint32_t field(uint32_t v, unsigned shift, uint32_t mask) { return (v >> shift) & mask; }

/* SR's counters and level flags follow the FIFOs */
static void update_sr(void)
{
    uint32_t sr = DSPI_0->SR & (DSPI_SR_TCF | DSPI_SR_EOQF | DSPI_SR_TFUF | DSPI_SR_RFOF);
    uint32_t mcr = DSPI_0->MCR;
    if (s_txCount < s_depth) sr |= DSPI_SR_TFFF;
    if (s_rxCount > 0u) sr |= DSPI_SR_RFDF;
    if (!(mcr & DSPI_MCR_HALT) && !(mcr & DSPI_MCR_MDIS) && !(sr & DSPI_SR_EOQF)) sr |= DSPI_SR_TXRXS;
    sr |= (uint32_t)s_txCount << DSPI_SR_TXCTR_SHIFT;
    sr |= (uint32_t)s_rxCount << DSPI_SR_RXCTR_SHIFT;
    DSPI_0->SR = sr;
}

void Dspi_Reset(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    memset(&Vmcu_Spc58Dspi0, 0, sizeof Vmcu_Spc58Dspi0);
    DSPI_0->MCR = DSPI_MCR_RESET;
    DSPI_0->CTAR[0] = DSPI_0->CTAR[1] = DSPI_CTAR_RESET;
    s_depth = (b != NULL && b->mcu.fifoDepth > 0u) ? b->mcu.fifoDepth : 4u;
    if (s_depth > DSPI_FIFO_MAX) s_depth = DSPI_FIFO_MAX;
    s_txHead = s_txCount = s_rxHead = s_rxCount = 0u;
    s_busy = 0u;
    s_endAt = NEVER;
    s_idleUntil = 0u;
    s_lastPop = 0u;
    s_warned = 0u;
    update_sr();
}

/* ---------------------------------------------------------------- timing from CTAR */
static const uint32_t s_pbr[4] = { 2u, 3u, 5u, 7u };
static const uint32_t s_pre[4] = { 1u, 3u, 5u, 7u };
static const uint32_t s_br[16] = { 2u, 4u, 6u, 8u, 16u, 32u, 64u, 128u, 256u, 512u, 1024u, 2048u, 4096u, 8192u, 16384u, 32768u };

static uint32_t ns_of(uint64_t cycles, uint32_t hz) { return (uint32_t)((cycles * 1000000000ull + hz / 2u) / hz); }

static uint32_t delay_ns(uint32_t ctar, unsigned preShift, unsigned scShift, uint32_t hz)
{
    uint64_t c = (uint64_t)s_pre[field(ctar, preShift, DSPI_CTAR_P_MASK)] << (field(ctar, scShift, DSPI_CTAR_S_MASK) + 1u);
    return ns_of(c, hz);
}

/* the module clock fPER the DSPI divides: fixed by the MCU variant (lab); without one, the peripheral clock */
static uint32_t module_hz(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    return (b != NULL && b->mcu.clockHz > 0u) ? b->mcu.clockHz : VmcuF_TimerClockHz();
}

static int can_run(void)
{
    uint32_t mcr = DSPI_0->MCR;
    return !(mcr & (DSPI_MCR_HALT | DSPI_MCR_MDIS)) && !(DSPI_0->SR & DSPI_SR_EOQF);
}

/* take the next TX FIFO entry and put it on the wire */
static void kick(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    uint32_t pushr, ctar, hz, pcs, fmsz;
    uint8_t cs = 0xFFu, n;
    if (s_busy || s_txCount == 0u || !can_run()) return;
    if (!(DSPI_0->MCR & DSPI_MCR_MSTR)) {
        warn_once(W_MSTR, "DSPI_0 MCR.MSTR = 0: slave mode is not modelled, the TX FIFO is not sent");
        return;
    }
    hz = module_hz();
    if (hz == 0u) {
        warn_once(W_CLK, "DSPI_0 has no clock (peripheral clock off): the TX FIFO is not sent");
        return;
    }
    pushr = s_tx[s_txHead];
    s_txHead = (uint8_t)((s_txHead + 1u) % DSPI_FIFO_MAX);
    s_txCount--;
    ctar = DSPI_0->CTAR[field(pushr, DSPI_PUSHR_CTAS_SHIFT, DSPI_PUSHR_CTAS_MASK) & 1u];
    fmsz = field(ctar, DSPI_CTAR_FMSZ_SHIFT, DSPI_CTAR_FMSZ_MASK);
    if (fmsz < 3u) {
        warn_once(W_FMSZ, "DSPI_0 CTAR.FMSZ < 3 is reserved (frames are 4..16 bits): 4 bits are sent");
        fmsz = 3u;
    }
    pcs = field(pushr, DSPI_PUSHR_PCS_SHIFT, 0xFFu);
    for (n = 0u; n < VMCU_SPI_CS_LINES; n++) {
        if (pcs & (1u << n)) { cs = n; break; }
    }
    if (pcs != 0u && (pcs & (pcs - 1u)) != 0u) warn_once(W_PCS, "DSPI_0 PUSHR.PCS asserts more than one chip select: only the lowest is modelled");

    memset(&s_frame, 0, sizeof s_frame);
    s_frame.cs = cs;
    s_frame.cpol = (ctar & DSPI_CTAR_CPOL) ? 1u : 0u;
    s_frame.cpha = (ctar & DSPI_CTAR_CPHA) ? 1u : 0u;
    s_frame.lsbFirst = (ctar & DSPI_CTAR_LSBFE) ? 1u : 0u;
    s_frame.bits = (uint8_t)(fmsz + 1u);
    s_frame.cont = (pushr & DSPI_PUSHR_CONT) ? 1u : 0u;
    s_frame.csDriven = 1u;
    s_frame.csIdleHigh = (cs < VMCU_SPI_CS_LINES && (DSPI_0->MCR & DSPI_MCR_PCSIS(cs))) ? 1u : 0u;
    s_frame.misoRouted = (b != NULL && (SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN] & SIUL2_IMCR_SSS_MASK) == b->mcu.misoSelect) ? 1u : 0u;
    /* SCK = fP / PBR x (1 + DBR) / BR */
    s_frame.halfPeriodNs = ns_of((uint64_t)s_pbr[field(ctar, DSPI_CTAR_PBR_SHIFT, DSPI_CTAR_P_MASK)] *
                                 s_br[field(ctar, DSPI_CTAR_BR_SHIFT, DSPI_CTAR_S_MASK)],
                                 hz * ((ctar & DSPI_CTAR_DBR) ? 2u : 1u) * 2u);
    s_frame.leadNs = delay_ns(ctar, DSPI_CTAR_PCSSCK_SHIFT, DSPI_CTAR_CSSCK_SHIFT, hz);
    s_frame.trailNs = delay_ns(ctar, DSPI_CTAR_PASC_SHIFT, DSPI_CTAR_ASC_SHIFT, hz);
    s_frame.startNs = Vmcu_Now();
    if (cs >= VMCU_SPI_CS_LINES || !SpiWire_Selected(cs)) {
        if (s_frame.startNs < s_idleUntil) s_frame.startNs = s_idleUntil;   /* the DT delay after the last frame */
    }
    s_frame.mosi = pushr & DSPI_PUSHR_TXDATA_MASK & ((1u << s_frame.bits) - 1u);
    s_framePushr = pushr;
    s_endAt = s_frame.startNs + SpiWire_Duration(&s_frame);
    if (!s_frame.cont) s_idleUntil = s_endAt + delay_ns(ctar, DSPI_CTAR_PDT_SHIFT, DSPI_CTAR_DT_SHIFT, hz);
    s_busy = 1u;
    update_sr();
}

static void push_rx(uint32_t w)
{
    if (s_rxCount >= s_depth) {
        DSPI_0->SR |= DSPI_SR_RFOF;
        if (DSPI_0->MCR & DSPI_MCR_ROOE) s_rx[(s_rxHead + s_rxCount - 1u) % DSPI_FIFO_MAX] = w;
        return;
    }
    s_rx[(s_rxHead + s_rxCount) % DSPI_FIFO_MAX] = w;
    s_rxCount++;
}

static void finish_frame(void)
{
    uint32_t w = SpiWire_Transfer(&s_frame);
    s_busy = 0u;
    s_endAt = NEVER;
    push_rx(w);
    DSPI_0->SR |= DSPI_SR_TCF;
    if (s_framePushr & DSPI_PUSHR_EOQ) DSPI_0->SR |= DSPI_SR_EOQF;
    update_sr();
}

uint64_t Dspi_NextEvent(void) { return s_busy ? s_endAt : NEVER; }

void Dspi_ProcessEvent(uint64_t t)
{
    if (!s_busy || s_endAt > t) return;
    finish_frame();
    kick();
}

/* ---------------------------------------------------------------- register access */
int Dspi_OnRead(const volatile void *addr, uint32_t *value)
{
    if (addr == &DSPI_0->POPR) {
        if (s_rxCount == 0u) {
            warn_once(W_POP, "DSPI_0 POPR read with the RX FIFO empty (SR.RFDF = 0): the value is stale");
            *value = s_lastPop;
            return 1;
        }
        s_lastPop = s_rx[s_rxHead];
        s_rxHead = (uint8_t)((s_rxHead + 1u) % DSPI_FIFO_MAX);
        s_rxCount--;
        update_sr();
        DSPI_0->POPR = s_lastPop;
        *value = s_lastPop;
        return 1;
    }
    if (addr == &DSPI_0->SR) {
        update_sr();
        *value = DSPI_0->SR;
        return 1;
    }
    return 0;
}

int Dspi_OnWrite(volatile void *addr, uint32_t v)
{
    if (addr == &DSPI_0->MCR) {
        if (v & DSPI_MCR_CLR_TXF) { s_txHead = 0u; s_txCount = 0u; }
        if (v & DSPI_MCR_CLR_RXF) { s_rxHead = 0u; s_rxCount = 0u; }
        DSPI_0->MCR = v & ~(DSPI_MCR_CLR_TXF | DSPI_MCR_CLR_RXF);   /* self-clearing */
        update_sr();
        kick();
        return 1;
    }
    if (addr == &DSPI_0->SR) {
        DSPI_0->SR &= ~(v & DSPI_SR_W1C);
        update_sr();
        kick();   /* clearing EOQF lets the queue run again */
        return 1;
    }
    if (addr == &DSPI_0->PUSHR) {
        DSPI_0->PUSHR = v;
        if (DSPI_0->MCR & DSPI_MCR_MDIS) {
            warn_once(W_MDIS, "DSPI_0 PUSHR written while MCR.MDIS = 1: the module is disabled, the entry is lost");
            return 1;
        }
        if (s_txCount >= s_depth) {
            warn_once(W_FULL, "DSPI_0 PUSHR written with the TX FIFO full (SR.TFFF = 0): the entry is lost");
            return 1;
        }
        s_tx[(s_txHead + s_txCount) % DSPI_FIFO_MAX] = v;
        s_txCount++;
        update_sr();
        kick();
        return 1;
    }
    if (addr == &DSPI_0->POPR) {
        Vmcu_Warn("write to read-only DSPI_0_POPR ignored");
        return 1;
    }
    if (addr == &DSPI_0->CTAR[0] || addr == &DSPI_0->CTAR[1] || addr == &DSPI_0->RSER || addr == &DSPI_0->TCR) {
        *(volatile uint32_t *)addr = v;
        return 1;
    }
    return 0;
}
