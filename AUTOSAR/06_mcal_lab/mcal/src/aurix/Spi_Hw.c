/* aurix/Spi_Hw.c - SPI driver, AURIX part. YOUR CODE (exercise steps 9 and 10).
 * QSPIn as master, n = cfg->Module: QSPI(cfg->Module)->PISEL and so on; keep the pointer for the calls without cfg.
 * Registers (vmcu/aurix/regs.h, QSPI_*):
 *   PISEL.MRIS       which pin is MISO: cfg->MisoSelect
 *   ECON[cs]         per chip select: the baud fields Q A B C (Spi_ExternalDeviceConfigType.HwTiming),
 *                    CPH = 1 latches data on the leading edge (that is SPI CPHA 0), CPOL = 1 idles SCLK high
 *   SSOC             OEN(cs) = the unit drives CS line cs; AOL(cs) = it is active high
 *   GLOBALCON        EN runs the unit, MS = 0 master, TQ = cfg->TimeQuantum
 *   BACONENTRY       one frame's format: HwDelays (LEAD TRAIL IDLE), DL = bits - 1, CS, MSB first, LAST
 *   DATAENTRY        the frame's data, written after its BACON entry
 *   STATUS           RXFIFOLEVEL: replies waiting; RXEXIT: the oldest reply
 *   FLAGSCLEAR       write the TXF RXF PT1F bits to clear them */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Spi_Hw_Init(const Spi_ConfigType *cfg)
{
    /* TODO step 9: PISEL; for every device ECON[CsId] and its SSOC bits; then GLOBALCON (EN, TQ) */
    (void)cfg;
}

void Spi_Hw_DeInit(void)
{
    /* TODO step 9: GLOBALCON, SSOC and PISEL back to 0 */
}

void Spi_Hw_StartFrame(const Spi_ExternalDeviceConfigType *dev, const Spi_ChannelConfigType *ch,
                       Spi_DataBufferType data, boolean last)
{
    /* TODO step 10: BACONENTRY = HwDelays | DL | CS | MSB (unless LsbFirst) | LAST (if last); then DATAENTRY */
    (void)dev;
    (void)ch;
    (void)data;
    (void)last;
}

boolean Spi_Hw_FrameDone(Spi_DataBufferType *rx)
{
    /* TODO step 10: RX FIFO empty -> FALSE; otherwise *rx = RXEXIT, clear the flags, TRUE */
    (void)rx;
    return FALSE;
}
