/* spc58/Port_Hw.c - Port driver, SPC58 part. YOUR CODE (exercise step 1; step 6 if you start on AURIX).
 * Registers (vmcu/spc58/regs.h): SIUL2_MSCR[pin] configures the pad (OBE, ODE, IBE, PUS, PUE, SSS),
 * SIUL2_GPDO[pin] is the output level (one byte per pin). The lab pin ID is the MSCR index.
 * Access registers ONLY with VMCU_WRITE32/VMCU_READ32 (MSCR) and VMCU_WRITE8/VMCU_READ8 (GPDO). */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Port_Hw_InitPin(const Port_PinConfigType *pin)
{
    /* TODO step 1:
     * 1. write the initial level to SIUL2->GPDO[pin->Pin] (1 for STD_HIGH, 0 for STD_LOW)
     *    (first, so the pin does not glitch when its output buffer turns on)
     * 2. write pin->InitReg (the MSCR value the generator computed) to SIUL2->MSCR[pin->Pin] */
    (void)pin;
}

void Port_Hw_Apply(const Port_PinConfigType *pin, Port_PinDirectionType dir, Port_PinModeType mode)
{
    /* TODO step 1: build the MSCR value and write it
     * - always SIUL2_MSCR_IBE (so Dio can read the pad back)
     * - pull: UP = PUE | PUS, DOWN = PUE, NONE = neither
     * - output: add SIUL2_MSCR_OBE, the mode in SSS (0 = GPIO), and SIUL2_MSCR_ODE if pin->OpenDrain */
    (void)pin;
    (void)dir;
    (void)mode;
}
