/* BoardUp.c - board bring-up, reference (AURIX only; lab step 13). Dio and Spi only; see BoardUp.h for the contract.
 * Facts, each from a data sheet:
 *   TCAN2451-Q1 SLLSFO8C: 16-bit frame ADDRESS[6:0], R/W (1 = write), one data byte, the answer INT_GLOBAL then the data
 *     (8.3.9, pages 46 to 50); DEVICE_ID 00h..07h reads "C2451" (9.1.1 Table 9-3, page 116); WD_CONFIG_1 13h, WD_CONFIG
 *     [7:6] = 00b disables the watchdog, writable in Standby only (9.1.13 Table 9-15, page 128; 8.3.13.8, pages 81 and 82);
 *     INT_1 51h, INT_2 52h, INT_3 53h are write-1-to-clear (9.1.64 to 9.1.66, pages 179 to 181); nINT is low while an
 *     unmasked flag is set (8.3.8, page 46).
 *   L9966 DS12459 Rev 10: 32-bit in-frame protocol, chip address in [31:30], odd parity on each 16-bit word (13.4 Tables 34
 *     to 38, pages 53 and 54); the chip answers only in NORMAL, after RST rising plus PB = 160 us (5.6, pages 12 and 15; 16.17
 *     Table 69, page 96); DEV_ID 5Ah (13.7, page 58); CURR_SRC_CTRL_x, CIS 0000 forces the control signal to 0, MODE
 *     inverts it, SEL 001b pull-up to VPRE (CS = 1), 100b pull-down (CS = 1) (16.5 Table 56, page 78); DIG_IN_STAT bit x-1 is
 *     IOx (16.27 Table 80, page 109); single conversion SC_CONF / SC_RESULT (9.1 page 37, 16.21 to 16.23 pages 101 to 104);
 *     ADC1 12 bits, 5 V full scale at PUP_DIV 00b (8.1, page 33); ADC2 result = 2048 x RPD / RRx (8.2, page 36);
 *     RR1, RR2, RR3 = 470 ohm, 9 kohm, 50 kohm with settling 50 us, 400 us, 1.8 ms (8.2 Table 23, pages 36 and 37). */
#include "BoardUp.h"

/* ---- TCAN2451 ---- */
#define TCAN_RD(a)         ((Spi_DataBufferType)(a) << 9)
#define TCAN_WR(a, d)      (((Spi_DataBufferType)(a) << 9) | 0x100u | (Spi_DataBufferType)(d))
#define TCAN_DEVICE_ID     0x00u
#define TCAN_DEVICE_ID_C   0x43u   /* 'C' of "C2451" */
#define TCAN_WD_CONFIG_1   0x13u
#define TCAN_WD_CONFIG     0xC0u   /* WD_CONFIG [7:6]; 00b = disabled */
#define TCAN_INT_1         0x51u
#define TCAN_INT_2         0x52u
#define TCAN_INT_3         0x53u
/* step 14 (TCAN2451-Q1 SLLSFO8C): SBC_CONFIG 0Ch, SBC_MODE_SEL [3:2] = 00b Sleep, 01b Standby, 10b Normal (9.1.6 Table 9-8, page 121);
 * VREG_CONFIG1 0Dh, VCC1_CFG [7:6] = 10b "on in all SBC modes except Sleep and Fail-safe" (reset value, 9.1.7 Table 9-9, page 122);
 * INT_1 51h: CANINT_1 bit 6 "CAN bus wake up interrupt", LWU bit 5 "Local wake up" (9.1.64 Table 9-66, page 179), all R/W1C;
 * INT_2 52h: PWRON bit 6 "Power on", reset 1b (9.1.65 Table 9-67, page 180), R/W1C;
 * Sleep by SPI needs every wake interrupt cleared first (8.4.6 Sleep Mode, Note, page 112). */
#define TCAN_SBC_CONFIG    0x0Cu
#define TCAN_MODE_SEL      0x0Cu   /* SBC_MODE_SEL [3:2] */
#define TCAN_VREG_CONFIG1  0x0Du
#define TCAN_VCC1_CFG      0xC0u   /* VCC1_CFG [7:6] */
#define TCAN_VCC1_NOT_SLEEP 0x80u  /* 10b */
#define TCAN_INT1_CANINT   0x40u
#define TCAN_INT1_LWU      0x20u
#define TCAN_INT2_PWRON    0x40u

/* ---- L9966 ---- */
#define L_DEV_ID           0x04u
#define L_DEV_ID_VALUE     0x5Au
#define L_CURR_SRC_CTRL(x) (0x20u + (x))
#define L_ADC_TIMING       0x82u
#define L_SC_CONF          0x81u
#define L_SC_RESULT        0x83u
#define L_DIG_IN_STAT      0xE0u
#define L_SC_ADC_RUN       0x0100u
#define L_SC_VOLT          0x0001u   /* R_VOLT_MEAS_SELECT: 1 = ADC1 (voltage), 0 = ADC2 (resistance) */
#define L_NEW_RESULT       0x4000u
#define L_PB_US            200u      /* PB 160 us, plus the +-9 % of the 16 MHz oscillator (Table 9 MAIN_OSC) */
#define L_CONV_POLLS       200u
#define L_CONV_POLL_US     50u       /* ADC2 with RR3 needs 1.8 ms settling + 80 us */

static const BoardUp_ConfigType *s_cfg;

static boolean odd(uint32 w)
{
    uint8 n = 0u;
    w &= 0xFFFFu;
    while (w != 0u) { n = (uint8)(n + (w & 1u)); w >>= 1; }
    return (boolean)(n & 1u);
}

/* one frame on a channel through a sequence */
static Std_ReturnType xfer(Spi_ChannelType ch, Spi_SequenceType seq, Spi_DataBufferType frame, Spi_DataBufferType *rx)
{
    if (Spi_WriteIB(ch, &frame) != E_OK) return E_NOT_OK;
    if (Spi_SyncTransmit(seq) != E_OK) return E_NOT_OK;
    return Spi_ReadIB(ch, rx);
}

static Std_ReturnType tcan_read(uint8 reg, uint8 *v)
{
    Spi_DataBufferType rx = 0u;
    if (xfer(s_cfg->TcanChannel, s_cfg->TcanSeq, TCAN_RD(reg), &rx) != E_OK) return E_NOT_OK;
    *v = (uint8)rx;
    return E_OK;
}

static Std_ReturnType tcan_write(uint8 reg, uint8 v)
{
    Spi_DataBufferType rx = 0u;
    return xfer(s_cfg->TcanChannel, s_cfg->TcanSeq, TCAN_WR(reg, v), &rx);
}

/* L9966 frame: the instruction word has parity in bit 0 of the word, the data word in bit 15 (odd weight over 16 bits) */
static Spi_DataBufferType l_frame(uint8 chip, boolean write, uint8 reg, uint16 data)
{
    uint16 ins = (uint16)(0x8000u | ((uint16)(s_cfg->ChipAddr[chip] & 1u) << 14) | (write ? 0x2000u : 0u) | 0x1000u | ((uint16)reg << 4));
    uint16 d = (uint16)(data & 0x7FFFu);
    if (!odd(ins)) ins = (uint16)(ins | 1u);
    if (!odd(d)) d = (uint16)(d | 0x8000u);
    return ((Spi_DataBufferType)ins << 16) | d;
}

/* one access; *v = the 15 data bits of the answer (the register content read, or before the write).
 * The answer must carry the check pattern 10101b in [29:25] and odd parity over [15:0]. */
static Std_ReturnType l_access(uint8 chip, boolean write, uint8 reg, uint16 data, uint16 *v)
{
    Spi_DataBufferType rx = 0u;
    Spi_SequenceType seq = chip < 2u ? s_cfg->PairSeq : s_cfg->CSeq;
    if (xfer(s_cfg->L9966Channel, seq, l_frame(chip, write, reg, data), &rx) != E_OK) return E_NOT_OK;
    if (((rx >> 25) & 0x1Fu) != 0x15u || !odd(rx)) return E_NOT_OK;
    *v = (uint16)(rx & 0x7FFFu);
    return E_OK;
}

static Std_ReturnType l_read(uint8 chip, uint8 reg, uint16 *v) { return l_access(chip, FALSE, reg, 0u, v); }
static Std_ReturnType l_write(uint8 chip, uint8 reg, uint16 data) { uint16 old; return l_access(chip, TRUE, reg, data, &old); }

Std_ReturnType BoardUp_Init(const BoardUp_ConfigType *Cfg)
{
    uint8 id, wd, chip;
    uint16 v;
    if (Cfg == NULL_PTR || Cfg->DelayUs == NULL_PTR) return E_NOT_OK;
    s_cfg = Cfg;   /* the helpers read it; every failure below puts NULL_PTR back: BoardUp is not up */
    /* 1. the TCAN2451 answers as a TCAN2451, and its watchdog is switched off while it is still in Standby */
    if (tcan_read(TCAN_DEVICE_ID, &id) != E_OK || id != TCAN_DEVICE_ID_C) { s_cfg = NULL_PTR; return E_NOT_OK; }
    if (tcan_read(TCAN_WD_CONFIG_1, &wd) != E_OK || tcan_write(TCAN_WD_CONFIG_1, (uint8)(wd & ~TCAN_WD_CONFIG)) != E_OK ||
        tcan_read(TCAN_WD_CONFIG_1, &wd) != E_OK || (wd & TCAN_WD_CONFIG) != 0u) { s_cfg = NULL_PTR; return E_NOT_OK; }
    /* 2. and 3. RST rising, then the blanking time PB without any frame to the L9966 */
    for (chip = 0u; chip < BOARDUP_CHIP_COUNT; chip++) Dio_WriteChannel(Cfg->Rst[chip], STD_HIGH);
    Cfg->DelayUs(L_PB_US);
    /* 4. every L9966 answers as an L9966: only NORMAL answers */
    for (chip = 0u; chip < BOARDUP_CHIP_COUNT; chip++) {
        if (l_read(chip, L_DEV_ID, &v) != E_OK || (v & 0x00FFu) != L_DEV_ID_VALUE) { s_cfg = NULL_PTR; return E_NOT_OK; }
    }
    /* 5. SYNC */
    Dio_WriteChannel(Cfg->Sync, STD_HIGH);
    return E_OK;
}

Std_ReturnType BoardUp_Poll(BoardUp_TcanFlagsType *Flags)
{
    if (Flags == NULL_PTR || s_cfg == NULL_PTR) return E_NOT_OK;
    Flags->Int1 = Flags->Int2 = Flags->Int3 = 0u;
    if (Dio_ReadChannel(s_cfg->TcanNint) == STD_HIGH) return E_OK;
    if (tcan_read(TCAN_INT_1, &Flags->Int1) != E_OK || tcan_read(TCAN_INT_2, &Flags->Int2) != E_OK ||
        tcan_read(TCAN_INT_3, &Flags->Int3) != E_OK) return E_NOT_OK;
    /* write-1-to-clear: writing back what was read clears exactly those flags, a flag set meanwhile stays */
    if (Flags->Int1 != 0u && tcan_write(TCAN_INT_1, Flags->Int1) != E_OK) return E_NOT_OK;
    if (Flags->Int2 != 0u && tcan_write(TCAN_INT_2, Flags->Int2) != E_OK) return E_NOT_OK;
    if (Flags->Int3 != 0u && tcan_write(TCAN_INT_3, Flags->Int3) != E_OK) return E_NOT_OK;
    return E_OK;
}

Std_ReturnType BoardUp_Sleep(void)
{
    uint8_t v;
    if (s_cfg == NULL_PTR) return E_NOT_OK;
    /* 1. every flag is write-1-to-clear: FFh clears all of INT_1, INT_2 and INT_3 */
    if (tcan_write(TCAN_INT_1, 0xFFu) != E_OK || tcan_write(TCAN_INT_2, 0xFFu) != E_OK || tcan_write(TCAN_INT_3, 0xFFu) != E_OK) return E_NOT_OK;
    /* 2. VCC1 off in Sleep, the other bits as they are */
    if (tcan_read(TCAN_VREG_CONFIG1, &v) != E_OK ||
        tcan_write(TCAN_VREG_CONFIG1, (uint8_t)((v & ~TCAN_VCC1_CFG) | TCAN_VCC1_NOT_SLEEP)) != E_OK) return E_NOT_OK;
    /* 3. request Sleep (MODE_SEL = 00b), the other bits as they are */
    if (tcan_read(TCAN_SBC_CONFIG, &v) != E_OK || tcan_write(TCAN_SBC_CONFIG, (uint8_t)(v & ~TCAN_MODE_SEL)) != E_OK) return E_NOT_OK;
    /* 4. a chip that refused Sleep still reads Standby or Normal */
    if (tcan_read(TCAN_SBC_CONFIG, &v) != E_OK || (v & TCAN_MODE_SEL) != 0u) return E_NOT_OK;
    return E_OK;
}

BoardUp_WakeReasonType BoardUp_WakeReason(void)
{
    uint8_t i1, i2;
    BoardUp_WakeReasonType r = BOARDUP_WAKE_NONE;
    if (s_cfg == NULL_PTR || tcan_read(TCAN_INT_1, &i1) != E_OK || tcan_read(TCAN_INT_2, &i2) != E_OK) return BOARDUP_WAKE_NONE;
    if ((i1 & TCAN_INT1_CANINT) != 0u) r = BOARDUP_WAKE_CAN;
    else if ((i1 & TCAN_INT1_LWU) != 0u) r = BOARDUP_WAKE_LOCAL;
    else if ((i2 & TCAN_INT2_PWRON) != 0u) r = BOARDUP_WAKE_POWER_ON;
    /* write-1-to-clear: writing back what was read clears exactly those flags */
    if (i1 != 0u && tcan_write(TCAN_INT_1, i1) != E_OK) return BOARDUP_WAKE_NONE;
    if (i2 != 0u && tcan_write(TCAN_INT_2, i2) != E_OK) return BOARDUP_WAKE_NONE;
    return r;
}

/* CURR_SRC_CTRL_x: CIS 0000 (control signal forced to 0) with MODE = 1 gives control signal 1, so SEL's first source is on */
static uint16 digital_input_setup(uint8 sel, uint8 cv)
{
    return (uint16)((0u << 11) | (0u << 9) | ((uint16)cv << 6) | (3u << 4) | ((uint16)sel << 1) | 1u);   /* CTR 00b: Uth1 */
}

Std_ReturnType BoardUp_ReadSwitch(uint8 Chip, uint8 Io, boolean ToBat, boolean *Closed)
{
    uint16 v;
    if (s_cfg == NULL_PTR || Closed == NULL_PTR || Chip >= BOARDUP_CHIP_COUNT || Io < 1u || Io > 15u) return E_NOT_OK;
    /* to BAT: open must read low, so pull the pin down (SEL 100b); to GND: open must read high, so pull it up to VPRE (SEL 001b) */
    if (l_write(Chip, L_CURR_SRC_CTRL(Io), digital_input_setup(ToBat ? 4u : 1u, 1u)) != E_OK) return E_NOT_OK;
    if (l_read(Chip, L_DIG_IN_STAT, &v) != E_OK) return E_NOT_OK;
    *Closed = (boolean)((((v >> (Io - 1u)) & 1u) != 0u) == (ToBat != FALSE));
    return E_OK;
}

/* a single conversion: start it, wait for ADC_RUN to clear, read SC_RESULT */
static Std_ReturnType convert(uint8 chip, uint8 io, uint8 pupDiv, boolean volt, uint16 *result)
{
    uint16 conf = (uint16)(L_SC_ADC_RUN | ((uint16)io << 3) | ((uint16)pupDiv << 1) | (volt ? L_SC_VOLT : 0u));
    uint16 v = 0u;
    uint8 polls;
    if (l_write(chip, L_SC_CONF, conf) != E_OK) return E_NOT_OK;
    for (polls = 0u; polls < L_CONV_POLLS; polls++) {
        s_cfg->DelayUs(L_CONV_POLL_US);
        if (l_read(chip, L_SC_CONF, &v) != E_OK) return E_NOT_OK;
        if ((v & L_SC_ADC_RUN) == 0u) return l_read(chip, L_SC_RESULT, result);
    }
    return E_NOT_OK;
}

Std_ReturnType BoardUp_ReadPot(uint8 Chip, uint8 Io, uint16 *Millivolt)
{
    uint16 r;
    if (s_cfg == NULL_PTR || Millivolt == NULL_PTR || Chip >= BOARDUP_CHIP_COUNT || Io < 1u || Io > 12u) return E_NOT_OK;
    if (convert(Chip, Io, 0u, TRUE, &r) != E_OK || (r & L_NEW_RESULT) == 0u) return E_NOT_OK;
    *Millivolt = (uint16)(((uint32)(r & 0x0FFFu) * 5000u + 2048u) / 4096u);   /* 12 bits over the 5 V full scale */
    return E_OK;
}

Std_ReturnType BoardUp_ReadNtc(uint8 Chip, uint8 Io, uint32 *Ohm)
{
    static const uint16 rr[3] = { 470u, 9000u, 50000u };   /* RR1..RR3, PUP_DIV 01b..11b */
    uint8 k;
    if (s_cfg == NULL_PTR || Ohm == NULL_PTR || Chip >= BOARDUP_CHIP_COUNT || Io < 1u || Io > 12u) return E_NOT_OK;
    /* CT_PU1 = 1 (200 us >= 50 us), CT_PU2 = 3 (600 us, above the 400 us maximum of Table 23), CT_PU3 = 9 (1800 us): the settling times of Table 23 */
    if (l_write(Chip, L_ADC_TIMING, (uint16)((9u << 8) | (3u << 4) | 1u)) != E_OK) return E_NOT_OK;
    for (k = 0u; k < 3u; k++) {
        uint16 r;
        if (convert(Chip, Io, (uint8)(k + 1u), FALSE, &r) != E_OK) return E_NOT_OK;
        r &= 0x7FFFu;
        if (r >= 8u * 2048u && k < 2u) continue;                      /* RPD > 8 x RRx (or saturated): the next, larger pull-up */
        if (r == 0u || r == 0x7FFFu) return E_NOT_OK;                 /* 0: no new result; 7FFFh: nothing pulls the pin to GND */
        *Ohm = (uint32)(((uint64)r * rr[k] + 1024u) / 2048u);
        return E_OK;
    }
    return E_NOT_OK;
}
