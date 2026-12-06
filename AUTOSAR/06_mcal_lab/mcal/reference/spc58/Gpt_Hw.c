/* spc58/Gpt_Hw.c - GPT driver, SPC58 part (reference): PIT channels.
 * Hardware channel h is PIT channel h. The PIT counts down from LDVAL and reloads by itself,
 * so a continuous channel needs nothing in its interrupt; a one-shot channel clears TEN. */
#include "Mcal_Hw.h"
#include "vmcu.h"

static void isr0(void) { Gpt_Lab_Isr(0u); }
static void isr1(void) { Gpt_Lab_Isr(1u); }
static void isr2(void) { Gpt_Lab_Isr(2u); }
static void isr3(void) { Gpt_Lab_Isr(3u); }
static const Vmcu_IsrType s_isr[4] = { isr0, isr1, isr2, isr3 };

void Gpt_Hw_Init(const Gpt_ConfigType *cfg)
{
    uint8 i;
    VMCU_WRITE32(PIT->MCR, 0u);   /* MDIS = 0: module clock on */
    for (i = 0u; i < cfg->ChannelCount; i++) {
        uint8 hw = cfg->Channels[i].HwChannel;
        VMCU_WRITE32(PIT->CH[hw].TCTRL, 0u);
        VMCU_WRITE32(INTC->PSR[hw], 1u);   /* priority > 0 enables the source */
        Irq_Install((Irq_SourceType)(IRQ_PIT_CH0 + hw), s_isr[hw]);
    }
}

void Gpt_Hw_Start(const Gpt_ChannelConfigType *ch, Gpt_ValueType value)
{
    uint8 hw = ch->HwChannel;
    VMCU_WRITE32(PIT->CH[hw].LDVAL, value - 1u);   /* period = LDVAL + 1 ticks */
    VMCU_WRITE32(PIT->CH[hw].TFLG, PIT_TFLG_TIF);   /* drop a stale flag */
    VMCU_WRITE32(PIT->CH[hw].TCTRL, PIT_TCTRL_TEN | PIT_TCTRL_TIE);
}

void Gpt_Hw_Stop(const Gpt_ChannelConfigType *ch)
{
    VMCU_WRITE32(PIT->CH[ch->HwChannel].TCTRL, 0u);
}

Gpt_ValueType Gpt_Hw_Elapsed(const Gpt_ChannelConfigType *ch)
{
    uint8 hw = ch->HwChannel;
    return VMCU_READ32(PIT->CH[hw].LDVAL) - VMCU_READ32(PIT->CH[hw].CVAL);
}

void Gpt_Hw_Expired(const Gpt_ChannelConfigType *ch, Gpt_ValueType value)
{
    uint8 hw = ch->HwChannel;
    (void)value;
    VMCU_WRITE32(PIT->CH[hw].TFLG, PIT_TFLG_TIF);   /* write 1 to clear */
    if (ch->Mode == GPT_CH_MODE_ONESHOT) VMCU_WRITE32(PIT->CH[hw].TCTRL, 0u);
}
