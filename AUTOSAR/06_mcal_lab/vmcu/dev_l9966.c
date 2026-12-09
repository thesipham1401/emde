/* dev_l9966.c - the ST L9966 FlexInput IC (datasheet DS12459 Rev 10, section numbers below are the datasheet's).
 * Three instances; two may share a CS line, told apart by the chip address latched from CTRL_CFG.
 * SPI (13): 32-bit in-frame protocol, mode CPOL 0 / CPHA 1, odd parity on every 16-bit word, TRANS_F for the
 * previous transfer, burst mode (CLK_MON = 0). Modes (5.6): WAKE -> RST rising -> INIT -> PB -> NORMAL;
 * RST low -> RST_ACTIVE (configuration lost). Soft reset (5.6.1). Not modelled: SLEEP, POLLING, FAULT.
 * Inputs (6, 12): each IO's pin voltage follows what is connected and the current source CURR_SRC_CTRL_x selects;
 * DIG_IN_STAT is the output of the comparator CTR selects, with the typical thresholds and their hysteresis. */
#include "dev_l9966.h"
#include <string.h>

#define NEVER UINT64_MAX
#define US    1000ull

/* fixed supplies of the model, mV (Table 12: VPRE = UBSW - 0.2 V below 20 V) */
#define MV_UBSW  12000u
#define MV_VPRE  11800u
#define MV_5VREF  5000u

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

/* a driver reads DIG_IN_STAT: report wired pins that float, once each */
static void check_floating(Chip *c)
{
    uint8_t io;
    for (io = 1u; io <= 15u; io++) {
        int fl;
        uint16_t bit = (uint16_t)(1u << (io - 1u));
        (void)io_mv(c, io, &fl);
        if (!fl) { c->floatWarned &= (uint16_t)~bit; continue; }
        if (!(c->wired & bit) || (c->floatWarned & bit)) continue;
        c->floatWarned |= bit;
        Vmcu_Warn("%s IO%u floats: nothing drives it and its current source is off (CURR_SRC_CTRL_%u, datasheet 6.3): DIG_IN reads 0",
                  c->name, (unsigned)io, (unsigned)io);
    }
}

/* ---------------------------------------------------------------- registers */
static uint16_t read_value(Chip *c, uint8_t a)
{
    if (a == L9966_REG_SQNCR_INT_MSK_FLG) return c->reg[a] & 0x003Fu;   /* INT_EUx_CONF are write-only (16.20) */
    if (a == L9966_REG_DIG_IN_STAT) { update_inputs(c); return c->dig & 0x7FFFu; }
    return c->reg[a] & 0x7FFFu;
}

/* the side effects of an SPI read: clear-on-read bits */
static void consume(Chip *c, uint8_t a)
{
    if (a == L9966_REG_GEN_STATUS || a == L9966_REG_SQNCR_INT_MSK_FLG) c->reg[a] &= (uint16_t)~0x0007u;
}

static void write_reg(Chip *c, uint8_t a, uint16_t d)
{
    const RegInfo *r = reg_info(a);
    if (r == NULL) return;
    c->reg[a] = (uint16_t)((c->reg[a] & ~r->wr) | (d & r->wr));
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
    return c->mode == L9966_MODE_INIT ? c->initEnd : NEVER;
}

static void process_event(void *ctx, uint64_t t)
{
    Chip *c = (Chip *)ctx;
    (void)t;
    if (c->mode == L9966_MODE_INIT) c->mode = L9966_MODE_NORMAL;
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
