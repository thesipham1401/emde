/* legacy_chips.h - the LSBC and LEE25 lab chips, kept ONLY for tests/test_dspi_spc58.c.
 * The AURIX board has the real TCAN2451 and L9966; these two made-up chips were the DSPI test's wire partners.
 * They are not part of the vmcu core or of any variant set. They go with the DSPI model (R3b-2 task 3). */
#ifndef LEGACY_CHIPS_H
#define LEGACY_CHIPS_H

#include "spi_wire.h"

typedef struct {
    uint8_t  cpol, cpha;                 /* the SBC's SPI mode */
    uint8_t  frameBits;                  /* 16, or 24 with CRC */
    uint8_t  crc;                        /* 1: the last 8 bits are a CRC-8 over the first 16 */
    uint8_t  crcPoly, crcInit;
    uint8_t  devId;
    uint8_t  wdFailLimit;                /* watchdog fails until the SBC resets the ECU */
    uint32_t sclkMaxHz;
    uint32_t leadMinNs, trailMinNs, idleMinNs;
    uint32_t wdOpenUs, wdCloseUs;        /* a trigger must come inside [open, close] after the previous one */
} Vmcu_SbcParams;

typedef struct {
    uint8_t  addrBytes;                  /* 2 or 3 */
    uint16_t pageSize;
    uint32_t sizeBytes;
    uint32_t twcNs;                      /* write cycle time */
    uint32_t sclkMaxHz;
    uint32_t leadMinNs, trailMinNs, idleMinNs;
} Vmcu_EepromParams;

const SpiWire_Slave *DevEeprom_Init(const Vmcu_EepromParams *p);
const SpiWire_Slave *DevSbc_Init(const Vmcu_SbcParams *p);

/* test access to chip state */
uint8_t  DevEeprom_Peek(uint32_t addr);
void     DevEeprom_Poke(uint32_t addr, uint8_t v);
uint8_t  DevEeprom_Status(void);
uint8_t  DevSbc_Reg(uint8_t addr);
uint8_t  DevSbc_Crc8(uint8_t hi, uint8_t lo);

/* SBC register map */
#define SBC_REG_DEV_ID  0x00u
#define SBC_REG_MODE    0x01u
#define SBC_REG_WD_CFG  0x02u
#define SBC_REG_WD_TRIG 0x03u
#define SBC_REG_STATUS  0x04u
#define SBC_REG_RST_CNT 0x05u
#define SBC_MODE_INIT    0u
#define SBC_MODE_NORMAL  1u
#define SBC_MODE_STANDBY 2u
#define SBC_MODE_SLEEP   3u
#define SBC_WD_CFG_EN    0x01u
#define SBC_ST_SPIERR    0x01u
#define SBC_ST_CRCERR    0x02u
#define SBC_ST_WDFAIL    0x04u
#define SBC_ST_WAKE      0x08u

/* EEPROM commands and status */
#define EE_CMD_WRSR 0x01u
#define EE_CMD_WRITE 0x02u
#define EE_CMD_READ 0x03u
#define EE_CMD_WRDI 0x04u
#define EE_CMD_RDSR 0x05u
#define EE_CMD_WREN 0x06u
#define EE_ST_WIP 0x01u
#define EE_ST_WEL 0x02u
#define EE_ST_BP_SHIFT 2u
#define EE_ST_BP_MASK  0x0Cu

/* the DSPI test's fixture: SBC-A on CS0 (mode 1, 16 bits, no CRC), EE-A on CS1; call after every Vmcu_Reset */
void Legacy_Attach(const Vmcu_SbcParams *sbc, const Vmcu_EepromParams *ee);
extern const Vmcu_SbcParams Legacy_SbcA;
extern const Vmcu_EepromParams Legacy_EeA;

#endif
