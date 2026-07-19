---
name: ecu-schematic-reader
description: Reads and interprets automotive ECU schematics, tracing the complex connections between the microcontroller (MCU) and surrounding chips (CAN/LIN transceivers, SBC/PMIC, gate drivers, sensors, memory). Produces a structured net-by-net and pin-by-pin readout, identifies buses/interfaces, and flags issues. Trigger with "read this ECU schematic", "trace the MCU connections", "what is connected to pin X", "explain this automotive schematic", "map the chip-to-MCU nets", or when given a schematic image, PDF, netlist, or EDA file (KiCad/Altium/Eagle) of an ECU.
---

# ECU Schematic Reader

Interpret an automotive **Electronic Control Unit (ECU)** schematic and produce a clear,
structured readout of the connections between the **microcontroller (MCU)** and the
surrounding chips. Optimized for the dense, multi-interface wiring typical of ECUs:
power management, communication transceivers, gate drivers, sensors, and memory all
fanning into one MCU.

## When to use this skill

- The user supplies a schematic (image/PDF/screenshot, netlist, or EDA project) and asks
  to "read", "trace", "explain", or "map" it.
- The user asks what connects to a specific MCU pin, net, or chip.
- The user wants a bus/interface inventory (SPI, I²C, CAN, LIN, UART, ADC, PWM...) for an ECU.

## Inputs this skill handles

| Input form | How to read it |
|------------|----------------|
| **Image / PDF / screenshot** | Use the Read tool (it renders images and PDF pages). Visually trace nets, labels, refdes, pin numbers. |
| **Netlist** (`.net`, `.cir`, SPICE, KiCad netlist) | Parse net→node lists directly; each net lists all connected `refdes.pin`. |
| **EDA project** (KiCad `.kicad_sch`/`.kicad_pro`, Altium, Eagle `.sch`) | Grep for net labels, component symbols, and pin assignments. |
| **BOM + pin list** | Cross-reference refdes to part, then map to MCU pins. |
| **Photo of a PCB** | Best-effort: identify ICs by marking, infer interfaces; state uncertainty. |

If the input is missing or ambiguous, ask the user to attach the file or paste the netlist
**before** guessing.

## Reading procedure

Follow these steps in order. Do not skip the MCU-centric framing — in an ECU the MCU is the hub.

1. **Identify the MCU.** Find the central controller (e.g. NXP S32K, Infineon AURIX/TC2xx/TC3xx,
   ST SPC5/Stellar, Renesas RH850, TI TMS570/AM263, Microchip dsPIC/PIC32). Note its package and
   pin count. This is the reference frame for everything else.

2. **Inventory the surrounding chips.** List every other IC by reference designator, part number
   (if printed), and role. Use `reference/automotive-ics.md` to classify unfamiliar parts by
   marking/prefix.

3. **Classify each interface.** For every chip↔MCU link, determine the bus type from the pin
   names and net labels. Use `reference/interface-signatures.md` to recognize SPI/I²C/UART/CAN/
   LIN/ADC/PWM/GPIO patterns.

4. **Trace nets exhaustively.** For each net connecting the MCU to another chip, record:
   `net name | MCU pin (name + number) | far-end chip.pin | signal direction | bus | notes`.
   Resolve net labels, hierarchical labels, and power/ground symbols.

5. **Group into functional blocks.** Power (SBC/PMIC/regulators), Communication (CAN/LIN/Ethernet),
   Actuation (gate/motor/relay drivers), Sensing (ADC inputs, Hall, current shunts), Memory
   (SPI/QSPI flash, EEPROM), Debug (JTAG/SWD).

6. **Flag findings.** Note shared buses with chip-select fan-out, level-shifted nets, missing
   pull-ups on I²C/open-drain, NRES/watchdog/safety lines, unconnected MCU pins, and any pin
   double-booked across functions.

7. **Write and store the report.** After presenting the readout, **always save it to a file**
   (see "Saving the report" below). Then tell the user the saved path.

## Output format

Produce the readout in this structure (adapt depth to the schematic's size):

```
## ECU Schematic Readout — <title/board>

### 1. Microcontroller
- Part / package / role

### 2. Connected Chips (inventory)
| Refdes | Part | Role | Interface to MCU |

### 3. Interface Map (MCU as hub)
For each bus:
- **SPI0** (MCU pins …) → devices on this bus with their chip-selects
- **I2C1** (SDA/SCL pins …) → addresses
- **CAN0 / LIN0** → transceiver refdes, wake/enable lines
- **ADC** → which channels read which sensors
- **GPIO/PWM** → drivers, enables, status flags

### 4. Net-by-Net Trace (the detailed table)
| Net | MCU pin | Far-end (chip.pin) | Dir | Bus | Notes |

### 5. Functional Block Diagram (ASCII)
Show the MCU in the center with blocks fanning out.

### 6. Findings & Flags
- Shared buses, missing pull-ups, safety/reset/watchdog lines, anomalies.
```

Always render an **ASCII block diagram** centered on the MCU so the user sees the topology at a glance.

## Saving the report

This is a required step, not optional. After analysis:

1. **Location.** Save under a `reports/` directory in the workspace root: `reports/`.
   Create the directory if it does not exist (use the Write tool — it makes parent dirs).
2. **Filename.** Derive from the source schematic plus the date, kebab-cased:
   `reports/<source-stem>_readout_<YYYY-MM-DD>.md`
   e.g. analyzing `b500367_PMIC.pdf` on 2026-06-17 →
   `reports/b500367_PMIC_readout_2026-06-17.md`.
   If a file with that name already exists, append `_v2`, `_v3`, … rather than overwriting.
3. **Contents.** Write the full readout (sections 1–6 above) verbatim, prefixed with this
   front matter so reports are self-describing and indexable:

   ```markdown
   ---
   source: <relative path to the analyzed schematic>
   source_type: <netlist | pdf | image | eda-project>
   analyzed: <YYYY-MM-DD>
   tool: ecu-schematic-reader
   confidence: <high | medium | low>   # low for raster images, high for netlists
   ---
   ```

4. **Confirm.** After writing, state the saved path to the user as a clickable link and
   note the confidence level.
5. **Index (optional).** If `reports/INDEX.md` exists, append a one-line entry
   (`- [<title>](<file>) — <date>, <source>`); create it on the first report.

Do not ask whether to save — saving is the default behavior of this skill. Only skip
saving if the user explicitly says not to.

## Guidance

- **Be explicit about uncertainty.** From an image you may misread a pin number or a crossing net.
  Mark inferred connections as "(likely)" and say what would confirm them (e.g. "check net label on
  page 2", "need the netlist to confirm CS routing").
- **Use real signal names.** Prefer `CAN0_TX`, `SPI1_SCK`, `nRST`, `INT`, `VDD_3V3` over generic
  "pin 14". Map both the net label and the silicon pin name when available.
- **Respect chip-select fan-out.** On a shared SPI bus, the distinguishing detail is which GPIO
  drives each device's CS — call these out individually.
- **Highlight the safety path.** ECUs almost always have a watchdog/SBC reset (NRES/WDI/WDO) and
  enable lines; surface these because they govern whether the MCU even runs.
- See `reference/ecu-architecture.md` for the canonical ECU block topology and typical net naming.

## Reference files (load on demand)

- `reference/automotive-ics.md` — common automotive chips, their roles, and how to identify them.
- `reference/interface-signatures.md` — how to recognize each bus/interface from pin names.
- `reference/ecu-architecture.md` — canonical ECU topology, power/safety/comm domains, net naming.
- `../../Electric_Circuit_Components.md` — general component reference (passives, semis, connectors).
