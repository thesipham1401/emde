/* dev_tcan2451.c - TI TCAN2451-Q1 system basis chip, the part of it an SPI driver sees (datasheet SLLSFO8C).
 * Frame (8.3.9), MSB first: ADDRESS[6:0] R/W (1 = write), then one data byte; with BYTE_CNT = 1 two data
 * bytes (address and address + 1); with CRC_EN = 1 one data byte (00h filler on a read) and a CRC byte.
 * SDO: INT_GLOBAL during the command byte, then the read data or, on a write, the previous content.
 * A window with the wrong bit count, a bad CRC, or a broken SCLK/CS limit is ignored and sets INT_3
 * (SPIERR or CRCERR; the timing case is a model assumption, the datasheet is silent).
 * Modes (8.4): Standby, Normal, Sleep (SBC_CONFIG.SBC_MODE_SEL) and Restart (nRST low for 2 ms).
 * Watchdog (8.3.13.8): timeout or window, WD_TIMER x WD_PRE from Table 8-16 as printed, the initial
 * long window after Restart, the error counter and the configuration lock. Q&A behaves as disabled.
 * CAN wake (8.3.12.1): in Sleep a wake-up pattern on the CAN bus (can_bus.h) sets INT_1.CANINT and goes to Restart.
 * Fail-safe, selective wake, high-side switches, PWM, WAKE pins and the regulators are not modelled:
 * their registers are plain storage. */
#include "dev_tcan2451.h"
#include "can_bus.h"
#include <stdio.h>
#include <string.h>

#define NEVER     UINT64_MAX
#define MS        1000000ull
#define RESTART_NS (2u * MS)              /* typical tNRST_TOG / tRSTN_act with 29h[5] = 0 (6.9) */

/* reset values of the documented registers (Table 9-1, 9.1.x headers); -1 = no register */
static const int16_t s_resetValue[128] = {
    0x43, 0x32, 0x34, 0x35, 0x31, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x00, 0x86, 0xA0, 0x01, 0x00,   /* 00 */
    0x04, 0x00, 0x02, 0x82, 0x60, 0x00, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x28, -1,   0x00, 0x00,   /* 10 */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, -1,   0x40, 0x0C, 0xF0, 0x22, -1,   0x0A, 0x00, 0x3C,   /* 20 */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   /* 30 */
    0x00, -1,   -1,   -1,   0x50, 0x00, 0x1F, 0x00, -1,   -1,   -1,   -1,   -1,   0x00, 0x00, 0x00,   /* 40 */
    0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0xFF, 0x7F, 0xFE, 0xBF, 0x00, -1,   0x00, -1,   0x1F, -1,     /* 50 */
    0xC7, -1,   0xFF, -1,   -1,   0x28, -1,   -1,   -1,   -1,   -1,   -1,   -1,   -1,   -1,   -1,     /* 60 */
    -1,   -1,   -1,   -1,   -1,   -1,   -1,   -1,   0x00, 0x66, 0x66, 0x20, -1,   -1,   -1,   -1,     /* 70 */
};

/* Table 8-16 as printed, ms: [WD_TIMER][WD_PRE]; 0 = reserved */
static const uint16_t s_wdTable[8][4] = {
    { 4u, 8u, 12u, 16u }, { 32u, 64u, 96u, 128u }, { 128u, 256u, 384u, 512u }, { 256u, 384u, 512u, 768u },
    { 512u, 1024u, 1536u, 2048u }, { 2048u, 4096u, 6144u, 8192u }, { 10240u, 20240u, 0u, 0u }, { 0u, 0u, 0u, 0u },
};
static const uint16_t s_longWindowMs[4] = { 150u, 300u, 600u, 1000u };

enum { WD_OFF, WD_LONG, WD_TIMEOUT, WD_WINDOW };

static uint8_t  s_reg[128];
static uint8_t  s_mode;
static uint8_t  s_vcc1On, s_spiDead;
static uint8_t  s_wd, s_wdErr, s_rsrtCnt;
static uint8_t  s_wdHeldOff;              /* the board's watchdog jumper (lab aid): no watchdog runs, WD_CONFIG reads off */
static uint64_t s_wdStart, s_restartEnd;
static uint8_t  s_writesLeft;             /* bit 0: 13h, bit 1: 14h, bit 2: 16h may be written once more */
static uint8_t  s_global;                 /* INT_GLOBAL latched at CS fall */
static uint32_t s_in, s_inBits, s_outBits;
static uint8_t  s_out[2];
static uint8_t  s_badWindow;
static uint8_t  s_nrst = 1u;              /* level of nRST */
static char     s_nrstCause[128];         /* why nRST fell; empty when the ECU is not to reset (a wake) */
static SpiWire_Slave s_slave;

/* CAN wake-up pattern detector (Sleep only): each phase is filtered (the bus holds its level for tWK_FILTER), the
 * pattern is dominant, recessive, dominant within tWK_TIMEOUT. A run of the wrong level shorter than the filter is
 * ignored ("other bus traffic does not reset the bus monitor", 8.3.12.1). */
enum { WUP_OFF, WUP_WAIT_REC, WUP_DOM1, WUP_REC, WUP_DOM2 };   /* DOMn/REC: waiting for that filtered phase */
static uint8_t  s_wup = WUP_OFF;
static uint64_t s_wupRun;                 /* when the bus took the level of the phase being waited for; NEVER = not yet */
static uint64_t s_wupStart;               /* when the first filtered dominant began */

uint8_t DevTcan_Crc8(uint8_t poly, const uint8_t *data, unsigned n)
{
    uint8_t c = 0xFFu, k;
    unsigned i;
    for (i = 0u; i < n; i++) {
        c ^= data[i];
        for (k = 0u; k < 8u; k++) c = (uint8_t)((c & 0x80u) ? (uint8_t)(c << 1) ^ poly : (uint8_t)(c << 1));
    }
    return (uint8_t)(c ^ 0xFFu);
}

static uint8_t crc_poly(void) { return (s_reg[TCAN_REG_CRC_POLY_SET] & TCAN_CRC_POLY_J1850) ? 0x1Du : 0x2Fu; }

/* the CRC of a frame: two bytes, the command (or INT_GLOBAL) and the data byte (8.3.9.1) */
static uint8_t crc2(uint8_t a, uint8_t b)
{
    uint8_t d[2];
    d[0] = a;
    d[1] = b;
    return DevTcan_Crc8(crc_poly(), d, 2u);
}
static int two_byte(void) { return (s_reg[TCAN_REG_SPI_CONFIG] & TCAN_SPI_BYTE_CNT) != 0u; }
static int crc_on(void) { return (s_reg[TCAN_REG_CRC_CNTL] & TCAN_CRC_EN) != 0u; }

static uint8_t global(void)
{
    uint8_t g = 0u;
    if (s_reg[TCAN_REG_INT_1]) g |= TCAN_GLOBAL_INT_1;
    if (s_reg[TCAN_REG_INT_2]) g |= TCAN_GLOBAL_INT_2;
    if (s_reg[TCAN_REG_INT_3]) g |= TCAN_GLOBAL_INT_3;
    return g;
}

uint8_t DevTcan_Reg(uint8_t addr)
{
    addr &= 0x7Fu;
    if (s_resetValue[addr] < 0) return 0u;
    switch (addr) {
    case TCAN_REG_SBC_CONFIG:
        return (uint8_t)((s_reg[addr] & ~TCAN_MODE_SEL_MASK) |
                         ((s_mode == TCAN_MODE_RESTART ? TCAN_MODE_SEL_STANDBY : s_mode) << TCAN_MODE_SEL_SHIFT));
    case TCAN_REG_WD_CONFIG_2:   return (uint8_t)((s_reg[addr] & ~TCAN_WD_ERR_CNT_MASK) | (s_wdErr << 1));
    case TCAN_REG_WD_CONFIG_1:   return s_wdHeldOff ? (uint8_t)(s_reg[addr] & ~(3u << TCAN_WD_CONFIG_SHIFT)) : s_reg[addr];
    case TCAN_REG_WD_RST_PULSE:  return (uint8_t)((s_reg[addr] & 0xF0u) | s_rsrtCnt);
    case TCAN_REG_INT_GLOBAL:    return global();
    default:                     return s_reg[addr];
    }
}

uint8_t DevTcan_Mode(void) { return s_mode; }
int DevTcan_Vcc1On(void) { return s_vcc1On; }

int DevTcan_Nint(void)
{
    uint8_t pending = (uint8_t)((s_reg[TCAN_REG_INT_1] & s_reg[TCAN_REG_INT_EN_1]) |
                                (s_reg[TCAN_REG_INT_2] & s_reg[TCAN_REG_INT_EN_2]) |
                                (s_reg[TCAN_REG_INT_3] & s_reg[TCAN_REG_INT_EN_3]));
    return !((s_mode == TCAN_MODE_STANDBY || s_mode == TCAN_MODE_NORMAL) && pending != 0u);
}

/* ---------------------------------------------------------------- SPI format of the chip */
static void apply_spi_config(void)
{
    uint8_t m = s_reg[TCAN_REG_SPI_CONFIG] & TCAN_SPI_MODE_MASK;
    s_slave.cpol = (uint8_t)(m >> 1);
    s_slave.cpha = (uint8_t)(m & 1u);
    s_slave.sclkMaxHz = two_byte() ? 2000000u : 4000000u;   /* fSCK (6.9) */
    if (two_byte() && crc_on()) s_spiDead = 1u;              /* 8.3.9.1 note: only a reset recovers */
}

/* ---------------------------------------------------------------- watchdog */
static uint64_t wd_period_ns(void)
{
    uint8_t timer = (uint8_t)(s_reg[TCAN_REG_WD_CONFIG_2] >> TCAN_WD_TIMER_SHIFT);
    uint8_t pre = (uint8_t)((s_reg[TCAN_REG_WD_CONFIG_1] >> TCAN_WD_PRE_SHIFT) & 3u);
    uint16_t ms = s_wdTable[timer][pre];
    return (uint64_t)(ms != 0u ? ms : 256u) * MS;
}

/* the watchdog type the current mode runs (8.3.13.8) */
static uint8_t wd_type(void)
{
    uint8_t cfg = (uint8_t)(s_reg[TCAN_REG_WD_CONFIG_1] >> TCAN_WD_CONFIG_SHIFT);
    uint8_t normal = cfg == 1u ? WD_TIMEOUT : cfg == 2u ? WD_WINDOW : WD_OFF;   /* Q&A: not modelled */
    if (s_wdHeldOff) return WD_OFF;
    if (s_mode == TCAN_MODE_NORMAL) return normal;
    if (s_mode != TCAN_MODE_STANDBY || (s_reg[TCAN_REG_WD_CONFIG_2] & TCAN_WD_STBY_DIS)) return WD_OFF;
    if (s_reg[TCAN_REG_WD_CONFIG_1] & TCAN_WD_STBY_TYPE) return normal;
    return cfg == 0u ? WD_OFF : WD_TIMEOUT;
}

static void wd_start(uint64_t now)
{
    s_wd = wd_type();
    s_wdStart = now;
}

static void enter_restart(uint64_t now, int resetEcu, const char *why);

/* nRST falls; the board's ESR0 net resets the ECU for a cause (wd, counter), not after a wake */
static void nrst_fall(int resetEcu, const char *why)
{
    s_nrst = 0u;
    snprintf(s_nrstCause, sizeof s_nrstCause, "%s", resetEcu ? why : "");
}

int DevTcan_Nrst(void) { return s_nrst; }
const char *DevTcan_NrstCause(void) { return s_nrstCause[0] != '\0' ? s_nrstCause : NULL; }

static void wd_error(uint64_t now, const char *why)
{
    char text[128];
    s_reg[TCAN_REG_INT_1] |= TCAN_INT1_WD;
    if (s_wdErr < 15u) s_wdErr++;
    Vmcu_Warn("TCAN2451 watchdog %s (error count %u, limit WD_ERR_CNT_SET %u)", why, (unsigned)s_wdErr,
              (unsigned)(s_reg[TCAN_REG_WD_RST_PULSE] >> 4));
    if (s_wdErr > (s_reg[TCAN_REG_WD_RST_PULSE] >> 4)) {
        s_wdErr = 0u;
        snprintf(text, sizeof text, "ECU reset by TCAN2451 watchdog (%s)", why);
        enter_restart(now, 1, text);
        return;
    }
    wd_start(now);
}

static void wd_trigger(uint64_t now)
{
    if (s_wd == WD_OFF) return;
    s_writesLeft = 0u;                        /* the first trigger locks 13h, 14h, 16h */
    if (s_wd == WD_WINDOW && now - s_wdStart < wd_period_ns() / 2u) { wd_error(now, "triggered in the closed window"); return; }
    if (s_wdErr > 0u) s_wdErr--;
    wd_start(now);                            /* after the long window, the mode's own watchdog starts */
}

/* ---------------------------------------------------------------- modes */
static void power_off(const char *why)
{
    char text[128];
    s_vcc1On = 0u;
    snprintf(text, sizeof text, "TCAN2451 %s: VCC1 off", why);
    Vmcu_PowerOff("TCAN2451", text);
}

static void wup_arm(void);

static void enter_sleep(const char *why)
{
    s_mode = TCAN_MODE_SLEEP;
    s_wd = WD_OFF;
    wup_arm();
    if ((s_reg[TCAN_REG_VREG_CONFIG1] & TCAN_VCC1_CFG_MASK) != TCAN_VCC1_ON_IN_SLEEP && s_vcc1On) power_off(why);
}

static void enter_standby(uint64_t now)
{
    s_mode = TCAN_MODE_STANDBY;
    s_writesLeft = 7u;                        /* one write each to 13h, 14h, 16h (8.3.13.8.2.1) */
    wd_start(now);
}

/* nRST in Sleep: SLLSFO8C Table 8-27 says "Low unless VCC1 programmed on" and Fig 8-7 is ambiguous; the model's choice cannot be observed, since with VCC1 off the ECU is powered off. */
static void enter_restart(uint64_t now, int resetEcu, const char *why)
{
    uint8_t limit = (uint8_t)(s_reg[TCAN_REG_RSRT_CNTR] >> 4);
    if (s_rsrtCnt < 15u) s_rsrtCnt++;
    if (limit != 0u && s_rsrtCnt > limit) {   /* restart counter exceeded: to Sleep (fail-safe not modelled) */
        s_reg[TCAN_REG_INT_3] |= TCAN_INT3_RSRT_CNT;
        nrst_fall(resetEcu, why);
        enter_sleep("restart counter exceeded RSRT_CNTR_SEL");
        return;
    }
    s_mode = TCAN_MODE_RESTART;
    s_wd = WD_OFF;
    s_wup = WUP_OFF;                          /* the bus monitor runs in Sleep only */
    s_wupRun = NEVER;
    s_restartEnd = now + RESTART_NS;
    if (!s_vcc1On) {                          /* the wake brings VCC1 back: the MCU is powered again (it boots when nRST rises) */
        s_vcc1On = 1u;
        Vmcu_PowerOn("TCAN2451", "TCAN2451 wake: VCC1 on");
    }
    nrst_fall(resetEcu, why);
}

/* ---------------------------------------------------------------- CAN wake-up pattern */
static uint64_t wup_phase_deadline(void) { return s_wup >= WUP_DOM1 && s_wupRun != NEVER ? s_wupRun + TCAN_T_WK_FILTER_MAX_NS : NEVER; }
static uint64_t wup_timeout_at(void) { return s_wup == WUP_REC || s_wup == WUP_DOM2 ? s_wupStart + TCAN_T_WK_TIMEOUT_MIN_NS : NEVER; }
static uint64_t wup_deadline(void) { uint64_t p = wup_phase_deadline(), o = wup_timeout_at(); return o < p ? o : p; }

static void wup_arm(void)                 /* Sleep entered: the bus monitor starts from the level the bus has now */
{
    s_wupRun = NEVER;
    s_wup = CanBus_Level() == CANBUS_DOMINANT ? WUP_WAIT_REC : WUP_DOM1;   /* a bus already dominant is no pattern: wait for a recessive first */
}

/* the filtered phase being waited for has lasted tWK_FILTER: take it, wait for the next one */
static void wup_phase_done(uint64_t t)
{
    uint64_t begin = s_wupRun;
    s_wupRun = NEVER;
    switch (s_wup) {
    case WUP_DOM1: s_wupStart = begin; s_wup = WUP_REC; return;
    case WUP_REC:  s_wup = WUP_DOM2; return;
    case WUP_DOM2:
        s_wup = WUP_OFF;
        s_reg[TCAN_REG_INT_1] |= TCAN_INT1_CANINT;
        enter_restart(t, 0, "wake");
        return;
    default: return;
    }
}

/* the events due by t, in time order: a phase complete (an edge at exactly the filter time counts), or the
 * pattern past tWK_TIMEOUT, so the monitor waits for the next recessive and then a new pattern (8.3.12.1) */
static void wup_settle(uint64_t t)
{
    while (s_wup != WUP_OFF && wup_deadline() <= t) {
        if (wup_phase_deadline() <= wup_timeout_at()) {
            wup_phase_done(wup_phase_deadline());
        } else {
            s_wupRun = NEVER;
            s_wup = CanBus_Level() == CANBUS_DOMINANT ? WUP_WAIT_REC : WUP_DOM1;
        }
    }
}

void DevTcan_CanEdge(uint64_t t, int level)
{
    if (s_wup == WUP_OFF || s_mode != TCAN_MODE_SLEEP) return;
    wup_settle(t);
    if (s_wup == WUP_OFF) return;
    if (s_wup == WUP_WAIT_REC) {
        if (level == CANBUS_RECESSIVE) s_wup = WUP_DOM1;
        return;
    }
    {
        int want = (s_wup == WUP_REC) ? CANBUS_RECESSIVE : CANBUS_DOMINANT;   /* level of the phase being waited for */
        s_wupRun = level == want ? t : NEVER;                                  /* the other level: that run is too short */
    }
}

static void request_mode(uint8_t sel, uint64_t now)
{
    if (sel == TCAN_MODE_SEL_NORMAL && s_mode != TCAN_MODE_NORMAL) {
        s_mode = TCAN_MODE_NORMAL;
        s_writesLeft = 0u;                    /* entering Normal locks the watchdog registers */
        wd_start(now);
    } else if (sel == TCAN_MODE_SEL_STANDBY && s_mode != TCAN_MODE_STANDBY) {
        enter_standby(now);
    } else if (sel == TCAN_MODE_SEL_SLEEP && s_mode != TCAN_MODE_SLEEP) {
        if (s_reg[TCAN_REG_INT_1] & (TCAN_INT1_CANINT | TCAN_INT1_LWU)) return;   /* wake flags pending (8.4.6) */
        enter_sleep("Sleep by SPI");
    }
}

void DevTcan_InjectWake(uint8_t source)
{
    if (s_mode != TCAN_MODE_SLEEP || source != TCAN_WAKE_LOCAL) return;   /* a CAN wake needs a wake-up pattern on the bus */
    s_reg[TCAN_REG_INT_1] |= TCAN_INT1_LWU;
    enter_restart(Vmcu_Now(), 0, "wake");
}

void DevTcan_RaiseFlag(uint8_t addr, uint8_t bits)
{
    if (addr >= TCAN_REG_INT_1 && addr <= TCAN_REG_INT_1 + 2u) s_reg[addr] |= bits;
}

/* ---------------------------------------------------------------- registers */
static void write_reg(uint8_t addr, uint8_t v, uint64_t now)
{
    addr &= 0x7Fu;
    if (s_resetValue[addr] < 0 || addr <= TCAN_REG_REV_ID || addr == TCAN_REG_INT_GLOBAL || addr == 0x78u) return;
    switch (addr) {
    case TCAN_REG_SPI_CONFIG:   s_reg[addr] = v & 0x0Fu; apply_spi_config(); return;
    case TCAN_REG_CRC_CNTL:     s_reg[addr] = v & TCAN_CRC_EN; apply_spi_config(); return;
    case TCAN_REG_CRC_POLY_SET: s_reg[addr] = v & TCAN_CRC_POLY_J1850; return;
    case TCAN_REG_SBC_CONFIG:
        s_reg[addr] = (uint8_t)((s_reg[addr] & TCAN_MODE_SEL_MASK) | (v & ~TCAN_MODE_SEL_MASK));
        if (((v & TCAN_MODE_SEL_MASK) >> TCAN_MODE_SEL_SHIFT) != 3u) request_mode((uint8_t)((v & TCAN_MODE_SEL_MASK) >> TCAN_MODE_SEL_SHIFT), now);
        return;
    case TCAN_REG_WD_CONFIG_1:
    case TCAN_REG_WD_CONFIG_2:
    case TCAN_REG_WD_RST_PULSE: {
        uint8_t bit = addr == TCAN_REG_WD_CONFIG_1 ? 1u : addr == TCAN_REG_WD_CONFIG_2 ? 2u : 4u;
        if (addr == TCAN_REG_WD_RST_PULSE && (v & 0x0Fu)) s_rsrtCnt = (uint8_t)(s_rsrtCnt & ~(v & 0x0Fu));   /* RSRT_CNTR: W1C */
        if (s_mode != TCAN_MODE_STANDBY || !(s_writesLeft & bit)) return;                                 /* locked */
        s_writesLeft &= (uint8_t)~bit;
        if (addr == TCAN_REG_WD_CONFIG_2) s_reg[addr] = (uint8_t)(v & ~TCAN_WD_ERR_CNT_MASK);
        else if (addr == TCAN_REG_WD_RST_PULSE) s_reg[addr] = v & 0xF0u;
        else s_reg[addr] = v;
        if (addr != TCAN_REG_WD_RST_PULSE && (s_wd != WD_LONG || wd_type() == WD_OFF)) wd_start(now);   /* new timing restarts the timer */
        return;
    }
    case TCAN_REG_WD_INPUT_TRIG: if (v == TCAN_WD_TRIGGER) wd_trigger(now); return;
    case TCAN_REG_RSRT_CNTR:     s_reg[addr] = v & 0xF0u; return;
    case TCAN_REG_INT_1: case TCAN_REG_INT_2: case TCAN_REG_INT_3:
    case 0x54u: case 0x55u: case 0x5Au: case 0x5Cu:
        s_reg[addr] = (uint8_t)(s_reg[addr] & ~v);   /* W1C */
        return;
    default:
        s_reg[addr] = v;
        return;
    }
}

/* ---------------------------------------------------------------- the SPI window */
static uint8_t frame_bits(void) { return (two_byte() || crc_on()) ? 24u : 16u; }

static void spi_error(uint8_t flag) { s_reg[TCAN_REG_INT_3] |= flag; }

static void frame_done(uint32_t flags)
{
    uint64_t now = Vmcu_Now();
    uint8_t cmd, addr, d1;
    if (s_spiDead || s_mode == TCAN_MODE_RESTART || !s_vcc1On) return;
    if (s_badWindow || (flags & (SPIWIRE_VIOL_OVERCLOCK | SPIWIRE_VIOL_LEAD_SHORT | SPIWIRE_VIOL_TRAIL_SHORT)) ||
        s_inBits != frame_bits()) {
        spi_error(TCAN_INT3_SPIERR);
        return;
    }
    cmd = (uint8_t)(s_in >> (s_inBits - 8u));
    addr = (uint8_t)(cmd >> 1);
    d1 = (uint8_t)(s_in >> (s_inBits - 16u));
    if (crc_on() && crc2(cmd, d1) != (uint8_t)s_in) {
        spi_error(TCAN_INT3_CRCERR);
        return;
    }
    if (!(cmd & 1u)) return;                         /* a read changes nothing */
    write_reg(addr, d1, now);
    if (two_byte()) write_reg((uint8_t)(addr + 1u), (uint8_t)s_in, now);
}

static void sel(void *ctx, int selected, uint32_t flags)
{
    (void)ctx;
    if (selected) {
        s_global = global();
        s_in = s_inBits = s_outBits = 0u;
        memset(s_out, 0, sizeof s_out);
        s_badWindow = (flags & SPIWIRE_SEL_IDLE_SHORT) ? 1u : 0u;
        return;
    }
    frame_done(flags);
}

static void rx(void *ctx, int bit)
{
    (void)ctx;
    s_in = (s_in << 1) | (uint32_t)(bit & 1);
    s_inBits++;
    if (s_inBits == 8u) {                            /* command byte in: prepare the answer (8.3.9.4) */
        uint8_t addr = (uint8_t)((s_in >> 1) & 0x7Fu);
        s_out[0] = DevTcan_Reg(addr);
        s_out[1] = two_byte() ? DevTcan_Reg((uint8_t)(addr + 1u)) : 0u;
        if (crc_on() && !two_byte()) s_out[1] = crc2(s_global, s_out[0]);
    }
}

static int tx(void *ctx)
{
    uint32_t n = s_outBits++;
    (void)ctx;
    if (s_spiDead || s_mode == TCAN_MODE_RESTART || !s_vcc1On) return -1;   /* SDO high-impedance */
    if (n < 8u) return (s_global >> (7u - n)) & 1u;
    if (n < 24u) return (s_out[(n - 8u) / 8u] >> (7u - (n % 8u))) & 1u;
    return 0;
}

/* ---------------------------------------------------------------- time */
static uint64_t next_event(void *ctx)
{
    (void)ctx;
    if (s_mode == TCAN_MODE_RESTART) return s_restartEnd;
    if (s_mode == TCAN_MODE_SLEEP) return wup_deadline();
    switch (s_wd) {
    case WD_LONG:    return s_wdStart + (uint64_t)s_longWindowMs[s_reg[TCAN_REG_WD_CONFIG_1] & TCAN_WD_LW_SEL_MASK] * MS;
    case WD_TIMEOUT:
    case WD_WINDOW:  return s_wdStart + wd_period_ns();
    default:         return NEVER;
    }
}

static void process_event(void *ctx, uint64_t t)
{
    (void)ctx;
    if (s_mode == TCAN_MODE_SLEEP) {
        wup_settle(t);
        return;
    }
    if (s_mode == TCAN_MODE_RESTART) {
        enter_standby(t);
        s_nrst = 1u;
        s_wd = WD_LONG;                              /* nRST rises: the initial long window (8.3.13.8) */
        if (wd_type() == WD_OFF) s_wd = WD_OFF;
        return;
    }
    wd_error(t, s_wd == WD_LONG ? "not triggered in the initial long window" : "not triggered before the window closed");
}

const SpiWire_Slave *DevTcan_Init(int wdHeldOff)
{
    unsigned i;
    s_wdHeldOff = wdHeldOff ? 1u : 0u;
    for (i = 0u; i < 128u; i++) s_reg[i] = s_resetValue[i] < 0 ? 0u : (uint8_t)s_resetValue[i];
    s_reg[TCAN_REG_SBC_CONFIG] &= (uint8_t)~TCAN_MODE_SEL_MASK;
    s_vcc1On = 1u;
    s_spiDead = 0u;
    s_wdErr = 0u;
    s_rsrtCnt = 0u;
    s_nrst = 1u;
    s_nrstCause[0] = '\0';
    s_wup = WUP_OFF;
    s_wupRun = NEVER;
    memset(&s_slave, 0, sizeof s_slave);
    s_slave.name = "TCAN2451";
    s_slave.leadMinNs = 100u;    /* tnCSS (6.9) */
    s_slave.trailMinNs = 100u;   /* tnCSH */
    s_slave.idleMinNs = 50u;     /* tnCSD */
    s_slave.select = sel;
    s_slave.rx = rx;
    s_slave.tx = tx;
    s_slave.nextEvent = next_event;
    s_slave.processEvent = process_event;
    apply_spi_config();
    enter_standby(Vmcu_Now());
    s_wd = wd_type() == WD_OFF ? WD_OFF : WD_LONG;   /* power-up: the initial long window */
    return &s_slave;
}
