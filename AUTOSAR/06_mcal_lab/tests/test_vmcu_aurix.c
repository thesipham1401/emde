/* test_vmcu_aurix.c - step 0: the AURIX register model itself (no MCAL code involved) */
#include "tlib.h"
#include <string.h>

#define PIN_LED    VMCU_PIN_ID(0u, 5u)   /* P00.5 */
#define PIN_OD     VMCU_PIN_ID(0u, 6u)   /* P00.6 */
#define PIN_SWITCH VMCU_PIN_ID(0u, 7u)   /* P00.7 */

static const Vmcu_BoardItem s_board[] = {
    { PIN_LED,    VMCU_BOARD_LED,    1u, 0u, "LockLed" },
    { PIN_SWITCH, VMCU_BOARD_SWITCH, 0u, 0u, "DoorSwitch" },
};

static void setup(void)
{
    Vmcu_SetBoard(s_board, 2u);
    Vmcu_Reset();
}

static void set_pc(Vmcu_PortRegs *p, unsigned pin, uint32_t code)
{
    VMCU_MODIFY32(p->IOCR[PORT_IOCR_INDEX(pin)], PORT_IOCR_PC_MASK(pin), code << PORT_IOCR_PC_SHIFT(pin));
}

static void omr_sets_clears_and_toggles(void)
{
    VMCU_WRITE32(P00->OMR, PORT_OMR_PS(5u) | PORT_OMR_PS(9u));
    EXPECT_EQ(P00->OUT, (1u << 5) | (1u << 9));
    VMCU_WRITE32(P00->OMR, PORT_OMR_PCL(9u));
    EXPECT_EQ(P00->OUT, 1u << 5);
    VMCU_WRITE32(P00->OMR, PORT_OMR_PS(5u) | PORT_OMR_PCL(5u) | PORT_OMR_PS(1u) | PORT_OMR_PCL(1u));
    EXPECT_EQ(P00->OUT, 1u << 1);
    EXPECT_EQ(VMCU_READ32(P00->OMR), 0u);
}

static void output_drives_pad_and_led(void)
{
    set_pc(P00, 5u, PORT_PC_OUTPUT);
    EXPECT_EQ(Vmcu_PinState(PIN_LED), 0);
    EXPECT_EQ(Vmcu_LedOn(PIN_LED), 0);
    VMCU_WRITE32(P00->OMR, PORT_OMR_PS(5u));
    EXPECT_EQ(Vmcu_PinState(PIN_LED), 1);
    EXPECT_EQ(Vmcu_LedOn(PIN_LED), 1);
    EXPECT_EQ(VMCU_READ32(P00->IN) & (1u << 5), 1u << 5);
}

static void input_reads_pull_and_switch(void)
{
    set_pc(P00, 7u, PORT_PC_INPUT_PULLUP);
    EXPECT_EQ((VMCU_READ32(P00->IN) >> 7) & 1u, 1u);
    Vmcu_SetSwitch(PIN_SWITCH, 1);
    EXPECT_EQ((VMCU_READ32(P00->IN) >> 7) & 1u, 0u);
    set_pc(P00, 8u, PORT_PC_INPUT_PULLDOWN);
    EXPECT_EQ(Vmcu_PinState(VMCU_PIN_ID(0u, 8u)), 0);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void floating_input_warns_once(void)
{
    (void)VMCU_READ32(P00->IN);   /* every P00 pin is an input with no pull after reset */
    EXPECT_EQ(Vmcu_PinState(PIN_SWITCH), -1);
    EXPECT_TRUE(Vmcu_WarnCount() > 0u);
    {
        uint32_t n = Vmcu_WarnCount();
        (void)VMCU_READ32(P00->IN);
        EXPECT_EQ(Vmcu_WarnCount(), n);
    }
}

static void open_drain_drives_low_or_releases(void)
{
    set_pc(P00, 6u, PORT_PC_OUTPUT | PORT_PC_OPENDRAIN);
    EXPECT_EQ(Vmcu_PinState(PIN_OD), 0);
    VMCU_WRITE32(P00->OMR, PORT_OMR_PS(6u));
    EXPECT_EQ(Vmcu_PinState(PIN_OD), -1);   /* released, nothing pulls it */
}

static void contention_warns_and_output_wins(void)
{
    set_pc(P00, 7u, PORT_PC_OUTPUT);
    VMCU_WRITE32(P00->OMR, PORT_OMR_PS(7u));
    Vmcu_SetSwitch(PIN_SWITCH, 1);
    EXPECT_EQ(Vmcu_PinLevel(PIN_SWITCH), 1);
    EXPECT_TRUE(Vmcu_WarnCount() > 0u);
}

static void unsupported_pc_code_warns(void)
{
    set_pc(P00, 3u, 0x05u);
    EXPECT_TRUE(Vmcu_WarnCount() > 0u);
}

/* the test build's chip is the TC36x of aurix-1: P20 has no pin 4, P20.14 has only ALT1 and ALT3 */
static void a_pin_the_package_lacks_reads_0_and_ignores_writes(void)
{
    Vmcu_PinCfg c;
    EXPECT_EQ(VmcuF_PinInfo(VMCU_PIN_ID(20u, 4u), &c), 0);
    EXPECT_EQ(VmcuF_PinByName("P20.4"), -1);
    EXPECT_EQ(VmcuF_PinByName("P20.3"), (int)VMCU_PIN_ID(20u, 3u));
    set_pc(P20, 4u, PORT_PC_OUTPUT);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_EQ(P20->IOCR[1], 0u);                    /* the bits stay 0 */
    VMCU_WRITE32(P20->OMR, PORT_OMR_PS(4u) | PORT_OMR_PS(3u));
    EXPECT_EQ(P20->OUT, 1u << 3);
    set_pc(P20, 4u, PORT_PC_OUTPUT);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);                /* once per pin */
}

static void an_alt_the_pin_lacks_drives_nothing(void)
{
    Vmcu_PinCfg c;
    set_pc(P20, 14u, PORT_PC_OUTPUT | 5u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_EQ(VmcuF_PinInfo(VMCU_PIN_ID(20u, 14u), &c), 1);
    EXPECT_EQ(c.isOutput, 0u);
    EXPECT_EQ(c.mode, 5u);
    set_pc(P20, 14u, PORT_PC_OUTPUT | 3u);
    EXPECT_EQ(VmcuF_PinInfo(VMCU_PIN_ID(20u, 14u), &c), 1);
    EXPECT_EQ(c.isOutput, 1u);
    EXPECT_EQ(c.mode, 3u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

/* P12 and P32 are TC36x ports, P34 a TC33x (TQFP-144) port; the lab chip (a variant without a chip) has none */
static void the_ports_follow_the_chip(void)
{
    const char *chip = Vmcu_AurixChipPins.name;
    int tc36x = strcmp(chip, "tc36x") == 0, tc33x = strcmp(chip, "tc33x") == 0;
    EXPECT_EQ(VmcuF_PinByName("P12.0") >= 0, tc36x);
    EXPECT_EQ(VmcuF_PinByName("P32.4") >= 0, tc36x);
    EXPECT_EQ(VmcuF_PinByName("P34.1") >= 0, tc33x);
    EXPECT_EQ(VmcuF_PinByName("P34.0"), -1);              /* TQFP-144 P34 has pins 1 and 2 only */
    EXPECT_TRUE(Vmcu_AurixPort(34u) == P34);
    VMCU_WRITE32(P34->OMR, PORT_OMR_PS(1u) | PORT_OMR_PS(0u));
    EXPECT_EQ(P34->OUT, tc33x ? 1u << 1 : 0u);           /* a pin the chip lacks keeps 0 */
    VMCU_WRITE32(P12->OMR, PORT_OMR_PS(1u));
    EXPECT_EQ(P12->OUT, tc36x ? 1u << 1 : 0u);
}

/* P20.2 (TESTMODE) has no O0 row in either data sheet: an output mode drives nothing, the input still works */
static void an_input_only_pin_drives_nothing(void)
{
    Vmcu_PinCfg c;
    if (strcmp(Vmcu_AurixChipPins.name, "lab") == 0) return;   /* the lab chip has no input-only pins */
    set_pc(P20, 2u, PORT_PC_INPUT_PULLUP);
    EXPECT_EQ((VMCU_READ32(P20->IN) >> 2) & 1u, 1u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    set_pc(P20, 2u, PORT_PC_OUTPUT);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "P20.2 is input-only on this chip (no O0 in the data sheet)") != NULL);
    EXPECT_EQ(VmcuF_PinInfo(VMCU_PIN_ID(20u, 2u), &c), 1);
    EXPECT_EQ(c.isOutput, 0u);
    set_pc(P20, 2u, PORT_PC_OUTPUT | 1u);
    EXPECT_EQ(VmcuF_PinInfo(VMCU_PIN_ID(20u, 2u), &c), 1);
    EXPECT_EQ(c.isOutput, 0u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);                        /* once per pin */
}

static void read_only_writes_are_ignored(void)
{
    VMCU_WRITE32(P00->IN, 0xFFFFu);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    VMCU_WRITE32(STM0->TIM0, 5u);
    EXPECT_EQ(Vmcu_WarnCount(), 2u);
}

static void unknown_address_warns(void)
{
    static volatile uint32_t notARegister;
    (void)VMCU_READ32(notARegister);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void each_access_costs_10ns(void)
{
    uint64_t t0 = Vmcu_Now();
    (void)VMCU_READ32(STM0->TIM0);
    (void)VMCU_READ32(STM0->TIM0);
    EXPECT_EQ(Vmcu_Now() - t0, 2u * VMCU_ACCESS_NS);
}

static void reset_clock_is_backup_100mhz(void)
{
    EXPECT_EQ(Vmcu_SysClockHz(), 100000000u);
    EXPECT_EQ(Vmcu_TimerClockHz(), 100000000u);
    EXPECT_EQ(SCU->OSCCON, 20u);
}

static void stm_counts_at_timer_clock(void)
{
    Vmcu_RunFor(1000u);   /* 1 us at 100 MHz = 100 ticks */
    EXPECT_NEAR(VMCU_READ32(STM0->TIM0), 101u, 1u);
}

static void pll_locks_after_50us(void)
{
    VMCU_WRITE32(SCU->SYSPLLCON1, 1u << SCU_SYSPLLCON1_K2DIV_SHIFT);
    VMCU_WRITE32(SCU->SYSPLLCON0, (29u << SCU_SYSPLLCON0_NDIV_SHIFT) | SCU_SYSPLLCON0_PLLPWD);   /* VCO 600 MHz */
    EXPECT_EQ(VMCU_READ32(SCU->SYSPLLSTAT) & SCU_SYSPLLSTAT_PLOCK, 0u);
    Vmcu_RunFor(VMCU_PLL_LOCK_NS);
    EXPECT_EQ(VMCU_READ32(SCU->SYSPLLSTAT) & SCU_SYSPLLSTAT_PLOCK, SCU_SYSPLLSTAT_PLOCK);
    VMCU_WRITE32(SCU->CCUCON0, (1u << SCU_CCUCON0_CLKSEL_SHIFT) | (3u << SCU_CCUCON0_STMDIV_SHIFT));
    EXPECT_EQ(Vmcu_SysClockHz(), 300000000u);
    EXPECT_EQ(Vmcu_TimerClockHz(), 100000000u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void pll_out_of_range_never_locks(void)
{
    VMCU_WRITE32(SCU->SYSPLLCON0, (9u << SCU_SYSPLLCON0_NDIV_SHIFT) | SCU_SYSPLLCON0_PLLPWD);   /* VCO 200 MHz */
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    Vmcu_RunFor(1000000u);
    EXPECT_EQ(SCU->SYSPLLSTAT & SCU_SYSPLLSTAT_PLOCK, 0u);
}

static void selecting_unlocked_pll_warns(void)
{
    VMCU_WRITE32(SCU->CCUCON0, (1u << SCU_CCUCON0_CLKSEL_SHIFT) | (1u << SCU_CCUCON0_STMDIV_SHIFT));
    EXPECT_EQ(Vmcu_SysClockHz(), 100000000u);
    EXPECT_TRUE(Vmcu_WarnCount() > 0u);
}

static uint64_t s_isrAt;
static int s_isrCount;
static void stm_isr(void)
{
    s_isrAt = Vmcu_Now();
    s_isrCount++;
    VMCU_WRITE32(STM0->ISCR, STM_ISCR_CMPIRR(0u));
}

static void stm_compare_interrupt_at_exact_time(void)
{
    s_isrCount = 0;
    Irq_Install(IRQ_STM0_SR0, stm_isr);
    VMCU_WRITE32(STM0->CMCON, 31u << STM_CMCON_MSIZE_SHIFT(0u));
    VMCU_WRITE32(SRC->STMSR[0][0], SRC_SRE);
    VMCU_WRITE32(STM0->CMP[0], 1000u);                /* tick 1000 at 100 MHz = 10 us */
    VMCU_WRITE32(STM0->ICR, STM_ICR_CMPEN(0u));
    Vmcu_RunFor(20000u);
    EXPECT_EQ(s_isrCount, 1);
    EXPECT_EQ(s_isrAt, 10000u);                       /* tick 1000 = exactly 10 us */
    EXPECT_EQ(STM0->ICR & STM_ICR_CMPIR(0u), 0u);
}

static void stm_match_without_sre_only_sets_flag(void)
{
    s_isrCount = 0;
    Irq_Install(IRQ_STM0_SR0, stm_isr);
    VMCU_WRITE32(STM0->CMCON, 31u << STM_CMCON_MSIZE_SHIFT(0u));
    VMCU_WRITE32(STM0->CMP[0], 100u);
    VMCU_WRITE32(STM0->ICR, STM_ICR_CMPEN(0u));
    Vmcu_RunFor(5000u);
    EXPECT_EQ(s_isrCount, 0);
    EXPECT_EQ(STM0->ICR & STM_ICR_CMPIR(0u), STM_ICR_CMPIR(0u));
}

/* ---- M3a: SRC nodes and the priority dispatch ---- */
#define T_SRC(i) (SRC->STMSR[(i) / 2][(i) % 2])   /* source 0..3 = IRQ_STM0_SR0 .. IRQ_STM1_SR1 */

static int s_order[8], s_orderN;
static char s_evt[4096];
static void collect_evt(const char *line) { if (strstr(line, "\"type\":\"irq\"") != NULL && strlen(s_evt) + strlen(line) + 2u < sizeof s_evt) { strcat(s_evt, line); strcat(s_evt, "\n"); } }
static void note(int id) { if (s_orderN < 8) s_order[s_orderN++] = id; }
static void isr0(void) { note(0); }
static void isr1(void) { note(1); }
static void isr2(void) { note(2); }
static void isr3(void) { note(3); }

/* all four STM compares match at tick 1000 (10 us); the SRC nodes have the given SRPN and SRE */
static void arm_all(const uint32_t srpn[4])
{
    unsigned i;
    static void (*const isrs[4])(void) = { isr0, isr1, isr2, isr3 };
    s_orderN = 0;
    s_evt[0] = '\0';
    for (i = 0u; i < 4u; i++) {
        Irq_Install((Irq_SourceType)i, isrs[i]);
        VMCU_WRITE32(T_SRC(i), SRC_SRE | srpn[i]);
        VMCU_WRITE32(Vmcu_AurixStm[i / 2u].CMCON, (31u << STM_CMCON_MSIZE_SHIFT(0u)) | (31u << STM_CMCON_MSIZE_SHIFT(1u)));
        VMCU_WRITE32(Vmcu_AurixStm[i / 2u].CMP[i % 2u], 1000u);
        VMCU_MODIFY32(Vmcu_AurixStm[i / 2u].ICR, 0u, STM_ICR_CMPEN(i % 2u));
    }
}

static void highest_srpn_runs_first(void)
{
    static const uint32_t prio[4] = { 5u, 200u, 7u, 9u };
    Vmcu_SetEventHook(collect_evt);
    arm_all(prio);
    Vmcu_RunFor(20000u);
    Vmcu_SetEventHook(NULL);
    EXPECT_EQ(s_orderN, 4);
    EXPECT_EQ(s_order[0], 1);
    EXPECT_EQ(s_order[1], 3);
    EXPECT_EQ(s_order[2], 2);
    EXPECT_EQ(s_order[3], 0);
    EXPECT_TRUE(strstr(s_evt, "\"source\":1,\"prio\":200}") != NULL);
    EXPECT_TRUE(strstr(s_evt, "\"source\":0,\"prio\":5}") != NULL);
}

static void equal_srpn_runs_in_source_order(void)
{
    static const uint32_t prio[4] = { 9u, 9u, 9u, 9u };
    arm_all(prio);
    Vmcu_RunFor(20000u);
    EXPECT_EQ(s_orderN, 4);
    EXPECT_EQ(s_order[0], 0);
    EXPECT_EQ(s_order[1], 1);
    EXPECT_EQ(s_order[2], 2);
    EXPECT_EQ(s_order[3], 3);
}

static void srpn_zero_is_serviced_in_the_lab(void)
{
    static const uint32_t prio[4] = { 0u, 0u, 1u, 0u };
    arm_all(prio);
    Vmcu_RunFor(20000u);
    EXPECT_EQ(s_orderN, 4);
    EXPECT_EQ(s_order[0], 2);
    EXPECT_EQ(s_order[1], 0);
}

static void isr_a_raises_higher(void)
{
    note(10);
    Vmcu_RequestIrq(IRQ_STM1_SR1);   /* SRPN 250: still waits until this ISR returns */
    Vmcu_RunFor(100u);
    note(11);
}

static void a_higher_request_does_not_nest(void)
{
    s_orderN = 0;
    Irq_Install(IRQ_STM0_SR0, isr_a_raises_higher);
    Irq_Install(IRQ_STM1_SR1, isr3);
    VMCU_WRITE32(T_SRC(0), SRC_SRE | 1u);
    VMCU_WRITE32(T_SRC(3), SRC_SRE | 250u);
    Vmcu_RequestIrq(IRQ_STM0_SR0);
    Vmcu_RunFor(1000u);
    EXPECT_EQ(s_orderN, 3);
    EXPECT_EQ(s_order[0], 10);
    EXPECT_EQ(s_order[1], 11);
    EXPECT_EQ(s_order[2], 3);
}

static void srr_is_set_on_a_request_and_cleared_when_taken(void)
{
    static const uint32_t prio[4] = { 3u, 3u, 3u, 3u };
    arm_all(prio);
    EXPECT_EQ(T_SRC(0) & SRC_SRR, 0u);
    Vmcu_RunFor(9000u);
    EXPECT_EQ(T_SRC(0) & SRC_SRR, 0u);       /* not yet */
    Vmcu_RunFor(1010u);                      /* the match at 10 us: raised and taken in the same step */
    EXPECT_EQ(s_orderN, 4);
    EXPECT_EQ(T_SRC(0) & SRC_SRR, 0u);       /* taken: SRR is clear again */
    EXPECT_EQ(T_SRC(0) & (SRC_SRPN_MASK | SRC_SRE), 3u | SRC_SRE);
}

static void a_request_raised_with_sre_off_is_served_when_sre_is_set(void)
{
    VMCU_WRITE32(STM0->CMCON, 31u << STM_CMCON_MSIZE_SHIFT(0u));
    VMCU_WRITE32(STM0->CMP[0], 100u);
    VMCU_WRITE32(STM0->ICR, STM_ICR_CMPEN(0u));
    s_orderN = 0;
    Irq_Install(IRQ_STM0_SR0, isr0);
    Vmcu_RunFor(5000u);
    EXPECT_EQ(T_SRC(0) & SRC_SRR, SRC_SRR);      /* raised, but SRE = 0: it waits in SRR */
    EXPECT_EQ(s_orderN, 0);
    VMCU_WRITE32(T_SRC(0), SRC_SRE | 2u);        /* SRE set: the waiting request reaches the CPU */
    Vmcu_RunFor(1000u);
    EXPECT_EQ(s_orderN, 1);
    EXPECT_EQ(T_SRC(0) & SRC_SRR, 0u);
}

static void clrr_before_sre_prevents_the_request(void)
{
    s_orderN = 0;
    Irq_Install(IRQ_STM0_SR1, isr1);
    Aurix_RaiseSrc(IRQ_STM0_SR1);
    VMCU_WRITE32(T_SRC(1), SRC_CLRR);
    VMCU_WRITE32(T_SRC(1), SRC_SRE | 2u);
    Vmcu_RunFor(1000u);
    EXPECT_EQ(s_orderN, 0);
}

static void tos_set_back_to_0_releases_a_waiting_request(void)
{
    s_orderN = 0;
    Irq_Install(IRQ_STM0_SR1, isr1);
    VMCU_WRITE32(T_SRC(1), SRC_SRE | (2u << SRC_TOS_SHIFT) | 2u);
    Aurix_RaiseSrc(IRQ_STM0_SR1);
    Vmcu_RunFor(1000u);
    EXPECT_EQ(s_orderN, 0);
    VMCU_WRITE32(T_SRC(1), SRC_SRE | 2u);
    Vmcu_RunFor(1000u);
    EXPECT_EQ(s_orderN, 1);
}

static uint32_t s_ownSrr, s_waitSrr, s_bSrr;
static void isr_a_checks_srr(void)
{
    Aurix_RaiseSrc(IRQ_STM1_SR1);                /* raised during an ISR: waits, no nesting */
    s_ownSrr = T_SRC(0) & SRC_SRR;
    s_waitSrr = T_SRC(3) & SRC_SRR;
}
static void isr_b_checks_srr(void) { s_bSrr = T_SRC(3) & SRC_SRR; note(3); }

static void srr_is_set_while_a_request_waits_and_clear_inside_its_isr(void)
{
    s_orderN = 0;
    Irq_Install(IRQ_STM0_SR0, isr_a_checks_srr);
    Irq_Install(IRQ_STM1_SR1, isr_b_checks_srr);
    VMCU_WRITE32(T_SRC(0), SRC_SRE | 1u);
    VMCU_WRITE32(T_SRC(3), SRC_SRE | 250u);
    Aurix_RaiseSrc(IRQ_STM0_SR0);
    Vmcu_RunFor(1000u);
    EXPECT_EQ(s_ownSrr, 0u);                     /* taken: its own SRR is clear inside its ISR */
    EXPECT_EQ(s_waitSrr, SRC_SRR);               /* the waiting source shows SRR = 1 */
    EXPECT_EQ(s_orderN, 1);
    EXPECT_EQ(s_bSrr, 0u);                       /* and clear again inside its own ISR */
    EXPECT_EQ(T_SRC(3) & SRC_SRR, 0u);
}

static void srr_is_read_only(void)
{
    VMCU_WRITE32(T_SRC(1), SRC_SRR | SRC_SRE | 4u);
    EXPECT_EQ(T_SRC(1), SRC_SRE | 4u);
}

static void clrr_clears_srr_and_the_pending_request(void)
{
    s_orderN = 0;
    Irq_Install(IRQ_STM0_SR1, isr1);
    VMCU_WRITE32(T_SRC(1), SRC_SRE | 4u);
    Aurix_RaiseSrc(IRQ_STM0_SR1);
    EXPECT_EQ(T_SRC(1) & SRC_SRR, SRC_SRR);
    VMCU_WRITE32(T_SRC(1), SRC_CLRR | SRC_SRE | 4u);
    EXPECT_EQ(T_SRC(1), SRC_SRE | 4u);           /* CLRR reads back 0 */
    Vmcu_RunFor(1000u);
    EXPECT_EQ(s_orderN, 0);                      /* the request is gone */
}

static void sre_off_blocks_the_cpu_but_not_srr(void)
{
    s_orderN = 0;
    Irq_Install(IRQ_STM0_SR1, isr1);
    VMCU_WRITE32(T_SRC(1), 4u);
    Aurix_RaiseSrc(IRQ_STM0_SR1);
    Vmcu_RunFor(1000u);
    EXPECT_EQ(s_orderN, 0);
    EXPECT_EQ(T_SRC(1) & SRC_SRR, SRC_SRR);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void tos_not_zero_warns_once_and_goes_nowhere(void)
{
    s_orderN = 0;
    Irq_Install(IRQ_STM0_SR1, isr1);
    VMCU_WRITE32(T_SRC(1), SRC_SRE | (2u << SRC_TOS_SHIFT) | 4u);
    Aurix_RaiseSrc(IRQ_STM0_SR1);
    Aurix_RaiseSrc(IRQ_STM0_SR1);
    Vmcu_RunFor(1000u);
    EXPECT_EQ(s_orderN, 0);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "TOS selects no CPU0") != NULL);
    EXPECT_EQ(T_SRC(1) & SRC_SRR, SRC_SRR);
    VMCU_WRITE32(T_SRC(1), SRC_SRE | 4u);        /* back to CPU0: the waiting request is served */
    Vmcu_RunFor(1000u);
    EXPECT_EQ(s_orderN, 1);
    Aurix_RaiseSrc(IRQ_STM0_SR1);                /* and a new one works again */
    Vmcu_RunFor(1000u);
    EXPECT_EQ(s_orderN, 2);
}

static void src_registers_are_named_for_the_dashboard(void)
{
    char periph[32], name[32];
    EXPECT_EQ(VmcuF_Describe(&SRC->QSPISR[2][3], periph, name), 1);
    EXPECT_TRUE(strcmp(periph, "SRC") == 0);
    EXPECT_TRUE(strcmp(name, "QSPI2ERR") == 0);
    EXPECT_EQ(VmcuF_Describe(&SRC->STMSR[1][0], periph, name), 1);
    EXPECT_TRUE(strcmp(name, "STM1SR0") == 0);
}

/* ---- M3b: TOS = 1 routes a request to DMA channel SRPN ---- */
/* channel ch moves one word from a lab RAM word holding 0x1234ABCD to another holding 0; TREL moves, hardware requests off */
static uint32_t *s_dmaSrc, *s_dmaDst;
static void dma_one_word(unsigned ch, uint32_t trel)
{
    s_dmaSrc = (uint32_t *)Vmcu_DmaBuf("test.route.src", 16u);
    s_dmaDst = (uint32_t *)Vmcu_DmaBuf("test.route.dst", 16u);
    s_dmaSrc[0] = 0x1234ABCDu;
    s_dmaDst[0] = 0u;
    VMCU_WRITE32(DMA->CH[ch].SADR, Vmcu_Addr(s_dmaSrc) - VMCU_DMA_RAM_LOCAL + VMCU_DMA_RAM_GLOBAL);
    VMCU_WRITE32(DMA->CH[ch].DADR, Vmcu_Addr(s_dmaDst) - VMCU_DMA_RAM_LOCAL + VMCU_DMA_RAM_GLOBAL);
    VMCU_WRITE32(DMA->CH[ch].ADICR, DMA_ADICR_INCS | DMA_ADICR_INCD);
    VMCU_WRITE32(DMA->CH[ch].CHCFGR, (trel << DMA_CHCFGR_TREL_SHIFT) | (DMA_CHDW_32 << DMA_CHCFGR_CHDW_SHIFT));
}

static void tos_1_hands_the_request_to_the_dma_channel_srpn(void)
{
    s_orderN = 0;
    Irq_Install(IRQ_STM0_SR1, isr1);
    dma_one_word(3u, 2u);
    VMCU_WRITE32(DMA->CH[3].TSR, DMA_TSR_ECH);
    EXPECT_EQ(DMA->CH[3].TSR & DMA_TSR_HTRE, DMA_TSR_HTRE);
    VMCU_WRITE32(T_SRC(1), SRC_SRE | (SRC_TOS_DMA << SRC_TOS_SHIFT) | 3u);
    Aurix_RaiseSrc(IRQ_STM0_SR1);
    EXPECT_EQ(s_dmaDst[0], 0x1234ABCDu);             /* one request, one move */
    EXPECT_EQ(DMA->CH[3].CHCSR & DMA_CHCSR_TCOUNT_MASK, 1u);
    EXPECT_EQ(T_SRC(1) & SRC_SRR, 0u);               /* the DMA took it */
    Vmcu_RunFor(1000u);
    EXPECT_EQ(s_orderN, 0);                          /* the CPU never saw it */
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void tos_1_waits_while_htre_is_off_and_fires_on_ech(void)
{
    dma_one_word(6u, 1u);
    VMCU_WRITE32(T_SRC(1), SRC_SRE | (SRC_TOS_DMA << SRC_TOS_SHIFT) | 6u);
    Aurix_RaiseSrc(IRQ_STM0_SR1);
    EXPECT_EQ(T_SRC(1) & SRC_SRR, SRC_SRR);          /* HTRE = 0: the request stays pending */
    EXPECT_EQ(s_dmaDst[0], 0u);
    VMCU_WRITE32(DMA->CH[6].TSR, DMA_TSR_ECH);       /* enabling the channel retries it */
    EXPECT_EQ(s_dmaDst[0], 0x1234ABCDu);
    EXPECT_EQ(T_SRC(1) & SRC_SRR, 0u);
    EXPECT_EQ(DMA->CH[6].CHCSR & DMA_CHCSR_ICH, DMA_CHCSR_ICH);   /* the one move ended the transaction */
    EXPECT_EQ(DMA->CH[6].TSR & DMA_TSR_HTRE, 0u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void tos_1_without_sre_waits_until_the_node_is_enabled(void)
{
    dma_one_word(2u, 1u);
    VMCU_WRITE32(DMA->CH[2].TSR, DMA_TSR_ECH);
    VMCU_WRITE32(T_SRC(1), (SRC_TOS_DMA << SRC_TOS_SHIFT) | 2u);
    Aurix_RaiseSrc(IRQ_STM0_SR1);
    EXPECT_EQ(s_dmaDst[0], 0u);
    VMCU_WRITE32(T_SRC(1), SRC_SRE | (SRC_TOS_DMA << SRC_TOS_SHIFT) | 2u);
    EXPECT_EQ(s_dmaDst[0], 0x1234ABCDu);
    EXPECT_EQ(T_SRC(1) & SRC_SRR, 0u);
}

static void a_cleared_request_is_not_moved(void)
{
    dma_one_word(2u, 1u);
    VMCU_WRITE32(T_SRC(1), SRC_SRE | (SRC_TOS_DMA << SRC_TOS_SHIFT) | 2u);
    Aurix_RaiseSrc(IRQ_STM0_SR1);
    VMCU_WRITE32(T_SRC(1), SRC_CLRR | SRC_SRE | (SRC_TOS_DMA << SRC_TOS_SHIFT) | 2u);
    VMCU_WRITE32(DMA->CH[2].TSR, DMA_TSR_ECH);
    EXPECT_EQ(s_dmaDst[0], 0u);
}

static void tos_1_with_srpn_16_or_more_warns_once(void)
{
    s_orderN = 0;
    Irq_Install(IRQ_STM0_SR1, isr1);
    VMCU_WRITE32(T_SRC(1), SRC_SRE | (SRC_TOS_DMA << SRC_TOS_SHIFT) | 16u);
    Aurix_RaiseSrc(IRQ_STM0_SR1);
    Aurix_RaiseSrc(IRQ_STM0_SR1);
    Vmcu_RunFor(1000u);
    EXPECT_EQ(s_orderN, 0);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "no DMA channel SRPN = 16") != NULL);
    EXPECT_EQ(T_SRC(1) & SRC_SRR, SRC_SRR);
}

static void dma_registers_and_nodes_are_named_for_the_dashboard(void)
{
    char periph[32], name[32];
    EXPECT_EQ(VmcuF_Describe(&SRC->DMACH[5], periph, name), 1);
    EXPECT_TRUE(strcmp(periph, "SRC") == 0 && strcmp(name, "DMACH5") == 0);
    EXPECT_EQ(VmcuF_Describe(&DMA->ERRSR, periph, name), 1);
    EXPECT_TRUE(strcmp(periph, "DMA") == 0 && strcmp(name, "ERRSR") == 0);
    EXPECT_EQ(VmcuF_Describe(&DMA->CLRE, periph, name), 1);
    EXPECT_TRUE(strcmp(name, "CLRE") == 0);
    EXPECT_EQ(VmcuF_Describe(&DMA->CH[12].CHCFGR, periph, name), 1);
    EXPECT_TRUE(strcmp(periph, "DMACH12") == 0 && strcmp(name, "CHCFGR") == 0);
    EXPECT_EQ(VmcuF_Describe(&DMA->CH[0].SADR, periph, name), 1);
    EXPECT_TRUE(strcmp(periph, "DMACH0") == 0 && strcmp(name, "SADR") == 0);
    EXPECT_EQ(VmcuF_Describe(&DMA->CH[15].TSR, periph, name), 1);
    EXPECT_TRUE(strcmp(periph, "DMACH15") == 0 && strcmp(name, "TSR") == 0);
}

static void wrong_cmcon_warns(void)
{
    VMCU_WRITE32(STM0->ICR, STM_ICR_CMPEN(0u));   /* CMCON is 0 after reset: MSIZE0 = 0 */
    EXPECT_TRUE(Vmcu_WarnCount() > 0u);
}

/* the runner clears the SPI bench before every case: these two cases run back to back */
static void a_case_may_register_a_spi_bench(void)
{
    static Vmcu_SpiBench bench;
    Vmcu_SetSpiBench(&bench);
    EXPECT_TRUE(Vmcu_GetSpiBench() == &bench);
}

static void the_next_case_does_not_inherit_the_bench(void)
{
    EXPECT_TRUE(Vmcu_GetSpiBench() == NULL);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, a_case_may_register_a_spi_bench),
    TLIB_CASE(0, the_next_case_does_not_inherit_the_bench),
    TLIB_CASE(0, omr_sets_clears_and_toggles),
    TLIB_CASE(0, output_drives_pad_and_led),
    TLIB_CASE(0, input_reads_pull_and_switch),
    TLIB_CASE(0, floating_input_warns_once),
    TLIB_CASE(0, open_drain_drives_low_or_releases),
    TLIB_CASE(0, contention_warns_and_output_wins),
    TLIB_CASE(0, unsupported_pc_code_warns),
    TLIB_CASE(0, a_pin_the_package_lacks_reads_0_and_ignores_writes),
    TLIB_CASE(0, an_alt_the_pin_lacks_drives_nothing),
    TLIB_CASE(0, the_ports_follow_the_chip),
    TLIB_CASE(0, an_input_only_pin_drives_nothing),
    TLIB_CASE(0, read_only_writes_are_ignored),
    TLIB_CASE(0, unknown_address_warns),
    TLIB_CASE(0, each_access_costs_10ns),
    TLIB_CASE(0, reset_clock_is_backup_100mhz),
    TLIB_CASE(0, stm_counts_at_timer_clock),
    TLIB_CASE(0, pll_locks_after_50us),
    TLIB_CASE(0, pll_out_of_range_never_locks),
    TLIB_CASE(0, selecting_unlocked_pll_warns),
    TLIB_CASE(0, stm_compare_interrupt_at_exact_time),
    TLIB_CASE(0, stm_match_without_sre_only_sets_flag),
    TLIB_CASE(0, wrong_cmcon_warns),
    TLIB_CASE(0, highest_srpn_runs_first),
    TLIB_CASE(0, equal_srpn_runs_in_source_order),
    TLIB_CASE(0, srpn_zero_is_serviced_in_the_lab),
    TLIB_CASE(0, a_higher_request_does_not_nest),
    TLIB_CASE(0, srr_is_set_on_a_request_and_cleared_when_taken),
    TLIB_CASE(0, a_request_raised_with_sre_off_is_served_when_sre_is_set),
    TLIB_CASE(0, clrr_before_sre_prevents_the_request),
    TLIB_CASE(0, tos_set_back_to_0_releases_a_waiting_request),
    TLIB_CASE(0, srr_is_set_while_a_request_waits_and_clear_inside_its_isr),
    TLIB_CASE(0, srr_is_read_only),
    TLIB_CASE(0, clrr_clears_srr_and_the_pending_request),
    TLIB_CASE(0, sre_off_blocks_the_cpu_but_not_srr),
    TLIB_CASE(0, tos_not_zero_warns_once_and_goes_nowhere),
    TLIB_CASE(0, src_registers_are_named_for_the_dashboard),
    TLIB_CASE(0, tos_1_hands_the_request_to_the_dma_channel_srpn),
    TLIB_CASE(0, tos_1_waits_while_htre_is_off_and_fires_on_ech),
    TLIB_CASE(0, tos_1_without_sre_waits_until_the_node_is_enabled),
    TLIB_CASE(0, a_cleared_request_is_not_moved),
    TLIB_CASE(0, tos_1_with_srpn_16_or_more_warns_once),
    TLIB_CASE(0, dma_registers_and_nodes_are_named_for_the_dashboard),
};

const Tlib_Suite Suite_Vmcu = { "Vmcu", setup, s_cases, TLIB_COUNT(s_cases) };
