# Canonical ECU Architecture & Net Naming

The mental model to overlay on any ECU schematic. The MCU sits at the center; everything
else belongs to one of a few domains. Use this to organize the readout and to predict what
*should* be present (and flag what's missing).

## The five domains

```
                         ┌─────────────────────┐
        VBAT ──[RevPol]──┤   POWER DOMAIN      │
                         │  SBC / PMIC / Reg   │── VDD_5V, VDD_3V3, VDD_1V2
                         └──────┬───────┬──────┘
                       NRES/WDI │       │ SPI (safety/config)
                                ▼       ▼
   ┌──────────────┐ CAN/LIN/Eth   ┌──────────────┐  SPI/QSPI  ┌────────────┐
   │ COMMS DOMAIN │◄────TXD/RXD───►│              │◄──────────►│  MEMORY    │
   │ transceivers │                │     MCU      │            │ flash/EEPROM│
   └──────┬───────┘                │   (the hub)  │            └────────────┘
   CANH/L │ to connector           │              │
          ▼                        └───┬──────┬───┘
   ┌──────────────┐         PWM/GPIO    │      │  ADC / SENT
   │  vehicle bus │◄───────────────────┐│      │
   └──────────────┘                    ▼▼      ▼
                          ┌──────────────┐  ┌──────────────┐
                          │  ACTUATION   │  │   SENSING    │
                          │ gate/motor/  │  │ shunt/Hall/  │
                          │ relay drivers│  │ temp/MEMS    │
                          └──────┬───────┘  └──────────────┘
                                 ▼ to loads (motor, solenoid, relay)
```

## Domain checklist

1. **Power domain** — battery input → reverse-polarity & load-dump protection → SBC/PMIC →
   regulated rails (commonly 5 V, 3.3 V, 1.2/1.8 V core). The SBC's **SPI** carries config and
   safety status; its **NRES** resets the MCU; **WDI/WDO** is the watchdog handshake.

2. **Communication domain** — CAN/LIN/FlexRay/Ethernet transceivers. Logic side (TXD/RXD/EN) to
   MCU, bus side (differential or single wire) to the vehicle connector through TVS/ESD and
   common-mode chokes. CAN bus carries 120 Ω termination + split capacitor.

3. **Actuation domain** — PWM/GPIO from MCU → gate/motor/relay/LED drivers → power stage
   (MOSFETs/IGBTs) → loads. Drivers usually return `nFAULT`/`DIAG` to the MCU.

4. **Sensing domain** — current shunts via sense amps, Hall/position sensors (analog/SENT/PWM),
   temperature (NTC + divider or I²C), MEMS (SPI/I²C) → MCU ADC / timer / serial inputs.

5. **Debug domain** — JTAG/SWD header, sometimes a trace port; often isolated/depopulated in
   production.

## Typical net-naming conventions

| Prefix / name | Meaning |
|---------------|---------|
| `VBAT`, `VB`, `KL30`, `KL15` | Battery / ignition-switched supply (German "Klemme") |
| `VDD_*`, `V3V3`, `V5`, `VCORE` | Regulated rails |
| `GND`, `PGND`, `AGND`, `DGND` | Power / analog / digital grounds |
| `nRST`, `NRES`, `PORST` | Reset (active low) |
| `WDI`, `WDO`, `WD_*` | Watchdog in/out |
| `CANx_TX/RX`, `CANH/CANL` | CAN logic / bus |
| `LIN`, `LINx_*` | LIN |
| `SPIx_SCK/MOSI/MISO/CSn` | SPI |
| `I2Cx_SDA/SCL` | I²C |
| `ADCx_INy`, `AN*` | Analog input |
| `INT`, `nINT`, `IRQ` | Interrupt |
| `EN`, `STB`, `INH`, `WAKE` | Enable / standby / wake |
| `nFAULT`, `DIAG`, `SO` | Fault / diagnostic feedback |

> "KLxx" labels (KL30 = permanent battery, KL15 = ignition) are a strong signal that the schematic
> is an automotive ECU.

## What to flag (common ECU review points)

- **Shared SPI bus** — confirm each device has a distinct chip-select GPIO; ambiguous CS = bug.
- **Missing I²C pull-ups** — open-drain buses need them; absence is a classic error.
- **Safety chain integrity** — NRES from SBC to MCU, WDI/WDO loop, enable sequencing.
- **Termination** — CAN needs 120 Ω (split termination + cap); LIN master needs its pull-up.
- **Protection at connector** — TVS/ESD on every externally exposed pin (power, CAN, LIN, IO).
- **Level domains** — note any 5 V sensor → 3.3 V MCU path and whether a level shifter exists.
- **Floating / NC MCU pins** — call out unconnected or undriven pins.
- **Pin multiplexing conflicts** — same MCU pin claimed by two functions.
