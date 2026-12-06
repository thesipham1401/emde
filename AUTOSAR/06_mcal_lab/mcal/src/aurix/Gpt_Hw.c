/* aurix/Gpt_Hw.c - GPT driver, AURIX part. YOUR CODE (exercise step 4; step 6 if you start on SPC58).
 * Hardware channel h = STM(h / 2) compare (h % 2): 0 STM0_CMP0, 1 STM0_CMP1, 2 STM1_CMP0, 3 STM1_CMP1.
 * The STM counts up for ever (TIM0). A channel is a compare value CMPx plus an interrupt:
 *   CMCON: MSIZEx must be 31 and MSTARTx 0 (compare all 32 bits)
 *   ICR: CMPxEN enables the compare interrupt, CMPxIR is its flag; ISCR: CMPxIRR clears the flag
 *   SRC->STMSR[stm][cmp]: SRE must be 1 for the interrupt to reach the CPU
 * A compare matches ONCE: a continuous channel moves CMPx forward by one period in its interrupt.
 * Install one ISR per used hardware channel with Irq_Install(IRQ_STM0_SR0 + h, isr); each ISR
 * calls Gpt_Lab_Isr(h). */
#include "Mcal_Hw.h"
#include "vmcu.h"

/* TODO step 4: per hardware channel, the TIM0 value at which the current period started */

void Gpt_Hw_Init(const Gpt_ConfigType *cfg)
{
    /* TODO step 4: for every configured channel: CMCON fields, CMPxEN off, SRE on, Irq_Install */
    (void)cfg;
}

void Gpt_Hw_Start(const Gpt_ChannelConfigType *ch, Gpt_ValueType value)
{
    /* TODO step 4: start = TIM0; CMPx = start + value; clear CMPxIR (ISCR); set CMPxEN */
    (void)ch;
    (void)value;
}

void Gpt_Hw_Stop(const Gpt_ChannelConfigType *ch)
{
    /* TODO step 4: clear CMPxEN */
    (void)ch;
}

Gpt_ValueType Gpt_Hw_Elapsed(const Gpt_ChannelConfigType *ch)
{
    /* TODO step 4: TIM0 - start (unsigned subtraction handles the wrap) */
    (void)ch;
    return 0u;
}

void Gpt_Hw_Expired(const Gpt_ChannelConfigType *ch, Gpt_ValueType value)
{
    /* TODO step 4: clear CMPxIR. Continuous: start += value, CMPx = start + value (add to the old
     * start, not to TIM0, or every period gets longer by the interrupt latency). One-shot: clear CMPxEN. */
    (void)ch;
    (void)value;
}
