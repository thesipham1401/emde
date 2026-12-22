/* EcuM.c - the lab's ECU state manager, start-up only (integration lab, I4; see EcuM.h). Provided. */
#include <stdio.h>
#include "EcuM.h"
#include "vmcu.h"
#include "Det.h"
#include "Mcu.h"
#include "Port.h"
#include "Gpt.h"
#include "Spi.h"
#include "DoorLock.h"
#include "Comms.h"
#include "Os.h"
#include "Os_Cfg.h"
#include "Runnables.h"
#include "BswM.h"
#include "BoardUp.h"

#define PLL_LOCK_POLLS 100000u   /* about 1 ms of virtual time; the PLL needs about 50 us */

static boolean s_twoDone;

static void emit_list(char *buf, size_t size, size_t *n, const char *name, const EcuM_LabDriverInitListType *l)
{
    uint8 i;
    int k = snprintf(buf + *n, size - *n, "%s\"%s\":[", *n > 1u ? "," : "", name);
    if (k < 0 || (size_t)k >= size - *n) return;
    *n += (size_t)k;
    for (i = 0u; i < l->Count; i++) {
        k = snprintf(buf + *n, size - *n, "%s\"%s\"", i ? "," : "", l->Items[i].Name);
        if (k < 0 || (size_t)k >= size - *n) return;
        *n += (size_t)k;
    }
    if (*n + 1u < size) { buf[(*n)++] = ']'; buf[*n] = '\0'; }
}

static void run_list(const char *name, const EcuM_LabDriverInitListType *l)
{
    uint8 i;
    for (i = 0u; i < l->Count; i++) {
        uint64_t t0 = Vmcu_Now();
        Std_ReturnType r = l->Items[i].Init();
        Vmcu_Emitf("{\"type\":\"ecum\",\"t\":%llu,\"list\":\"%s\",\"item\":\"%s\",\"ns\":%llu,\"ok\":%d}", (unsigned long long)t0, name,
                   l->Items[i].Name, (unsigned long long)(Vmcu_Now() - t0), r == E_OK ? 1 : 0);
        if (r != E_OK) Vmcu_Warn("EcuM: %s (EcuMDriverInitList%s) returned E_NOT_OK", l->Items[i].Name, name);
    }
}

void EcuM_Init(void)
{
    char lists[512];
    size_t n = 0u;
    s_twoDone = FALSE;
    BswM_Deinit();   /* a reboot: BswM starts again in EcuM_StartupTwo */
    lists[n++] = '{'; lists[n] = '\0';
    emit_list(lists, sizeof lists, &n, "Zero", &EcuM_Config.ListZero);
    emit_list(lists, sizeof lists, &n, "One", &EcuM_Config.ListOne);
    emit_list(lists, sizeof lists, &n, "Two", &EcuM_Config.ListTwo);
    Vmcu_Emitf("{\"type\":\"ecumMeta\",\"t\":%llu,\"configured\":%d,\"lists\":%s}}", (unsigned long long)Vmcu_Now(),
               EcuM_Config.Configured ? 1 : 0, lists);
    run_list("Zero", &EcuM_Config.ListZero);
    /* here AUTOSAR EcuM selects the post-build configuration (EcuM_DeterminePbConfiguration): the lab has one */
    run_list("One", &EcuM_Config.ListOne);
    Os_Lab_UseConfig(&Os_Config);
    StartOS(OSDEFAULTAPPMODE);
}

void EcuM_StartupTwo(void)
{
    if (s_twoDone) {
        Vmcu_Warn("EcuM_StartupTwo called again: EcuMLabDriverInitListTwo runs once per start-up");
        return;
    }
    s_twoDone = TRUE;
    BswM_Init(&BswM_Config);   /* I6: AUTOSAR EcuM_StartupTwo initialises BswM, which takes over the modes from here */
    run_list("Two", &EcuM_Config.ListTwo);
    BswM_EcuM_CurrentState(ECUM_STATE_RUN);
}

Std_ReturnType EcuM_GoDownHaltPoll(uint16 Caller)
{
    Std_ReturnType r;
    Vmcu_Emitf("{\"type\":\"ecumDown\",\"t\":%llu,\"caller\":%u,\"target\":\"OFF\"}", (unsigned long long)Vmcu_Now(), (unsigned)Caller);
    ShutdownOS(E_OK);
    r = BoardUp_Sleep();   /* EcuM_AL_SwitchOff for the target OFF: the TCAN2451 cuts VCC1 */
    if (r != E_OK && Vmcu_Running())
        Vmcu_Warn("EcuM: the TCAN2451 did not go to Sleep (BoardUp_Sleep E_NOT_OK): the OS is down and the ECU stays powered, doing nothing");
    Os_Lab_Halt();   /* AUTOSAR's EcuM_GoDownHaltPoll does not return: the CPU is off, or halted with the OS down */
    return Vmcu_Running() ? E_NOT_OK : E_OK;
}

/* ---------------------------------------------------------------- the init functions */
Std_ReturnType EcuM_Lab_Det_Init(void) { DetSpy_Reset(); return E_OK; }
Std_ReturnType EcuM_Lab_Mcu_Init(void) { Mcu_Init(&Mcu_Config); return E_OK; }
Std_ReturnType EcuM_Lab_Mcu_InitClock(void) { return Mcu_InitClock(McuConf_McuClockSettingConfig_Main); }

Std_ReturnType EcuM_Lab_Mcu_WaitPllLocked(void)
{
    uint32 polls = 0u;
    while (Mcu_GetPllStatus() != MCU_PLL_LOCKED && polls < PLL_LOCK_POLLS) polls++;
    if (Mcu_GetPllStatus() != MCU_PLL_LOCKED) {
        Vmcu_Warn("EcuM: the PLL did not lock after %u polls (Mcu_GetPllStatus %d): did Mcu.InitClock run before?", (unsigned)polls,
                  (int)Mcu_GetPllStatus());
        return E_NOT_OK;
    }
    return E_OK;
}

Std_ReturnType EcuM_Lab_Mcu_DistributePllClock(void) { return Mcu_DistributePllClock(); }
Std_ReturnType EcuM_Lab_Port_Init(void) { Port_Init(&Port_Config); return E_OK; }
Std_ReturnType EcuM_Lab_Gpt_Init(void) { Gpt_Init(&Gpt_Config); return E_OK; }

Std_ReturnType EcuM_Lab_Spi_Init(void)
{
    Spi_Init(&Spi_Config);
    return Spi_GetStatus() == SPI_UNINIT ? E_NOT_OK : E_OK;
}

Std_ReturnType EcuM_Lab_DoorLock_Init(void) { DoorLock_Init(); return E_OK; }
Std_ReturnType EcuM_Lab_Comms_Init(void) { return Comms_Init(); }
Std_ReturnType EcuM_Lab_Rte_Start(void) { return Rte_Start(); }
