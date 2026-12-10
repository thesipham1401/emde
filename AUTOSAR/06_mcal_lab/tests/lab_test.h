/* lab_test.h - shared set-up for the MCAL test suites (uses the fixture configuration in tests/config/<flavour>) */
#ifndef LAB_TEST_H
#define LAB_TEST_H

#include "tlib.h"
#include "Board_Cfg.h"
#include "Port.h"
#include "Dio.h"
#include "Mcu.h"
#include "Gpt.h"
#ifdef VMCU_AURIX   /* SPC58 has no SPI driver (R3b-2) */
#include "Spi.h"
#endif

/* fixture board wired, registers at reset, every driver uninitialised */
static inline void Lab_Fresh(void)
{
    Vmcu_SetBoard(Board_Items, Board_Count);
    Vmcu_SetSpiBench(NULL);   /* no SPI bench unless a test registers one */
    Vmcu_Reset();
    Port_Lab_Reset();
    Mcu_Lab_Reset();
    Gpt_Lab_Reset();
#ifdef VMCU_AURIX
    Spi_Lab_Reset();   /* SPC58 has no SPI driver (R3b-2) */
#endif
}

/* runs virtual time up to an absolute time in milliseconds */
static inline void Lab_RunToMs(uint64_t ms)
{
    uint64_t t = ms * 1000000u;
    if (t > Vmcu_Now()) Vmcu_RunFor(t - Vmcu_Now());
}

#endif /* LAB_TEST_H */
