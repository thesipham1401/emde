/* dev_l9966.c - the ST L9966 FlexInput IC (datasheet DS12459 Rev 10, section numbers below are the datasheet's).
 * Three instances; two may share a CS line, told apart by the chip address latched from CTRL_CFG.
 * SPI (13): 32-bit in-frame protocol, mode CPOL 0 / CPHA 1, odd parity on every 16-bit word, TRANS_F for the
 * previous transfer, burst mode (CLK_MON = 0). Modes (5.6): WAKE -> RST rising -> INIT -> PB -> NORMAL;
 * RST low -> RST_ACTIVE (configuration lost). Soft reset (5.6.1). Not modelled: SLEEP, POLLING, FAULT.
 * Inputs (6, 12): each IO's pin voltage follows what is connected and the current source CURR_SRC_CTRL_x selects;
 * DIG_IN_STAT is the output of the comparator CTR selects, with the typical thresholds and their hysteresis.
 * ADC (8, 9.1): ADC1 measures voltages, ADC2 resistances; a single conversion (SC) starts with ADC_RUN and ends with
 * SC_RESULT, the INT_SC flag and, unless masked, a 16 us low pulse on INT (14.3).
 * Sequencer (9.2): execution units EU1 and EU2 walk the SQNCR_CMD_x lines into internal buffers; a copy command
 * moves the buffers to SQNCR_RESULT_x (Table 25). An ADC goes to SC, then EU1, then EU2 (9.2.3). A SYNC rising edge
 * that stays high for tSYNC-glitch (Table 26) starts units with EUx_SYNC_EN and copies the results if enabled. */
#include "dev_l9966.h"
#include <string.h>

#define NEVER UINT64_MAX
#define US    1000ull

/* fixed supplies of the model, mV (Table 12: VPRE = UBSW - 0.2 V below 20 V) */
#define MV_UBSW  12000u
#define MV_VPRE  11800u
#define MV_5VREF  5000u

/* reference resistors of ADC2 (Table 23), indexed by PUP_DIV; 00b has no pull-up */
static const uint32_t s_rrOhm[4] = { 0u, 470u, 9000u, 50000u };

enum { U_NONE, U_SC, U_EU1, U_EU2 };                  /* who owns an ADC */
enum { EU_IDLE, EU_WAIT, EU_CONV, EU_BLOCKED };        /* an execution unit */
static const uint16_t s_euEn[2] = { L9966_EU1_EN, L9966_EU2_EN };
static const uint16_t s_euInt[2] = { L9966_INT_EU1, L9966_INT_EU2 };
static const uint16_t s_euCfg[2] = { L9966_CFG_EU1, L9966_CFG_EU2 };
typedef struct { uint8_t owner, chan, pup, volt; uint64_t end; } Job;   /* a conversion in progress */

/* register map (16): PORn reset value, the bits reset by RSTn (RST_ACTIVE, soft reset), the writable bits */
typedef struct { uint8_t lo, hi; uint16_t por, rst, wr; } RegInfo;
static const RegInfo s_map[] = {
    { 0x01u, 0x01u, 0x4004u, 0x6048u, 0x6048u },   /* GEN_STATUS: CFG_CHK 10b, WAK_UP_FLG */
    { 0x02u, 0x02u, 0x0001u, 0x0000u, 0x0000u },   /* DEV_V: rev xA */
    { 0x03u, 0x03u, 0x0001u, 0x0000u, 0x0000u },   /* HW_REV: rev Ax */
    { 0x04u, 0x04u, 0x005Au, 0x0000u, 0x0000u },   /* DEV_ID (13.7) */
    { 0x21u, 0x2Fu, 0x0030u, 0x7FFFu, 0x7FFFu },   /* CURR_SRC_CTRL_1..15: CV_DW 11b */
    { 0x30u, 0x30u, 0x2000u, 0x30FFu, 0x3FFFu },   /* SWITCH_ROUTE: AUX_EVENCH 1 */
    { 0x31u, 0x31u, 0x0000u, 0x1EFFu, 0x1EFFu },   /* DWT_VOLT_SRC_LSF_CTRL */
    { 0x33u, 0x33u, 0x0000u, 0x0000u, 0x0000u },   /* DIG_IN_STAT_LTC */
    { 0x34u, 0x34u, 0x0000u, 0x3FFFu, 0x3FFFu },   /* GTM_TO_SENT_ROUTE_1_2 */
    { 0x35u, 0x35u, 0x00F0u, 0x3FFFu, 0x3FFFu },   /* GTM_TO_SENT_ROUTE_3_4: SENT4_GTM_ROUTE 1111b */
    { 0x36u, 0x36u, 0x0000u, 0x1E0Fu, 0x1E0Fu },   /* ACTIVE_DISCHARGE_LSF_CTRL */
    { 0x40u, 0x41u, 0x0000u, 0x7FFFu, 0x7FFFu },   /* WAK_MSK, SLEEP_CONFIG */
    { 0x42u, 0x42u, 0x0010u, 0x00F0u, 0x00FFu },   /* WAK_CONFIG: PT 01b */
    { 0x43u, 0x43u, 0x0000u, 0x000Fu, 0x000Fu },   /* SOFT_RST_CMD */
    { 0x51u, 0x51u, 0x0000u, 0x6BFFu, 0x0FFFu },   /* VRS */
    { 0x80u, 0x80u, 0x0000u, 0x3FFFu, 0x3FF8u },   /* SQNCR_INT_MSK_FLG */
    { 0x81u, 0x81u, 0x0000u, 0x01FFu, 0x01FFu },   /* SC_CONF */
    { 0x82u, 0x82u, 0x0000u, 0x7FFFu, 0x7FFFu },   /* ADC_TIMING */
    { 0x83u, 0x83u, 0x0000u, 0x7FFFu, 0x0000u },   /* SC_RESULT */
    { 0xC1u, 0xCFu, 0x0000u, 0x007Fu, 0x007Fu },   /* SQNCR_CMD_1..15 */
    { 0xD0u, 0xD0u, 0x00C0u, 0x5F5Fu, 0x5FDFu },   /* SQNCR_CTRL: SYNC_COPY_CMD_EN, EU1_SYNC_EN */
    { 0xDFu, 0xDFu, 0x0000u, 0x0000u, 0x0000u },   /* SQNCR_RSLT_COPY_CMD */
    { 0xE0u, 0xE0u, 0x0000u, 0x0000u, 0x0000u },   /* DIG_IN_STAT */
    { 0xE1u, 0xEFu, 0x0000u, 0x7FFFu, 0x0000u },   /* SQNCR_RESULT_1..15 */
};

typedef struct {
    SpiWire_Slave slave;
    char     name[8];
    uint8_t  idx, ctrlCfgHigh, chipAddr, mode, rst, csLow;
    uint16_t reg[256];
    uint64_t initEnd;
    uint8_t  transF;                 /* the previous transfer to this chip was invalid (13.1) */
    uint8_t  softStep;               /* soft reset activation codes received so far (5.6.1) */
    /* the CS window */
    uint8_t  active, matched;        /* NORMAL at CS fall; address 0 = not yet known, 1 = ours, 2 = another chip's */
    uint8_t  err, stop, write, clkMon, addr, startAddr;
    uint32_t rxBits, txBits, rxWord;
    uint16_t outWord, lastData;
    /* the pins */
    uint8_t  ioKind[16];
    uint32_t ioValue[16];
    uint16_t wired, floatWarned;     /* bit io-1: something was connected with DevL9966_SetIo; floating already reported */
    uint16_t dig;                    /* comparator outputs, bit io-1 */
    /* the ADCs */
    Job      adc[2];                 /* 0: ADC1 (voltage), 1: ADC2 (resistance) */
    uint8_t  scPending, scVolt;      /* ADC_RUN written, waiting for its ADC; type of the result in SC_RESULT */
    uint8_t  intLow;                 /* INT pulse running */
    uint64_t intEnd;
    /* the sequencer */
    uint8_t  euState[2], euPc[2], euRestart[2];
    uint8_t  eu1Yield;               /* EU1 gives way once: its loop ended, or both units started together */
    uint16_t buf[16];                /* internal result buffers, by line */
    uint16_t bufNew, bufVolt;        /* bit line: measured since the last copy; ADC1 measurement */
    uint16_t resVolt;                /* bit line: SQNCR_RESULT_line holds an ADC1 result */
    /* the SYNC pin */
    uint8_t  sync, syncPending;      /* level; a rising edge in the glitch filter */
    uint64_t syncAt;
} Chip;

static Chip s_chip[DEVL9966_COUNT];
static const uint8_t s_softCode[3] = { 0x9u, 0x6u, 0x3u };

static const RegInfo *reg_info(uint8_t a)
{
    unsigned i;
    for (i = 0u; i < sizeof s_map / sizeof s_map[0]; i++) if (a >= s_map[i].lo && a <= s_map[i].hi) return &s_map[i];
    return NULL;
}

static int odd16(uint32_t w)
{
    unsigned n = 0u;
    w &= 0xFFFFu;
    while (w) { n += w & 1u; w >>= 1; }
    return (int)(n & 1u);
}

/* a 15-bit content with PAR_MISO_DATA in bit 15: odd weight over [15:0] (Table 38) */
static uint16_t with_parity(uint16_t v)
{
    v &= 0x7FFFu;
    return odd16(v) ? v : (uint16_t)(v | 0x8000u);
}

static void reset_fields(Chip *c, int por)
{
    unsigned i, a;
    for (i = 0u; i < sizeof s_map / sizeof s_map[0]; i++) {
        for (a = s_map[i].lo; a <= s_map[i].hi; a++) {
            if (por) c->reg[a] = s_map[i].por;
            else c->reg[a] = (uint16_t)((c->reg[a] & ~s_map[i].rst) | (s_map[i].por & s_map[i].rst));
        }
    }
}

/* ---------------------------------------------------------------- the pins (6, 12) */
enum { SRC_NONE, SRC_PU_VPRE, SRC_PU_5V, SRC_PU_VVAR, SRC_PD };

/* CV[2:0] pull-up current in 0.1 uA (Table 56; 1 uA instead of 7.5 uA to VVAR at 000b).
 * A pull-down takes an open pin or a resistor to GND to 0 V whatever its current, so its values are not needed. */
static const uint32_t s_puTenthUa[8] = { 75u, 200u, 2500u, 5000u, 10000u, 50000u, 100000u, 200000u };

static uint16_t vvar_mv(const Chip *c)
{
    uint32_t v = 800u + 50u * (c->reg[L9966_REG_DWT_VOLT_SRC] & 0x1Fu);   /* VAR_V (16.10) */
    return (uint16_t)(v > 1900u ? 1900u : v);
}

/* the control signal that switches the current source (Table 56: CIS, MODE_INV) */
static int control_signal(const Chip *c, uint8_t io)
{
    uint16_t r = c->reg[L9966_REG_CURR_SRC_CTRL(io)];
    uint8_t cis = (uint8_t)((r >> L9966_CS_CIS_SHIFT) & 0xFu);
    int s = 0;
    if (cis == io) {                                  /* the channel itself: VRS or CTRL_CFG (16.9) */
        uint16_t aux = (io & 1u) ? L9966_SR_AUX_ODDCH : L9966_SR_AUX_EVENCH;
        s = (c->reg[L9966_REG_SWITCH_ROUTE] & aux) ? c->ctrlCfgHigh : 0;   /* VRS is not modelled: 0 */
    } else if (cis != 0u) {
        s = (c->dig >> (cis - 1u)) & 1u;              /* another channel's comparator */
    }
    return s ^ (int)(r & L9966_CS_MODE_INV);
}

static uint8_t source(const Chip *c, uint8_t io)
{
    static const uint8_t on[8] = { SRC_NONE, SRC_PU_VPRE, SRC_PU_5V, SRC_PU_VVAR, SRC_PD, SRC_PU_VPRE, SRC_PU_5V, SRC_PU_VVAR };
    static const uint8_t off[8] = { SRC_NONE, SRC_NONE, SRC_NONE, SRC_NONE, SRC_NONE, SRC_PD, SRC_PD, SRC_PD };
    uint8_t sel = (uint8_t)((c->reg[L9966_REG_CURR_SRC_CTRL(io)] >> L9966_CS_SEL_SHIFT) & 7u);
    uint8_t src = control_signal(c, io) ? on[sel] : off[sel];
    if (io >= 13u && (src == SRC_PU_5V || src == SRC_PU_VVAR)) src = SRC_PU_VPRE;   /* IO13-15 pull up to VPRE only */
    return src;
}

/* the pin voltage in mV; *floating set when nothing defines it */
static uint16_t io_mv(const Chip *c, uint8_t io, int *floating)
{
    uint8_t src = source(c, io), cv = (uint8_t)((c->reg[L9966_REG_CURR_SRC_CTRL(io)] >> L9966_CS_CV_SHIFT) & 7u);
    uint32_t rail = src == SRC_PU_VPRE ? MV_VPRE : src == SRC_PU_5V ? MV_5VREF : src == SRC_PU_VVAR ? vvar_mv(c) : 0u;
    uint32_t tenthUa = src == SRC_PU_VVAR && cv == 0u ? 10u : s_puTenthUa[cv];
    *floating = 0;
    switch (c->ioKind[io]) {
    case L9966_IO_VOLTAGE:
        return (uint16_t)c->ioValue[io];
    case L9966_IO_RESISTOR: {
        uint64_t mv;
        if (src == SRC_NONE || src == SRC_PD) return 0u;
        mv = (uint64_t)tenthUa * c->ioValue[io] / 10000u;   /* 0.1 uA x ohm = 0.1 uV */
        return (uint16_t)(mv > rail ? rail : mv);
    }
    default:                                          /* open */
        if (src == SRC_NONE) { *floating = 1; return 0u; }
        return (uint16_t)rail;
    }
}

/* the comparators (Tables 30, 31): typical L->H and H->L thresholds */
static void update_inputs(Chip *c)
{
    static const uint16_t l2h[4] = { 3150u, 1864u, 5330u, (uint16_t)(MV_VPRE * 66u / 100u) };
    static const uint16_t h2l[4] = { 2640u, 1162u, 4620u, (uint16_t)(MV_VPRE * 33u / 100u) };
    uint8_t io;
    for (io = 1u; io <= 15u; io++) {
        int fl;
        uint16_t mv = io_mv(c, io, &fl), bit = (uint16_t)(1u << (io - 1u));
        uint8_t ctr = (uint8_t)((c->reg[L9966_REG_CURR_SRC_CTRL(io)] >> L9966_CS_CTR_SHIFT) & 3u);
        if (c->dig & bit) { if (mv < h2l[ctr]) c->dig &= (uint16_t)~bit; }
        else if (mv >= l2h[ctr]) c->dig |= bit;
    }
}

/* a driver reads or converts a pin: report it once if it is wired and floats */
static void check_float(Chip *c, uint8_t io)
{
    int fl;
    uint16_t bit = (uint16_t)(1u << (io - 1u));
    (void)io_mv(c, io, &fl);
    if (!fl) { c->floatWarned &= (uint16_t)~bit; return; }
    if (!(c->wired & bit) || (c->floatWarned & bit)) return;
    c->floatWarned |= bit;
    Vmcu_Warn("%s IO%u floats: nothing drives it and its current source is off (CURR_SRC_CTRL_%u, datasheet 6.3): it reads 0 V",
              c->name, (unsigned)io, (unsigned)io);
}

/* a driver reads DIG_IN_STAT */
static void check_floating(Chip *c)
{
    uint8_t io;
    for (io = 1u; io <= 15u; io++) check_float(c, io);
}

/* ---------------------------------------------------------------- the ADCs (8, 9.1) */
/* the IO number 1..15 an ADC_MUX code selects, 0 for an internal channel or an invalid code */
static uint8_t mux_io(uint8_t chan)
{
    if (chan >= 1u && chan <= 12u) return chan;
    if (chan >= L9966_MUX_IO13 && chan <= L9966_MUX_IO13 + 2u) return (uint8_t)(chan - 3u);
    return 0u;
}

/* ADC1 code of an ADC_MUX channel: IO pins through PUP_DIV's full scale, internal channels through their divider
 * onto 1.25 V (Table 29) */
static uint16_t adc1_code(Chip *c, uint8_t chan, uint8_t pup)
{
    static const uint32_t fs[4] = { 5000u, 20000u, 40000u, 1250u };
    uint64_t code;
    uint8_t io = mux_io(chan);
    if (io) {
        uint32_t full = io >= 13u && pup == 0u ? 1250u : fs[pup];
        int fl;
        if (io >= 13u) {
            uint8_t ctr = (uint8_t)((c->reg[L9966_REG_CURR_SRC_CTRL(io)] >> L9966_CS_CTR_SHIFT) & 3u);
            if (ctr != L9966_CTR_UTH2 && ctr != L9966_CTR_RATIO)
                Vmcu_Warn("%s IO%u converted on ADC1 with CTR = %u: IO13-15 need UTh2 or the ratiometric threshold "
                          "for a voltage measurement (datasheet 8.1)", c->name, (unsigned)io, (unsigned)ctr);
        }
        check_float(c, io);
        code = (uint64_t)io_mv(c, io, &fl) * 4096u / full;
    } else switch (chan) {
    case L9966_MUX_DEBUG: code = 990ull * 4096u / 1250u; break;                       /* 3V3 / 3.344 */
    case L9966_MUX_UBSW:  code = (uint64_t)MV_UBSW * 4096u / (33u * 1250u); break;     /* UBSW / 33 */
    case L9966_MUX_VI5V:  code = 5000ull * 4096u * 10u / (41u * 1250u); break;         /* VI5V / 4.1 */
    case L9966_MUX_BG:    code = 1240ull * 4096u * 1000u / (1975u * 1250u); break;     /* BG / 1.975 */
    case L9966_MUX_TJ:    code = 2151u; break;                                         /* 25 C */
    default:              code = 0u; break;                                            /* VIX = 0 V; invalid codes */
    }
    return (uint16_t)(code > 4095u ? 4095u : code);
}

/* ADC2 code: R / RRx x 2048, IO1-12 only */
static uint16_t adc2_code(Chip *c, uint8_t chan, uint8_t pup)
{
    uint64_t code;
    if (chan < 1u || chan > 12u) return 0u;
    if (pup == 0u) {
        Vmcu_Warn("%s ADC2 on IO%u with PUP_DIV = 00b: no pull-up resistor is selected, the result is 0 (datasheet 8.2)",
                  c->name, (unsigned)chan);
        return 0u;
    }
    switch (c->ioKind[chan]) {
    case L9966_IO_VOLTAGE:
        Vmcu_Warn("%s ADC2 on IO%u: a voltage source drives the pin, its resistance cannot be measured (result 7FFFh)",
                  c->name, (unsigned)chan);
        return 0x7FFFu;
    case L9966_IO_RESISTOR:
        code = (uint64_t)c->ioValue[chan] * 2048u / s_rrOhm[pup];
        return (uint16_t)(code > 0x7FFFu ? 0x7FFFu : code);
    default:
        return 0x7FFFu;                               /* open: no current returns */
    }
}

/* conversion time: ADC1 CT_AD x 8 us + settling (Table 22) + 40 us; ADC2 CT_PUx x 200 us + 40 us (model) */
static uint64_t conv_ns(const Chip *c, uint8_t volt, uint8_t chan, uint8_t pup)
{
    static const uint32_t settle[4] = { 1500u, 15000u, 10000u, 4000u };
    static const uint8_t ctPu[4] = { 0u, L9966_CT_PU1_SHIFT, L9966_CT_PU2_SHIFT, L9966_CT_PU3_SHIFT };
    uint16_t t = c->reg[L9966_REG_ADC_TIMING];
    if (volt) {
        uint32_t s = !mux_io(chan) ? 1500u : chan >= L9966_MUX_IO13 && pup == 0u ? 4000u : settle[pup];
        return (uint64_t)((t >> L9966_CT_AD_SHIFT) & 7u) * 8u * US + s + 40u * US;
    }
    return (pup ? (uint64_t)((t >> ctPu[pup]) & 0xFu) * 200u * US : 0u) + 40u * US;
}

/* an interrupt condition (9.3): the flag always, a pulse on INT unless masked or already pulsing */
static void raise_int(Chip *c, uint16_t flag, uint16_t mask)
{
    c->reg[L9966_REG_SQNCR_INT_MSK_FLG] |= flag;
    if ((c->reg[L9966_REG_SQNCR_INT_MSK_FLG] & mask) || c->intLow) return;
    c->intLow = 1u;
    c->intEnd = Vmcu_Now() + 16u * US;                /* INTtoggle (14.3) */
}

static void start(Chip *c, uint8_t a, uint8_t owner, uint8_t chan, uint8_t pup, uint8_t volt)
{
    Job *j = &c->adc[a];
    j->owner = owner;
    j->chan = chan;
    j->pup = pup;
    j->volt = volt;
    j->end = Vmcu_Now() + conv_ns(c, volt, chan, pup);
}

/* the ADC the line of unit x wants: 0 = ADC1, 1 = ADC2 */
static uint8_t eu_adc(const Chip *c, uint8_t x)
{
    return (c->reg[L9966_REG_SQNCR_CMD(c->euPc[x])] & L9966_R_VOLT) ? 0u : 1u;
}

/* give each free ADC to the highest requester: SC, EU1, EU2 (9.2.3) */
static void schedule(Chip *c)
{
    uint8_t a, k;
    /* eu1Yield is cleared on every call on purpose: the yield lasts one clock cycle (9.2.3), and Figure 22 has the
     * SC take the ADC at EU1's loop end while EU2 waits for the next loop end. Do not keep it across calls. */
    for (a = 0u; a < 2u; a++) {
        if (c->adc[a].owner != U_NONE) continue;
        if (c->scPending) {
            uint16_t f = c->reg[L9966_REG_SC_CONF];
            uint8_t volt = (uint8_t)(f & L9966_R_VOLT);
            if ((volt ? 0u : 1u) == a) {
                c->scPending = 0u;
                start(c, a, U_SC, (uint8_t)((f >> L9966_SC_MUX_SHIFT) & 0x1Fu), (uint8_t)((f >> L9966_PUP_DIV_SHIFT) & 3u), volt);
                continue;
            }
        }
        for (k = 0u; k < 2u; k++) {
            uint8_t x = c->eu1Yield ? (uint8_t)(1u - k) : k;
            uint16_t cmd;
            if (c->euState[x] != EU_WAIT || eu_adc(c, x) != a) continue;
            cmd = c->reg[L9966_REG_SQNCR_CMD(c->euPc[x])];
            c->euState[x] = EU_CONV;
            start(c, a, (uint8_t)(U_EU1 + x), c->euPc[x], (uint8_t)((cmd >> L9966_PUP_DIV_SHIFT) & 3u), (uint8_t)(cmd & L9966_R_VOLT));
            break;
        }
    }
    c->eu1Yield = 0u;
}

/* unit x starts at INIT_PC_EUx; 0000b blocks it (9.2.1) */
static void eu_begin(Chip *c, uint8_t x)
{
    uint16_t r = c->reg[L9966_REG_SQNCR_CTRL];
    uint8_t pc = (uint8_t)((r >> (x ? L9966_INIT_PC_EU2_SHIFT : L9966_INIT_PC_EU1_SHIFT)) & 0xFu);
    if (c->euState[x] == EU_CONV) { c->euRestart[x] = 1u; return; }   /* restarted during its last conversion */
    c->euPc[x] = pc;
    c->euState[x] = pc ? EU_WAIT : EU_BLOCKED;
}

/* units started at the same moment (bit x of mask); a conflict on their first lines goes to EU2 (9.2.3) */
static void eu_start(Chip *c, uint8_t mask)
{
    uint8_t x;
    for (x = 0u; x < 2u; x++) if (mask & (1u << x)) eu_begin(c, x);
    if (mask == 3u && c->euState[0] == EU_WAIT && c->euState[1] == EU_WAIT && eu_adc(c, 0u) == eu_adc(c, 1u)) c->eu1Yield = 1u;
    schedule(c);
}

/* a unit's conversion is done: store it, go to the next line (9.2.2) */
static void eu_done(Chip *c, uint8_t x, uint8_t line, uint16_t code, uint8_t volt)
{
    uint16_t bit = (uint16_t)(1u << line), *ctrl = &c->reg[L9966_REG_SQNCR_CTRL];
    uint8_t nxt = (uint8_t)((c->reg[L9966_REG_SQNCR_CMD(line)] >> L9966_NXT_PC_SHIFT) & 0xFu);
    uint8_t conf = (uint8_t)((c->reg[L9966_REG_SQNCR_INT_MSK_FLG] >> (x ? L9966_INT_EU2_CONF_SHIFT : L9966_INT_EU1_CONF_SHIFT)) & 0xFu);
    c->buf[line] = code;
    c->bufNew |= bit;
    if (volt) c->bufVolt |= bit; else c->bufVolt &= (uint16_t)~bit;
    c->euState[x] = EU_IDLE;
    if (c->euRestart[x]) { c->euRestart[x] = 0u; eu_begin(c, x); return; }
    if (!(*ctrl & s_euEn[x])) return;                 /* stopped by SPI: no interrupt */
    if (nxt == 0u) {                                  /* ENDLOOP: open loop over */
        *ctrl &= (uint16_t)~s_euEn[x];
        raise_int(c, s_euInt[x], s_euCfg[x]);
        return;
    }
    if (nxt == conf) {                                /* closed loop: the line pointing at INT_EUx_CONF (9.3) */
        raise_int(c, s_euInt[x], s_euCfg[x]);
        if (x == 0u) c->eu1Yield = 1u;
    }
    c->euPc[x] = nxt;
    c->euState[x] = EU_WAIT;
}

/* the copy command (Table 25): every buffer to SQNCR_RESULT_x; NEW_RESULT = measured since the last copy, or set
 * and not read. An ADC2 result has no flag: it is copied when new or unread, else the register reads 0 (model). */
static void copy_results(Chip *c)
{
    uint8_t line;
    for (line = 1u; line <= 15u; line++) {
        uint16_t bit = (uint16_t)(1u << line), *r = &c->reg[L9966_REG_SQNCR_RESULT(line)];
        int unread = (c->resVolt & bit) ? (*r & L9966_NEW_RESULT) != 0u : *r != 0u;
        int fresh = (c->bufNew & bit) || unread;
        if (c->bufVolt & bit) *r = (uint16_t)(c->buf[line] | (fresh ? L9966_NEW_RESULT : 0u));
        else *r = fresh ? c->buf[line] : 0u;
        if (c->bufVolt & bit) c->resVolt |= bit; else c->resVolt &= (uint16_t)~bit;
    }
    c->bufNew = 0u;
}

/* the end of a conversion: the pin is sampled now */
static void finish(Chip *c, uint8_t a)
{
    Job j = c->adc[a];
    uint16_t code = j.volt ? adc1_code(c, j.chan, j.pup) : adc2_code(c, j.chan, j.pup);
    c->adc[a].owner = U_NONE;
    if (j.owner == U_SC) {
        c->reg[L9966_REG_SC_RESULT] = j.volt ? (uint16_t)(L9966_NEW_RESULT | code) : code;
        c->scVolt = j.volt;
        c->reg[L9966_REG_SC_CONF] &= (uint16_t)~L9966_SC_ADC_RUN;
        raise_int(c, L9966_INT_SC, L9966_CFG_SC);
    } else if (j.owner != U_NONE) {
        eu_done(c, (uint8_t)(j.owner - U_EU1), j.chan, code, j.volt);
    }
}

/* RST low or soft reset: conversions and pulses stop */
static void reset_adc(Chip *c)
{
    memset(c->adc, 0, sizeof c->adc);
    c->scPending = c->scVolt = c->intLow = 0u;
    memset(c->euState, 0, sizeof c->euState);
    memset(c->euRestart, 0, sizeof c->euRestart);
    memset(c->buf, 0, sizeof c->buf);
    c->eu1Yield = 0u;
    c->bufNew = c->bufVolt = c->resVolt = 0u;
    c->syncPending = 0u;
}

/* a filtered SYNC rising edge: start the idle units with EUx_SYNC_EN, copy the results if SYNC_COPY_CMD_EN (9.2) */
static void sync_edge(Chip *c)
{
    uint16_t *ctrl = &c->reg[L9966_REG_SQNCR_CTRL];
    uint8_t up = 0u;
    if (*ctrl & L9966_SYNC_COPY_EN) copy_results(c);
    if ((*ctrl & L9966_EU1_SYNC_EN) && !(*ctrl & L9966_EU1_EN)) { *ctrl |= L9966_EU1_EN; up |= 1u; }
    if ((*ctrl & L9966_EU2_SYNC_EN) && !(*ctrl & L9966_EU2_EN)) { *ctrl |= L9966_EU2_EN; up |= 2u; }
    if (up) eu_start(c, up);
}

/* ---------------------------------------------------------------- registers */
static uint16_t read_value(Chip *c, uint8_t a)
{
    if (a == L9966_REG_SQNCR_INT_MSK_FLG) return c->reg[a] & 0x003Fu;   /* INT_EUx_CONF are write-only (16.20) */
    if (a == L9966_REG_DIG_IN_STAT) { update_inputs(c); return c->dig & 0x7FFFu; }
    return c->reg[a] & 0x7FFFu;
}

/* a read of an ADC result: an ADC1 result loses NEW_RESULT_FLAG, an ADC2 result is cleared (16.23, 16.28) */
static void consume_result(Chip *c, uint8_t a, int volt)
{
    if (volt) c->reg[a] &= (uint16_t)~L9966_NEW_RESULT;
    else c->reg[a] = 0u;
}

/* the side effects of an SPI read: clear-on-read bits */
static void consume(Chip *c, uint8_t a)
{
    if (a == L9966_REG_GEN_STATUS || a == L9966_REG_SQNCR_INT_MSK_FLG) c->reg[a] &= (uint16_t)~0x0007u;
    else if (a == L9966_REG_SC_RESULT) consume_result(c, a, c->scVolt);
    else if (a >= L9966_REG_SQNCR_RESULT(1) && a <= L9966_REG_SQNCR_RESULT(15))
        consume_result(c, a, (c->resVolt >> (a - L9966_REG_SQNCR_RESULT(0))) & 1u);
    else if (a == L9966_REG_SQNCR_RSLT_COPY) copy_results(c);
}

static void write_reg(Chip *c, uint8_t a, uint16_t d)
{
    const RegInfo *r = reg_info(a);
    uint16_t old = c->reg[a];
    if (r == NULL) return;
    c->reg[a] = (uint16_t)((old & ~r->wr) | (d & r->wr));
    if (a == L9966_REG_SC_CONF) {                     /* ADC_RUN: written to 1 only, cleared by the end (9.1) */
        if (old & L9966_SC_ADC_RUN) c->reg[a] = old;  /* model: the register is frozen while a conversion is pending or running */
        else if (c->reg[a] & L9966_SC_ADC_RUN) { c->scPending = 1u; schedule(c); }
    }
    if (a == L9966_REG_SQNCR_CTRL) {
        uint8_t x, up = 0u;
        if (old & (L9966_EU1_EN | L9966_EU2_EN)) {    /* running: only clearing EUx_EN, EUx_SYNC_EN counts (9.2.1) */
            uint16_t stop = (uint16_t)(old & ~d & (L9966_EU1_EN | L9966_EU2_EN | L9966_EU1_SYNC_EN | L9966_EU2_SYNC_EN));
            c->reg[a] = (uint16_t)(old & ~stop);
        }
        for (x = 0u; x < 2u; x++) {
            uint16_t en = s_euEn[x];
            if ((old & en) && !(c->reg[a] & en)) {    /* stopped: no restart after the last conversion either */
                c->euRestart[x] = 0u;
                if (c->euState[x] != EU_CONV) c->euState[x] = EU_IDLE;
            }
            if (!(old & en) && (c->reg[a] & en)) up |= (uint8_t)(1u << x);
        }
        if (up) eu_start(c, up);
    }
    update_inputs(c);
}

/* ---------------------------------------------------------------- modes */
static uint32_t pb_us(const Chip *c)
{
    static const uint32_t pb[4] = { 160u, 80u, 40u, 16u };
    return pb[(c->reg[L9966_REG_WAK_CONFIG] >> L9966_WAK_PB_SHIFT) & 3u];
}

void DevL9966_SetRst(uint8_t idx, int level)
{
    Chip *c;
    if (idx >= DEVL9966_COUNT) return;
    c = &s_chip[idx];
    level = level ? 1 : 0;
    if ((uint8_t)level == c->rst) return;
    c->rst = (uint8_t)level;
    if (!level) {
        if (c->mode == L9966_MODE_INIT || c->mode == L9966_MODE_NORMAL) {
            c->mode = L9966_MODE_RST_ACTIVE;          /* the configuration is lost */
            reset_fields(c, 0);
            reset_adc(c);
            c->softStep = 0u;
            update_inputs(c);
        }
        return;
    }
    if (c->mode == L9966_MODE_WAKE || c->mode == L9966_MODE_RST_ACTIVE) {
        c->mode = L9966_MODE_INIT;
        c->chipAddr = c->ctrlCfgHigh ? 3u : 2u;       /* Table 32: CTRL_CFG latched at WAKE/RST_ACTIVE -> INIT */
        c->initEnd = Vmcu_Now() + (uint64_t)pb_us(c) * US;
        if (c->csLow) c->transF = 1u;                 /* RST released with CS low (13.1) */
    }
}

static uint64_t next_event(void *ctx)
{
    const Chip *c = (const Chip *)ctx;
    uint64_t e = c->mode == L9966_MODE_INIT ? c->initEnd : NEVER;
    uint8_t a;
    for (a = 0u; a < 2u; a++) if (c->adc[a].owner != U_NONE && c->adc[a].end < e) e = c->adc[a].end;
    if (c->intLow && c->intEnd < e) e = c->intEnd;
    if (c->syncPending && c->syncAt < e) e = c->syncAt;
    return e;
}

static void process_event(void *ctx, uint64_t t)
{
    Chip *c = (Chip *)ctx;
    uint8_t a;
    if (c->mode == L9966_MODE_INIT && c->initEnd <= t) c->mode = L9966_MODE_NORMAL;
    if (c->intLow && c->intEnd <= t) c->intLow = 0u;
    for (a = 0u; a < 2u; a++) if (c->adc[a].owner != U_NONE && c->adc[a].end <= t) finish(c, a);
    if (c->syncPending && c->syncAt <= t) {
        c->syncPending = 0u;
        if (c->mode == L9966_MODE_NORMAL) sync_edge(c);
    }
    schedule(c);
}

void DevL9966_SetSync(uint8_t idx, int level)
{
    Chip *c;
    if (idx >= DEVL9966_COUNT) return;
    c = &s_chip[idx];
    level = level ? 1 : 0;
    if ((uint8_t)level == c->sync) return;
    c->sync = (uint8_t)level;
    c->syncPending = (uint8_t)level;                  /* a falling edge inside the filter cancels the rising one */
    c->syncAt = Vmcu_Now() + 4700u;                   /* tSYNC-glitch (Table 26) */
}

/* ---------------------------------------------------------------- the SPI window */
static uint16_t reply_for(Chip *c, uint8_t a)
{
    if (a == L9966_REG_DIG_IN_STAT) check_floating(c);
    return reg_info(a) != NULL ? with_parity(read_value(c, a)) : 0xFFFFu;   /* 0xFFFF: unknown instruction code (13.4) */
}

static void soft_reset_step(Chip *c, int valid)
{
    uint8_t code = (uint8_t)(c->lastData & 0x000Fu);
    if (!valid || !c->write || !c->clkMon || c->startAddr != L9966_REG_SOFT_RST_CMD) { c->softStep = 0u; return; }
    if (code != s_softCode[c->softStep]) { c->softStep = code == s_softCode[0] ? 1u : 0u; return; }
    if (++c->softStep == 3u) {
        reset_fields(c, 0);
        reset_adc(c);
        update_inputs(c);
        c->softStep = 0u;
    }
}

static void sel(void *ctx, int selected, uint32_t flags)
{
    Chip *c = (Chip *)ctx;
    uint32_t n;
    int valid;
    if (selected) {
        c->csLow = 1u;
        c->active = c->mode == L9966_MODE_NORMAL;
        c->matched = 0u;
        c->rxBits = c->txBits = c->rxWord = 0u;
        c->err = (flags & SPIWIRE_SEL_IDLE_SHORT) ? 1u : 0u;
        c->stop = 0u;
        c->outWord = 0xFFFFu;
        return;
    }
    c->csLow = 0u;
    if (!c->active || c->matched != 1u) return;       /* not ours: TRANS_F unchanged (13.1 item 4) */
    n = c->rxBits;
    if (flags & (SPIWIRE_VIOL_OVERCLOCK | SPIWIRE_VIOL_LEAD_SHORT | SPIWIRE_VIOL_TRAIL_SHORT)) c->err = 1u;
    if (n < 16u) c->err = 1u;
    if (c->clkMon) {                                  /* one frame: 32 bits, or a write of 16 + 16(1+2k) bits (13.5 note) */
        int ok = n == 32u || (c->write && n >= 64u && n % 16u == 0u && ((n - 16u) / 16u) % 2u == 1u);
        if (!ok) c->err = 1u;
        if (!c->err) {
            if (c->write) write_reg(c, c->startAddr, c->lastData);
            else consume(c, c->startAddr);
        }
    } else if (n % 16u != 0u) {
        c->err = 1u;                                  /* trailing bits of a burst are discarded (13.5) */
    }
    valid = !c->err;
    soft_reset_step(c, valid);
    c->transF = c->err;
}

static void rx(void *ctx, int bit)
{
    Chip *c = (Chip *)ctx;
    uint16_t d;
    if (!c->active || c->matched == 2u) return;
    c->rxWord = (c->rxWord << 1) | (uint32_t)(bit & 1);
    c->rxBits++;
    if (c->rxBits == 2u) {                            /* chip address [31:30] (13.2) */
        c->matched = (uint8_t)((c->rxWord & 3u) == c->chipAddr ? 1u : 2u);
        return;
    }
    if (c->rxBits == 16u) {                           /* instruction word (Table 35) */
        uint16_t ins = (uint16_t)c->rxWord;
        c->write = (uint8_t)((ins >> 13) & 1u);
        c->clkMon = (uint8_t)((ins >> 12) & 1u);
        c->addr = c->startAddr = (uint8_t)(ins >> 4);
        if (!odd16(ins) || reg_info(c->addr) == NULL) c->err = c->stop = 1u;   /* the whole access is invalid */
        c->outWord = reply_for(c, c->addr);
        return;
    }
    if (c->rxBits < 32u || c->rxBits % 16u != 0u) return;
    d = (uint16_t)c->rxWord;                          /* a data word (Table 36) */
    if (!odd16(d)) c->err = 1u;
    if (c->clkMon) {
        c->lastData = d;                              /* executed at CS rise */
        return;
    }
    if (c->stop) return;                              /* burst: a parity error rejects the rest (13.5) */
    if (!odd16(d)) { c->stop = 1u; return; }
    if (reg_info(c->addr) != NULL) {                  /* an unknown address inside a burst is skipped */
        if (c->write) write_reg(c, c->addr, d);
        else consume(c, c->addr);
    }
    c->addr++;
    c->outWord = reply_for(c, c->addr);
}

static int tx(void *ctx)
{
    Chip *c = (Chip *)ctx;
    uint32_t n = c->txBits++;
    if (!c->active || n < 2u || c->matched != 1u) return -1;   /* [31:30] HiZ; another chip's frame: HiZ */
    if (n < 7u) return (0x15u >> (6u - n)) & 1u;               /* [29:25] 10101b */
    if (n == 7u) return c->transF;                             /* [24] TRANS_F */
    if (n < 16u) {                                             /* [23:16] blind echo of the address, bits [27:20] */
        uint32_t j = n - 4u;                                   /* index of that bit in the received stream */
        return (int)((c->rxWord >> (c->rxBits - 1u - j)) & 1u);
    }
    return (c->outWord >> (15u - (n % 16u))) & 1u;
}

/* ---------------------------------------------------------------- test access */
uint16_t DevL9966_Reg(uint8_t idx, uint8_t addr)
{
    if (idx >= DEVL9966_COUNT || reg_info(addr) == NULL) return 0x7FFFu;
    return read_value(&s_chip[idx], addr);
}

void DevL9966_SetIo(uint8_t idx, uint8_t io, uint8_t kind, uint32_t value)
{
    Chip *c;
    if (idx >= DEVL9966_COUNT || io < 1u || io > 15u) return;
    c = &s_chip[idx];
    c->ioKind[io] = kind;
    c->ioValue[io] = value;
    c->wired |= (uint16_t)(1u << (io - 1u));
    update_inputs(c);
}

uint16_t DevL9966_IoMv(uint8_t idx, uint8_t io)
{
    int fl;
    if (idx >= DEVL9966_COUNT || io < 1u || io > 15u) return 0u;
    return io_mv(&s_chip[idx], io, &fl);
}

uint32_t DevL9966_IoLoad(uint8_t idx, uint8_t io, uint8_t *kind)
{
    if (idx >= DEVL9966_COUNT || io < 1u || io > 15u) {
        *kind = L9966_IO_OPEN;
        return 0u;
    }
    *kind = s_chip[idx].ioKind[io];
    return s_chip[idx].ioValue[io];
}

int DevL9966_Int(uint8_t idx) { return idx < DEVL9966_COUNT ? !s_chip[idx].intLow : 1; }

uint8_t DevL9966_Mode(uint8_t idx) { return idx < DEVL9966_COUNT ? s_chip[idx].mode : L9966_MODE_WAKE; }

const SpiWire_Slave *DevL9966_Init(uint8_t idx, int ctrlCfgHigh)
{
    Chip *c;
    if (idx >= DEVL9966_COUNT) return NULL;
    c = &s_chip[idx];
    memset(c, 0, sizeof *c);
    c->idx = idx;
    c->ctrlCfgHigh = ctrlCfgHigh ? 1u : 0u;
    c->mode = L9966_MODE_WAKE;                       /* power-on, EEPROM download done */
    reset_fields(c, 1);
    c->name[0] = 'L'; c->name[1] = '9'; c->name[2] = '9'; c->name[3] = '6'; c->name[4] = '6';
    c->name[5] = '#'; c->name[6] = (char)('0' + idx); c->name[7] = '\0';
    c->slave.name = c->name;
    c->slave.cpol = 0u;                              /* 13.3: CPOL 0, CPHA 1 */
    c->slave.cpha = 1u;
    c->slave.sclkMaxHz = 10000000u;                  /* Table 39: fSPICLK */
    c->slave.leadMinNs = 180u;                       /* tlead */
    c->slave.trailMinNs = 45u;                       /* tlag */
    c->slave.idleMinNs = 400u;                       /* tSPICS-high */
    c->slave.select = sel;
    c->slave.rx = rx;
    c->slave.tx = tx;
    c->slave.nextEvent = next_event;
    c->slave.processEvent = process_event;
    c->slave.ctx = c;
    return &c->slave;
}
