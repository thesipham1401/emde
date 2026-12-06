/* App.c - start-up sequence of the door-lock application.
 * Uses only MCAL APIs and generated configuration symbols: the same file runs on both chips. */
#include "App.h"
#include "DoorLock.h"
#include "Mcu.h"
#include "Port.h"
#include "Gpt.h"

void App_Init(void)
{
    Mcu_Init(&Mcu_Config);
    (void)Mcu_InitClock(McuConf_McuClockSettingConfig_Main);
    while (Mcu_GetPllStatus() == MCU_PLL_UNLOCKED) {
        /* the PLL needs about 50 us to lock */
    }
    (void)Mcu_DistributePllClock();
    Port_Init(&Port_Config);
    DoorLock_Init();
    Gpt_Init(&Gpt_Config);
    Gpt_EnableNotification(GptConf_GptChannelConfiguration_Task10ms);
    Gpt_StartTimer(GptConf_GptChannelConfiguration_Task10ms, GptConf_TickFrequency_Task10ms / 100u);   /* 10 ms */
}

void App_Gpt10msNotification(void)
{
    DoorLock_MainFunction();
}
