/* aurix/Spi_Hw.c - SPI driver, AURIX part (reference): QSPIn as master, n = cfg->Module (SpiLabModule).
 * A frame is one BACON entry (length, bit order, CS, delays, LAST) followed by its data in DATAENTRY.
 * ECONz holds the baud fields and the clock mode of the device on CS z (z = CsId & 7: CS8..CS15 share ECON0..ECON7).
 * Interrupt mode: a frame's reply entering the RX FIFO raises the module's RX request (GLOBALCON1.RXEN), which the node
 * SRC_QSPInRX (SRPN, SRE, TOS = CPU0) routes to the vector installed here. */
#include "Mcal_Hw.h"
#include "vmcu.h"

static Vmcu_QspiRegs *s_q = QSPI0;   /* the configured module, kept from Spi_Hw_Init for the calls without cfg */
static uint8          s_module;      /* its number n */
static uint8          s_prio;        /* SRPN of its RX request (SpiLabIrqPriority) */
static boolean        s_irqOn;       /* interrupt mode is on */

static void rx_isr(void)
{
    Spi_Lab_FrameIrq();
}

void Spi_Hw_Init(const Spi_ConfigType *cfg)
{
    uint32 ssoc = 0u;
    uint8 i;
    s_q = QSPI(cfg->Module);
    s_module = cfg->Module;
    s_prio = cfg->IrqPriority;
    s_irqOn = FALSE;
    VMCU_WRITE32(s_q->PISEL, cfg->MisoSelect & QSPI_PISEL_MRIS_MASK);
    for (i = 0u; i < cfg->DeviceCount; i++) {
        const Spi_ExternalDeviceConfigType *d = &cfg->Devices[i];
        /* CPH = 1 latches on the leading edge: that is SPI CPHA 0 */
        /* the unit has 8 ECON registers: line n (SLSOn, CS0..CS15) uses ECON[n & 7] */
        VMCU_WRITE32(s_q->ECON[d->CsId & 7u], d->HwTiming | (d->Cpha == 0u ? QSPI_ECON_CPH : 0u) | (d->Cpol != 0u ? QSPI_ECON_CPOL : 0u));
        if (d->CsEnabled) ssoc |= QSPI_SSOC_OEN(d->CsId);
        if (d->CsActiveHigh) ssoc |= QSPI_SSOC_AOL(d->CsId);
    }
    VMCU_WRITE32(s_q->SSOC, ssoc);
    VMCU_WRITE32(s_q->GLOBALCON, QSPI_GLOBALCON_EN | ((uint32)cfg->TimeQuantum << QSPI_GLOBALCON_TQ_SHIFT));   /* MS = 0: master */
}

void Spi_Hw_DeInit(void)
{
    if (s_irqOn) Spi_Hw_SetInterruptMode(FALSE);
    VMCU_WRITE32(s_q->GLOBALCON, 0u);
    VMCU_WRITE32(s_q->SSOC, 0u);
    VMCU_WRITE32(s_q->PISEL, 0u);
}

void Spi_Hw_StartFrame(const Spi_ExternalDeviceConfigType *dev, const Spi_ChannelConfigType *ch,
                       Spi_DataBufferType data, boolean last)
{
    uint32 bacon = dev->HwDelays | ((uint32)(ch->DataWidth - 1u) << QSPI_BACON_DL_SHIFT) |
                   ((uint32)dev->CsId << QSPI_BACON_CS_SHIFT) | (ch->LsbFirst ? 0u : QSPI_BACON_MSB) |
                   (last ? QSPI_BACON_LAST : 0u);
    VMCU_WRITE32(s_q->BACONENTRY, bacon);
    VMCU_WRITE32(s_q->DATAENTRY, data);
}

boolean Spi_Hw_FrameDone(Spi_DataBufferType *rx)
{
    uint32 status = VMCU_READ32(s_q->STATUS);
    if (((status >> QSPI_STATUS_RXFIFOLEVEL_SHIFT) & QSPI_STATUS_LEVEL_MASK) == 0u) return FALSE;
    *rx = VMCU_READ32(s_q->RXEXIT);
    VMCU_WRITE32(s_q->FLAGSCLEAR, QSPI_STATUS_TXF | QSPI_STATUS_RXF | QSPI_STATUS_PT1F);
    return TRUE;
}

void Spi_Hw_SetInterruptMode(boolean on)
{
    volatile uint32_t *node = &SRC->QSPISR[s_module][QSPI_SR_RX];
    if (on) {
        /* vector, node, peripheral: nothing can request before the vector is there */
        Irq_Install((Irq_SourceType)(IRQ_QSPI0_TX + 4u * s_module + QSPI_SR_RX), rx_isr);
        VMCU_WRITE32(*node, SRC_CLRR);   /* a stale request must not fire the moment SRE is set */
        VMCU_WRITE32(*node, (uint32)s_prio | SRC_SRE);   /* TOS = 0: CPU0 */
        VMCU_MODIFY32(s_q->GLOBALCON1, 0u, QSPI_GLOBALCON1_RXEN);
    } else {
        VMCU_MODIFY32(s_q->GLOBALCON1, QSPI_GLOBALCON1_RXEN, 0u);
        VMCU_WRITE32(*node, SRC_CLRR);   /* SRE, SRPN and TOS back to 0, request dropped */
    }
    s_irqOn = on;
}
