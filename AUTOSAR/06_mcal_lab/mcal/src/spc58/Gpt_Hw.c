/* spc58/Gpt_Hw.c - GPT driver, SPC58 part. YOUR CODE (exercise step 4; step 6 if you start on AURIX).
 * Hardware channel h = PIT channel h. PIT_MCR.MDIS = 1 after reset (module off).
 *   LDVAL: the period is LDVAL + 1 ticks. CVAL counts down from LDVAL and reloads by itself.
 *   TCTRL: TEN starts the channel, TIE enables its interrupt. TFLG.TIF: write 1 to clear.
 *   INTC->PSR[h]: priority; 0 means the interrupt never reaches the CPU.
 * Install one ISR per used hardware channel with Irq_Install(IRQ_PIT_CH0 + h, isr); each ISR
 * calls Gpt_Lab_Isr(h). */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Gpt_Hw_Init(const Gpt_ConfigType *cfg)
{
    /* TODO step 4: MCR = 0; for every configured channel: TCTRL = 0, PSR = 1, Irq_Install */
    (void)cfg;
}

void Gpt_Hw_Start(const Gpt_ChannelConfigType *ch, Gpt_ValueType value)
{
    /* TODO step 4: LDVAL = value - 1; clear TIF; TCTRL = TEN | TIE */
    (void)ch;
    (void)value;
}

void Gpt_Hw_Stop(const Gpt_ChannelConfigType *ch)
{
    /* TODO step 4: TCTRL = 0 */
    (void)ch;
}

Gpt_ValueType Gpt_Hw_Elapsed(const Gpt_ChannelConfigType *ch)
{
    /* TODO step 4: LDVAL - CVAL */
    (void)ch;
    return 0u;
}

void Gpt_Hw_Expired(const Gpt_ChannelConfigType *ch, Gpt_ValueType value)
{
    /* TODO step 4: clear TIF; a one-shot channel also clears TEN. Continuous needs nothing more:
     * the PIT reloads LDVAL by itself. */
    (void)ch;
    (void)value;
}
