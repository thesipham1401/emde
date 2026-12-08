/* spc58/Spi_Hw.c - SPI driver, SPC58 part (reference): DSPI_0 as master.
 * A frame is one PUSHR write: data, CS (PCS), which CTAR (CTAS), CONT to keep CS asserted.
 * CTAR holds the baud and delay fields plus the frame format, so it is written before each frame.
 * DSPI frames are 4..16 bits: wider data goes out as two frames in one CS window, the high part
 * (width - 16 bits, CTAR1) and the low 16 bits (CTAR0); LSB first sends the low part first. */
#include "Mcal_Hw.h"
#include "vmcu.h"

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
    (void)dev;   /* step 10 */
    (void)ch;
    (void)data;
    (void)last;
}

boolean Spi_Hw_FrameDone(Spi_DataBufferType *rx)
{
    (void)rx;   /* step 10 */
    return FALSE;
}
