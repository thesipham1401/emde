/* Gpt.c - GPT driver, generic part. YOUR CODE (exercise step 4).
 * Keeps per-channel state and calls the Gpt_Hw_* functions in <flavour>/Gpt_Hw.c.
 * Report errors with Det_ReportError(GPT_MODULE_ID, GPT_INSTANCE_ID, <GPT_SID_...>, <GPT_E_...>).
 * Reference: SWS GPT Driver R4.4, chapter 7 (channel states) and chapter 8. */
#include "Mcal_Hw.h"
#include "Det.h"
#include "vmcu.h"   /* lab: only for the dashboard's gpt event (Vmcu_Emitf, Vmcu_Now) */

/* TODO step 4: state. The configuration pointer, and per channel (up to 4):
 * - its state: initialised (never started), running, stopped or expired (one-shot only)
 * - the target value passed to Gpt_StartTimer
 * - the elapsed time captured when it was stopped
 * - whether its notification is enabled */

void Gpt_Lab_Reset(void)
{
    /* TODO step 4: forget the configuration */
}

void Gpt_Init(const Gpt_ConfigType *ConfigPtr)
{
    /* TODO step 4: already initialised -> GPT_E_ALREADY_INITIALIZED; NULL_PTR -> GPT_E_INIT_FAILED;
     * otherwise every channel: initialised state, notification off; Gpt_Hw_Init(ConfigPtr); store it */
    (void)ConfigPtr;
}

void Gpt_StartTimer(Gpt_ChannelType Channel, Gpt_ValueType Value)
{
    /* TODO step 4: GPT_E_UNINIT; Channel >= ChannelCount -> GPT_E_PARAM_CHANNEL; running -> GPT_E_BUSY;
     * Value == 0 or above TickValueMax -> GPT_E_PARAM_VALUE; then state running, Gpt_Hw_Start */
    (void)Channel;
    (void)Value;
}

void Gpt_StopTimer(Gpt_ChannelType Channel)
{
    /* TODO step 4: UNINIT / PARAM_CHANNEL checks; not running -> no error, no action;
     * otherwise capture Gpt_Hw_Elapsed, Gpt_Hw_Stop, state stopped */
    (void)Channel;
}

Gpt_ValueType Gpt_GetTimeElapsed(Gpt_ChannelType Channel)
{
    /* TODO step 4: UNINIT / PARAM_CHANNEL checks (return 0); running: Gpt_Hw_Elapsed;
     * stopped: the captured value; expired: the target; never started: 0 */
    (void)Channel;
    return 0u;
}

Gpt_ValueType Gpt_GetTimeRemaining(Gpt_ChannelType Channel)
{
    /* TODO step 4: UNINIT / PARAM_CHANNEL checks (return 0); running: target - elapsed;
     * stopped: target - captured; expired or never started: 0 */
    (void)Channel;
    return 0u;
}

void Gpt_EnableNotification(Gpt_ChannelType Channel)
{
    /* TODO step 4: UNINIT / PARAM_CHANNEL checks; no Notification configured -> GPT_E_PARAM_CHANNEL;
     * otherwise enable */
    (void)Channel;
}

void Gpt_DisableNotification(Gpt_ChannelType Channel)
{
    /* TODO step 4: same checks as Gpt_EnableNotification, then disable */
    (void)Channel;
}

void Gpt_Lab_Isr(uint8 hwChannel)
{
    /* TODO step 4: called from the Hw part's interrupt service routine. For the running channel that
     * uses hwChannel: Gpt_Hw_Expired(channel, target); a one-shot channel becomes expired; if its
     * notification is enabled, emit the dashboard event and call it:
     *   Vmcu_Emitf("{\"type\":\"gpt\",\"t\":%llu,\"channel\":%u,\"kind\":\"notification\"}",
     *              (unsigned long long)Vmcu_Now(), (unsigned)channelIndex);
     *   cfg->Notification(); */
    (void)hwChannel;
}
