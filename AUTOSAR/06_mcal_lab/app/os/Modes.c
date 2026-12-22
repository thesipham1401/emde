/* Modes.c - the application's side of the modes (integration lab, I6; see Modes.h). Provided. */
#include "Modes.h"
#include "BswM.h"
#include "Comms.h"
#include "Dio.h"

#define KL15_DEBOUNCE_SAMPLES 3u

static boolean s_kl15Known, s_kl15;
static uint8   s_kl15Count;

void Modes_Init(void)
{
    s_kl15Known = FALSE;
    s_kl15Count = 0u;
}

void Modes_Kl15Request(void)
{
#ifdef DioConf_DioChannel_Kl15
    boolean level = (boolean)(Dio_ReadChannel(DioConf_DioChannel_Kl15) == STD_HIGH);   /* the switch closes to VDD: ON */
    if (!s_kl15Known) { s_kl15 = level; s_kl15Known = TRUE; s_kl15Count = 0u; }        /* after a boot: the first sample counts */
    else if (level == s_kl15) s_kl15Count = 0u;
    else if (++s_kl15Count >= KL15_DEBOUNCE_SAMPLES) { s_kl15 = level; s_kl15Count = 0u; }
#else
    s_kl15 = TRUE;   /* no ignition input configured: always ON */
#endif
    BswM_RequestMode(OS_APP_BSWM_KL15, s_kl15 ? OS_APP_KL15_ON : OS_APP_KL15_OFF);
}

void Modes_CommsRequest(void)
{
    BswM_RequestMode(OS_APP_BSWM_COMMS, Comms_IsStopped() ? OS_APP_COMMS_STOPPED : OS_APP_COMMS_RUNNING);
}

Std_ReturnType BswM_Lab_Comms_Start(void) { Comms_Start(); return E_OK; }
Std_ReturnType BswM_Lab_Comms_Stop(void) { Comms_Stop(); return E_OK; }
