/* spc58/Spi_Hw.c - SPI driver, SPC58 part (reference): DSPI_0 as master.
 * A frame is one PUSHR write: data, CS (PCS), which CTAR (CTAS), CONT to keep CS asserted.
 * CTAR holds the baud and delay fields plus the frame format, so it is written before each frame.
 * DSPI frames are 4..16 bits: wider data goes out as two frames in one CS window, the high part
 * (width - 16 bits, CTAR1) and the low 16 bits (CTAR0); LSB first sends the low part first. */
#include "Mcal_Hw.h"
#include "vmcu.h"

static uint8   s_parts;      /* frames the data in flight was split into: 1 or 2 */
static boolean s_lsbFirst;   /* its bit order: which part came first */

static uint32 ctar(const Spi_ExternalDeviceConfigType *dev, const Spi_ChannelConfigType *ch, uint32 bits)
{
    return dev->HwTiming | ((bits - 1u) << DSPI_CTAR_FMSZ_SHIFT) | (dev->Cpol != 0u ? DSPI_CTAR_CPOL : 0u) |
           (dev->Cpha != 0u ? DSPI_CTAR_CPHA : 0u) | (ch->LsbFirst ? DSPI_CTAR_LSBFE : 0u);
}

void Spi_Hw_Init(const Spi_ConfigType *cfg)
{
    uint32 mcr = DSPI_MCR_MSTR | DSPI_MCR_CLR_TXF | DSPI_MCR_CLR_RXF;   /* MDIS = 0, HALT = 0: running */
    uint8 i;
    VMCU_WRITE32(SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN], cfg->MisoSelect & SIUL2_IMCR_SSS_MASK);
    for (i = 0u; i < cfg->DeviceCount; i++) {
        if (!cfg->Devices[i].CsActiveHigh) mcr |= DSPI_MCR_PCSIS(cfg->Devices[i].CsId);   /* inactive CS level high */
    }
    VMCU_WRITE32(DSPI_0->MCR, mcr);
}

void Spi_Hw_DeInit(void)
{
    VMCU_WRITE32(DSPI_0->MCR, DSPI_MCR_RESET);
    VMCU_WRITE32(SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN], 0u);
}

void Spi_Hw_StartFrame(const Spi_ExternalDeviceConfigType *dev, const Spi_ChannelConfigType *ch,
                       Spi_DataBufferType data, boolean last)
{
    uint32 pcs = dev->CsEnabled ? DSPI_PUSHR_PCS(dev->CsId) : 0u;
    uint32 cont = last ? 0u : DSPI_PUSHR_CONT;
    s_lsbFirst = ch->LsbFirst;
    /* CTAR is rewritten for every frame: allowed here because one frame is in flight at a time. A real DSPI
     * must not rewrite a CTARn while the module runs, and queued frames (milestone 3) need one CTAR per
     * device, selected by CTAS. */
    if (ch->DataWidth <= 16u) {
        s_parts = 1u;
        VMCU_WRITE32(DSPI_0->CTAR[0], ctar(dev, ch, ch->DataWidth));
        VMCU_WRITE32(DSPI_0->PUSHR, cont | pcs | (data & DSPI_PUSHR_TXDATA_MASK));
    } else {
        uint32 hiBits = ch->DataWidth - 16u;
        uint32 hi = (data >> 16) & ((1u << hiBits) - 1u), lo = data & 0xFFFFu;
        s_parts = 2u;
        VMCU_WRITE32(DSPI_0->CTAR[0], ctar(dev, ch, 16u));
        VMCU_WRITE32(DSPI_0->CTAR[1], ctar(dev, ch, hiBits));
        if (ch->LsbFirst) {
            VMCU_WRITE32(DSPI_0->PUSHR, DSPI_PUSHR_CONT | pcs | lo);
            VMCU_WRITE32(DSPI_0->PUSHR, cont | pcs | (1u << DSPI_PUSHR_CTAS_SHIFT) | hi);
        } else {
            VMCU_WRITE32(DSPI_0->PUSHR, DSPI_PUSHR_CONT | pcs | (1u << DSPI_PUSHR_CTAS_SHIFT) | hi);
            VMCU_WRITE32(DSPI_0->PUSHR, cont | pcs | lo);
        }
    }
}

boolean Spi_Hw_FrameDone(Spi_DataBufferType *rx)
{
    uint32 sr = VMCU_READ32(DSPI_0->SR), first, second;
    if (((sr >> DSPI_SR_RXCTR_SHIFT) & DSPI_SR_CTR_MASK) < s_parts) return FALSE;
    first = VMCU_READ32(DSPI_0->POPR);
    if (s_parts == 1u) {
        *rx = first;
    } else {
        second = VMCU_READ32(DSPI_0->POPR);
        *rx = s_lsbFirst ? ((second << 16) | first) : ((first << 16) | second);
    }
    VMCU_WRITE32(DSPI_0->SR, DSPI_SR_TCF | DSPI_SR_RFDF);
    return TRUE;
}
