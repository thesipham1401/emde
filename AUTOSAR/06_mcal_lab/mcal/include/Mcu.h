/* Mcu.h - AUTOSAR R4.4 MCU driver (lab subset: clock only). Module ID 101. */
#ifndef MCU_H
#define MCU_H

#include "Std_Types.h"

#define MCU_MODULE_ID 101u
#define MCU_INSTANCE_ID 0u

/* service IDs (SWS MCU, R4.4) */
#define MCU_SID_INIT                0x00u
#define MCU_SID_INIT_CLOCK          0x02u
#define MCU_SID_DISTRIBUTE_PLL_CLOCK 0x03u
#define MCU_SID_GET_PLL_STATUS      0x04u

/* development errors */
#define MCU_E_PARAM_CONFIG    0x0Au
#define MCU_E_PARAM_CLOCK     0x0Bu
#define MCU_E_PLL_NOT_LOCKED  0x0Eu
#define MCU_E_UNINIT          0x0Fu
#define MCU_E_PARAM_POINTER   0x10u

typedef uint8 Mcu_ClockType;   /* clock setting ID */

typedef enum {
    MCU_PLL_LOCKED = 0,
    MCU_PLL_UNLOCKED = 1,
    MCU_PLL_STATUS_UNDEFINED = 2
} Mcu_PllStatusType;

/* one clock setting; the divider values are computed by the generator (tools/gen_config.py) */
typedef struct {
    Mcu_ClockType ClockSettingId;
    uint32        SystemClockHz;   /* PLL output the setting produces */
    uint32        TimerClockHz;    /* fSTM (AURIX) or fPER (SPC58) after Mcu_DistributePllClock */
#if defined(VMCU_AURIX)
    uint8         Ndiv;            /* SYSPLLCON0.NDIV: multiply by Ndiv + 1 */
    uint8         Pdiv;            /* SYSPLLCON0.PDIV: divide by Pdiv + 1 */
    uint8         K2div;           /* SYSPLLCON1.K2DIV: divide by K2div + 1 */
    uint8         StmDiv;          /* CCUCON0.STMDIV: fSTM = fSOURCE / StmDiv */
#elif defined(VMCU_SPC58)
    uint8         Prediv;          /* PLL0DV.PREDIV: divide by Prediv */
    uint8         Mfd;             /* PLL0DV.MFD: multiply by Mfd */
    uint8         Rfdphi;          /* PLL0DV.RFDPHI: divide by Rfdphi */
    uint8         PerDiv;          /* fPER = fSYS / PerDiv; MC_CGM_SC_DC0.DIV holds PerDiv - 1 */
#endif
} Mcu_ClockSettingConfigType;

typedef struct {
    const Mcu_ClockSettingConfigType *ClockSettings;   /* index = ClockSettingId */
    uint8                             ClockSettingCount;
} Mcu_ConfigType;

#include "Mcu_Cfg.h"   /* generated: McuConf_McuClockSettingConfig_<Name> symbols */

void              Mcu_Init(const Mcu_ConfigType *ConfigPtr);
Std_ReturnType    Mcu_InitClock(Mcu_ClockType ClockSetting);
Std_ReturnType    Mcu_DistributePllClock(void);
Mcu_PllStatusType Mcu_GetPllStatus(void);

void Mcu_Lab_Reset(void);

#endif /* MCU_H */
