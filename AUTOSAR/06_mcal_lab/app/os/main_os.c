/* main_os.c - the application on the OS (integration lab, I1, I2): the drivers come up as in app/App.c, Comms brings the board
 * up, the Gpt 10 ms channel starts sampling (its interrupt writes the shared Sample), then StartOS runs the tasks of the Os
 * configuration. Flags as app/main.c: --events, --pace <x>, --max-ms <n>.
 * I4 replaces the start-up below with EcuM. */
#include "Board_Cfg.h"
#include "Bench_Cfg.h"
#include "vmcu.h"
#include "Port.h"
#include "Mcu.h"
#include "Gpt.h"
#include "Spi.h"
#include "DoorLock.h"
#include "Comms.h"
#include "Os.h"
#include "Os_Cfg.h"
#include "Runnables.h"

#define PLL_LOCK_POLLS 100000u   /* about 1 ms of virtual time; the PLL needs about 50 us */

/* the Gpt configuration names this notification (the door-lock application's 10 ms channel). The OS application's tasks get their
 * periods from the OS's alarms; the channel samples (I2): it runs in the Gpt interrupt, so it needs an OsIsr (STM0_SR0) */
void App_Gpt10msNotification(void) { Runnables_SampleIsr(); }

/* the OS calls it on a stack fault (I3): end the task that overflowed (its job is lost, the next activation runs again); in an
 * ISR the lab OS shuts down whatever the answer */
ProtectionReturnType ProtectionHook(StatusType FatalError)
{
    (void)FatalError;
    return PRO_TERMINATETASKISR;
}

static void drivers_init(void)
{
    uint32 polls = 0u;
    Mcu_Init(&Mcu_Config);
    (void)Mcu_InitClock(McuConf_McuClockSettingConfig_Main);
    while (Mcu_GetPllStatus() == MCU_PLL_UNLOCKED && polls < PLL_LOCK_POLLS) polls++;
    if (Mcu_GetPllStatus() == MCU_PLL_UNLOCKED) {
        Vmcu_Warn("PLL did not lock after %u polls: continuing without Mcu_DistributePllClock", (unsigned)polls);
    } else {
        (void)Mcu_DistributePllClock();
    }
    Port_Init(&Port_Config);
    DoorLock_Init();
    Gpt_Init(&Gpt_Config);
    Gpt_EnableNotification(GptConf_GptChannelConfiguration_Task10ms);
    Gpt_StartTimer(GptConf_GptChannelConfiguration_Task10ms, GptConf_TickFrequency_Task10ms / 100u);   /* 10 ms */
}

int main(int argc, char **argv)
{
    Vmcu_SetBoard(Board_Items, Board_Count);
    Vmcu_SetSpiBench(BENCH_CONFIG);
    Vmcu_Start(argc, argv);
    do {   /* a reset or a power cycle ends StartOS; Vmcu_Reboot() boots the MCU again (see app/main.c) */
        Port_Lab_Reset();
        Mcu_Lab_Reset();
        Gpt_Lab_Reset();
        Spi_Lab_Reset();
        Os_Lab_Reset();
        drivers_init();
        (void)Comms_Init();   /* E_NOT_OK: a warning says why; the runnables run, RE_Comms_10ms without traffic */
        Runnables_Declare();
        Os_Lab_UseConfig(&Os_Config);
        StartOS(OSDEFAULTAPPMODE);
    } while (Vmcu_Reboot());
    return Vmcu_Finish();
}
