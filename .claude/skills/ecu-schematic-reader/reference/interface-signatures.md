# Interface Signatures — Recognizing Buses from Pin Names

Use these patterns to classify an MCU↔chip link. Match on net labels and pin names.

## SPI (Serial Peripheral Interface)
- **Pins:** `SCK`/`SCLK`/`CLK`, `MOSI`/`SDI`/`SDO`*, `MISO`/`SDO`/`SDI`*, `CS`/`SS`/`NSS`/`CSn`
- **Topology:** one master (MCU), shared SCK/MOSI/MISO, **one CS per slave**.
- **Tell-tale:** multiple chips share 3 lines but each has its own GPIO chip-select.
- **In ECUs:** SBC config/safety, motor pre-driver, external flash, sensors.
- *Note MISO/MOSI naming flips between master and slave datasheets — confirm direction.*

## I²C / SMBus
- **Pins:** `SDA`, `SCL` (only two), plus `A0/A1/A2` address straps on slaves.
- **Tell-tale:** two lines with **pull-up resistors to VDD**; multiple devices share both.
- **Flag:** missing pull-ups is a common error to call out.
- **In ECUs:** EEPROM, temp sensors, PMIC, displays.

## UART / SCI / LIN-UART
- **Pins:** `TXD`/`TX`, `RXD`/`RX`, optionally `RTS`/`CTS`.
- **Tell-tale:** point-to-point, crossed (MCU TX → device RX).
- **In ECUs:** debug console, GPS, telematics, bridging to LIN/CAN transceiver logic side.

## CAN / CAN FD
- **Logic side (to MCU):** `TXD`/`CANTX`, `RXD`/`CANRX` + enable (`STB`,`EN`,`S`).
- **Bus side (to connector):** `CANH`, `CANL` differential pair, 120 Ω termination, split cap.
- **Tell-tale:** MCU has TXD/RXD to a transceiver; transceiver has the differential pair out.

## LIN
- **Logic side:** `TXD`,`RXD`,`EN`/`SLP`,`WAKE`.
- **Bus side:** single `LIN` wire, master node has ~1 kΩ pull-up to VBAT through a diode.

## FlexRay
- **Pins:** `TxD`,`RxD`,`TxEN` per channel; bus pairs `BP`/`BM` (channel A/B).

## Automotive Ethernet (xBASE-T1)
- **MAC↔PHY:** MII/RMII/RGMII (`TXD[0:3]`,`RXD[0:3]`,`TX_CLK`,`RX_CLK`,`TX_EN`) + **MDIO/MDC** mgmt.
- **PHY↔connector:** single differential pair `MDI±` (T1).

## ADC (Analog inputs)
- **Pins:** `ADCx_INy`, `ANx`, `AIN`; net often from a sensor, divider, or current-sense amp.
- **Tell-tale:** RC anti-alias filter (series R + cap to GND) right at the MCU pin.
- **In ECUs:** current shunts (via INA), NTC temperature, supply monitoring, analog Hall.

## PWM / Timer outputs
- **Pins:** `TIMx_CHy`, `PWM`, `GTM`, `eTPU`.
- **Tell-tale:** drives gate-driver IN pins, LED drivers, solenoid/relay control.

## GPIO / Discrete control & status
- Enables (`EN`,`STB`,`INH`), resets (`nRST`,`NRES`), interrupts (`INT`,`nINT`,`IRQ`),
  watchdog (`WDI`,`WDO`), faults (`nFAULT`,`DIAG`,`SO`), wake (`WAKE`).
- **Always classify these explicitly** — they define the safety/sequencing behavior.

## Debug
- **JTAG:** `TCK`,`TMS`,`TDI`,`TDO`,`nTRST`.
- **SWD (Arm):** `SWDIO`,`SWCLK`. **Aurora/DAP** on some safety MCUs.
- **SENT (SAE J2716):** single-wire sensor protocol into a timer/GPIO input.

## Quick decision tree
```
2 lines + pull-ups + addresses?      → I²C
3+ lines, one CS per device?         → SPI
TX/RX crossed, point-to-point?       → UART
TXD/RXD → chip → diff pair out?      → CAN (or LIN if single wire)
Analog net + RC filter at pin?       → ADC
Drives a gate/IN pin, fixed freq?    → PWM
EN/RST/INT/WDI single nets?          → GPIO control/status
```
