/* Port.c - Port driver, generic part. YOUR CODE (exercise step 1).
 * This part checks parameters, reports DET errors and keeps state. It never touches registers:
 * it calls Port_Hw_InitPin / Port_Hw_Apply in <flavour>/Port_Hw.c (see mcal/include/Mcal_Hw.h).
 * Report errors with Det_ReportError(PORT_MODULE_ID, PORT_INSTANCE_ID, <PORT_SID_...>, <PORT_E_...>).
 * Reference: SWS Port Driver R4.4, chapter 8 (API) and 7.x (errors). */
#include "Mcal_Hw.h"
#include "Det.h"

/* TODO step 1: state. You need the configuration pointer (NULL_PTR = not initialised) and,
 * per configured pin, its current direction and mode. */

void Port_Lab_Reset(void)
{
    /* TODO step 1: forget the configuration pointer, so that every API reports PORT_E_UNINIT again */
}

void Port_Init(const Port_ConfigType *ConfigPtr)
{
    /* TODO step 1:
     * - ConfigPtr == NULL_PTR: report PORT_E_INIT_FAILED and return
     * - for every pin of ConfigPtr->Pins: Port_Hw_InitPin(pin), remember its Direction and Mode
     * - store ConfigPtr (the driver is now initialised) */
    (void)ConfigPtr;
}

void Port_SetPinDirection(Port_PinType Pin, Port_PinDirectionType Direction)
{
    /* TODO step 1, checks in this order:
     * - not initialised: PORT_E_UNINIT
     * - Pin not in the configuration: PORT_E_PARAM_PIN
     * - the pin's DirectionChangeable is FALSE: PORT_E_DIRECTION_UNCHANGEABLE
     * then remember the direction and call Port_Hw_Apply(pin, Direction, <its current mode>) */
    (void)Pin;
    (void)Direction;
}

void Port_RefreshPortDirection(void)
{
    /* TODO step 1:
     * - not initialised: PORT_E_UNINIT
     * - for every pin whose DirectionChangeable is FALSE: apply its configured Direction again
     *   (pins that may change direction are left alone) */
}

void Port_SetPinMode(Port_PinType Pin, Port_PinModeType Mode)
{
    /* TODO step 1, checks in this order:
     * - not initialised: PORT_E_UNINIT
     * - Pin not in the configuration: PORT_E_PARAM_PIN
     * - ModeChangeable is FALSE: PORT_E_MODE_UNCHANGEABLE
     * - bit Mode of AllowedModes is 0: PORT_E_PARAM_INVALID_MODE
     * then remember the mode and call Port_Hw_Apply(pin, <its current direction>, Mode) */
    (void)Pin;
    (void)Mode;
}
