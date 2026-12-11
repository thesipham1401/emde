/* aurix/Spi_Hw.c - SPI driver, AURIX part (reference): QSPIn as master, n = cfg->Module (SpiLabModule).
 * A frame is one BACON entry (length, bit order, CS, delays, LAST) followed by its data in DATAENTRY.
 * ECONz holds the baud fields and the clock mode of the device on CS z (z = CsId & 7: CS8..CS15 share ECON0..ECON7).
 * Interrupt mode: a frame's reply entering the RX FIFO raises the module's RX request (GLOBALCON1.RXEN), which the node
 * SRC_QSPInRX (SRPN, SRE, TOS = CPU0) routes to the vector installed here.
 * DMA mode: both requests are routed to DMA channels (TOS = 1, SRPN = the channel). The TX channel moves {BACON, data} pairs
 * from a staging table into BACONENTRY / DATAENTRY (a circular destination of 8 bytes), the RX channel moves RXEXIT into a
 * reply table (a circular source of 4 bytes); the RX channel's end interrupt is the job's only CPU interrupt. The DMA needs
 * the GLOBAL address of the tables, not the local alias (uint32)&p would give on the CPU.
 * TOS = 1, SRPN = channel and the global address are TC3xx facts, unverified (no user manual in the repo; see MCU page §4). */
#include "Mcal_Hw.h"
#include "vmcu.h"

static Vmcu_QspiRegs *s_q = QSPI0;   /* the configured module, kept from Spi_Hw_Init for the calls without cfg */
static uint8          s_module;      /* its number n */
static uint8          s_prio;        /* SRPN of its RX request (SpiLabIrqPriority) */
static boolean        s_irqOn;       /* interrupt mode is on */
static boolean        s_dmaOn;       /* DMA mode is on */
static uint8          s_dmaTx, s_dmaRx;   /* the configured DMA channels (SpiLabDmaTxChannel / SpiLabDmaRxChannel) */
static uint16         s_dmaFrames;   /* frames staged for the job */
static uint32        *s_txTable;     /* lab DMA RAM: {BACON, data} per frame */
static uint32        *s_rxTable;     /* lab DMA RAM: the reply of each frame */

static void rx_isr(void)
{
    Spi_Lab_FrameIrq();
}

static void dma_isr(void)
{
    VMCU_WRITE32(DMA->CH[s_dmaRx].CHCSR, DMA_CHCSR_CICH);
    Spi_Lab_JobDmaDone();
}

/* the address the DMA uses for p: a lab DMA RAM block by its GLOBAL alias, a QSPI register by its peripheral address */
static uint32 dma_addr(const volatile void *p)
{
    uint32 a = Vmcu_Addr(p);
    if (a >= VMCU_DMA_RAM_LOCAL && a < VMCU_DMA_RAM_LOCAL + VMCU_DMA_RAM_SIZE) a = a - VMCU_DMA_RAM_LOCAL + VMCU_DMA_RAM_GLOBAL;
    return a;
}

void Spi_Hw_Init(const Spi_ConfigType *cfg)
{
    uint32 ssoc = 0u;
    uint8 i;
    s_q = QSPI(cfg->Module);
    s_module = cfg->Module;
    s_prio = cfg->IrqPriority;
    s_irqOn = FALSE;
    s_dmaOn = FALSE;
    s_dmaTx = cfg->DmaTxChannel;
    s_dmaRx = cfg->DmaRxChannel;
    s_dmaFrames = 0u;
    s_txTable = (uint32 *)Vmcu_DmaBuf("Spi.tx", 8u * SPI_LAB_DMA_MAX_FRAMES);
    s_rxTable = (uint32 *)Vmcu_DmaBuf("Spi.rx", 4u * SPI_LAB_DMA_MAX_FRAMES);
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
    if (s_dmaOn) Spi_Hw_SetDmaMode(FALSE);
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

/* ---------------------------------------------------------------- DMA mode */
void Spi_Hw_SetDmaMode(boolean on)
{
    volatile uint32_t *end = &SRC->DMACH[s_dmaRx];
    volatile uint32_t *txn = &SRC->QSPISR[s_module][QSPI_SR_TX];
    volatile uint32_t *rxn = &SRC->QSPISR[s_module][QSPI_SR_RX];
    if (on) {
        Irq_Install((Irq_SourceType)(IRQ_DMA_CH0 + s_dmaRx), dma_isr);
        VMCU_WRITE32(*end, SRC_CLRR);
        VMCU_WRITE32(*end, (uint32)s_prio | SRC_SRE);   /* TOS = 0: the CPU takes the channel's end interrupt */
        VMCU_WRITE32(*txn, SRC_CLRR);
        VMCU_WRITE32(*txn, (uint32)s_dmaTx | SRC_SRE | (SRC_TOS_DMA << SRC_TOS_SHIFT));   /* SRPN = the channel the request triggers */
        VMCU_WRITE32(*rxn, SRC_CLRR);
        VMCU_WRITE32(*rxn, (uint32)s_dmaRx | SRC_SRE | (SRC_TOS_DMA << SRC_TOS_SHIFT));
        VMCU_MODIFY32(s_q->GLOBALCON1, 0u, QSPI_GLOBALCON1_TXEN | QSPI_GLOBALCON1_RXEN);
    } else {
        VMCU_MODIFY32(s_q->GLOBALCON1, QSPI_GLOBALCON1_TXEN | QSPI_GLOBALCON1_RXEN, 0u);
        Spi_Hw_DmaAbort();
        VMCU_WRITE32(*txn, SRC_CLRR);
        VMCU_WRITE32(*rxn, SRC_CLRR);
        VMCU_WRITE32(*end, SRC_CLRR);
    }
    s_dmaOn = on;
}

void Spi_Hw_DmaBegin(void)
{
    s_dmaFrames = 0u;
}

void Spi_Hw_DmaAddFrame(const Spi_ExternalDeviceConfigType *dev, const Spi_ChannelConfigType *ch,
                        Spi_DataBufferType data, boolean last)
{
    if (s_dmaFrames >= SPI_LAB_DMA_MAX_FRAMES || s_txTable == NULL_PTR) return;   /* the generator keeps jobs within the table */
    s_txTable[2u * s_dmaFrames] = dev->HwDelays | ((uint32)(ch->DataWidth - 1u) << QSPI_BACON_DL_SHIFT) |
                                  ((uint32)dev->CsId << QSPI_BACON_CS_SHIFT) | (ch->LsbFirst ? 0u : QSPI_BACON_MSB) |
                                  (last ? QSPI_BACON_LAST : 0u);
    s_txTable[2u * s_dmaFrames + 1u] = data;
    s_dmaFrames++;
}

void Spi_Hw_DmaStart(void)
{
    Vmcu_DmaChRegs *rx = &DMA->CH[s_dmaRx], *tx = &DMA->CH[s_dmaTx];
    if (s_dmaFrames == 0u || s_txTable == NULL_PTR || s_rxTable == NULL_PTR) return;
    /* RX channel: RXEXIT every move (a circular source of 4 bytes), the reply table filled upward, interrupt at the end */
    VMCU_WRITE32(rx->SADR, dma_addr(&s_q->RXEXIT));
    VMCU_WRITE32(rx->DADR, dma_addr(s_rxTable));
    VMCU_WRITE32(rx->ADICR, DMA_ADICR_INCS | DMA_ADICR_SCBE | (2u << DMA_ADICR_CBLS_SHIFT) | DMA_ADICR_INCD |
                            (DMA_INTCT_END << DMA_ADICR_INTCT_SHIFT));
    VMCU_WRITE32(rx->CHCFGR, ((uint32)s_dmaFrames << DMA_CHCFGR_TREL_SHIFT) | (DMA_CHDW_32 << DMA_CHCFGR_CHDW_SHIFT));   /* BLKM 0 */
    /* TX channel: a {BACON, data} pair per move, into BACONENTRY and DATAENTRY (a circular destination of 8 bytes) */
    VMCU_WRITE32(tx->SADR, dma_addr(s_txTable));
    VMCU_WRITE32(tx->DADR, dma_addr(&s_q->BACONENTRY));
    VMCU_WRITE32(tx->ADICR, DMA_ADICR_INCS | DMA_ADICR_INCD | DMA_ADICR_DCBE | (3u << DMA_ADICR_CBLD_SHIFT));
    VMCU_WRITE32(tx->CHCFGR, ((uint32)s_dmaFrames << DMA_CHCFGR_TREL_SHIFT) | (1u << DMA_CHCFGR_BLKM_SHIFT) |
                             (DMA_CHDW_32 << DMA_CHCFGR_CHDW_SHIFT));
    /* the previous job's last TX request found its channel ended and waits in SRR: it must not move this job's first pair */
    VMCU_MODIFY32(SRC->QSPISR[s_module][QSPI_SR_TX], 0u, SRC_CLRR);   /* CLRR written alone would also zero SRPN, SRE and TOS */
    VMCU_MODIFY32(SRC->QSPISR[s_module][QSPI_SR_RX], 0u, SRC_CLRR);
    VMCU_WRITE32(rx->TSR, DMA_TSR_ECH);
    VMCU_WRITE32(tx->TSR, DMA_TSR_ECH);
    VMCU_WRITE32(tx->CHCSR, DMA_CHCSR_SCH);   /* pair 0 now: frame 0 starts, its frame end requests the rest */
}

Spi_DataBufferType Spi_Hw_DmaRx(uint16 i)
{
    return (i < SPI_LAB_DMA_MAX_FRAMES && s_rxTable != NULL_PTR) ? s_rxTable[i] : 0u;
}

void Spi_Hw_DmaAbort(void)
{
    VMCU_WRITE32(DMA->CH[s_dmaTx].TSR, DMA_TSR_DCH);
    VMCU_WRITE32(DMA->CH[s_dmaRx].TSR, DMA_TSR_DCH);
}
