/* BoardUp.h - board bring-up (lab step 13, AURIX only): the application's part of waking the chips beside the MCU.
 * It uses only the Dio and Spi drivers (Port_Init and Spi_Init have run; the RST and SYNC pins are outputs driven low,
 * nINT is an input) and a delay the application provides. The chips are the board's TCAN2451-Q1 (SLLSFO8C) and three L9966
 * (DS12459 Rev 10); the board's lines are named in the Board page of the datasheets.
 * Prefix BoardUp_: Board_ belongs to the virtual board (vmcu/board.c).
 *
 * BoardUp_Init does, in this order:
 *   1. read the TCAN2451 DEVICE_ID (a wrong answer: E_NOT_OK) and switch its watchdog off (WD_CONFIG = 00b, one write,
 *      possible only in Standby before the first trigger), so the chip does not reset the ECU when the lab board's
 *      watchdog jumper is off;
 *   2. release RST of every L9966 (RST rising: INIT for the blanking time PB, 160 us after every reset);
 *   3. wait out PB with Cfg->DelayUs; the first L9966 frame goes out only after it;
 *   4. read DEV_ID of every L9966: the chip answers only in NORMAL, so an answer with the 10101b check pattern and
 *      DEV_ID 5Ah proves NORMAL, any other reply (the chip is still in INIT, or not there) is E_NOT_OK;
 *   5. drive SYNC high (a rising edge starts the sequencer units that wait for it).
 * BoardUp_Poll serves the TCAN2451 interrupt line. The BoardUp_Read* functions measure one sensor through the L9966.
 * BoardUp_Sleep puts the board to sleep and BoardUp_WakeReason tells after a boot what started it (lab step 14).
 *
 * Chips are numbered as on the board: 0 = L9966 A, 1 = B (the pair, one chip-select line), 2 = C. */
#ifndef BOARDUP_H
#define BOARDUP_H

#include "Std_Types.h"
#include "Dio.h"
#include "Spi.h"

#define BOARDUP_CHIP_COUNT 3u

typedef struct {
    Dio_ChannelType  Rst[BOARDUP_CHIP_COUNT];   /* RST of each L9966; chips A and B may share one line (the same channel twice) */
    Dio_ChannelType  Sync;         /* L9966 SYNC of all three */
    Dio_ChannelType  TcanNint;     /* TCAN2451 nINT: low while an enabled interrupt flag is set */
    Spi_ChannelType  TcanChannel;  /* IB channel of one 16-bit TCAN2451 frame */
    Spi_SequenceType TcanSeq;      /* the sequence that sends it to the TCAN2451 device */
    Spi_ChannelType  L9966Channel; /* IB channel of one 32-bit L9966 frame */
    Spi_SequenceType PairSeq;      /* the sequence that sends it to the pair's device (chips 0 and 1) */
    Spi_SequenceType CSeq;         /* the sequence that sends it to chip C's device */
    uint8            ChipAddr[BOARDUP_CHIP_COUNT];   /* chip address bit of each L9966: 0 = 10b (CTRL_CFG low), 1 = 11b */
    void           (*DelayUs)(uint32 Microseconds);  /* waits at least that long; the application's timer (required) */
} BoardUp_ConfigType;

typedef struct {
    uint8 Int1;   /* INT_1 (51h) as read before it was cleared; 0 when nothing was pending */
    uint8 Int2;   /* INT_2 (52h) */
    uint8 Int3;   /* INT_3 (53h) */
} BoardUp_TcanFlagsType;

/* The bring-up above. Cfg must stay valid (it is kept, not copied). Returns E_NOT_OK on a NULL_PTR, a missing DelayUs, a
 * failed SPI transmission, a TCAN2451 that does not answer as TCAN2451 or an L9966 that is not in NORMAL after PB. */
Std_ReturnType BoardUp_Init(const BoardUp_ConfigType *Cfg);

/* nINT high: nothing to do, *Flags all 0, E_OK without any SPI traffic. nINT low: read INT_1, INT_2 and INT_3, return them
 * in *Flags and clear what was read (write the value back: the flags are write-1-to-clear), E_OK. E_NOT_OK before
 * BoardUp_Init, with a NULL_PTR or when an SPI transmission fails. */
Std_ReturnType BoardUp_Poll(BoardUp_TcanFlagsType *Flags);

/* ---- step 14: sleep and wake reason. Both need BoardUp_Init to have succeeded (E_NOT_OK / BOARDUP_WAKE_NONE before it). ---- */

typedef enum {
    BOARDUP_WAKE_NONE = 0,   /* no TCAN2451 flag says why: for example after an ESR0 reset (the watchdog), or a second call */
    BOARDUP_WAKE_POWER_ON,   /* INT_2.PWRON: the supply came up (a cold start) */
    BOARDUP_WAKE_CAN,        /* INT_1.CANINT_1: a wake-up pattern on the CAN bus */
    BOARDUP_WAKE_LOCAL       /* INT_1.LWU: a local wake (a WAKE pin) */
} BoardUp_WakeReasonType;

/* Sleep with VCC1 off. In this order, all through the TCAN2451 TcanSeq:
 *   1. clear every wake and interrupt flag of INT_1, INT_2 and INT_3 (write-1-to-clear), because the chip does not enter Sleep
 *      while a wake interrupt is pending;
 *   2. VREG_CONFIG1.VCC1_CFG = 10b (VCC1 on in every mode except Sleep and Fail-safe), other bits kept;
 *   3. SBC_CONFIG.SBC_MODE_SEL = 00b (Sleep), other bits kept;
 *   4. read SBC_CONFIG back: SBC_MODE_SEL must read 00b.
 * With VCC1 off the MCU loses its supply as soon as the chip is in Sleep, so on real hardware a successful call does not return;
 * on the lab board the call returns, but the MCU is off at the read-back, so its result is not defined (the read-back gets the
 * MISO pull). E_NOT_OK before BoardUp_Init, when an SPI transmission fails, or when the chip refused Sleep (a wake flag came up
 * after step 1; on a real chip also when no wake source is enabled, which the lab does not model): the mode then reads back as Standby or Normal and VCC1 stays on. The flags cleared in step 1 are lost, so
 * call BoardUp_WakeReason first if you want the reason of the last boot. */
Std_ReturnType BoardUp_Sleep(void);

/* Call once after a boot, after BoardUp_Init. Reads INT_1 and INT_2 and reports the reason, in this order of priority: CANINT_1
 * gives BOARDUP_WAKE_CAN, LWU gives BOARDUP_WAKE_LOCAL, PWRON gives BOARDUP_WAKE_POWER_ON; when none of them is set, or on a
 * failed SPI transmission, BOARDUP_WAKE_NONE. Every flag read as set (the three above and any other, for example the watchdog
 * flag INT_1.WD) is cleared by writing it back, so the next call returns BOARDUP_WAKE_NONE until a new event. Do not call
 * BoardUp_Poll first: it clears the same flags. */
BoardUp_WakeReasonType BoardUp_WakeReason(void);

/* A switch on IO Io of L9966 Chip (1..15). ToBat: the switch closes to BAT (12 V) when TRUE, to GND when FALSE. The IO is set
 * up as a digital input and DIG_IN_STAT read: a to-BAT switch gets a pull-down (reads 1 closed), a to-GND switch a pull-up
 * to VPRE (reads 0 closed). *Closed = TRUE when the switch is closed. */
Std_ReturnType BoardUp_ReadSwitch(uint8 Chip, uint8 Io, boolean ToBat, boolean *Closed);

/* A voltage source (a pot) on IO 1..12 of Chip: ADC1 single conversion at the 5 V full scale, 12 bits; *Millivolt in mV. */
Std_ReturnType BoardUp_ReadPot(uint8 Chip, uint8 Io, uint16 *Millivolt);

/* A resistor to GND (an NTC) on IO 1..12 of Chip: ADC2 single conversion. The pull-up RRx is picked so that RPD / RRx stays
 * between 0.1 and 8 where the resistance allows it; *Ohm = ADC result x RRx / 2048. E_NOT_OK when the result is 0 or 7FFFh
 * (no resistor, or a source on the pin). */
Std_ReturnType BoardUp_ReadNtc(uint8 Chip, uint8 Io, uint32 *Ohm);

#endif /* BOARDUP_H */
