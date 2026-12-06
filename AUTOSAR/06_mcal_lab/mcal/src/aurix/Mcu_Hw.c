/* aurix/Mcu_Hw.c - MCU driver, AURIX part. YOUR CODE (exercise step 3; step 6 if you start on SPC58).
 * SCU registers (vmcu/aurix/regs.h, lab layout bit positions):
 *   SYSPLLCON0: NDIV, PDIV, PLLPWD    SYSPLLCON1: K2DIV    SYSPLLSTAT: PLOCK    CCUCON0: STMDIV, CLKSEL
 *   fPLL = 20 MHz * (NDIV+1) / ((PDIV+1) * (K2DIV+1)); PLOCK is set 50 us after SYSPLLCON0 is written. */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Mcu_Hw_StartPll(const Mcu_ClockSettingConfigType *cs)
{
    /* TODO step 3: write K2DIV (cs->K2div) to SYSPLLCON1, then NDIV, PDIV and PLLPWD to SYSPLLCON0 */
    (void)cs;
}

boolean Mcu_Hw_PllLocked(void)
{
    /* TODO step 3: TRUE when SYSPLLSTAT.PLOCK is 1 */
    return FALSE;
}

void Mcu_Hw_SwitchToPll(const Mcu_ClockSettingConfigType *cs)
{
    /* TODO step 3: one CCUCON0 write: CLKSEL = 1 (PLL0) and STMDIV = cs->StmDiv */
    (void)cs;
}
