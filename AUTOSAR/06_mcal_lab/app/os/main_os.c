/* main_os.c - the application on the OS (integration lab, I1–I4). Provided. EcuM_Init (ecum/EcuM.h) starts the drivers in the
 * order of the EcuM configuration's init lists (step 23), then StartOS runs the tasks of the Os configuration; the RTE start
 * (Rte_Start: the Gpt 10 ms channel starts sampling, its interrupt writes the shared Sample) belongs after StartOS.
 * Flags as app/main.c: --events, --pace <x>, --max-ms <n>, --detlog <file>. */
#include "Board_Cfg.h"
#include "Bench_Cfg.h"
#include "vmcu.h"
#include "DetLog_Lab.h"
#include "Port.h"
#include "Mcu.h"
#include "Gpt.h"
#include "Spi.h"
#include "DoorLock.h"
#include "Comms.h"
#include "Os.h"
#include "Os_Cfg.h"
#include "Runnables.h"
#include "EcuM.h"
#include "Modes.h"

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

/* the lab's RTE start (I4): starts the RTE's periodic source outside the OS, the Gpt 10 ms sampling channel. EcuM runs it as the
 * item Rte.Start; AUTOSAR starts the RTE once the OS runs (BswM, from the init task) */
Std_ReturnType Rte_Start(void)
{
    Gpt_EnableNotification(GptConf_GptChannelConfiguration_Task10ms);
    Gpt_StartTimer(GptConf_GptChannelConfiguration_Task10ms, GptConf_TickFrequency_Task10ms / 100u);   /* 10 ms */
    return E_OK;
}

int main(int argc, char **argv)
{
    Vmcu_SetBoard(Board_Items, Board_Count);
    Vmcu_SetSpiBench(BENCH_CONFIG);
    DetLog_Lab_Attach();
    Vmcu_Start(argc, argv);
    do {   /* a reset or a power cycle ends StartOS; Vmcu_Reboot() boots the MCU again (see app/main.c) */
        DetLog_Lab_Boot();
        Port_Lab_Reset();
        Mcu_Lab_Reset();
        Gpt_Lab_Reset();
        Spi_Lab_Reset();
        Os_Lab_Reset();
        Runnables_Declare();
        Modes_Init();
        EcuM_Init();   /* the init lists of the EcuM configuration, then StartOS; an item that fails gives a warning, the start goes on */
    } while (Vmcu_Reboot());
    DetLog_Lab_Finish(argc, argv);
    return Vmcu_Finish();
}
