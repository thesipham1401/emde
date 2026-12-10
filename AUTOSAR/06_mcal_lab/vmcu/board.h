/* board.h - vmcu-internal: the chips beside the SPI bench and the nets that wire them to MCU pins (board.c). */
#ifndef BOARD_H
#define BOARD_H
#include "spi_wire.h"

void     Board_Reset(void);                        /* chips from the bench's Vmcu_ChipBoard (none if NULL) */
void     Board_PinsChanged(void);                  /* MCU pin levels -> chip input pins */
int      Board_PadLevel(uint16_t pin, int *level); /* 1 if the board sets the level of an undriven pin */
uint64_t Board_NextEvent(void);                    /* UINT64_MAX if none */
void     Board_ProcessEvent(uint64_t t);
void     Board_CheckLevels(void);                  /* INT, nINT, nRST changed since last shown? pin events; nRST falling resets the ECU (also after each wire frame) */
int      Board_ResetHeld(void);                    /* 1 while the board holds the ECU in reset (the TCAN2451's nRST is low on the ESR0 net) */
void     Board_EmitInfo(void);                     /* events: the chips and sensors, then their state (after meta) */
void     Board_Emit(void);                         /* events: a "chip" line for each chip whose mode, RST, SYNC or INT changed */

/* tests: the chip model of L9966 idx, to put it on the wire; NULL if the board has none */
const SpiWire_Slave *Board_Chip(uint8_t idx);

#endif /* BOARD_H */
