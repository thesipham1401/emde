/* spi_test.h - shared set-up for the SPI bench tests: a fixture bench and raw pin helpers.
 * Tests may write pad registers directly; drivers may not. */
#ifndef SPI_TEST_H
#define SPI_TEST_H

#include "tlib.h"
#include "spi_wire.h"

#if defined(VMCU_AURIX)
#define T_SCLK  VMCU_PIN_ID(15u, 3u)   /* P15.3 */
#define T_MOSI  VMCU_PIN_ID(15u, 5u)   /* P15.5 */
#define T_MISO  VMCU_PIN_ID(15u, 7u)   /* P15.7 */
#define T_CS0   VMCU_PIN_ID(15u, 2u)   /* P15.2 */
#define T_CS1   VMCU_PIN_ID(15u, 1u)   /* P15.1 */
#define T_CS12  VMCU_PIN_ID(15u, 4u)   /* P15.4: wire line 12, for the tests of the upper lines */
#define T_ALT   3u
#define T_ALT1  3u
#define T_MISO_SELECT 0u
#define T_CLOCK_HZ    100000000u   /* fQSPI 100 MHz */
#else
#define T_SCLK  VMCU_PIN_ID(1u, 2u)    /* PB2 */
#define T_MOSI  VMCU_PIN_ID(1u, 3u)    /* PB3 */
#define T_MISO  VMCU_PIN_ID(1u, 4u)    /* PB4 */
#define T_CS0   VMCU_PIN_ID(1u, 5u)    /* PB5 */
#define T_CS1   VMCU_PIN_ID(1u, 6u)    /* PB6 */
#define T_CS12  VMCU_PIN_ID(1u, 7u)    /* PB7: wire line 12, for the tests of the upper lines */
#define T_ALT   1u
#define T_ALT1  2u
#define T_MISO_SELECT 2u
#define T_CLOCK_HZ    16000000u    /* fPER 16 MHz */
#endif

/* the 16 CS line pins: lines 0 and 1 wired, the others VMCU_PIN_NONE (a 0 would be P00.0) */
#define T_NONE4 VMCU_PIN_NONE, VMCU_PIN_NONE, VMCU_PIN_NONE, VMCU_PIN_NONE
#define T_CS_PINS { T_CS0, T_CS1, T_NONE4, T_NONE4, T_NONE4, VMCU_PIN_NONE, VMCU_PIN_NONE }

/* SBC-A on CS0, EE-A on CS1, pull-up on MISO */
static const Vmcu_SpiBench SpiTest_Bench = {
    "SBC-A,EE-A,test",
    { T_SCLK, T_MOSI, T_MISO, T_CS_PINS, T_ALT, T_ALT, { T_ALT, T_ALT1 }, T_MISO_SELECT, VMCU_PULL_UP, T_CLOCK_HZ, 4u, 0u },
    { 0u, 1u, 16u, 0u, 0u, 0u, 0xA1u, 3u, 4000000u, 250u, 250u, 1000u, 10000u, 30000u },
    0u,
    { 2u, 32u, 8192u, 5000000u, 5000000u, 100u, 100u, 100u },
    1u,
    NULL,
};

#if defined(VMCU_AURIX)
static inline void SpiTest_Pc(uint16_t pin, uint32_t pc)
{
    Vmcu_PortRegs *p = Vmcu_AurixPort(VMCU_PIN_PORT(pin));
    uint8_t i = VMCU_PIN_INDEX(pin);
    VMCU_MODIFY32(p->IOCR[PORT_IOCR_INDEX(i)], PORT_IOCR_PC_MASK(i), pc << PORT_IOCR_PC_SHIFT(i));
}
static inline void SpiTest_PinFunction(uint16_t pin, uint8_t alt) { SpiTest_Pc(pin, PORT_PC_OUTPUT | alt); }
static inline void SpiTest_PinInput(uint16_t pin) { SpiTest_Pc(pin, PORT_PC_INPUT_NOPULL); }
static inline void SpiTest_PinGpioOut(uint16_t pin, int level)
{
    Vmcu_PortRegs *p = Vmcu_AurixPort(VMCU_PIN_PORT(pin));
    uint8_t i = VMCU_PIN_INDEX(pin);
    VMCU_WRITE32(p->OMR, level ? PORT_OMR_PS(i) : PORT_OMR_PCL(i));
    SpiTest_Pc(pin, PORT_PC_OUTPUT);
}
#else
static inline void SpiTest_PinFunction(uint16_t pin, uint8_t alt) { VMCU_WRITE32(SIUL2->MSCR[pin], SIUL2_MSCR_OBE | SIUL2_MSCR_IBE | alt); }
static inline void SpiTest_PinInput(uint16_t pin) { VMCU_WRITE32(SIUL2->MSCR[pin], SIUL2_MSCR_IBE); }
static inline void SpiTest_PinGpioOut(uint16_t pin, int level)
{
    VMCU_WRITE8(SIUL2->GPDO[pin], level ? 1u : 0u);
    VMCU_WRITE32(SIUL2->MSCR[pin], SIUL2_MSCR_OBE | SIUL2_MSCR_IBE);
}
#endif

/* every SPI pin in its function, MISO an input */
static inline void SpiTest_RoutePins(void)
{
    SpiTest_PinFunction(T_SCLK, T_ALT);
    SpiTest_PinFunction(T_MOSI, T_ALT);
    SpiTest_PinFunction(T_CS0, T_ALT);
    SpiTest_PinFunction(T_CS1, T_ALT1);
    SpiTest_PinInput(T_MISO);
}

/* the fixture bench, wired and at reset */
static inline void SpiTest_Fresh(void)
{
    Vmcu_SetBoard(NULL, 0u);
    Vmcu_SetSpiBench(&SpiTest_Bench);
    Vmcu_Reset();
}

#endif /* SPI_TEST_H */
