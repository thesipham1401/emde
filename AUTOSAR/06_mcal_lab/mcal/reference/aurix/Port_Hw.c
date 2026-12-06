/* aurix/Port_Hw.c - Port driver, AURIX part (reference): Pn_OMR for the level, Pn_IOCRx.PCy for the pad */
#include "Mcal_Hw.h"
#include "vmcu.h"

static void write_pc(uint16 pinId, uint32 pc)
{
    Vmcu_PortRegs *port = Vmcu_AurixPort(VMCU_PIN_PORT(pinId));
    uint8 idx = VMCU_PIN_INDEX(pinId);
    VMCU_MODIFY32(port->IOCR[PORT_IOCR_INDEX(idx)], PORT_IOCR_PC_MASK(idx), pc << PORT_IOCR_PC_SHIFT(idx));
}

void Port_Hw_InitPin(const Port_PinConfigType *pin)
{
    Vmcu_PortRegs *port = Vmcu_AurixPort(VMCU_PIN_PORT(pin->Pin));
    uint8 idx = VMCU_PIN_INDEX(pin->Pin);
    /* the level first: the pin must not glitch when its output driver turns on */
    VMCU_WRITE32(port->OMR, pin->Level == STD_HIGH ? PORT_OMR_PS(idx) : PORT_OMR_PCL(idx));
    write_pc(pin->Pin, pin->InitReg);
}

void Port_Hw_Apply(const Port_PinConfigType *pin, Port_PinDirectionType dir, Port_PinModeType mode)
{
    uint32 pc;
    if (dir == PORT_PIN_OUT) {
        pc = PORT_PC_OUTPUT | (pin->OpenDrain ? PORT_PC_OPENDRAIN : 0u) | ((uint32)mode & PORT_PC_ALT_MASK);
    } else {
        pc = pin->Pull == PORT_PULL_UP ? PORT_PC_INPUT_PULLUP
           : pin->Pull == PORT_PULL_DOWN ? PORT_PC_INPUT_PULLDOWN : PORT_PC_INPUT_NOPULL;
    }
    write_pc(pin->Pin, pc);
}
