/* App.c - start-up sequence of the door-lock application.
 * Uses only MCAL APIs and generated configuration symbols: the same file runs on both chips. */
#include "App.h"
#include "DoorLock.h"
#include "Mcu.h"
#include "Port.h"
#include "Gpt.h"
#include "vmcu.h"
#include "Bench_Cfg.h"
#include "Comms.h"

#define APP_PLL_LOCK_POLLS 100000u   /* about 1 ms of virtual time; the PLL needs about 50 us */

void App_Init(void)
{
    Mcu_Init(&Mcu_Config);
    (void)Mcu_InitClock(McuConf_McuClockSettingConfig_Main);
    {   /* bounded wait: a PLL that never locks must not block start-up forever */
        uint32_t polls = 0u;
        while (Mcu_GetPllStatus() == MCU_PLL_UNLOCKED && polls < APP_PLL_LOCK_POLLS) {
            polls++;
        }
        if (Mcu_GetPllStatus() == MCU_PLL_UNLOCKED) {
            Vmcu_Warn("PLL did not lock after %u polls: Mcu_GetPllStatus() still reports MCU_PLL_UNLOCKED; "
                      "continuing without Mcu_DistributePllClock (check Mcu_Hw_PllLocked and Mcu_Hw_InitClock)", (unsigned)polls);
        } else {
            (void)Mcu_DistributePllClock();
        }
    }
    Port_Init(&Port_Config);
    DoorLock_Init();
    Gpt_Init(&Gpt_Config);
    Gpt_EnableNotification(GptConf_GptChannelConfiguration_Task10ms);
    Gpt_StartTimer(GptConf_GptChannelConfiguration_Task10ms, GptConf_TickFrequency_Task10ms / 100u);   /* 10 ms */
}

void App_Gpt10msNotification(void)
{
    DoorLock_MainFunction();
#if BENCH_HAS_SPI   /* SPC58 has no SPI driver (R3b-2) */
    Comms_MainFunction();   /* only starts the due SPI sequences: it never waits, so the notification stays short */
#endif
}
