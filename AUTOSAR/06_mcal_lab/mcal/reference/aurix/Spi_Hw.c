/* aurix/Spi_Hw.c - SPI driver, AURIX part (reference): QSPI0 as master.
 * A frame is one BACON entry (length, bit order, CS, delays, LAST) followed by its data in DATAENTRY.
 * ECONz holds the baud fields and the clock mode of the device on CS z. */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Spi_Hw_Init(const Spi_ConfigType *cfg)
{
    uint32 ssoc = 0u;
    uint8 i;
    VMCU_WRITE32(QSPI0->PISEL, cfg->MisoSelect & QSPI_PISEL_MRIS_MASK);
    for (i = 0u; i < cfg->DeviceCount; i++) {
        const Spi_ExternalDeviceConfigType *d = &cfg->Devices[i];
        /* CPH = 1 latches on the leading edge: that is SPI CPHA 0 */
        VMCU_WRITE32(QSPI0->ECON[d->CsId], d->HwTiming | (d->Cpha == 0u ? QSPI_ECON_CPH : 0u) | (d->Cpol != 0u ? QSPI_ECON_CPOL : 0u));
        if (d->CsEnabled) ssoc |= QSPI_SSOC_OEN(d->CsId);
        if (d->CsActiveHigh) ssoc |= QSPI_SSOC_AOL(d->CsId);
    }
    VMCU_WRITE32(QSPI0->SSOC, ssoc);
    VMCU_WRITE32(QSPI0->GLOBALCON, QSPI_GLOBALCON_EN | ((uint32)cfg->TimeQuantum << QSPI_GLOBALCON_TQ_SHIFT));   /* MS = 0: master */
}

void Spi_Hw_DeInit(void)
{
    VMCU_WRITE32(QSPI0->GLOBALCON, 0u);
    VMCU_WRITE32(QSPI0->SSOC, 0u);
    VMCU_WRITE32(QSPI0->PISEL, 0u);
}

void Spi_Hw_StartFrame(const Spi_ExternalDeviceConfigType *dev, const Spi_ChannelConfigType *ch,
                       Spi_DataBufferType data, boolean last)
{
    uint32 bacon = dev->HwDelays | ((uint32)(ch->DataWidth - 1u) << QSPI_BACON_DL_SHIFT) |
                   ((uint32)dev->CsId << QSPI_BACON_CS_SHIFT) | (ch->LsbFirst ? 0u : QSPI_BACON_MSB) |
                   (last ? QSPI_BACON_LAST : 0u);
    VMCU_WRITE32(QSPI0->BACONENTRY, bacon);
    VMCU_WRITE32(QSPI0->DATAENTRY, data);
}

boolean Spi_Hw_FrameDone(Spi_DataBufferType *rx)
{
    uint32 status = VMCU_READ32(QSPI0->STATUS);
    if (((status >> QSPI_STATUS_RXFIFOLEVEL_SHIFT) & QSPI_STATUS_LEVEL_MASK) == 0u) return FALSE;
    *rx = VMCU_READ32(QSPI0->RXEXIT);
    VMCU_WRITE32(QSPI0->FLAGSCLEAR, QSPI_STATUS_TXF | QSPI_STATUS_RXF | QSPI_STATUS_PT1F);
    return TRUE;
}
