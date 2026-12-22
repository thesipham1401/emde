/* test_detlog.c - the DET log that survives a reset (det/DetLog.c) */
#include "tlib.h"
#include "DetLog.h"
#include <setjmp.h>
#include <string.h>

#define PORST VMCU_RSTSTAT_PORST
#define ESR0  VMCU_RSTSTAT_ESR0
#define ERR(e) ((void)DetLog_ErrorHook(83u, 0u, 3u, (uint8)(e)))   /* Spi_AsyncTransmit, error e */

/* a reset: .bss is cleared, DetLog_Ram is not */
static void boot(uint32 reason)
{
    DetLog_Lab_Reset();
    DetLog_Init(reason);
}

static void setup(void)
{
    Vmcu_NoInitRam(&DetLog_Ram, sizeof DetLog_Ram);
    Vmcu_Reset();   /* power-on: random RAM */
    boot(PORST);
}

static DetLog_EntryType entry(uint32 i)
{
    DetLog_EntryType e;
    memset(&e, 0, sizeof e);
    EXPECT_EQ(DetLog_Get(i, &e), E_OK);
    return e;
}

static uint32 boot_reason(uint32 ago)
{
    DetLog_BootType b = { 0u, 0u, 0u };
    EXPECT_EQ(DetLog_GetBoot(ago, &b), E_OK);
    return b.Reason;
}

static void random_ram_after_power_on_is_an_empty_log(void)
{
    uint32 i;
    for (i = 0u; i < 2000u; i++) {
        Vmcu_Reset();
        boot(PORST);
        EXPECT_EQ(DetLog_Count(), 0u);
        EXPECT_EQ(DetLog_Ram.Boot, 1u);
    }
    EXPECT_EQ(DetLog_Get(0u, &(DetLog_EntryType){ 0 }), E_NOT_OK);
}

static void uniform_ram_is_an_empty_log(void)
{
    static const int fill[] = { 0x00, 0xFF, 0x55, 0xAA };
    uint32 i;
    for (i = 0u; i < 4u; i++) {
        memset((void *)&DetLog_Ram, fill[i], sizeof DetLog_Ram);
        boot(PORST);
        EXPECT_EQ(DetLog_Count(), 0u);
        EXPECT_EQ(DetLog_Ram.Boot, 1u);
    }
}

static void an_error_survives_a_reset(void)
{
    DetLog_EntryType e;
    Vmcu_RunFor(5000000u);   /* 5 ms = 50 ticks */
    (void)DetLog_RuntimeErrorHook(83u, 2u, 0x10u, 0x5Au);
    boot(ESR0);
    EXPECT_EQ(DetLog_Count(), 1u);
    e = entry(0u);
    EXPECT_EQ(e.Boot, 1u);
    EXPECT_EQ(e.ModuleId, 83u);
    EXPECT_EQ(e.InstanceId, 2u);
    EXPECT_EQ(e.ApiId, 0x10u);
    EXPECT_EQ(e.ErrorId, 0x5Au);
    EXPECT_EQ(e.Kind, DETLOG_KIND_RUNTIME);
    EXPECT_EQ(e.FirstTime, 50u);
    EXPECT_EQ(boot_reason(0u), ESR0);
    EXPECT_EQ(boot_reason(1u), PORST);
}

static void power_loss_empties_the_log(void)
{
    ERR(1);
    Vmcu_PowerOff("test", "off");
    EXPECT_EQ(Vmcu_ResetStatus(), PORST);
    boot(Vmcu_ResetStatus());
    EXPECT_EQ(DetLog_Count(), 0u);
}

static void a_repeated_error_takes_one_slot(void)
{
    uint32 i;
    DetLog_EntryType e;
    ERR(1);
    for (i = 0u; i < 1000u; i++) {
        Vmcu_RunFor(1000000u);
        ERR(2);
        ERR(3);   /* two errors that alternate */
    }
    EXPECT_EQ(DetLog_Count(), 3u);
    EXPECT_EQ(entry(0u).ErrorId, 1u);
    e = entry(1u);
    EXPECT_EQ(e.Count, 1000u);
    EXPECT_EQ(e.FirstTime, 10u);
    EXPECT_EQ(e.LastTime, 10000u);
}

static void the_same_error_in_the_next_boot_is_a_new_entry(void)
{
    ERR(1);
    boot(ESR0);
    ERR(1);
    EXPECT_EQ(DetLog_Count(), 2u);
    EXPECT_EQ(entry(0u).Boot, 1u);
    EXPECT_EQ(entry(1u).Boot, 2u);
}

static void every_field_makes_an_error_different(void)
{
    (void)DetLog_ErrorHook(83u, 0u, 3u, 1u);
    (void)DetLog_ErrorHook(84u, 0u, 3u, 1u);
    (void)DetLog_ErrorHook(83u, 1u, 3u, 1u);
    (void)DetLog_ErrorHook(83u, 0u, 4u, 1u);
    (void)DetLog_ErrorHook(83u, 0u, 3u, 2u);
    (void)DetLog_RuntimeErrorHook(83u, 0u, 3u, 1u);
    EXPECT_EQ(DetLog_Count(), 6u);
}

static void a_full_log_keeps_the_first_and_the_newest(void)
{
    uint32 i;
    for (i = 1u; i <= 40u; i++) ERR(i);
    EXPECT_EQ(DetLog_Count(), DETLOG_SLOTS);
    for (i = 0u; i < DETLOG_KEEP_FIRST; i++) EXPECT_EQ(entry(i).ErrorId, i + 1u);
    for (; i < DETLOG_SLOTS; i++) EXPECT_EQ(entry(i).ErrorId, 40u - DETLOG_SLOTS + 1u + i);
}

static void a_reset_loop_keeps_the_first_error(void)
{
    uint32 i;
    ERR(0x77);
    for (i = 0u; i < 100u; i++) { boot(ESR0); ERR(1); }
    EXPECT_EQ(entry(0u).ErrorId, 0x77u);
    EXPECT_EQ(entry(DETLOG_SLOTS - 1u).Boot, 101u);
    EXPECT_EQ(entry(DETLOG_SLOTS - 1u).Seq, 101u);
}

static void an_error_before_init_is_kept(void)
{
    DetLog_BootType b;
    DetLog_Lab_Reset();   /* boot 2: the DET is used before DetLog_Init */
    ERR(9);
    EXPECT_EQ(boot_reason(0u), DETLOG_REASON_UNKNOWN);
    DetLog_Init(ESR0);
    EXPECT_EQ(DetLog_GetBoot(0u, &b), E_OK);
    EXPECT_EQ(b.Boot, 2u);   /* not counted twice */
    EXPECT_EQ(b.Reason, ESR0);
    EXPECT_EQ(b.BuildId, DETLOG_BUILD_ID);
    EXPECT_EQ(entry(0u).ErrorId, 9u);
    EXPECT_EQ(entry(0u).Boot, 2u);
}

/* ---- a reset after any single write to the log ---- */
static jmp_buf s_reset;
static uint32  s_writesLeft;

static void count_down(void)
{
    if (--s_writesLeft == 0u) longjmp(s_reset, 1);
}

/* runs what until its n-th write to the log, then resets; 0 if it finished before that */
static int cut_after(uint32 n, void (*what)(void))
{
    int cut = 1;
    s_writesLeft = n;
    DetLog_Lab_AfterWrite = count_down;
    if (setjmp(s_reset) == 0) { what(); cut = 0; }
    DetLog_Lab_AfterWrite = NULL;
    return cut;
}

static void report_new(void)      { ERR(0x99); }
static void report_repeated(void) { ERR(DETLOG_SLOTS); }
static void start_boot(void)      { boot(ESR0); }

static void fill(void)
{
    uint32 i;
    setup();
    for (i = 1u; i <= DETLOG_SLOTS; i++) ERR(i);
}

static void a_reset_while_an_error_is_written(void)
{
    uint32 n, i, count;
    for (n = 1u; ; n++) {
        int cut;
        fill();
        cut = cut_after(n, report_new);   /* reuses the slot of error KEEP_FIRST + 1 */
        boot(ESR0);
        count = DetLog_Count();
        EXPECT_TRUE(count == DETLOG_SLOTS || count == DETLOG_SLOTS - 1u);
        for (i = 0u; i < count; i++) {     /* complete entries only: the old ones, and perhaps the new one */
            DetLog_EntryType e = entry(i);
            EXPECT_EQ(e.ModuleId, 83u);
            EXPECT_EQ(e.Boot, 1u);
            EXPECT_EQ(e.Count, 1u);
            if (e.ErrorId == 0x99u) EXPECT_EQ(e.Seq, DETLOG_SLOTS + 1u);
            else EXPECT_EQ(e.ErrorId, e.Seq);
            EXPECT_TRUE(e.ErrorId != DETLOG_KEEP_FIRST + 1u);
        }
        ERR(0x42);                         /* and it goes on working */
        EXPECT_EQ(entry(DetLog_Count() - 1u).ErrorId, 0x42u);
        if (!cut) break;
    }
    EXPECT_EQ(n, 10u);                     /* 9 writes were cut one by one */
}

static void a_reset_while_a_repeated_error_is_counted(void)
{
    uint32 n;
    for (n = 1u; ; n++) {
        int cut;
        fill();
        cut = cut_after(n, report_repeated);
        boot(ESR0);
        EXPECT_EQ(DetLog_Count(), DETLOG_SLOTS);   /* the entry itself is never lost */
        EXPECT_TRUE(entry(DETLOG_SLOTS - 1u).Count <= 2u);
        if (!cut) break;
    }
    EXPECT_EQ(n, 3u);
}

static void a_reset_while_a_boot_is_started(void)
{
    uint32 n;
    for (n = 1u; ; n++) {
        int cut;
        DetLog_BootType b;
        fill();
        cut = cut_after(n, start_boot);
        boot(ESR0);
        EXPECT_EQ(DetLog_Count(), DETLOG_SLOTS);
        EXPECT_TRUE(DetLog_Ram.Boot == 2u || DetLog_Ram.Boot == 3u);   /* the boot that was cut may be counted or not */
        EXPECT_EQ(DetLog_GetBoot(DetLog_Ram.Boot - 1u, &b), E_OK);
        EXPECT_EQ(b.Reason, PORST);                                    /* the record of boot 1 is untouched */
        if (!cut) break;
    }
    EXPECT_EQ(n, 11u);
}

static void any_changed_bit_is_detected(void)
{
    uint32 w, b;
    ERR(1);
    for (w = 0u; w < 6u; w++) {   /* the five checked words and Check itself */
        for (b = 0u; b < 32u; b++) {
            ((volatile uint32 *)&DetLog_Ram.Slots[0])[w] ^= 1u << b;
            EXPECT_EQ(DetLog_Count(), 0u);
            ((volatile uint32 *)&DetLog_Ram.Slots[0])[w] ^= 1u << b;
        }
    }
    EXPECT_EQ(DetLog_Count(), 1u);
}

static void a_damaged_header_does_not_cost_the_errors(void)
{
    boot(ESR0);
    ERR(1);
    DetLog_Ram.Boot = 77u;   /* a reset between the writes of Boot and BootInverse */
    boot(ESR0);
    EXPECT_EQ(DetLog_Ram.Boot, 3u);
    EXPECT_EQ(DetLog_Count(), 1u);
}

static void clear_removes_errors_and_keeps_the_boots(void)
{
    uint32 i;
    for (i = 1u; i <= 20u; i++) ERR(i);
    DetLog_Clear();
    EXPECT_EQ(DetLog_Count(), 0u);
    EXPECT_EQ(boot_reason(0u), PORST);
    ERR(5);
    EXPECT_EQ(entry(0u).ErrorId, 5u);
    EXPECT_EQ(entry(0u).Seq, 21u);
    boot(ESR0);
    EXPECT_EQ(DetLog_Ram.Boot, 2u);
}

static void only_the_last_boots_are_kept(void)
{
    uint32 i;
    DetLog_BootType b;
    for (i = 0u; i < 20u; i++) boot(ESR0);
    EXPECT_EQ(DetLog_GetBoot(DETLOG_BOOTS - 1u, &b), E_OK);
    EXPECT_EQ(b.Boot, 21u - DETLOG_BOOTS + 1u);
    EXPECT_EQ(DetLog_GetBoot(DETLOG_BOOTS, &b), E_NOT_OK);
    EXPECT_EQ(DetLog_GetBoot(0u, NULL_PTR), E_NOT_OK);
    EXPECT_EQ(DetLog_Get(0u, NULL_PTR), E_NOT_OK);
}

static void the_det_feeds_the_log(void)
{
    (void)Det_ReportError(120u, 0u, 0u, 0x0Au);
    (void)Det_ReportRuntimeError(83u, 0u, 0x10u, 0x5Au);
    EXPECT_EQ(DetSpy_Count(), 2u);
    EXPECT_EQ(entry(0u).Kind, DETLOG_KIND_DEVELOPMENT);
    EXPECT_EQ(entry(0u).ModuleId, 120u);
    EXPECT_EQ(entry(1u).Kind, DETLOG_KIND_RUNTIME);
}

static void the_layout_has_no_padding(void)
{
    EXPECT_EQ(sizeof(DetLog_RamType), 4u * (5u + 4u * DETLOG_BOOTS + 8u * DETLOG_SLOTS));
}

static const Tlib_Case cases[] = {
    TLIB_CASE(0, random_ram_after_power_on_is_an_empty_log),
    TLIB_CASE(0, uniform_ram_is_an_empty_log),
    TLIB_CASE(0, an_error_survives_a_reset),
    TLIB_CASE(0, power_loss_empties_the_log),
    TLIB_CASE(0, a_repeated_error_takes_one_slot),
    TLIB_CASE(0, the_same_error_in_the_next_boot_is_a_new_entry),
    TLIB_CASE(0, every_field_makes_an_error_different),
    TLIB_CASE(0, a_full_log_keeps_the_first_and_the_newest),
    TLIB_CASE(0, a_reset_loop_keeps_the_first_error),
    TLIB_CASE(0, an_error_before_init_is_kept),
    TLIB_CASE(0, a_reset_while_an_error_is_written),
    TLIB_CASE(0, a_reset_while_a_repeated_error_is_counted),
    TLIB_CASE(0, a_reset_while_a_boot_is_started),
    TLIB_CASE(0, any_changed_bit_is_detected),
    TLIB_CASE(0, a_damaged_header_does_not_cost_the_errors),
    TLIB_CASE(0, clear_removes_errors_and_keeps_the_boots),
    TLIB_CASE(0, only_the_last_boots_are_kept),
    TLIB_CASE(0, the_det_feeds_the_log),
    TLIB_CASE(0, the_layout_has_no_padding),
};

const Tlib_Suite Suite_DetLog = { "DetLog", setup, cases, TLIB_COUNT(cases) };
