/* EcuM.h - the lab's ECU state manager, start-up only (integration lab, I4). Provided.
 *
 * AUTOSAR EcuM starts the ECU in two halves around StartOS:
 *
 *   EcuM_Init (main_os.c)    runs EcuMDriverInitListZero, then EcuMDriverInitListOne, then StartOS; it returns only when the
 *                            run ends or the MCU resets
 *   EcuM_StartupTwo          runs the lab's EcuMLabDriverInitListTwo: what must run once the OS is up (the RTE start). In AUTOSAR
 *                            BswM does this from its start-up rules; the lab calls it from an autostart task (OsTaskAutostart)
 *
 * Which init functions run in which list, and in which order, is the integrator's choice: the EcuM module of
 * config/aurix/Mcal.arxml (the generator writes os/EcuM_Cfg.c). ListZero runs before EcuM selects the post-build configuration,
 * so it takes no init function with a configuration pointer. Without an EcuM module the generator writes the lab's default
 * order (everything in ListOne) and EcuM reports configured 0 (step 23 fails).
 *
 * Every item emits one event {"type":"ecum","t","list","item","ns","ok"}; EcuM_Init first emits {"type":"ecumMeta","configured",
 * "lists"} (tools/timing.py checks the order, step 23). I6: EcuM_StartupTwo hands over to BswM (bswm/BswM.h), and BswM's action
 * BswMEcuMGoDownHaltPoll shuts the ECU down through EcuM_GoDownHaltPoll. */
#ifndef ECUM_H
#define ECUM_H

#include "Std_Types.h"

typedef Std_ReturnType (*EcuM_LabInitFnType)(void);

typedef struct {
    const char        *Name;    /* "<EcuMModuleID>.<EcuMModuleService>", e.g. "Port.Init" */
    EcuM_LabInitFnType Init;    /* calls the driver's init function with its configuration (EcuMModuleParameter) */
} EcuM_LabDriverInitItemType;

typedef struct {
    const EcuM_LabDriverInitItemType *Items;
    uint8                             Count;
} EcuM_LabDriverInitListType;

typedef struct {
    boolean                    Configured;   /* FALSE: no EcuM module, the lab's default order */
    EcuM_LabDriverInitListType ListZero;
    EcuM_LabDriverInitListType ListOne;
    EcuM_LabDriverInitListType ListTwo;      /* EcuMLabDriverInitListTwo: after StartOS, from EcuM_StartupTwo */
} EcuM_ConfigType;

extern const EcuM_ConfigType EcuM_Config;   /* os/EcuM_Cfg.c (generated) */

void EcuM_Init(void);
void EcuM_StartupTwo(void);   /* also BswM_Init, then BswM_EcuM_CurrentState(ECUM_STATE_RUN) (I6) */

/* I6, BswM's action BswMEcuMGoDownHaltPoll: the shutdown. ShutdownOS, then the lab's one shutdown target, OFF: BoardUp_Sleep, the
 * TCAN2451 cuts VCC1 and the MCU loses its supply (a CAN wake-up powers it again: a new start-up). On a real ECU the call does not
 * return; in the lab it returns E_NOT_OK, with a warning, when the TCAN2451 refused Sleep: the OS is then down and the ECU powered,
 * doing nothing. Emits {"type":"ecumDown"}. */
Std_ReturnType EcuM_GoDownHaltPoll(uint16 Caller);

/* the init functions EcuM can call: one per EcuMModuleID.EcuMModuleService the generator knows (tools/gen_config.py ECUM_ITEMS) */
Std_ReturnType EcuM_Lab_Det_Init(void);                /* Det.Init: the lab's Det clears its log (DetSpy_Reset) */
Std_ReturnType EcuM_Lab_Mcu_Init(void);                /* Mcu.Init: Mcu_Init(&Mcu_Config) */
Std_ReturnType EcuM_Lab_Mcu_InitClock(void);           /* Mcu.InitClock: Mcu_InitClock(McuConf_McuClockSettingConfig_Main) */
Std_ReturnType EcuM_Lab_Mcu_WaitPllLocked(void);       /* Mcu.WaitPllLocked: polls Mcu_GetPllStatus until LOCKED (about 1 ms) */
Std_ReturnType EcuM_Lab_Mcu_DistributePllClock(void);  /* Mcu.DistributePllClock */
Std_ReturnType EcuM_Lab_Port_Init(void);               /* Port.Init: Port_Init(&Port_Config) */
Std_ReturnType EcuM_Lab_Gpt_Init(void);                /* Gpt.Init: Gpt_Init(&Gpt_Config) */
Std_ReturnType EcuM_Lab_Spi_Init(void);                /* Spi.Init: Spi_Init(&Spi_Config) */
Std_ReturnType EcuM_Lab_DoorLock_Init(void);           /* DoorLock.Init */
Std_ReturnType EcuM_Lab_Comms_Init(void);              /* Comms.Init: brings the board's SPI chips up (BoardUp_Init) */
Std_ReturnType EcuM_Lab_Rte_Start(void);               /* Rte.Start: Rte_Start (app/os/Runnables.h) */

#endif /* ECUM_H */
