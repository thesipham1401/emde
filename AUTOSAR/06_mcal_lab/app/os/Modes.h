/* Modes.h - the application's side of the modes (integration lab, I6). Provided.
 *
 * Two mode requesters call BswM_RequestMode every 10 ms (BswM arbitrates every request, even one that repeats the mode):
 *
 *   requester OS_APP_BSWM_KL15 (1)   the ignition, KL15: Dio channel Kl15 (P00.8, the board's Kl15Switch), debounced 3 samples
 *                                    (30 ms) as the door switch: 0 OFF, 1 ON. From RE_DoorLock_10ms. A configuration without a Dio
 *                                    channel Kl15 has no ignition input: the requester then always says ON
 *   requester OS_APP_BSWM_COMMS (2)  the Comms items: 0 RUNNING, 1 STOPPED (Comms_IsStopped: stopped and no SPI sequence in
 *                                    flight). From RE_Comms_10ms
 *
 * The BswM configuration (module BswM, step 24) gives each requester a BswMGenericRequest with its BswMModeRequesterId and
 * BswMRequestedModeMax 1. The user callouts BswM can call: BswM_Lab_Comms_Start and BswM_Lab_Comms_Stop (bswm/BswM.h). */
#ifndef MODES_H
#define MODES_H

#include "Std_Types.h"

#define OS_APP_BSWM_KL15     1u
#define OS_APP_KL15_OFF      0u
#define OS_APP_KL15_ON       1u
#define OS_APP_BSWM_COMMS    2u
#define OS_APP_COMMS_RUNNING 0u
#define OS_APP_COMMS_STOPPED 1u

void Modes_Init(void);           /* EcuM's start-up (with Runnables_Declare): the KL15 debounce starts from its first sample */
void Modes_Kl15Request(void);    /* RE_DoorLock_10ms */
void Modes_CommsRequest(void);   /* RE_Comms_10ms */

#endif /* MODES_H */
