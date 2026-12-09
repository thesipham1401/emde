/* dev_l9966.h - vmcu-internal: the ST L9966 FlexInput IC (datasheet DS12459 Rev 10), up to three on the SPI wire.
 * Register addresses and fields used by the model and its tests; section numbers are the datasheet's. */
#ifndef DEV_L9966_H
#define DEV_L9966_H
#include "spi_wire.h"

#define DEVL9966_COUNT 3u

/* registers (section 16) */
#define L9966_REG_GEN_STATUS        0x01u
#define L9966_REG_DEV_V             0x02u
#define L9966_REG_HW_REV            0x03u
#define L9966_REG_DEV_ID            0x04u
#define L9966_REG_CURR_SRC_CTRL(x)  (0x20u + (x))   /* x = 1..15 */
#define L9966_REG_SWITCH_ROUTE      0x30u
#define L9966_REG_DWT_VOLT_SRC      0x31u
#define L9966_REG_DIG_IN_STAT_LTC   0x33u
#define L9966_REG_WAK_CONFIG        0x42u
#define L9966_REG_SOFT_RST_CMD      0x43u
#define L9966_REG_VRS               0x51u
#define L9966_REG_SQNCR_INT_MSK_FLG 0x80u
#define L9966_REG_SC_CONF           0x81u
#define L9966_REG_ADC_TIMING        0x82u
#define L9966_REG_SC_RESULT         0x83u
#define L9966_REG_SQNCR_CMD(x)      (0xC0u + (x))   /* x = 1..15 */
#define L9966_REG_SQNCR_CTRL        0xD0u
#define L9966_REG_SQNCR_RSLT_COPY   0xDFu
#define L9966_REG_DIG_IN_STAT       0xE0u
#define L9966_REG_SQNCR_RESULT(x)   (0xE0u + (x))   /* x = 1..15 */

/* GEN_STATUS (16.1) */
#define L9966_GEN_CFG_CHK_SHIFT     13u
#define L9966_GEN_WAK_UP_FLG        0x0004u

/* CURR_SRC_CTRL_x (16.5-16.8) */
#define L9966_CS_CIS_SHIFT          11u
#define L9966_CS_CTR_SHIFT          9u
#define L9966_CS_CV_SHIFT           6u
#define L9966_CS_CV_DW_SHIFT        4u
#define L9966_CS_SEL_SHIFT          1u
#define L9966_CS_MODE_INV           0x0001u
#define L9966_CTR_UTH1              0u
#define L9966_CTR_UTH2              1u
#define L9966_CTR_UTH3              2u
#define L9966_CTR_RATIO             3u
#define L9966_SEL_HIGHZ             0u      /* SEL: source when the control signal is 1 - when it is 0 */
#define L9966_SEL_PU_VPRE           1u      /* pull-up to VPRE - high-Z */
#define L9966_SEL_PU_5V             2u      /* pull-up to 5V_REF - high-Z */
#define L9966_SEL_PU_VVAR           3u      /* pull-up to VVAR - high-Z */
#define L9966_SEL_PD                4u      /* pull-down - high-Z */
#define L9966_SEL_PU_VPRE_PD        5u      /* pull-up to VPRE - pull-down */
#define L9966_SEL_PU_5V_PD          6u
#define L9966_SEL_PU_VVAR_PD        7u
/* SWITCH_ROUTE (16.9) */
#define L9966_SR_AUX_EVENCH         0x2000u
#define L9966_SR_AUX_ODDCH          0x1000u
/* WAK_CONFIG (16.17) */
#define L9966_WAK_PB_SHIFT          6u
/* SQNCR_INT_MSK_FLG (16.20) */
#define L9966_INT_SC                0x0001u /* flags, clear on read */
#define L9966_INT_EU1               0x0002u
#define L9966_INT_EU2               0x0004u
#define L9966_CFG_SC                0x0008u /* masks: 1 = no pulse on INT */
#define L9966_CFG_EU1               0x0010u
#define L9966_CFG_EU2               0x0020u
#define L9966_INT_EU1_CONF_SHIFT    6u      /* write-only */
#define L9966_INT_EU2_CONF_SHIFT    10u
/* SC_CONF (16.21); PUP_DIV and R_VOLT_MEAS_SELECT sit at the same place in SQNCR_CMD_x (16.24) */
#define L9966_SC_ADC_RUN            0x0100u
#define L9966_SC_MUX_SHIFT          3u
#define L9966_PUP_DIV_SHIFT         1u
#define L9966_R_VOLT                0x0001u /* 1: voltage (ADC1), 0: resistance (ADC2) */
#define L9966_NXT_PC_SHIFT          3u
#define L9966_MUX_DEBUG             0u      /* ADC_MUX codes; IO1..IO12 are 1..12 */
#define L9966_MUX_UBSW              13u
#define L9966_MUX_VI5V              14u
#define L9966_MUX_VIX               15u
#define L9966_MUX_IO13              16u     /* IO14 17, IO15 18 */
#define L9966_MUX_BG                19u
#define L9966_MUX_TJ                20u
/* ADC_TIMING (16.22) */
#define L9966_CT_AD_SHIFT           12u     /* 8 us steps */
#define L9966_CT_PU1_SHIFT          0u      /* 200 us steps */
#define L9966_CT_PU2_SHIFT          4u
#define L9966_CT_PU3_SHIFT          8u
/* SC_RESULT, SQNCR_RESULT_x (16.23, 16.28): ADC1 results */
#define L9966_NEW_RESULT            0x4000u
/* SQNCR_CTRL (16.25) */
#define L9966_EU1_EN                0x0001u
#define L9966_INIT_PC_EU1_SHIFT     1u
#define L9966_EU1_SYNC_EN           0x0040u
#define L9966_SYNC_COPY_EN          0x0080u
#define L9966_EU2_EN                0x0100u
#define L9966_INIT_PC_EU2_SHIFT     9u
#define L9966_EU2_SYNC_EN           0x4000u

/* operating modes (5.6); FAULT, SLEEP and POLLING are not modelled */
#define L9966_MODE_WAKE             0u
#define L9966_MODE_RST_ACTIVE       1u
#define L9966_MODE_INIT             2u
#define L9966_MODE_NORMAL           3u

/* what is connected to an IO pin (test hook until R3 wires the board) */
#define L9966_IO_OPEN               0u      /* nothing */
#define L9966_IO_VOLTAGE            1u      /* stiff voltage source, value in mV */
#define L9966_IO_RESISTOR           2u      /* resistor to GND, value in ohms */

/* SPI frame (13.4): instruction word without its parity bit */
#define L9966_INSTR(chipAddr, write, clkMon, reg) \
    ((uint16_t)(0x8000u | (((chipAddr) & 1u) << 14) | ((write) ? 0x2000u : 0u) | ((clkMon) ? 0x1000u : 0u) | ((uint16_t)(reg) << 4)))

const SpiWire_Slave *DevL9966_Init(uint8_t idx, int ctrlCfgHigh);   /* power-on: WAKE, POR reset values */
uint16_t DevL9966_Reg(uint8_t idx, uint8_t addr);   /* 15-bit content as a read returns it, no side effect; 7FFFh if unknown */
uint8_t  DevL9966_Mode(uint8_t idx);                /* L9966_MODE_... */
void     DevL9966_SetRst(uint8_t idx, int level);   /* RST pin */
void     DevL9966_SetIo(uint8_t idx, uint8_t io, uint8_t kind, uint32_t value);   /* io 1..15 */
uint16_t DevL9966_IoMv(uint8_t idx, uint8_t io);    /* pin voltage the model computes, mV */
uint32_t DevL9966_IoLoad(uint8_t idx, uint8_t io, uint8_t *kind);   /* tests: what DevL9966_SetIo wired to io (kind, value) */
void     DevL9966_SetSync(uint8_t idx, int level);  /* SYNC pin */
int      DevL9966_Int(uint8_t idx);                 /* INT pin: 1 idle, 0 during a 16 us pulse */

#endif /* DEV_L9966_H */
