/* spc58/Mcu_Hw.c - MCU driver, SPC58 part (reference): PLLDIG, MC_CGM divider, MC_ME mode change */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Mcu_Hw_StartPll(const Mcu_ClockSettingConfigType *cs)
{
    VMCU_WRITE32(PLLDIG->PLL0DV, ((uint32)cs->Prediv << PLLDIG_PLL0DV_PREDIV_SHIFT) |
                                 ((uint32)cs->Mfd << PLLDIG_PLL0DV_MFD_SHIFT) |
                                 ((uint32)cs->Rfdphi << PLLDIG_PLL0DV_RFDPHI_SHIFT));
}

boolean Mcu_Hw_PllLocked(void)
{
    return (VMCU_READ32(PLLDIG->PLL0SR) & PLLDIG_PLL0SR_LOCK) != 0u ? TRUE : FALSE;
}

void Mcu_Hw_SwitchToPll(const Mcu_ClockSettingConfigType *cs)
{
    const uint32 drun = MC_ME_MODE_DRUN << MC_ME_MCTL_TARGET_MODE_SHIFT;
    VMCU_WRITE32(MC_CGM->SC_DC0, MC_CGM_DC_DE | ((uint32)(cs->PerDiv - 1u) << MC_CGM_DC_DIV_SHIFT));
    VMCU_WRITE32(MC_ME->DRUN_MC, MC_ME_SYSCLK_PLL_PHI);
    /* a mode change (DRUN -> DRUN) applies the new DRUN configuration: key, then inverted key */
    VMCU_WRITE32(MC_ME->MCTL, drun | MC_ME_MCTL_KEY);
    VMCU_WRITE32(MC_ME->MCTL, drun | MC_ME_MCTL_INVKEY);
    while ((VMCU_READ32(MC_ME->GS) & MC_ME_GS_S_MTRANS) != 0u) {
        /* the transition takes 10 us; every register read advances virtual time */
    }
}
