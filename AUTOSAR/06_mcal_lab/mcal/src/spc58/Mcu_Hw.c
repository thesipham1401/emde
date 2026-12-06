/* spc58/Mcu_Hw.c - MCU driver, SPC58 part. YOUR CODE (exercise step 3; step 6 if you start on AURIX).
 * Registers (vmcu/spc58/regs.h, lab layout bit positions):
 *   PLLDIG_PLL0DV: PREDIV, MFD, RFDPHI; fPHI = 40 MHz * MFD / (PREDIV * RFDPHI); PLL0SR.LOCK after 50 us
 *   MC_CGM_SC_DC0: DE, DIV (divide by DIV + 1) -> fPER, the PIT clock
 *   MC_ME: DRUN_MC.SYSCLK selects the clock; a mode change applies it:
 *          MCTL = DRUN | key 0x5AF0, then MCTL = DRUN | key 0xA50F; GS.S_MTRANS is 1 while it runs (10 us) */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Mcu_Hw_StartPll(const Mcu_ClockSettingConfigType *cs)
{
    /* TODO step 3: write PREDIV, MFD and RFDPHI (cs->Prediv, cs->Mfd, cs->Rfdphi) to PLLDIG->PLL0DV */
    (void)cs;
}

boolean Mcu_Hw_PllLocked(void)
{
    /* TODO step 3: TRUE when PLLDIG_PLL0SR.LOCK is 1 */
    return FALSE;
}

void Mcu_Hw_SwitchToPll(const Mcu_ClockSettingConfigType *cs)
{
    /* TODO step 3:
     * 1. MC_CGM->SC_DC0 = DE | (cs->PerDiv - 1) in DIV
     * 2. MC_ME->DRUN_MC = MC_ME_SYSCLK_PLL_PHI
     * 3. the two MCTL writes (target mode DRUN, key then inverted key)
     * 4. wait while MC_ME->GS has S_MTRANS set (every register read advances virtual time) */
    (void)cs;
}
