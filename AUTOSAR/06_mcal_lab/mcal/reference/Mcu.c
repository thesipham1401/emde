/* Mcu.c - MCU driver, generic part (reference). Registers are touched only in <flavour>/Mcu_Hw.c. */
#include "Mcal_Hw.h"
#include "Det.h"

static const Mcu_ConfigType             *s_cfg;
static const Mcu_ClockSettingConfigType *s_clock;   /* setting passed to Mcu_InitClock */

static void report(uint8 sid, uint8 err)
{
    (void)Det_ReportError(MCU_MODULE_ID, MCU_INSTANCE_ID, sid, err);
}

void Mcu_Lab_Reset(void)
{
    s_cfg = NULL_PTR;
    s_clock = NULL_PTR;
}

void Mcu_Init(const Mcu_ConfigType *ConfigPtr)
{
    if (ConfigPtr == NULL_PTR) { report(MCU_SID_INIT, MCU_E_PARAM_CONFIG); return; }
    s_cfg = ConfigPtr;
    s_clock = NULL_PTR;
}

Std_ReturnType Mcu_InitClock(Mcu_ClockType ClockSetting)
{
    if (s_cfg == NULL_PTR) { report(MCU_SID_INIT_CLOCK, MCU_E_UNINIT); return E_NOT_OK; }
    if (ClockSetting >= s_cfg->ClockSettingCount) { report(MCU_SID_INIT_CLOCK, MCU_E_PARAM_CLOCK); return E_NOT_OK; }
    s_clock = &s_cfg->ClockSettings[ClockSetting];
    Mcu_Hw_StartPll(s_clock);
    return E_OK;
}

Mcu_PllStatusType Mcu_GetPllStatus(void)
{
    if (s_cfg == NULL_PTR) { report(MCU_SID_GET_PLL_STATUS, MCU_E_UNINIT); return MCU_PLL_STATUS_UNDEFINED; }
    return Mcu_Hw_PllLocked() ? MCU_PLL_LOCKED : MCU_PLL_UNLOCKED;
}

Std_ReturnType Mcu_DistributePllClock(void)
{
    if (s_cfg == NULL_PTR) { report(MCU_SID_DISTRIBUTE_PLL_CLOCK, MCU_E_UNINIT); return E_NOT_OK; }
    if (s_clock == NULL_PTR || !Mcu_Hw_PllLocked()) {
        report(MCU_SID_DISTRIBUTE_PLL_CLOCK, MCU_E_PLL_NOT_LOCKED);
        return E_NOT_OK;
    }
    Mcu_Hw_SwitchToPll(s_clock);
    return E_OK;
}
