# Automotive ICs — Identification & Roles

How to recognize the chips that surround the MCU in an ECU, and what each does.
Use the part-number prefix / marking to classify a chip when its role isn't labeled.

## Microcontrollers (the hub)

| Family | Vendor | Typical prefix | Notes |
|--------|--------|----------------|-------|
| AURIX TC2xx/TC3xx | Infineon | `TC2`, `TC3`, `SAK-TC` | Multicore safety MCU, lockstep cores |
| S32K1/S32K3 | NXP | `S32K`, `FS32K` | Arm Cortex-M, body/chassis |
| SPC5 / Stellar | ST | `SPC5`, `SR5` | PowerPC e200 / Arm |
| RH850 | Renesas | `R7F70`, `R7F701` | Powertrain, body |
| TMS570 / AM263 | TI | `TMS570`, `AM263` | Lockstep, safety (Hercules) |
| dsPIC / PIC32 | Microchip | `dsPIC33`, `PIC32` | Smaller ECUs, motor control |

## System Basis Chips (SBC) & Power Management

The SBC is the second most important chip — it powers and watches the MCU.

| Role | Identify by | Examples |
|------|-------------|----------|
| **SBC** (regulator + CAN/LIN + watchdog) | Big QFN near MCU, SPI to MCU, connects to battery + CAN/LIN | NXP UJA116x/FS65, Infineon TLE926x/TLF35584, ST L99xx |
| **PMIC** | Multiple regulator outputs, SPI/I²C control | TI TPS65xx, NXP PF series |
| **Buck/LDO regulator** | Inductor (buck) or simple 3-pin, VIN/VOUT/GND | TLE423x, LM, TPS62/TPS7 |
| **Watchdog** | WDI/WDO lines, NRES to MCU | Often inside SBC |

> In a modern ECU the SBC integrates regulator + transceiver + watchdog + reset. Its **SPI link
> carries safety and config data**, and its **NRES line resets the MCU** — always trace these.

## Communication Transceivers

| Bus | Role | Identify by | Examples |
|-----|------|-------------|----------|
| **CAN / CAN FD** | Logic ↔ differential bus | TXD/RXD to MCU, CANH/CANL to connector, `STB`/`EN` | TJA1042/1043/1051, TCAN, MCP2562 |
| **LIN** | Single-wire body bus | TXD/RXD, LIN pin, `EN`/`WAKE`, master pull-up | TJA1021/1027, TLE7259, MCP2003 |
| **FlexRay** | Dual-channel deterministic | BP/BM pairs, TxD/RxD/TxEN | TJA1080/1082 |
| **Automotive Ethernet** | 100BASE-T1/1000BASE-T1 PHY | MDI pair, MII/RGMII to MCU, MDIO | TJA110x, DP83TC81x, 88Q |
| **Transceiver enable** | Standby/wake control | `STB`, `EN`, `NSTB`, `INH`, `WAKE` GPIO from MCU | — |

## Actuation / Drivers

| Role | Identify by | Examples |
|------|-------------|----------|
| **Gate driver** | Drives MOSFET/IGBT gates, IN/HO/LO/HB pins | UCC27xx, DRV8xxx, 2ED, TLE987x (integrated) |
| **Motor driver / pre-driver** | Phase outputs U/V/W, SPI config | DRV8301/8323, TLE9180, A89xxx |
| **Low-side / high-side switch** | Load outputs, diagnostic feedback | BTS/BTT (Infineon), VN (ST), TPS1H |
| **Relay driver** | Open-drain outputs to relay coils | ULN2003, dedicated |
| **LED driver** | Constant-current channels | TLD, A6261 |

## Sensing

| Role | Identify by | Examples |
|------|-------------|----------|
| **Current sense amp** | Shunt inputs, gain set, analog out to ADC | INA2xx, TLI4971, ACS |
| **Hall / position sensor** | Analog or SENT/PWM output | TLE5012, A1330, SENT interface |
| **Temperature sensor** | I²C/analog, near power devices | TMP, NTC + divider |
| **Accel/gyro (MEMS)** | SPI/I²C, for crash/IMU | ADXL, BMI |
| **Pressure/MAP** | Analog/SENT/I²C | — |

## Memory

| Role | Identify by | Examples |
|------|-------------|----------|
| **SPI/QSPI NOR flash** | 8-pin SOIC, SCK/CS/IO0-3 | W25Q, MX25, S25FL |
| **EEPROM** | Small 8-pin, I²C (`A0/A1/A2`) or SPI | 24LCxx, 25LCxx, M95 |
| **FRAM** | Fast non-volatile, SPI/I²C | FM25, MB85 |

## Protection / Misc

| Role | Identify by | Examples |
|------|-------------|----------|
| **TVS / ESD array** | On connector pins, CAN/LIN/power | PESD, CDSOT, SMBJ |
| **Reverse-polarity / load-dump** | Series FET or smart diode at battery input | — |
| **Crystal / oscillator** | Two caps to ground, XIN/XOUT pins | — |
| **Level shifter** | Between voltage domains (5V↔3.3V) | TXB, TXS, 74LVC |
