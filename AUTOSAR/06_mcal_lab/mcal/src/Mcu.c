/* Mcu.c - MCU driver, generic part. YOUR CODE (exercise step 3).
 * Calls Mcu_Hw_StartPll / Mcu_Hw_PllLocked / Mcu_Hw_SwitchToPll in <flavour>/Mcu_Hw.c.
 * Report errors with Det_ReportError(MCU_MODULE_ID, MCU_INSTANCE_ID, <MCU_SID_...>, <MCU_E_...>).
 * Reference: SWS MCU Driver R4.4, chapter 8. */
#include "Mcal_Hw.h"
#include "Det.h"

/* TODO step 3: state: the configuration pointer, and the clock setting passed to Mcu_InitClock */

void Mcu_Lab_Reset(void)
{
    /* TODO step 3: forget the configuration and the clock setting */
}

void Mcu_Init(const Mcu_ConfigType *ConfigPtr)
{
    /* TODO step 3: NULL_PTR -> MCU_E_PARAM_CONFIG; otherwise store it */
    (void)ConfigPtr;
}

Std_ReturnType Mcu_InitClock(Mcu_ClockType ClockSetting)
{
    /* TODO step 3: not initialised -> MCU_E_UNINIT; ClockSetting >= ClockSettingCount -> MCU_E_PARAM_CLOCK
     * (both return E_NOT_OK); otherwise remember the setting, Mcu_Hw_StartPll(setting), return E_OK */
    (void)ClockSetting;
    return E_NOT_OK;
}

Mcu_PllStatusType Mcu_GetPllStatus(void)
{
    /* TODO step 3: not initialised -> MCU_E_UNINIT and MCU_PLL_STATUS_UNDEFINED;
     * otherwise MCU_PLL_LOCKED or MCU_PLL_UNLOCKED from Mcu_Hw_PllLocked() */
    return MCU_PLL_STATUS_UNDEFINED;
}

Std_ReturnType Mcu_DistributePllClock(void)
{
    /* TODO step 3: not initialised -> MCU_E_UNINIT; no Mcu_InitClock yet or PLL not locked ->
     * MCU_E_PLL_NOT_LOCKED (both return E_NOT_OK and change nothing);
     * otherwise Mcu_Hw_SwitchToPll(setting) and return E_OK */
    return E_NOT_OK;
}
