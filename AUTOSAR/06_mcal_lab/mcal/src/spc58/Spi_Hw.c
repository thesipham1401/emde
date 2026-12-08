/* spc58/Spi_Hw.c - SPI driver, SPC58 part. YOUR CODE (exercise steps 9 and 10).
 * DSPI_0 as master. Registers (vmcu/spc58/regs.h, DSPI_* and SIUL2_*):
 *   SIUL2 IMCR[SIUL2_IMCR_DSPI0_SIN]  which pin is MISO: cfg->MisoSelect
 *   MCR      MSTR master; PCSIS(cs) = CS line cs is inactive high (active-low device); CLR_TXF CLR_RXF
 *            empty the FIFOs; HALT and MDIS must be 0 to run. DSPI_MCR_RESET is its reset value.
 *   CTAR[n]  a frame format: HwTiming (baud and delays) | FMSZ = bits - 1 | CPOL | CPHA | LSBFE
 *   PUSHR    one frame: CONT keeps CS asserted after it, CTAS picks CTAR[n], PCS(cs), TXDATA (16 bits)
 *   SR       RXCTR: replies waiting; POPR: the oldest reply; write TCF RFDF to clear them
 * DSPI frames are 4..16 bits. A wider channel (20..32 bits) goes out as two frames in one CS window:
 * the high (width - 16) bits with CTAR1, then the low 16 bits with CTAR0; LSB first sends the low
 * part first. Spi_Hw_FrameDone then waits for both replies and joins them. */
#include "Mcal_Hw.h"
#include "vmcu.h"

/* TODO step 10: remember how many frames the data in flight was split into (1 or 2)
 * TODO step 11: remember its bit order */

void Spi_Hw_Init(const Spi_ConfigType *cfg)
{
    /* TODO step 9: IMCR; MCR = MSTR | CLR_TXF | CLR_RXF | PCSIS for every active-low device */
    (void)cfg;
}

void Spi_Hw_DeInit(void)
{
    /* TODO step 9: MCR back to DSPI_MCR_RESET, IMCR back to 0 */
}

void Spi_Hw_StartFrame(const Spi_ExternalDeviceConfigType *dev, const Spi_ChannelConfigType *ch,
                       Spi_DataBufferType data, boolean last)
{
    /* TODO step 10: CTAR[0] for the frame, then PUSHR = CONT (unless last) | PCS (if CsEnabled) | data.
     * TODO step 11: widths above 16: CTAR[1] for the high part and two PUSHR writes */
    (void)dev;
    (void)ch;
    (void)data;
    (void)last;
}

boolean Spi_Hw_FrameDone(Spi_DataBufferType *rx)
{
    /* TODO step 10: RXCTR below the frames sent -> FALSE; otherwise *rx = POPR (two parts: join them),
     * clear TCF and RFDF in SR, TRUE */
    (void)rx;
    return FALSE;
}
