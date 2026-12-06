/* Port.c - Port driver, generic part (reference). Registers are touched only in <flavour>/Port_Hw.c. */
#include "Mcal_Hw.h"
#include "Det.h"

#define PORT_LAB_MAX_PINS 64u

static const Port_ConfigType *s_cfg;
static Port_PinDirectionType  s_dir[PORT_LAB_MAX_PINS];
static Port_PinModeType       s_mode[PORT_LAB_MAX_PINS];

static void report(uint8 sid, uint8 err)
{
    (void)Det_ReportError(PORT_MODULE_ID, PORT_INSTANCE_ID, sid, err);
}

/* index of Pin in the configuration, or -1 */
static sint32 find_pin(Port_PinType Pin)
{
    uint16 i;
    for (i = 0u; i < s_cfg->PinCount; i++) {
        if (s_cfg->Pins[i].Pin == Pin) return (sint32)i;
    }
    return -1;
}

void Port_Lab_Reset(void)
{
    s_cfg = NULL_PTR;
}

void Port_Init(const Port_ConfigType *ConfigPtr)
{
    uint16 i;
    if (ConfigPtr == NULL_PTR || ConfigPtr->PinCount > PORT_LAB_MAX_PINS) {
        report(PORT_SID_INIT, PORT_E_INIT_FAILED);
        return;
    }
    for (i = 0u; i < ConfigPtr->PinCount; i++) {
        const Port_PinConfigType *pin = &ConfigPtr->Pins[i];
        Port_Hw_InitPin(pin);
        s_dir[i] = pin->Direction;
        s_mode[i] = pin->Mode;
    }
    s_cfg = ConfigPtr;
}

void Port_SetPinDirection(Port_PinType Pin, Port_PinDirectionType Direction)
{
    sint32 idx;
    if (s_cfg == NULL_PTR) { report(PORT_SID_SET_PIN_DIRECTION, PORT_E_UNINIT); return; }
    idx = find_pin(Pin);
    if (idx < 0) { report(PORT_SID_SET_PIN_DIRECTION, PORT_E_PARAM_PIN); return; }
    if (!s_cfg->Pins[idx].DirectionChangeable) { report(PORT_SID_SET_PIN_DIRECTION, PORT_E_DIRECTION_UNCHANGEABLE); return; }
    s_dir[idx] = Direction;
    Port_Hw_Apply(&s_cfg->Pins[idx], Direction, s_mode[idx]);
}

void Port_RefreshPortDirection(void)
{
    uint16 i;
    if (s_cfg == NULL_PTR) { report(PORT_SID_REFRESH_PORT_DIRECTION, PORT_E_UNINIT); return; }
    for (i = 0u; i < s_cfg->PinCount; i++) {
        const Port_PinConfigType *pin = &s_cfg->Pins[i];
        if (pin->DirectionChangeable) continue;   /* SWS_Port_00061: only pins whose direction is fixed */
        s_dir[i] = pin->Direction;
        Port_Hw_Apply(pin, pin->Direction, s_mode[i]);
    }
}

void Port_SetPinMode(Port_PinType Pin, Port_PinModeType Mode)
{
    sint32 idx;
    if (s_cfg == NULL_PTR) { report(PORT_SID_SET_PIN_MODE, PORT_E_UNINIT); return; }
    idx = find_pin(Pin);
    if (idx < 0) { report(PORT_SID_SET_PIN_MODE, PORT_E_PARAM_PIN); return; }
    if (!s_cfg->Pins[idx].ModeChangeable) { report(PORT_SID_SET_PIN_MODE, PORT_E_MODE_UNCHANGEABLE); return; }
    if (Mode > 15u || (s_cfg->Pins[idx].AllowedModes & (1u << Mode)) == 0u) {
        report(PORT_SID_SET_PIN_MODE, PORT_E_PARAM_INVALID_MODE);
        return;
    }
    s_mode[idx] = Mode;
    Port_Hw_Apply(&s_cfg->Pins[idx], s_dir[idx], Mode);
}
