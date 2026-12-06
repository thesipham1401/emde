/* aurix/Port_Hw.c - Port driver, AURIX part. YOUR CODE (exercise step 1; step 6 if you start on SPC58).
 * Registers (vmcu/aurix/regs.h): Pn_OMR sets/clears output latch bits, Pn_IOCR0/4/8/12 hold a
 * 5-bit PCx code per pin. Use Vmcu_AurixPort(VMCU_PIN_PORT(pin)) to find the port and
 * VMCU_PIN_INDEX(pin) for the pin number inside it. Access registers ONLY with VMCU_READ32,
 * VMCU_WRITE32 and VMCU_MODIFY32. */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Port_Hw_InitPin(const Port_PinConfigType *pin)
{
    /* TODO step 1:
     * 1. write the initial level through OMR: PORT_OMR_PS(i) for STD_HIGH, PORT_OMR_PCL(i) for STD_LOW
     *    (first, so the pin does not glitch when it becomes an output)
     * 2. write pin->InitReg (the PCx code the generator computed) into the pin's IOCR field:
     *    register IOCR[PORT_IOCR_INDEX(i)], mask PORT_IOCR_PC_MASK(i), shift PORT_IOCR_PC_SHIFT(i) */
    (void)pin;
}

void Port_Hw_Apply(const Port_PinConfigType *pin, Port_PinDirectionType dir, Port_PinModeType mode)
{
    /* TODO step 1: compute the PCx code and write it into the pin's IOCR field
     * - output: PORT_PC_OUTPUT | (PORT_PC_OPENDRAIN if pin->OpenDrain) | mode (0 = GPIO, 1..7 = ALTn)
     * - input:  PORT_PC_INPUT_PULLUP / _PULLDOWN / _NOPULL from pin->Pull */
    (void)pin;
    (void)dir;
    (void)mode;
}
