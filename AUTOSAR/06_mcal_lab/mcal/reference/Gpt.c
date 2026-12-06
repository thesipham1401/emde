/* Gpt.c - GPT driver, generic part (reference). Registers are touched only in <flavour>/Gpt_Hw.c. */
#include "Mcal_Hw.h"
#include "Det.h"
#include "vmcu.h"   /* lab: only for the dashboard's gpt event (Vmcu_Emitf, Vmcu_Now) */

#define GPT_LAB_MAX_CHANNELS 4u

typedef enum { CH_INITIALIZED, CH_RUNNING, CH_STOPPED, CH_EXPIRED } Gpt_ChStateType;

typedef struct {
    Gpt_ChStateType state;
    Gpt_ValueType   target;          /* value passed to Gpt_StartTimer */
    Gpt_ValueType   stoppedElapsed;  /* elapsed time captured by Gpt_StopTimer */
    boolean         notify;          /* notification enabled */
} Gpt_ChRuntimeType;

static const Gpt_ConfigType *s_cfg;
static Gpt_ChRuntimeType     s_ch[GPT_LAB_MAX_CHANNELS];

static void report(uint8 sid, uint8 err)
{
    (void)Det_ReportError(GPT_MODULE_ID, GPT_INSTANCE_ID, sid, err);
}

/* common checks: initialised and a valid channel */
static boolean check(uint8 sid, Gpt_ChannelType ch)
{
    if (s_cfg == NULL_PTR) { report(sid, GPT_E_UNINIT); return FALSE; }
    if (ch >= s_cfg->ChannelCount) { report(sid, GPT_E_PARAM_CHANNEL); return FALSE; }
    return TRUE;
}

void Gpt_Lab_Reset(void)
{
    s_cfg = NULL_PTR;
}

void Gpt_Init(const Gpt_ConfigType *ConfigPtr)
{
    uint8 i;
    if (s_cfg != NULL_PTR) { report(GPT_SID_INIT, GPT_E_ALREADY_INITIALIZED); return; }
    if (ConfigPtr == NULL_PTR || ConfigPtr->ChannelCount > GPT_LAB_MAX_CHANNELS) {
        report(GPT_SID_INIT, GPT_E_INIT_FAILED);
        return;
    }
    for (i = 0u; i < GPT_LAB_MAX_CHANNELS; i++) {
        s_ch[i].state = CH_INITIALIZED;
        s_ch[i].target = 0u;
        s_ch[i].stoppedElapsed = 0u;
        s_ch[i].notify = FALSE;
    }
    Gpt_Hw_Init(ConfigPtr);
    s_cfg = ConfigPtr;
}

void Gpt_StartTimer(Gpt_ChannelType Channel, Gpt_ValueType Value)
{
    if (!check(GPT_SID_START_TIMER, Channel)) return;
    if (s_ch[Channel].state == CH_RUNNING) { report(GPT_SID_START_TIMER, GPT_E_BUSY); return; }
    if (Value == 0u || Value > s_cfg->Channels[Channel].TickValueMax) {
        report(GPT_SID_START_TIMER, GPT_E_PARAM_VALUE);
        return;
    }
    s_ch[Channel].target = Value;
    s_ch[Channel].state = CH_RUNNING;
    Gpt_Hw_Start(&s_cfg->Channels[Channel], Value);
}

void Gpt_StopTimer(Gpt_ChannelType Channel)
{
    if (!check(GPT_SID_STOP_TIMER, Channel)) return;
    if (s_ch[Channel].state != CH_RUNNING) return;   /* SWS_Gpt_00099: no error, no action */
    s_ch[Channel].stoppedElapsed = Gpt_Hw_Elapsed(&s_cfg->Channels[Channel]);
    Gpt_Hw_Stop(&s_cfg->Channels[Channel]);
    s_ch[Channel].state = CH_STOPPED;
}

Gpt_ValueType Gpt_GetTimeElapsed(Gpt_ChannelType Channel)
{
    if (!check(GPT_SID_GET_TIME_ELAPSED, Channel)) return 0u;
    switch (s_ch[Channel].state) {
    case CH_RUNNING: return Gpt_Hw_Elapsed(&s_cfg->Channels[Channel]);
    case CH_STOPPED: return s_ch[Channel].stoppedElapsed;
    case CH_EXPIRED: return s_ch[Channel].target;
    default:         return 0u;
    }
}

Gpt_ValueType Gpt_GetTimeRemaining(Gpt_ChannelType Channel)
{
    if (!check(GPT_SID_GET_TIME_REMAINING, Channel)) return 0u;
    switch (s_ch[Channel].state) {
    case CH_RUNNING: return s_ch[Channel].target - Gpt_Hw_Elapsed(&s_cfg->Channels[Channel]);
    case CH_STOPPED: return s_ch[Channel].target - s_ch[Channel].stoppedElapsed;
    default:         return 0u;
    }
}

void Gpt_EnableNotification(Gpt_ChannelType Channel)
{
    if (!check(GPT_SID_ENABLE_NOTIFICATION, Channel)) return;
    if (s_cfg->Channels[Channel].Notification == NULL_PTR) {
        report(GPT_SID_ENABLE_NOTIFICATION, GPT_E_PARAM_CHANNEL);
        return;
    }
    s_ch[Channel].notify = TRUE;
}

void Gpt_DisableNotification(Gpt_ChannelType Channel)
{
    if (!check(GPT_SID_DISABLE_NOTIFICATION, Channel)) return;
    if (s_cfg->Channels[Channel].Notification == NULL_PTR) {
        report(GPT_SID_DISABLE_NOTIFICATION, GPT_E_PARAM_CHANNEL);
        return;
    }
    s_ch[Channel].notify = FALSE;
}

/* called from the Hw part's interrupt service routines */
void Gpt_Lab_Isr(uint8 hwChannel)
{
    uint8 i;
    if (s_cfg == NULL_PTR) return;
    for (i = 0u; i < s_cfg->ChannelCount; i++) {
        const Gpt_ChannelConfigType *ch = &s_cfg->Channels[i];
        if (ch->HwChannel != hwChannel || s_ch[i].state != CH_RUNNING) continue;
        Gpt_Hw_Expired(ch, s_ch[i].target);
        if (ch->Mode == GPT_CH_MODE_ONESHOT) s_ch[i].state = CH_EXPIRED;
        if (s_ch[i].notify && ch->Notification != NULL_PTR) {
            Vmcu_Emitf("{\"type\":\"gpt\",\"t\":%llu,\"channel\":%u,\"kind\":\"notification\"}",
                       (unsigned long long)Vmcu_Now(), (unsigned)i);
            ch->Notification();
        }
    }
}
