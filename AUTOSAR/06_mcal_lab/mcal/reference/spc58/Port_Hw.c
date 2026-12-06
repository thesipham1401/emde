/* spc58/Port_Hw.c - Port driver, SPC58 part (reference): SIUL2_GPDO for the level, SIUL2_MSCR for the pad */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Port_Hw_InitPin(const Port_PinConfigType *pin)
{
    /* the level first: the pin must not glitch when its output buffer turns on */
    VMCU_WRITE8(SIUL2->GPDO[pin->Pin], pin->Level == STD_HIGH ? 1u : 0u);
    VMCU_WRITE32(SIUL2->MSCR[pin->Pin], pin->InitReg);
}

void Port_Hw_Apply(const Port_PinConfigType *pin, Port_PinDirectionType dir, Port_PinModeType mode)
{
    uint32 mscr = SIUL2_MSCR_IBE;   /* keep the input buffer on so the pad can be read back */
    if (pin->Pull == PORT_PULL_UP) mscr |= SIUL2_MSCR_PUE | SIUL2_MSCR_PUS;
    else if (pin->Pull == PORT_PULL_DOWN) mscr |= SIUL2_MSCR_PUE;
    if (dir == PORT_PIN_OUT) {
        mscr |= SIUL2_MSCR_OBE | ((uint32)mode & SIUL2_MSCR_SSS_MASK) << SIUL2_MSCR_SSS_SHIFT;
        if (pin->OpenDrain) mscr |= SIUL2_MSCR_ODE;
    }
    VMCU_WRITE32(SIUL2->MSCR[pin->Pin], mscr);
}
