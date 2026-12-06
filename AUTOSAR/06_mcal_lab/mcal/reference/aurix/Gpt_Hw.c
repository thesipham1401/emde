/* aurix/Gpt_Hw.c - GPT driver, AURIX part (reference): STM compare registers.
 * Hardware channel h uses STM(h / 2), compare (h % 2). The STM counts up and never stops;
 * a channel is a compare value plus an interrupt enable. A compare matches once, so a
 * continuous channel moves CMPx forward by one period in its interrupt. */
#include "Mcal_Hw.h"
#include "vmcu.h"

static uint32 s_start[4];   /* TIM0 value at the start of the current period */

#define STM_OF(hw) (&Vmcu_AurixStm[(hw) / 2u])
#define CMP_OF(hw) ((hw) % 2u)

static void isr0(void) { Gpt_Lab_Isr(0u); }
static void isr1(void) { Gpt_Lab_Isr(1u); }
static void isr2(void) { Gpt_Lab_Isr(2u); }
static void isr3(void) { Gpt_Lab_Isr(3u); }
static const Vmcu_IsrType s_isr[4] = { isr0, isr1, isr2, isr3 };

void Gpt_Hw_Init(const Gpt_ConfigType *cfg)
{
    uint8 i;
    for (i = 0u; i < cfg->ChannelCount; i++) {
        uint8 hw = cfg->Channels[i].HwChannel;
        uint32 c = CMP_OF(hw);
        Vmcu_StmRegs *stm = STM_OF(hw);
        /* compare all 32 bits of TIM0: MSIZEx = 31, MSTARTx = 0 */
        VMCU_MODIFY32(stm->CMCON, (STM_CMCON_FIELD_MASK << STM_CMCON_MSIZE_SHIFT(c)) | (STM_CMCON_FIELD_MASK << STM_CMCON_MSTART_SHIFT(c)),
                      31u << STM_CMCON_MSIZE_SHIFT(c));
        VMCU_MODIFY32(stm->ICR, STM_ICR_CMPEN(c), 0u);
        VMCU_WRITE32(SRC->STMSR[hw / 2u][c], SRC_SRE);
        Irq_Install((Irq_SourceType)(IRQ_STM0_SR0 + hw), s_isr[hw]);
    }
}

void Gpt_Hw_Start(const Gpt_ChannelConfigType *ch, Gpt_ValueType value)
{
    uint8 hw = ch->HwChannel;
    uint32 c = CMP_OF(hw);
    Vmcu_StmRegs *stm = STM_OF(hw);
    s_start[hw] = VMCU_READ32(stm->TIM0);
    VMCU_WRITE32(stm->CMP[c], s_start[hw] + value);
    VMCU_WRITE32(stm->ISCR, STM_ISCR_CMPIRR(c));      /* drop a stale request flag */
    VMCU_MODIFY32(stm->ICR, 0u, STM_ICR_CMPEN(c));
}

void Gpt_Hw_Stop(const Gpt_ChannelConfigType *ch)
{
    VMCU_MODIFY32(STM_OF(ch->HwChannel)->ICR, STM_ICR_CMPEN(CMP_OF(ch->HwChannel)), 0u);
}

Gpt_ValueType Gpt_Hw_Elapsed(const Gpt_ChannelConfigType *ch)
{
    return VMCU_READ32(STM_OF(ch->HwChannel)->TIM0) - s_start[ch->HwChannel];
}

void Gpt_Hw_Expired(const Gpt_ChannelConfigType *ch, Gpt_ValueType value)
{
    uint8 hw = ch->HwChannel;
    uint32 c = CMP_OF(hw);
    Vmcu_StmRegs *stm = STM_OF(hw);
    VMCU_WRITE32(stm->ISCR, STM_ISCR_CMPIRR(c));
    if (ch->Mode == GPT_CH_MODE_CONTINUOUS) {
        s_start[hw] += value;                             /* the period started at the match, not now */
        VMCU_WRITE32(stm->CMP[c], s_start[hw] + value);
    } else {
        VMCU_MODIFY32(stm->ICR, STM_ICR_CMPEN(c), 0u);
    }
}
