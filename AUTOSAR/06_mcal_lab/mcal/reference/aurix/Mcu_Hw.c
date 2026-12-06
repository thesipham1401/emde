/* aurix/Mcu_Hw.c - MCU driver, AURIX part (reference): SCU SYSPLLCONx, SYSPLLSTAT, CCUCON0 */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Mcu_Hw_StartPll(const Mcu_ClockSettingConfigType *cs)
{
    VMCU_WRITE32(SCU->SYSPLLCON1, (uint32)cs->K2div << SCU_SYSPLLCON1_K2DIV_SHIFT);
    /* writing SYSPLLCON0 restarts the PLL: PLOCK goes to 0 and returns 50 us later */
    VMCU_WRITE32(SCU->SYSPLLCON0, ((uint32)cs->Ndiv << SCU_SYSPLLCON0_NDIV_SHIFT) |
                                  ((uint32)cs->Pdiv << SCU_SYSPLLCON0_PDIV_SHIFT) | SCU_SYSPLLCON0_PLLPWD);
}

boolean Mcu_Hw_PllLocked(void)
{
    return (VMCU_READ32(SCU->SYSPLLSTAT) & SCU_SYSPLLSTAT_PLOCK) != 0u ? TRUE : FALSE;
}

void Mcu_Hw_SwitchToPll(const Mcu_ClockSettingConfigType *cs)
{
    /* one write selects PLL0 as fSOURCE and sets the STM divider */
    VMCU_WRITE32(SCU->CCUCON0, (1u << SCU_CCUCON0_CLKSEL_SHIFT) | ((uint32)cs->StmDiv << SCU_CCUCON0_STMDIV_SHIFT));
}
