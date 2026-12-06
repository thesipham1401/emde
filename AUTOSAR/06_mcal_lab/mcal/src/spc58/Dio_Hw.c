/* spc58/Dio_Hw.c - DIO driver, SPC58 part. YOUR CODE (exercise step 2; step 6 if you start on AURIX).
 * SIUL2_GPDO[pin] (output) and SIUL2_GPDI[pin] (pad level) are one byte per pin, data in bit 0,
 * so a single-pin write is atomic by design. GPDI reads 0 unless the pin's MSCR.IBE = 1.
 * Channel = lab pin ID = GPDO/GPDI index; port p holds pins p*16 .. p*16+15.
 * Use VMCU_READ8 / VMCU_WRITE8 for these byte registers. */
#include "Mcal_Hw.h"
#include "vmcu.h"

Dio_LevelType Dio_Hw_ReadChannel(Dio_ChannelType ch)
{
    /* TODO step 2: bit 0 of SIUL2->GPDI[ch] */
    (void)ch;
    return STD_LOW;
}

void Dio_Hw_WriteChannel(Dio_ChannelType ch, Dio_LevelType level)
{
    /* TODO step 2: write 1 or 0 to SIUL2->GPDO[ch] */
    (void)ch;
    (void)level;
}

Dio_LevelType Dio_Hw_FlipChannel(Dio_ChannelType ch)
{
    /* TODO step 2: write the inverse of GPDO[ch], then return the pad level from GPDI[ch] */
    (void)ch;
    return STD_LOW;
}

Dio_PortLevelType Dio_Hw_ReadPort(Dio_PortType port)
{
    /* TODO step 2: build a 16-bit value from GPDI[port*16 + i], i = 0..15 */
    (void)port;
    return 0u;
}

void Dio_Hw_WritePortMasked(Dio_PortType port, Dio_PortLevelType level, Dio_PortLevelType mask)
{
    /* TODO step 2: for every bit i set in mask, write bit i of level to GPDO[port*16 + i] */
    (void)port;
    (void)level;
    (void)mask;
}
