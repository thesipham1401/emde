/* spc58/spc58.c - behaviour of the SPC58-style peripherals */
#include "../vmcu.h"
#include <string.h>
#include <stdio.h>
#include <stddef.h>

Vmcu_Siul2Regs Vmcu_Spc58Siul2;
Vmcu_PitRegs   Vmcu_Spc58Pit;
Vmcu_IntcRegs  Vmcu_Spc58Intc;
Vmcu_PllRegs   Vmcu_Spc58Pll;
Vmcu_MeRegs    Vmcu_Spc58Me;
Vmcu_CgmRegs   Vmcu_Spc58Cgm;

typedef struct {
    int      running;
    uint64_t cycleStart;   /* tick count when the current period started */
    uint64_t period;       /* ticks in the current period (LDVAL + 1) */
    uint64_t next;         /* absolute time of the next timeout, UINT64_MAX if none */
} PitState;

static PitState s_pit[4];
static uint64_t s_tickBase, s_timeBase;   /* fPER tick count at s_timeBase */
static uint32_t s_sysHz, s_perHz;
static uint64_t s_lockAt;                 /* PLL lock time, UINT64_MAX if not locking */
static uint64_t s_transEnd;               /* end of an MC_ME mode transition, UINT64_MAX if none */
static int      s_keyStage;               /* 1 after the first MC_ME key write */
static uint32_t s_keyTarget;

/* ---------------------------------------------------------------- clocks */
static uint64_t pit_ticks(uint64_t t)
{
    return s_tickBase + Vmcu_NsToTicks(t - s_timeBase, s_perHz);
}

static uint32_t field(uint32_t v, unsigned shift, uint32_t mask) { return (v >> shift) & mask; }

static uint32_t phi_hz(void)
{
    uint32_t dv = PLLDIG->PLL0DV;
    uint32_t prediv = field(dv, PLLDIG_PLL0DV_PREDIV_SHIFT, PLLDIG_PLL0DV_PREDIV_MASK);
    uint32_t mfd = field(dv, PLLDIG_PLL0DV_MFD_SHIFT, PLLDIG_PLL0DV_MFD_MASK);
    uint32_t rfd = field(dv, PLLDIG_PLL0DV_RFDPHI_SHIFT, PLLDIG_PLL0DV_RFDPHI_MASK);
    if (prediv == 0u || rfd == 0u) return 0u;
    return (uint32_t)((uint64_t)VMCU_XOSC_HZ * mfd / ((uint64_t)prediv * rfd));
}

static void pit_schedule(int c)
{
    PitState *p = &s_pit[c];
    p->next = UINT64_MAX;
    if (!p->running || s_perHz == 0u) return;
    p->next = s_timeBase + Vmcu_TicksToNs(p->cycleStart + p->period - s_tickBase, s_perHz);
}

static void update_clocks(void)
{
    uint64_t now = Vmcu_Now();
    uint32_t dc = MC_CGM->SC_DC0, per;
    uint32_t sysclk = MC_ME->GS & MC_ME_GS_S_SYSCLK_MASK;
    int c;
    s_sysHz = sysclk == MC_ME_SYSCLK_PLL_PHI ? phi_hz() : VMCU_IRC_HZ;
    if (!(dc & MC_CGM_DC_DE)) Vmcu_Warn("MC_CGM_SC_DC0.DE = 0 stops the peripheral clock (PIT)");
    per = (dc & MC_CGM_DC_DE) ? s_sysHz / (field(dc, MC_CGM_DC_DIV_SHIFT, MC_CGM_DC_DIV_MASK) + 1u) : 0u;
    if (per != s_perHz) {
        if (s_perHz != 0u) s_tickBase = pit_ticks(now);
        s_timeBase = now;
        s_perHz = per;
        for (c = 0; c < 4; c++) pit_schedule(c);
    }
}

uint32_t VmcuF_SysClockHz(void) { return s_sysHz; }
uint32_t VmcuF_TimerClockHz(void) { return s_perHz; }
uint8_t  VmcuF_IrqPriority(Irq_SourceType src) { (void)src; return 0u; }   /* no priorities: source order */
int      VmcuF_IrqIsSpi(Irq_SourceType src) { (void)src; return 0; }   /* no SPI unit */
void     VmcuF_IrqTaken(Irq_SourceType src) { (void)src; }
int      VmcuF_PllLocked(void) { return (PLLDIG->PLL0SR & PLLDIG_PLL0SR_LOCK) != 0u; }

/* ---------------------------------------------------------------- PIT */
static uint32_t pit_cval(int c)
{
    PitState *p = &s_pit[c];
    uint64_t e;
    if (!p->running || s_perHz == 0u) return PIT->CH[c].CVAL;
    e = pit_ticks(Vmcu_Now()) - p->cycleStart;
    if (e >= p->period) e = p->period - 1u;
    return (uint32_t)(p->period - 1u - e);
}

static void pit_start(int c)
{
    PitState *p = &s_pit[c];
    p->running = 1;
    p->cycleStart = pit_ticks(Vmcu_Now());
    p->period = (uint64_t)PIT->CH[c].LDVAL + 1u;
    PIT->CH[c].CVAL = PIT->CH[c].LDVAL;
    pit_schedule(c);
}

static void pit_stop(int c)
{
    PIT->CH[c].CVAL = pit_cval(c);
    s_pit[c].running = 0;
    s_pit[c].next = UINT64_MAX;
}

static int pit_should_run(int c)
{
    return !(PIT->MCR & PIT_MCR_MDIS) && (PIT->CH[c].TCTRL & PIT_TCTRL_TEN);
}

static void pit_sync(int c)
{
    int want = pit_should_run(c);
    if (want && !s_pit[c].running) pit_start(c);
    else if (!want && s_pit[c].running) pit_stop(c);
}

/* ---------------------------------------------------------------- reset */
void VmcuF_Reset(void)
{
    memset(&Vmcu_Spc58Siul2, 0, sizeof Vmcu_Spc58Siul2);
    memset(&Vmcu_Spc58Pit, 0, sizeof Vmcu_Spc58Pit);
    memset(&Vmcu_Spc58Intc, 0, sizeof Vmcu_Spc58Intc);
    memset(&Vmcu_Spc58Pll, 0, sizeof Vmcu_Spc58Pll);
    memset(&Vmcu_Spc58Me, 0, sizeof Vmcu_Spc58Me);
    memset(&Vmcu_Spc58Cgm, 0, sizeof Vmcu_Spc58Cgm);
    memset(s_pit, 0, sizeof s_pit);
    s_pit[0].next = s_pit[1].next = s_pit[2].next = s_pit[3].next = UINT64_MAX;
    PIT->MCR = PIT_MCR_MDIS;
    MC_ME->GS = (MC_ME_MODE_DRUN << MC_ME_GS_S_CURRENT_MODE_SHIFT) | MC_ME_SYSCLK_IRC;
    MC_ME->DRUN_MC = MC_ME_SYSCLK_IRC;
    MC_CGM->SC_DC0 = MC_CGM_DC_DE;
    s_tickBase = 0u;
    s_timeBase = 0u;
    s_perHz = 0u;
    s_lockAt = UINT64_MAX;
    s_transEnd = UINT64_MAX;
    s_keyStage = 0;
    update_clocks();
}

/* ---------------------------------------------------------------- pins */
int VmcuF_PinInfo(uint16_t pin, Vmcu_PinCfg *cfg)
{
    uint32_t m;
    if (pin >= VMCU_NUM_PINS) return 0;
    m = SIUL2->MSCR[pin];
    memset(cfg, 0, sizeof *cfg);
    cfg->inputEnabled = (m & SIUL2_MSCR_IBE) ? 1u : 0u;
    cfg->mode = (uint8_t)field(m, SIUL2_MSCR_SSS_SHIFT, SIUL2_MSCR_SSS_MASK);
    if (m & SIUL2_MSCR_PUE) cfg->pull = (m & SIUL2_MSCR_PUS) ? VMCU_PULL_UP : VMCU_PULL_DOWN;
    if (m & SIUL2_MSCR_OBE) {
        cfg->isOutput = 1u;
        cfg->openDrain = (m & SIUL2_MSCR_ODE) ? 1u : 0u;
        cfg->outLevel = cfg->mode == 0u ? (uint8_t)(SIUL2->GPDO[pin] & 1u) : 0u;
    }
    return 1;
}

void VmcuF_PinName(uint16_t pin, char *buf)
{
    sprintf(buf, "P%c%u", 'A' + VMCU_PIN_PORT(pin), (unsigned)VMCU_PIN_INDEX(pin));
}

int VmcuF_PinByName(const char *name)
{
    char port;
    unsigned idx;
    if (sscanf(name, "P%c%u", &port, &idx) != 2 || port < 'A' || port > 'H' || idx > 15u) return -1;
    return (int)VMCU_PIN_ID((unsigned)(port - 'A'), idx);
}

/* ---------------------------------------------------------------- address decoding */
static int in_block(const volatile void *addr, const volatile void *base, size_t size, size_t *off)
{
    const volatile uint8_t *a = (const volatile uint8_t *)addr, *b = (const volatile uint8_t *)base;
    if (a < b || a >= b + size) return 0;
    *off = (size_t)(a - b);
    return 1;
}

/* ---------------------------------------------------------------- register reads */
uint32_t VmcuF_OnRead(const volatile void *addr, unsigned size)
{
    size_t off;
    (void)size;
    if (in_block(addr, SIUL2->GPDI, sizeof SIUL2->GPDI, &off)) {
        uint16_t pin = (uint16_t)off;
        SIUL2->GPDI[pin] = (SIUL2->MSCR[pin] & SIUL2_MSCR_IBE) ? (uint8_t)Vmcu_PinLevel(pin) : 0u;
        return SIUL2->GPDI[pin];
    }
    if (in_block(addr, SIUL2->GPDO, sizeof SIUL2->GPDO, &off)) return SIUL2->GPDO[off];
    if (in_block(addr, PIT->CH, sizeof PIT->CH, &off) && off % sizeof(Vmcu_PitChRegs) == offsetof(Vmcu_PitChRegs, CVAL)) {
        int c = (int)(off / sizeof(Vmcu_PitChRegs));
        PIT->CH[c].CVAL = pit_cval(c);
    }
    return *(const volatile uint32_t *)addr;
}

/* ---------------------------------------------------------------- register writes */
static void pll_write(void)
{
    uint32_t dv = PLLDIG->PLL0DV;
    uint32_t prediv = field(dv, PLLDIG_PLL0DV_PREDIV_SHIFT, PLLDIG_PLL0DV_PREDIV_MASK);
    uint32_t mfd = field(dv, PLLDIG_PLL0DV_MFD_SHIFT, PLLDIG_PLL0DV_MFD_MASK);
    uint32_t rfd = field(dv, PLLDIG_PLL0DV_RFDPHI_SHIFT, PLLDIG_PLL0DV_RFDPHI_MASK);
    uint64_t vco;
    PLLDIG->PLL0SR &= ~PLLDIG_PLL0SR_LOCK;
    s_lockAt = UINT64_MAX;
    if ((MC_ME->GS & MC_ME_GS_S_SYSCLK_MASK) == MC_ME_SYSCLK_PLL_PHI) {
        Vmcu_Warn("PLL0DV changed while the system runs on PLL_PHI: the PLL lost lock, system clock falls back to the IRC");
        MC_ME->GS = (MC_ME->GS & ~MC_ME_GS_S_SYSCLK_MASK) | MC_ME_SYSCLK_IRC;
        update_clocks();
    }
    if (prediv == 0u || rfd == 0u || mfd < 8u) {
        Vmcu_Warn("PLL0DV PREDIV=%u MFD=%u RFDPHI=%u is not valid (PREDIV 1..7, MFD 8..127, RFDPHI 1..63): the PLL will not lock",
                  prediv, mfd, rfd);
        return;
    }
    vco = (uint64_t)VMCU_XOSC_HZ * mfd / prediv;
    if (vco < VMCU_VCO_MIN_HZ || vco > VMCU_VCO_MAX_HZ) {
        Vmcu_Warn("PLL VCO = %lu MHz is outside %u..%u MHz: the PLL will not lock",
                  (unsigned long)(vco / 1000000u), VMCU_VCO_MIN_HZ / 1000000u, VMCU_VCO_MAX_HZ / 1000000u);
        return;
    }
    s_lockAt = Vmcu_Now() + VMCU_PLL_LOCK_NS;
}

static void mctl_write(uint32_t v)
{
    uint32_t key = v & MC_ME_MCTL_KEY_MASK, target = v >> MC_ME_MCTL_TARGET_MODE_SHIFT;
    if (s_keyStage == 0) {
        if (key == MC_ME_MCTL_KEY) { s_keyStage = 1; s_keyTarget = target; return; }
        Vmcu_Warn("MC_ME invalid key 0x%04X: write target mode with key 0x5AF0, then with 0xA50F", (unsigned)key);
        return;
    }
    s_keyStage = 0;
    if (key != MC_ME_MCTL_INVKEY || target != s_keyTarget) {
        Vmcu_Warn("MC_ME invalid key sequence: the second MCTL write must repeat the target mode with key 0xA50F");
        return;
    }
    if (target != MC_ME_MODE_DRUN) {
        Vmcu_Warn("MC_ME target mode %u is not modelled (only DRUN = 3)", (unsigned)target);
        return;
    }
    MC_ME->GS |= MC_ME_GS_S_MTRANS;
    s_transEnd = Vmcu_Now() + VMCU_MTRANS_NS;
}

static void read_only(const char *name)
{
    Vmcu_Warn("write to read-only %s ignored", name);
}

void VmcuF_OnWrite(volatile void *addr, unsigned size, uint32_t v)
{
    size_t off;
    (void)size;
    if (in_block(addr, SIUL2->GPDO, sizeof SIUL2->GPDO, &off)) { SIUL2->GPDO[off] = (uint8_t)(v & 1u); return; }
    if (in_block(addr, SIUL2->GPDI, sizeof SIUL2->GPDI, &off)) { read_only("SIUL2_GPDI"); return; }
    if (in_block(addr, SIUL2->MSCR, sizeof SIUL2->MSCR, &off)) { *(volatile uint32_t *)addr = v; return; }
    if (in_block(addr, PIT->CH, sizeof PIT->CH, &off)) {
        int c = (int)(off / sizeof(Vmcu_PitChRegs));
        size_t r = off % sizeof(Vmcu_PitChRegs);
        if (r == offsetof(Vmcu_PitChRegs, CVAL)) read_only("PIT_CVAL");
        else if (r == offsetof(Vmcu_PitChRegs, TFLG)) { if (v & PIT_TFLG_TIF) PIT->CH[c].TFLG &= ~PIT_TFLG_TIF; }
        else if (r == offsetof(Vmcu_PitChRegs, TCTRL)) { PIT->CH[c].TCTRL = v & (PIT_TCTRL_TEN | PIT_TCTRL_TIE); pit_sync(c); }
        else PIT->CH[c].LDVAL = v;   /* takes effect at the next reload, as on the real PIT */
        return;
    }
    if (addr == &PIT->MCR) {
        int c;
        PIT->MCR = v & PIT_MCR_MDIS;
        for (c = 0; c < 4; c++) pit_sync(c);
        return;
    }
    if (addr == &PLLDIG->PLL0SR) { read_only("PLLDIG_PLL0SR"); return; }
    if (addr == &MC_ME->GS) { read_only("MC_ME_GS"); return; }
    *(volatile uint32_t *)addr = v;
    if (addr == &PLLDIG->PLL0DV) pll_write();
    else if (addr == &MC_ME->MCTL) mctl_write(v);
    else if (addr == &MC_CGM->SC_DC0) update_clocks();
}

/* ---------------------------------------------------------------- events */
uint64_t VmcuF_NextEvent(void)
{
    uint64_t e = s_lockAt < s_transEnd ? s_lockAt : s_transEnd;
    int c;
    for (c = 0; c < 4; c++) if (s_pit[c].next < e) e = s_pit[c].next;
    return e;
}

static void finish_transition(void)
{
    uint32_t want = MC_ME->DRUN_MC & MC_ME_MC_SYSCLK_MASK;
    s_transEnd = UINT64_MAX;
    MC_ME->GS &= ~MC_ME_GS_S_MTRANS;
    if (want == MC_ME_SYSCLK_PLL_PHI && !(PLLDIG->PLL0SR & PLLDIG_PLL0SR_LOCK)) {
        Vmcu_Warn("DRUN_MC.SYSCLK selects PLL_PHI but PLLDIG_PLL0SR.LOCK = 0: system clock stays on the IRC");
        return;
    }
    if (want != MC_ME_SYSCLK_IRC && want != MC_ME_SYSCLK_PLL_PHI) {
        Vmcu_Warn("DRUN_MC.SYSCLK = %u is not modelled (0 = IRC, 2 = PLL_PHI)", (unsigned)want);
        return;
    }
    MC_ME->GS = (MC_ME->GS & ~MC_ME_GS_S_SYSCLK_MASK) | want;
    update_clocks();
}

void VmcuF_ProcessEvent(uint64_t t)
{
    int c;
    if (s_lockAt <= t) {
        s_lockAt = UINT64_MAX;
        PLLDIG->PLL0SR |= PLLDIG_PLL0SR_LOCK;
    }
    if (s_transEnd <= t) finish_transition();
    for (c = 0; c < 4; c++) {
        PitState *p = &s_pit[c];
        if (p->next > t) continue;
        PIT->CH[c].TFLG |= PIT_TFLG_TIF;
        if ((PIT->CH[c].TCTRL & PIT_TCTRL_TIE) && (INTC->PSR[c] & INTC_PSR_PRIN_MASK) != 0u)
            Vmcu_RequestIrq((Irq_SourceType)c);
        p->cycleStart += p->period;                 /* reload: the next period uses the current LDVAL */
        p->period = (uint64_t)PIT->CH[c].LDVAL + 1u;
        pit_schedule(c);
    }
}
