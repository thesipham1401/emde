/* aurix/aurix.c - behaviour of the AURIX TC3xx-style peripherals */
#include "../vmcu.h"
#include "qspi.h"
#include "dma.h"
#include <string.h>
#include <stdio.h>
#include <stddef.h>

Vmcu_PortRegs Vmcu_AurixPorts[VMCU_NUM_PORTS];
const uint8_t Vmcu_AurixPortNumbers[VMCU_NUM_PORTS] = { 0u, 2u, 10u, 11u, 12u, 13u, 14u, 15u, 20u, 21u, 22u, 23u, 32u, 33u, 34u };
Vmcu_StmRegs Vmcu_AurixStm[2];
Vmcu_SrcRegs Vmcu_AurixSrc;
static uint64_t s_srcWarned;   /* bit n: source n has warned about TOS 2..3 */
static uint64_t s_srcBadCh;    /* bit n: source n has warned about TOS = 1 with SRPN >= 16 */
static uint64_t s_dmaPend;     /* bit n: source n's request is routed to a DMA channel and waits for its move */
static unsigned s_depth;       /* nesting of register handlers and event processing: DMA moves run when it returns to 0 */
static void dma_flush(void);
Vmcu_ScuRegs Vmcu_AurixScu;

typedef struct {
    uint64_t tickBase;   /* 64-bit count at timeBase */
    uint64_t timeBase;
    uint64_t match[2];   /* absolute time of the next compare match, UINT64_MAX if none */
} StmState;

static StmState s_stm[2];
static uint64_t s_lockAt;        /* PLL lock time, UINT64_MAX if not locking */
static uint32_t s_sysHz;         /* effective fSOURCE */
static uint32_t s_stmHz;         /* effective fSTM */
static uint16_t s_warnedPin[VMCU_NUM_PORTS];   /* a write to a missing pin was reported */
static uint16_t s_warnedAlt[VMCU_NUM_PORTS];   /* an ALT the pin lacks, or an output on an input-only pin, was reported */

static int pin_exists(int pi, unsigned idx) { return (Vmcu_AurixChipPins.pins[pi] >> idx) & 1u; }
static int input_only(int pi, unsigned idx) { return (Vmcu_AurixChipPins.inputOnly[pi] >> idx) & 1u; }
static int pin_has_alt(int pi, unsigned idx, unsigned alt)
{
    if (input_only(pi, idx)) return 0;   /* no output driver at all, not even GPIO (ALT0) */
    return alt == 0u || ((Vmcu_AurixChipPins.alts[pi][idx] >> alt) & 1u);
}

Vmcu_PortRegs *Vmcu_AurixPort(uint8_t portNumber)
{
    unsigned i;
    for (i = 0u; i < VMCU_NUM_PORTS; i++) if (Vmcu_AurixPortNumbers[i] == portNumber) return &Vmcu_AurixPorts[i];
    return NULL;
}

/* ---------------------------------------------------------------- clocks */
static uint32_t pll_hz(void)
{
    uint32_t c0 = SCU->SYSPLLCON0, c1 = SCU->SYSPLLCON1;
    uint32_t ndiv = (c0 >> SCU_SYSPLLCON0_NDIV_SHIFT) & SCU_SYSPLLCON0_NDIV_MASK;
    uint32_t pdiv = (c0 >> SCU_SYSPLLCON0_PDIV_SHIFT) & SCU_SYSPLLCON0_PDIV_MASK;
    uint32_t k2 = (c1 >> SCU_SYSPLLCON1_K2DIV_SHIFT) & SCU_SYSPLLCON1_K2DIV_MASK;
    return (uint32_t)((uint64_t)VMCU_FOSC_HZ * (ndiv + 1u) / ((pdiv + 1u) * (k2 + 1u)));
}

static uint64_t vco_hz(void)
{
    uint32_t c0 = SCU->SYSPLLCON0;
    uint32_t ndiv = (c0 >> SCU_SYSPLLCON0_NDIV_SHIFT) & SCU_SYSPLLCON0_NDIV_MASK;
    uint32_t pdiv = (c0 >> SCU_SYSPLLCON0_PDIV_SHIFT) & SCU_SYSPLLCON0_PDIV_MASK;
    return (uint64_t)VMCU_FOSC_HZ * (ndiv + 1u) / (pdiv + 1u);
}

static uint64_t stm_count(int x, uint64_t t)
{
    return s_stm[x].tickBase + Vmcu_NsToTicks(t - s_stm[x].timeBase, s_stmHz);
}

static void stm_schedule(int x);

static void update_clocks(void)
{
    uint64_t now = Vmcu_Now();
    uint32_t clksel = (SCU->CCUCON0 >> SCU_CCUCON0_CLKSEL_SHIFT) & SCU_CCUCON0_CLKSEL_MASK;
    uint32_t stmdiv = (SCU->CCUCON0 >> SCU_CCUCON0_STMDIV_SHIFT) & SCU_CCUCON0_STMDIV_MASK;
    uint32_t sys = VMCU_BACKUP_HZ, stm;
    int x;
    if (clksel == 1u) {
        if (SCU->SYSPLLSTAT & SCU_SYSPLLSTAT_PLOCK) sys = pll_hz();
        else Vmcu_Warn("CCUCON0.CLKSEL selects PLL0 but SYSPLLSTAT.PLOCK = 0: clock stays on the back-up clock");
    } else if (clksel != 0u) {
        Vmcu_Warn("CCUCON0.CLKSEL = %u is not modelled (0 = back-up, 1 = PLL0)", clksel);
    }
    if (stmdiv == 0u) Vmcu_Warn("CCUCON0.STMDIV = 0 stops the STM clock");
    stm = stmdiv ? sys / stmdiv : 0u;
    if (stm != s_stmHz) {
        for (x = 0; x < 2; x++) {
            s_stm[x].tickBase = s_stmHz ? stm_count(x, now) : s_stm[x].tickBase;
            s_stm[x].timeBase = now;
        }
        s_stmHz = stm;
        for (x = 0; x < 2; x++) stm_schedule(x);
    }
    s_sysHz = sys;
}

uint32_t VmcuF_SysClockHz(void) { return s_sysHz; }
uint32_t VmcuF_TimerClockHz(void) { return s_stmHz; }
int      VmcuF_PllLocked(void) { return (SCU->SYSPLLSTAT & SCU_SYSPLLSTAT_PLOCK) != 0u; }

/* ---------------------------------------------------------------- STM */
static void stm_schedule_one(int x, int c)
{
    uint32_t cmcon = Vmcu_AurixStm[x].CMCON;
    uint32_t msize = (cmcon >> STM_CMCON_MSIZE_SHIFT(c)) & STM_CMCON_FIELD_MASK;
    uint32_t mstart = (cmcon >> STM_CMCON_MSTART_SHIFT(c)) & STM_CMCON_FIELD_MASK;
    uint64_t now = Vmcu_Now(), cnt, delta;
    s_stm[x].match[c] = UINT64_MAX;
    if (msize != 31u || mstart != 0u || s_stmHz == 0u) return;
    cnt = stm_count(x, now);
    delta = (uint64_t)((Vmcu_AurixStm[x].CMP[c] - (uint32_t)cnt) & 0xFFFFFFFFu);
    if (delta == 0u) delta = 0x100000000ull;
    s_stm[x].match[c] = s_stm[x].timeBase + Vmcu_TicksToNs(cnt + delta - s_stm[x].tickBase, s_stmHz);
}

static void stm_schedule(int x)
{
    stm_schedule_one(x, 0);
    stm_schedule_one(x, 1);
}

static void stm_check_cmcon(int x)
{
    int c;
    for (c = 0; c < 2; c++) {
        uint32_t cmcon = Vmcu_AurixStm[x].CMCON;
        uint32_t msize = (cmcon >> STM_CMCON_MSIZE_SHIFT(c)) & STM_CMCON_FIELD_MASK;
        uint32_t mstart = (cmcon >> STM_CMCON_MSTART_SHIFT(c)) & STM_CMCON_FIELD_MASK;
        if ((Vmcu_AurixStm[x].ICR & STM_ICR_CMPEN(c)) && (msize != 31u || mstart != 0u))
            Vmcu_Warn("STM%d compare %d enabled with CMCON MSIZE%d=%u MSTART%d=%u: the lab models only MSIZE=31, MSTART=0, so it never matches",
                      x, c, c, msize, c, mstart);
    }
}

/* ---------------------------------------------------------------- reset */
void VmcuF_Reset(void)
{
    memset(Vmcu_AurixPorts, 0, sizeof Vmcu_AurixPorts);
    memset(Vmcu_AurixStm, 0, sizeof Vmcu_AurixStm);
    memset(&Vmcu_AurixSrc, 0, sizeof Vmcu_AurixSrc);
    s_srcWarned = 0u;
    s_srcBadCh = 0u;
    s_dmaPend = 0u;
    memset(&Vmcu_AurixScu, 0, sizeof Vmcu_AurixScu);
    memset(s_stm, 0, sizeof s_stm);
    memset(s_warnedPin, 0, sizeof s_warnedPin);
    memset(s_warnedAlt, 0, sizeof s_warnedAlt);
    SCU->OSCCON = VMCU_FOSC_HZ / 1000000u;     /* shows 20 (MHz) */
    SCU->CCUCON0 = 1u << SCU_CCUCON0_STMDIV_SHIFT;
    s_lockAt = UINT64_MAX;
    s_stmHz = 0u;
    s_sysHz = VMCU_BACKUP_HZ;
    s_stm[0].match[0] = s_stm[0].match[1] = s_stm[1].match[0] = s_stm[1].match[1] = UINT64_MAX;
    update_clocks();
    Qspi_Reset();
    Dma_Reset();
}

/* ---------------------------------------------------------------- pins */
int VmcuF_PinInfo(uint16_t pin, Vmcu_PinCfg *cfg)
{
    Vmcu_PortRegs *p = Vmcu_AurixPort(VMCU_PIN_PORT(pin));
    uint8_t idx = VMCU_PIN_INDEX(pin);
    uint32_t pc;
    if (p == NULL || !pin_exists((int)(p - Vmcu_AurixPorts), idx)) return 0;
    pc = (p->IOCR[PORT_IOCR_INDEX(idx)] >> PORT_IOCR_PC_SHIFT(idx)) & 0x1Fu;
    memset(cfg, 0, sizeof *cfg);
    cfg->inputEnabled = 1u;
    if (pc & PORT_PC_OUTPUT) {
        cfg->mode = (uint8_t)(pc & PORT_PC_ALT_MASK);
        cfg->isOutput = pin_has_alt((int)(p - Vmcu_AurixPorts), idx, cfg->mode) ? 1u : 0u;   /* no such ALTn: the driver stays off */
        cfg->openDrain = (pc & PORT_PC_OPENDRAIN) ? 1u : 0u;
        cfg->outLevel = cfg->mode == 0u ? (uint8_t)((p->OUT >> idx) & 1u) : 0u;
    } else {
        cfg->pull = pc == PORT_PC_INPUT_PULLUP ? VMCU_PULL_UP : pc == PORT_PC_INPUT_PULLDOWN ? VMCU_PULL_DOWN : VMCU_PULL_NONE;
    }
    return 1;
}

void VmcuF_PinName(uint16_t pin, char *buf)
{
    sprintf(buf, "P%02u.%u", (unsigned)VMCU_PIN_PORT(pin), (unsigned)VMCU_PIN_INDEX(pin));
}

int VmcuF_PinByName(const char *name)
{
    unsigned port, idx;
    if (sscanf(name, "P%u.%u", &port, &idx) != 2 || idx > 15u || port > 255u || Vmcu_AurixPort((uint8_t)port) == NULL) return -1;
    if (!pin_exists((int)(Vmcu_AurixPort((uint8_t)port) - Vmcu_AurixPorts), idx)) return -1;
    return (int)VMCU_PIN_ID(port, idx);
}

/* ---------------------------------------------------------------- register reads */
static int port_of(const volatile void *addr, int *pi, size_t *off)
{
    const volatile uint8_t *a = (const volatile uint8_t *)addr;
    const volatile uint8_t *base = (const volatile uint8_t *)Vmcu_AurixPorts;
    if (a < base || a >= base + sizeof Vmcu_AurixPorts) return 0;
    *pi = (int)((size_t)(a - base) / sizeof(Vmcu_PortRegs));
    *off = (size_t)(a - base) % sizeof(Vmcu_PortRegs);
    return 1;
}

static int stm_of(const volatile void *addr, int *x, size_t *off)
{
    const volatile uint8_t *a = (const volatile uint8_t *)addr;
    const volatile uint8_t *base = (const volatile uint8_t *)Vmcu_AurixStm;
    if (a < base || a >= base + sizeof Vmcu_AurixStm) return 0;
    *x = (int)((size_t)(a - base) / sizeof(Vmcu_StmRegs));
    *off = (size_t)(a - base) % sizeof(Vmcu_StmRegs);
    return 1;
}

static uint32_t on_read(const volatile void *addr, unsigned size)
{
    int pi, x;
    size_t off;
    uint32_t v;
    (void)size;
    if (Qspi_OnRead(addr, &v)) return v;
    if (port_of(addr, &pi, &off)) {
        Vmcu_PortRegs *p = &Vmcu_AurixPorts[pi];
        if (off == offsetof(Vmcu_PortRegs, IN)) {
            uint32_t v = 0u;
            unsigned i;
            for (i = 0u; i < 16u; i++)
                if (pin_exists(pi, i) && Vmcu_PinLevel(VMCU_PIN_ID(Vmcu_AurixPortNumbers[pi], i))) v |= 1u << i;
            p->IN = v;
        }
        if (off == offsetof(Vmcu_PortRegs, OMR)) return 0u;
    }
    if (stm_of(addr, &x, &off)) {
        if (off == offsetof(Vmcu_StmRegs, TIM0)) Vmcu_AurixStm[x].TIM0 = (uint32_t)stm_count(x, Vmcu_Now());
        if (off == offsetof(Vmcu_StmRegs, ISCR)) return 0u;
    }
    return *(const volatile uint32_t *)addr;
}

/* ---------------------------------------------------------------- service request nodes */

static volatile uint32_t *src_node(Irq_SourceType src)
{
    if ((int)src < 0) return NULL;
    if ((int)src < 4) return &SRC->STMSR[(int)src / 2][(int)src % 2];
    if ((int)src < (int)IRQ_DMA_CH0) return &SRC->QSPISR[((int)src - 4) / 4][((int)src - 4) % 4];
    if ((int)src < (int)IRQ_COUNT) return &SRC->DMACH[(int)src - (int)IRQ_DMA_CH0];
    return NULL;
}

static int src_of(const volatile void *addr, Irq_SourceType *src)
{
    const volatile uint8_t *a = (const volatile uint8_t *)addr, *base = (const volatile uint8_t *)&Vmcu_AurixSrc;
    if (a < base || a >= base + sizeof Vmcu_AurixSrc || ((size_t)(a - base) % 4u) != 0u) return 0;
    *src = (Irq_SourceType)((size_t)(a - base) / 4u);
    return 1;
}

/* a request takes part in dispatch while SRR = 1, SRE = 1 and TOS = 0 (checked when raised and when the node is written);
 * with TOS = 1 it is handed to DMA channel SRPN while that channel's HTRE = 1 (the move runs in dma_flush).
 * TC3xx fact, unverified (no user manual in the repo; see MCU §4) */
static void src_forward(Irq_SourceType src)
{
    volatile uint32_t *n = src_node(src);
    uint32_t v, tos;
    if (n == NULL) return;
    v = *n;
    if (!(v & SRC_SRR) || !(v & SRC_SRE)) return;
    tos = (v >> SRC_TOS_SHIFT) & SRC_TOS_MASK;
    if (tos == SRC_TOS_DMA) {
        uint32_t ch = v & SRC_SRPN_MASK;
        if (ch >= VMCU_DMA_CHANNELS) {
            if (!(s_srcBadCh & ((uint64_t)1u << (unsigned)src))) {
                s_srcBadCh |= (uint64_t)1u << (unsigned)src;
                Vmcu_Warn("SRC node %d: TOS = 1 routes to the DMA but there is no DMA channel SRPN = %u (0..15): the request goes nowhere", (int)src, (unsigned)ch);
            }
            return;
        }
        if (DMA->CH[ch].TSR & DMA_TSR_HTRE) s_dmaPend |= (uint64_t)1u << (unsigned)src;   /* else it waits in SRR */
        return;
    }
    if (tos != 0u) {
        if (!(s_srcWarned & ((uint64_t)1u << (unsigned)src))) {
            s_srcWarned |= (uint64_t)1u << (unsigned)src;
            Vmcu_Warn("SRC node %d: TOS selects no CPU0 (TOS = %u; the lab services TOS 0 and the DMA, TOS 1): the request goes nowhere", (int)src, (unsigned)tos);
        }
        return;
    }
    Vmcu_RequestIrq(src);
}

/* DMA channel ch's hardware requests were enabled: the requests waiting for it are handed over */
void Aurix_DmaEnabled(unsigned ch)
{
    unsigned s;
    for (s = 0u; s < (unsigned)IRQ_COUNT; s++) {
        uint32_t v = *src_node((Irq_SourceType)s);
        if ((v & SRC_SRR) && (v & SRC_SRE) && ((v >> SRC_TOS_SHIFT) & SRC_TOS_MASK) == SRC_TOS_DMA && (v & SRC_SRPN_MASK) == ch)
            s_dmaPend |= (uint64_t)1u << s;
    }
}

/* the DMA moves of the requests routed to it, highest channel first; run when no handler is active, so a peripheral's
 * event handler (a QSPI frame end) is never re-entered by the DMA */
static void dma_flush(void)
{
    static int flushing;
    if (flushing) return;
    flushing = 1;
    while (s_dmaPend) {
        int best = -1;
        uint32_t bestCh = 0u;
        unsigned s;
        volatile uint32_t *n;
        uint32_t v;
        for (s = 0u; s < (unsigned)IRQ_COUNT; s++) {
            uint32_t ch;
            if (!(s_dmaPend & ((uint64_t)1u << s))) continue;
            ch = *src_node((Irq_SourceType)s) & SRC_SRPN_MASK;
            if (best < 0 || ch > bestCh) { best = (int)s; bestCh = ch; }
        }
        s_dmaPend &= ~((uint64_t)1u << (unsigned)best);
        n = src_node((Irq_SourceType)best);
        v = *n;
        if (!(v & SRC_SRR) || !(v & SRC_SRE) || ((v >> SRC_TOS_SHIFT) & SRC_TOS_MASK) != SRC_TOS_DMA) continue;   /* changed meanwhile */
        if (bestCh >= VMCU_DMA_CHANNELS || !(DMA->CH[bestCh].TSR & DMA_TSR_HTRE)) continue;                   /* stays in SRR */
        *n &= ~SRC_SRR;
        Dma_Request(bestCh);
    }
    flushing = 0;
}

void Aurix_RaiseSrc(Irq_SourceType src)
{
    volatile uint32_t *n = src_node(src);
    if (n == NULL) return;
    *n |= SRC_SRR;
    src_forward(src);
    if (s_depth == 0u) dma_flush();   /* raised outside any handler (a test): no handler to wait for */
}

uint8_t VmcuF_IrqPriority(Irq_SourceType src)
{
    volatile uint32_t *n = src_node(src);
    return n == NULL ? 0u : (uint8_t)(*n & SRC_SRPN_MASK);
}

int VmcuF_IrqIsSpi(Irq_SourceType src)
{
    return (src >= IRQ_QSPI0_TX && src <= IRQ_QSPI3_ERR) || (src >= IRQ_DMA_CH0 && src <= IRQ_DMA_CH15);
}

void VmcuF_IrqTaken(Irq_SourceType src)
{
    volatile uint32_t *n = src_node(src);
    if (n != NULL) *n &= ~SRC_SRR;
}

/* ---------------------------------------------------------------- register writes */
/* the IOCR value as the port keeps it: the bits of a pin the package does not have stay 0 */
static uint32_t check_pc_codes(uint32_t iocr, int pi, unsigned reg)
{
    unsigned k;
    for (k = 0u; k < 4u; k++) {
        unsigned idx = reg * 4u + k;
        uint32_t pc = (iocr >> (3u + 8u * k)) & 0x1Fu;
        if (!pin_exists(pi, idx)) {
            if (pc != 0u && !(s_warnedPin[pi] & (1u << idx))) {
                s_warnedPin[pi] |= (uint16_t)(1u << idx);
                Vmcu_Warn("P%02u.%u does not exist on the %s: its IOCR bits are ignored", (unsigned)Vmcu_AurixPortNumbers[pi], idx,
                          Vmcu_AurixChipPins.name);
            }
            iocr &= ~(0xFFu << (8u * k));
            continue;
        }
        if (pc > PORT_PC_INPUT_PULLUP && pc < PORT_PC_OUTPUT)
            Vmcu_Warn("P%02u.%u: PCx code 0x%02X is not modelled (input codes 0x00-0x02, output codes 0x10-0x1F): treated as input, no pull",
                      (unsigned)Vmcu_AurixPortNumbers[pi], idx, (unsigned)pc);
        if ((pc & PORT_PC_OUTPUT) && input_only(pi, idx) && !(s_warnedAlt[pi] & (1u << idx))) {
            s_warnedAlt[pi] |= (uint16_t)(1u << idx);
            Vmcu_Warn("P%02u.%u is input-only on this chip (no O0 in the data sheet): the pin drives nothing",
                      (unsigned)Vmcu_AurixPortNumbers[pi], idx);
        } else if ((pc & PORT_PC_OUTPUT) && !pin_has_alt(pi, idx, pc & PORT_PC_ALT_MASK) && !(s_warnedAlt[pi] & (1u << idx))) {
            s_warnedAlt[pi] |= (uint16_t)(1u << idx);
            Vmcu_Warn("P%02u.%u has no ALT%u on the %s (see its pin table): the pin drives nothing", (unsigned)Vmcu_AurixPortNumbers[pi],
                      idx, (unsigned)(pc & PORT_PC_ALT_MASK), Vmcu_AurixChipPins.name);
        }
    }
    return iocr;
}

static void pll_restart(void)
{
    uint64_t vco = vco_hz();
    SCU->SYSPLLSTAT &= ~SCU_SYSPLLSTAT_PLOCK;
    s_lockAt = UINT64_MAX;
    if (!(SCU->SYSPLLCON0 & SCU_SYSPLLCON0_PLLPWD)) return;
    if (vco < VMCU_VCO_MIN_HZ || vco > VMCU_VCO_MAX_HZ) {
        Vmcu_Warn("PLL VCO = %lu MHz is outside %u..%u MHz: the PLL will not lock",
                  (unsigned long)(vco / 1000000u), VMCU_VCO_MIN_HZ / 1000000u, VMCU_VCO_MAX_HZ / 1000000u);
        return;
    }
    s_lockAt = Vmcu_Now() + VMCU_PLL_LOCK_NS;
}

static void on_write(volatile void *addr, unsigned size, uint32_t v)
{
    int pi, x;
    size_t off;
    (void)size;
    if (Qspi_OnWrite(addr, v)) return;
    if (Dma_OnWrite(addr, v)) return;
    if (port_of(addr, &pi, &off)) {
        Vmcu_PortRegs *p = &Vmcu_AurixPorts[pi];
        if (off == offsetof(Vmcu_PortRegs, OMR)) {
            uint32_t set = v & 0xFFFFu, clr = v >> 16, tog = set & clr;
            p->OUT = (((p->OUT | (set & ~tog)) & ~(clr & ~tog)) ^ tog) & Vmcu_AurixChipPins.pins[pi];
            p->OMR = 0u;
        } else if (off == offsetof(Vmcu_PortRegs, IN)) {
            Vmcu_Warn("write to read-only P%02u_IN ignored", (unsigned)Vmcu_AurixPortNumbers[pi]);
        } else if (off == offsetof(Vmcu_PortRegs, OUT)) {
            p->OUT = v & Vmcu_AurixChipPins.pins[pi];
        } else {
            *(volatile uint32_t *)addr = check_pc_codes(v, pi, (unsigned)((off - offsetof(Vmcu_PortRegs, IOCR)) / 4u));
        }
        return;
    }
    {
        Irq_SourceType sn;
        if (src_of(addr, &sn)) {
            volatile uint32_t *n = (volatile uint32_t *)addr;
            uint32_t keep = SRC_SRPN_MASK | SRC_SRE | (SRC_TOS_MASK << SRC_TOS_SHIFT);
            *n = (v & keep) | (*n & SRC_SRR);   /* SRR is read-only */
            if (v & SRC_CLRR) {
                *n &= ~SRC_SRR;
                Vmcu_ClearIrq(sn);
            } else {
                src_forward(sn);   /* SRR is set and SRE or TOS just changed: the request may reach the CPU now */
            }
            return;
        }
    }
    if (stm_of(addr, &x, &off)) {
        Vmcu_StmRegs *s = &Vmcu_AurixStm[x];
        if (off == offsetof(Vmcu_StmRegs, TIM0)) {
            Vmcu_Warn("write to read-only STM%d_TIM0 ignored", x);
        } else if (off == offsetof(Vmcu_StmRegs, ISCR)) {
            int c;
            for (c = 0; c < 2; c++) {
                if (v & STM_ISCR_CMPIRR(c)) s->ICR &= ~STM_ICR_CMPIR(c);
                if (v & STM_ISCR_CMPIRS(c)) s->ICR |= STM_ICR_CMPIR(c);
            }
        } else if (off == offsetof(Vmcu_StmRegs, ICR)) {
            s->ICR = (s->ICR & (STM_ICR_CMPIR(0) | STM_ICR_CMPIR(1))) | (v & ~(STM_ICR_CMPIR(0) | STM_ICR_CMPIR(1)));
            stm_check_cmcon(x);
        } else {
            *(volatile uint32_t *)addr = v;
            stm_schedule(x);
            stm_check_cmcon(x);
        }
        return;
    }
    if (addr == &SCU->SYSPLLSTAT || addr == &SCU->OSCCON) {
        Vmcu_Warn("write to read-only SCU register ignored");
        return;
    }
    *(volatile uint32_t *)addr = v;
    if (addr == &SCU->SYSPLLCON0) {
        int wasPll = (SCU->CCUCON0 >> SCU_CCUCON0_CLKSEL_SHIFT & SCU_CCUCON0_CLKSEL_MASK) == 1u;
        pll_restart();
        if (wasPll) Vmcu_Warn("SYSPLLCON0 changed while running on PLL0: the PLL lost lock");
        update_clocks();
    } else if (addr == &SCU->SYSPLLCON1 || addr == &SCU->CCUCON0) {
        update_clocks();
    }
}

uint32_t VmcuF_OnRead(const volatile void *addr, unsigned size)
{
    uint32_t v;
    s_depth++;
    v = on_read(addr, size);
    if (--s_depth == 0u) dma_flush();
    return v;
}

void VmcuF_OnWrite(volatile void *addr, unsigned size, uint32_t v)
{
    s_depth++;
    on_write(addr, size, v);
    if (--s_depth == 0u) dma_flush();
}

/* ---------------------------------------------------------------- events */
uint64_t VmcuF_NextEvent(void)
{
    uint64_t e = s_lockAt;
    int x, c;
    for (x = 0; x < 2; x++)
        for (c = 0; c < 2; c++)
            if (s_stm[x].match[c] < e) e = s_stm[x].match[c];
    if (Qspi_NextEvent() < e) e = Qspi_NextEvent();
    return e;
}

static void process_event(uint64_t t)
{
    int x, c;
    if (s_lockAt <= t) {
        s_lockAt = UINT64_MAX;
        SCU->SYSPLLSTAT |= SCU_SYSPLLSTAT_PLOCK;
        update_clocks();
    }
    Qspi_ProcessEvent(t);
    for (x = 0; x < 2; x++) {
        for (c = 0; c < 2; c++) {
            if (s_stm[x].match[c] > t) continue;
            Vmcu_AurixStm[x].ICR |= STM_ICR_CMPIR(c);
            if (Vmcu_AurixStm[x].ICR & STM_ICR_CMPEN(c)) Aurix_RaiseSrc((Irq_SourceType)(x * 2 + c));
            stm_schedule_one(x, c);   /* TIM0 == CMP now, so the next match is one full wrap later */
        }
    }
}

void VmcuF_ProcessEvent(uint64_t t)
{
    s_depth++;
    process_event(t);
    if (--s_depth == 0u) dma_flush();
}
