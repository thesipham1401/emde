/* aurix/Dio_Hw.c - DIO driver, AURIX part. YOUR CODE (exercise step 2; step 6 if you start on SPC58).
 * Pn_IN holds the pad levels. Pn_OMR changes output latch bits in ONE write: bit i sets pin i,
 * bit i+16 clears it, both bits toggle it. Never read-modify-write Pn_OUT: an interrupt between the
 * read and the write could lose another pin's change (a test checks this).
 * Channel = lab pin ID: port VMCU_PIN_PORT(ch), pin VMCU_PIN_INDEX(ch); port registers: Vmcu_AurixPort(port). */
#include "Mcal_Hw.h"
#include "vmcu.h"

Dio_LevelType Dio_Hw_ReadChannel(Dio_ChannelType ch)
{
    /* TODO step 2: bit VMCU_PIN_INDEX(ch) of the port's IN register */
    (void)ch;
    return STD_LOW;
}

void Dio_Hw_WriteChannel(Dio_ChannelType ch, Dio_LevelType level)
{
    /* TODO step 2: one OMR write, PORT_OMR_PS(i) or PORT_OMR_PCL(i) */
    (void)ch;
    (void)level;
}

Dio_LevelType Dio_Hw_FlipChannel(Dio_ChannelType ch)
{
    /* TODO step 2: one OMR write with both PS and PCL bits, then return the pad level */
    (void)ch;
    return STD_LOW;
}

Dio_PortLevelType Dio_Hw_ReadPort(Dio_PortType port)
{
    /* TODO step 2: the low 16 bits of IN */
    (void)port;
    return 0u;
}

void Dio_Hw_WritePortMasked(Dio_PortType port, Dio_PortLevelType level, Dio_PortLevelType mask)
{
    /* TODO step 2: one OMR write: set bits = level & mask, clear bits = ~level & mask (shifted by 16) */
    (void)port;
    (void)level;
    (void)mask;
}
