# Electric Circuit Components — Reference Guide

A reference of the components used in electric and electronic circuits, grouped by
function. Each entry lists the schematic symbol description, the SI unit, common
package/usage notes, and typical applications.

---

## Table of Contents

1. [Passive Components](#1-passive-components)
2. [Active Components](#2-active-components)
3. [Semiconductors](#3-semiconductors)
4. [Power Sources](#4-power-sources)
5. [Electromechanical Components](#5-electromechanical-components)
6. [Switches & Protection](#6-switches--protection)
7. [Sensors & Transducers](#7-sensors--transducers)
8. [Connectors & Interconnect](#8-connectors--interconnect)
9. [Integrated Circuits](#9-integrated-circuits)
10. [Optoelectronic Components](#10-optoelectronic-components)
11. [Schematic Symbol Quick Reference](#11-schematic-symbol-quick-reference)
12. [Design Note: Reverse-Biased Diodes](#12-design-note-reverse-biased-diodes)
13. [Schematic Design Guide](#13-schematic-design-guide)

---

## 1. Passive Components

Components that cannot introduce net energy into a circuit — they store or dissipate it.

| Component | Symbol unit | Function | Typical applications |
|-----------|-------------|----------|----------------------|
| **Resistor** | Ohm (Ω) | Limits current, divides voltage | Current limiting, pull-up/down, biasing |
| **Variable Resistor / Potentiometer** | Ω | Adjustable resistance / voltage division | Volume controls, calibration, sensors |
| **Rheostat** | Ω | Two-terminal variable resistor | Current/brightness control |
| **Capacitor** | Farad (F) | Stores energy in an electric field | Decoupling, filtering, timing, coupling |
| **Variable Capacitor** | F | Adjustable capacitance | Tuning circuits (RF), trimming |
| **Inductor / Coil** | Henry (H) | Stores energy in a magnetic field | Filters, chokes, energy storage in SMPS |
| **Transformer** | turns ratio | Couples AC energy, changes voltage | Power supplies, isolation, impedance matching |
| **Crystal / Resonator** | Hz | Precise frequency reference | Clock generation, oscillators |
| **Ferrite Bead** | Ω @ freq | Suppresses high-frequency noise | EMI suppression on power/signal lines |

### Resistor types
- **Fixed:** carbon film, metal film, wirewound, thick/thin film SMD
- **Networks/arrays:** multiple resistors in one package
- **Special:** thermistor (NTC/PTC), varistor (MOV), photoresistor (LDR), shunt (sense)

### Capacitor types
- **Ceramic** (MLCC) — small, general purpose, decoupling
- **Electrolytic** (aluminum) — polarized, high capacitance, bulk filtering
- **Tantalum** — polarized, stable, compact
- **Film** (polyester, polypropylene) — precision, audio, snubbers
- **Supercapacitor** — very high capacitance, energy backup

---

## 2. Active Components

Components that can control current/voltage and provide gain or switching, requiring a power source.

| Component | Function | Typical applications |
|-----------|----------|----------------------|
| **Transistor (BJT)** | Current-controlled amplifier/switch | Amplification, switching, logic |
| **Transistor (FET / MOSFET)** | Voltage-controlled switch/amplifier | Power switching, logic, analog gain |
| **Operational Amplifier (Op-Amp)** | High-gain differential amplifier | Signal conditioning, filters, comparators |
| **Vacuum Tube** | Thermionic amplifier (legacy) | Audio amps, RF transmitters |
| **Voltage Regulator** | Maintains constant output voltage | Power supply regulation (linear/switching) |

---

## 3. Semiconductors

| Component | Symbol cue | Function | Typical applications |
|-----------|-----------|----------|----------------------|
| **Diode (rectifier)** | Triangle + bar | Allows current one direction only | Rectification, reverse-polarity protection |
| **Schottky Diode** | Bent bar | Low forward drop, fast switching | SMPS, freewheeling, logic clamps |
| **Zener Diode** | Z-shaped bar | Fixed reverse breakdown voltage | Voltage reference, clamping |
| **LED** | Diode + arrows out | Emits light when forward biased | Indicators, displays, lighting |
| **Photodiode** | Diode + arrows in | Light → current | Light sensing, optical comms |
| **TVS Diode** | Bidirectional Zener | Transient voltage suppression | ESD/surge protection |
| **BJT (NPN/PNP)** | 3 terminals | Amplification/switching | General signal & power circuits |
| **MOSFET (N/P-channel)** | Gate + channel | Efficient switching | Power supplies, motor drives |
| **JFET** | Junction FET | High-impedance amplifier | Analog front-ends |
| **IGBT** | BJT+MOSFET hybrid | High-power switching | Inverters, EV drives, welders |
| **Thyristor / SCR** | Latching switch | High-power AC control | Phase control, crowbar protection |
| **TRIAC** | Bidirectional thyristor | AC power control | Dimmers, motor speed control |
| **DIAC** | Bidirectional trigger | Triggers TRIACs | Dimmer trigger circuits |

---

## 4. Power Sources

| Component | Function | Typical applications |
|-----------|----------|----------------------|
| **Battery / Cell** | DC chemical energy source | Portable power, backup |
| **Solar Cell / PV Panel** | Light → DC electricity | Renewable energy, chargers |
| **DC Power Supply** | Regulated DC output | Bench power, device powering |
| **AC Source / Mains** | Alternating voltage source | Grid power input |
| **Generator / Alternator** | Mechanical → electrical | Power generation |
| **Fuel Cell** | Chemical → DC electricity | Backup power, EVs |

---

## 5. Electromechanical Components

| Component | Function | Typical applications |
|-----------|----------|----------------------|
| **Relay** | Electrically operated switch | Isolated/high-power switching |
| **Solenoid** | Electromagnetic actuator | Valves, locks, plungers |
| **Motor (DC/AC/stepper)** | Electrical → rotary motion | Drives, actuation, robotics |
| **Speaker / Buzzer** | Electrical → sound | Audio, alarms, alerts |
| **Microphone** | Sound → electrical | Audio capture |
| **Vibration Motor** | Generates haptic vibration | Phones, wearables |

---

## 6. Switches & Protection

| Component | Function | Typical applications |
|-----------|----------|----------------------|
| **Switch (SPST/SPDT/DPDT)** | Manual circuit make/break | On/off, mode select |
| **Push Button** | Momentary contact | User input, reset |
| **DIP Switch** | Multi-position config | Hardware configuration |
| **Fuse** | Sacrificial overcurrent break | Overcurrent protection |
| **Circuit Breaker** | Resettable overcurrent trip | Mains/branch protection |
| **PTC Resettable Fuse (Polyfuse)** | Self-resetting overcurrent | USB ports, battery packs |
| **Varistor (MOV)** | Clamps voltage spikes | Surge/transient protection |
| **Gas Discharge Tube** | Diverts high-energy surges | Lightning/surge protection |

---

## 7. Sensors & Transducers

| Component | Senses | Typical applications |
|-----------|--------|----------------------|
| **Thermistor (NTC/PTC)** | Temperature | Temp measurement, inrush limiting |
| **Thermocouple / RTD** | Temperature | Industrial temp sensing |
| **Photoresistor (LDR)** | Light intensity | Light-activated switching |
| **Hall Effect Sensor** | Magnetic field | Position, current, speed sensing |
| **Strain Gauge** | Mechanical strain | Load cells, force sensing |
| **Piezoelectric Element** | Pressure/vibration | Sensors, buzzers, energy harvesting |
| **Accelerometer / Gyro (MEMS)** | Motion/orientation | IMUs, phones, drones |
| **Pressure Sensor** | Pressure | Barometers, fluid systems |

---

## 8. Connectors & Interconnect

| Component | Function | Typical applications |
|-----------|----------|----------------------|
| **Header / Pin connector** | Board-to-board/wire connection | Prototyping, modules |
| **Terminal Block** | Screw/clamp wire connection | Power, field wiring |
| **USB / Barrel Jack** | Standardized power/data | Powering, communication |
| **Jumper Wire** | Temporary connection | Breadboarding |
| **PCB Trace** | Conductive copper path | All board interconnect |
| **Ribbon Cable** | Multi-conductor flat cable | Internal bus connections |

---

## 9. Integrated Circuits

| Component | Function | Typical applications |
|-----------|----------|----------------------|
| **Microcontroller (MCU)** | Programmable controller | Embedded systems, IoT |
| **Microprocessor (CPU)** | General computation | Computers, SBCs |
| **Logic Gate IC** | Boolean logic (AND/OR/NOT…) | Digital logic, glue logic |
| **Op-Amp IC** | Analog amplification | Signal conditioning |
| **Voltage Regulator IC** | Power regulation (LDO/SMPS) | Power management |
| **Timer IC (e.g. 555)** | Timing/oscillation | Delays, PWM, pulses |
| **Memory IC (RAM/ROM/Flash)** | Data storage | Program/data storage |
| **ADC / DAC** | Analog↔digital conversion | Sensors, audio, DSP |
| **Comparator** | Compares two voltages | Threshold detection |
| **Driver IC (motor/gate/LED)** | Power interface | Driving high-current loads |

---

## 10. Optoelectronic Components

| Component | Function | Typical applications |
|-----------|----------|----------------------|
| **LED** | Light emission | Indicators, lighting |
| **Photodiode / Phototransistor** | Light detection | Sensing, comms |
| **Optocoupler / Optoisolator** | Optical signal isolation | Galvanic isolation |
| **7-Segment Display** | Numeric display | Counters, meters |
| **LCD / OLED Display** | Graphical/text display | UIs, instrumentation |
| **Laser Diode** | Coherent light source | Fiber optics, sensing |
| **Solar Cell** | Light → electricity | Power generation |

---

## 11. Schematic Symbol Quick Reference

| Component | Common Symbol (ASCII cue) |
|-----------|---------------------------|
| Resistor | `──[▭]──` (US zigzag `/\/\`) |
| Capacitor | `──┤├──` (polarized: `──┤│──`) |
| Inductor | `──▢▢▢──` (loops) |
| Diode | `──▷│──` |
| LED | `──▷│──` with two outward arrows |
| Battery | `──┤├─┤├──` (long/short lines) |
| Ground | `─┴─` (decreasing lines) |
| Switch | `──╱ ──` (open contact) |
| Transistor (NPN) | circle with arrow on emitter pointing out |
| Op-Amp | triangle with `+` and `−` inputs |
| Transformer | two coils with core lines `‖` |
| Fuse | `──▭──` or wavy line in box |

---

## 12. Design Note: Reverse-Biased Diodes

A diode is **reverse-biased** when the cathode is at a higher potential than the anode
(positive voltage applied cathode→anode). In this state it ideally blocks current and behaves
like an open switch — the foundation of rectification, protection, clamping, and voltage
reference circuits. This note covers the theory and how to actually design with it.

### 12.1 What happens under reverse bias

```
        anode (A) ──▷|── cathode (K)
   forward:  current flows A→K when V_AK > V_F  (~0.7 V Si, ~0.3 V Schottky)
   reverse:  V_AK < 0  → depletion region widens → only tiny leakage (I_R) flows
   breakdown: |V_reverse| > V_BR → avalanche/Zener conduction (large reverse current)
```

- **Leakage current (I_R):** small reverse current (nA–µA), roughly doubles every ~10 °C.
  Matters in low-power and high-impedance sensing nodes.
- **Junction capacitance (C_j):** the reverse-biased depletion region acts as a capacitor;
  C_j *decreases* as reverse voltage increases. This is exploited by **varactor diodes** and is
  a limiting factor for high-speed switching.
- **Reverse recovery (t_rr):** when switching from forward to reverse, stored charge must clear
  before the diode blocks. Slow recovery → loss and EMI. **Schottky diodes** have near-zero t_rr.
- **Breakdown (V_BR):** exceeding the rated reverse voltage causes conduction. For a *rectifier*
  this is destructive; for a *Zener/TVS* it is the intended, controlled operating mode.

### 12.2 The key rating to design around: PIV / V_RRM

The single most important number is the **Peak Inverse Voltage (PIV)**, a.k.a. **V_RRM**
(maximum repetitive reverse voltage). Rule:

> **Choose a diode whose V_RRM ≥ the maximum reverse voltage it will ever see × a safety margin
> (typically 1.5×–2×).**

| Circuit | Worst-case reverse voltage the diode sees |
|---------|-------------------------------------------|
| Half-wave rectifier | V_peak of the source |
| Full-wave bridge | V_peak (each diode) |
| Full-wave center-tapped | 2 × V_peak |
| Reverse-polarity series diode | full battery/supply voltage (plus transients) |
| Flyback/freewheeling across a coil | the supply rail it clamps to |
| Automotive (12 V system) | design for **load dump** — transients to 40 V+ → pick ≥ 60–100 V |

### 12.3 Design recipes (reverse bias put to work)

**A. Reverse-polarity protection (series diode)**
- Put a diode in series with the supply (anode→V+). If the battery is reversed, the diode is
  reverse-biased and blocks current.
- Pick **V_RRM ≥ supply + transients**, and **I_F ≥ load current**.
- Trade-off: forward drop wastes power (V_F × I). Use a **Schottky** (≈0.3 V) for low loss, or a
  **P-channel MOSFET "ideal diode"** when even that drop is too much (mΩ instead of 0.3 V).

**B. Freewheeling / flyback diode (across an inductive load)**
- Place a diode **reverse-biased across a relay coil, solenoid, or motor** (cathode→V+, anode→
  switch node). In normal operation it is reverse-biased and idle.
- When the drive transistor turns off, the collapsing magnetic field reverses the coil voltage;
  the diode becomes forward-biased and safely circulates the current, protecting the switch from
  the inductive kick (which can otherwise spike to hundreds of volts).
- Pick **I_F ≥ coil current**, **V_RRM ≥ supply**, and prefer **fast / Schottky** for clean turn-off.

**C. Voltage reference / clamp (Zener — intentional reverse breakdown)**
- Operate a **Zener diode in reverse breakdown**: cathode→V+ through a series resistor, anode→GND.
  The voltage across it stays ≈ V_Z over a range of current.
- Size the series resistor: `R = (V_in − V_Z) / I_Z`, keeping I_Z between the datasheet's
  min (to stay in regulation) and max (power limit: `P = V_Z × I_Z`).
- For *transient* protection instead of regulation, use a **TVS diode** — a Zener optimized to
  absorb large, brief reverse surges (ESD, load dump). Choose `V_WM` (stand-off) above the normal
  rail and `V_C` (clamp) below what the protected part can survive.

**D. Steering / blocking (OR-ing supplies, charge protection)**
- Reverse-biased diodes block back-feed: e.g., **diode-OR** two supplies so the higher one feeds
  the load while the lower-voltage source's diode is reverse-biased and isolated.

### 12.4 Selection checklist

When picking a diode for a reverse-bias role, verify on the datasheet:

- [ ] **V_RRM** ≥ max reverse voltage × (1.5–2). Account for transients/load dump.
- [ ] **I_F(av)** ≥ average forward current (for the conduction phase).
- [ ] **I_FSM** ≥ surge/inrush current (e.g., capacitor charging, lamp inrush).
- [ ] **V_F** acceptable for power budget (Schottky if low drop needed).
- [ ] **t_rr** fast enough for switching frequency (Schottky/fast-recovery for SMPS, PWM, flyback).
- [ ] **I_R** leakage low enough for the node impedance / standby power.
- [ ] **P_d & thermal**: `P ≈ V_F × I_F(av)`; confirm junction temp within rating at the PCB θ_JA.
- [ ] **Package** rated for the current and heat (SOD-123 signal → DPAK/TO-220 power).

### 12.5 Common mistakes

- **Under-rating PIV** — using a 50 V diode in a 12 V automotive circuit and losing it to a load-dump
  transient. Always design for the *transient*, not the nominal rail.
- **Forgetting the flyback diode** — switching an inductive load with a bare transistor; the back-EMF
  destroys the switch.
- **Slow diode in a fast switcher** — a general-purpose rectifier (1N400x) in a 100 kHz SMPS wastes
  power and radiates EMI through reverse recovery; use Schottky/fast-recovery.
- **Wrong orientation** — a reverse-polarity diode installed backwards blocks normal operation; a
  flyback diode installed forward shorts the supply. Mind anode/cathode (the band = cathode).
- **No series resistor on a Zener** — without current limiting it overheats and fails.

> **Automotive/ECU context:** reverse-biased diodes appear throughout an ECU — reverse-battery
> protection at the connector, freewheeling diodes across relay/solenoid drivers, TVS clamps on
> every externally exposed pin (CAN, LIN, KL30), and the body diodes inside MOSFET drivers. See
> [Switches & Protection](#6-switches--protection) and [Semiconductors](#3-semiconductors).

---

## 13. Schematic Design Guide

A schematic is the *intent* of a circuit: it captures every component and every electrical
connection (net), independent of physical layout. Good schematics are unambiguous, reviewable,
and translate cleanly to a PCB. This section collects the working knowledge needed to design one.

### 13.1 The design workflow

```
Requirements → Block diagram → Part selection → Schematic capture
   → Electrical Rule Check (ERC) → Design review → Netlist → PCB layout
   → (iterate) → Fabrication → Bring-up
```

1. **Requirements** — voltages, currents, interfaces, environment (automotive temp/EMC), cost.
2. **Block diagram** — partition into functional blocks (power, MCU, comms, sensing, actuation)
   *before* drawing detail. This becomes your sheet structure.
3. **Part selection** — choose real, available parts; pull datasheet pinouts and reference circuits.
4. **Capture** — draw symbols, wire nets, label everything (below).
5. **ERC** — let the tool catch unconnected pins, conflicting outputs, missing power.
6. **Review** — human review against a checklist (§13.10) before committing to layout.

### 13.2 Anatomy of a schematic

| Element | Purpose |
|---------|---------|
| **Symbol** | Graphical stand-in for a component, with named/numbered pins |
| **Reference designator (refdes)** | Unique ID per part: `R` resistor, `C` cap, `L` inductor, `D` diode, `Q` transistor, `U` IC, `Y` crystal, `J/P` connector, `SW` switch, `F` fuse, `TP` test point |
| **Value / part number** | `10k`, `100nF`, or full MPN for ICs |
| **Net** | An electrical connection; everything on a net is one node |
| **Net label** | A name placed on a wire (`VDD_3V3`, `SPI1_SCK`) — wires with the same label are connected even without a drawn line |
| **Power/ground symbols** | Global rails (`VCC`, `GND`) — connect implicitly by name |
| **Port / hierarchical label** | Carries a net between sheets in a multi-sheet design |
| **Title block** | Sheet metadata: project, sheet name, number, revision, author, date |

### 13.3 Net naming & reference designators (conventions)

- **Name by function, not location:** `CAN0_TX`, `VDD_5V`, `nRST` — not "wire7".
- **Active-low** signals get a marker: `nRST`, `RST_N`, `/CS`, `CSn`, or an overbar.
- **Power rails** encode the voltage: `VDD_3V3`, `+5V`, `VBAT`. Grounds: `GND`, `AGND`, `DGND`, `PGND`.
- **Buses** use indexed names: `D[0..7]`, `ADDR[0..15]`.
- **Refdes** should be sequential and ideally grouped by sheet/block; keep them stable across revisions.

### 13.4 Power & ground — the foundation

- **Star vs. distributed grounding:** keep analog (AGND), digital (DGND), and power (PGND) returns
  separated, joined at a single point (often under the ADC or the main connector).
- **Rail tree:** draw the supply hierarchy explicitly (battery → protection → regulator → rails).
  Label each regulator's input/output and current budget.
- **Every IC power pin** needs a connection to its rail *and* local decoupling (§13.5).
- **Bulk capacitance** at each regulator output; **reservoir caps** near high-current loads.
- Show **test points** on key rails for bring-up.

### 13.5 Decoupling / bypass capacitors

> Rule of thumb: **one 100 nF ceramic per IC power pin, placed (in layout) right at the pin**,
> plus bulk capacitance per rail.

- Small ceramics (100 nF / 10 nF) handle high-frequency transient current; bulk electrolytics/
  tantalum/MLCC (1–47 µF) handle low-frequency/bulk demand.
- For fast digital ICs, use multiple values in parallel (e.g., 100 nF + 1 µF).
- Place decoupling caps adjacent to their pin in the schematic so the layout intent is clear.

### 13.6 Pull-ups, pull-downs & terminations

| Need | Solution |
|------|----------|
| Open-drain bus (I²C, 1-Wire) | **Pull-up** to the bus voltage (typ. 4.7 kΩ I²C @ 100 kHz, 2.2 kΩ @ 400 kHz) |
| Define an unused/floating input | Pull-up or pull-down (10–100 kΩ) so it never floats |
| Reset / enable default state | Pull to the safe (inactive) level |
| MCU boot/strap pins | Set with resistors to select boot mode |
| Transmission-line signals (high speed, CAN) | **Termination** — CAN 120 Ω at each bus end; series/parallel term for fast digital |
| Crystal | Two load caps to ground per the crystal's C_L spec |

Never leave a logic input floating — it picks up noise and draws shoot-through current.

### 13.7 Protection & robustness (especially automotive/ECU)

- **Reverse-polarity** protection on the supply input (series diode or P-FET — see §12.3).
- **Overcurrent**: fuse or PTC on the input; current-limit on outputs.
- **Transient/ESD**: **TVS diodes** on every externally exposed net (power, CAN, LIN, KL30, IO);
  series resistors + clamp diodes on analog/sense inputs.
- **Load dump / surge** (automotive): design rail protection for 40 V+ transients on a 12 V system.
- **Watchdog / reset supervisor**: ensure a defined reset on brown-out and a safe power-up sequence.
- **Filtering**: ferrite beads + caps (pi filters) on noisy supplies and at connector entries for EMC.

### 13.8 Interfaces & buses (capture patterns)

- **SPI** — shared SCK/MOSI/MISO, one chip-select GPIO per device; label CS per device.
- **I²C** — SDA/SCL with pull-ups; note each device's 7-bit address and address straps.
- **UART** — TX/RX crossed (one device's TX → the other's RX).
- **CAN/LIN** — MCU logic side (TXD/RXD/EN) to a transceiver; bus side differential/single-wire to
  the connector with termination and TVS.
- **ADC inputs** — RC anti-alias filter at the pin; show the source impedance and reference.
- **Level shifting** — insert a translator whenever two nets cross voltage domains (e.g., 5 V↔3.3 V).

### 13.9 Drawing style & readability

- **Signal flow left→right, power top→bottom.** Inputs on the left, outputs on the right.
- **Positive rails up, grounds down.** Use the standard power/ground symbols, not stray wires.
- **One function per sheet** in hierarchical designs; keep sheets to a readable density.
- **Minimize crossings;** use net labels instead of long wires snaking across the page.
- **Group related parts** (a regulator and its caps/feedback divider together).
- **Annotate**: voltages, currents, default states, DNP (do-not-populate), and design notes on the sheet.
- **Pin 1 / polarity** clearly marked for polarized parts (electrolytics, diodes, connectors).

### 13.10 Pre-layout review checklist

- [ ] Every IC power & ground pin connected; decoupling present per pin.
- [ ] No floating inputs; unused gates/pins tied off correctly.
- [ ] Pull-ups/downs on all open-drain and strap/boot pins; correct default states.
- [ ] Bus terminations present (CAN 120 Ω, high-speed series term).
- [ ] Protection on all external nets (reverse-polarity, TVS, fuse, filtering).
- [ ] Power sequencing & reset/watchdog defined; brown-out safe.
- [ ] Current budget per rail vs. regulator rating; thermal checked.
- [ ] Refdes unique & sequential; net names by function; active-low marked.
- [ ] ERC clean (no errors; warnings understood).
- [ ] Test points on key rails/signals for bring-up.
- [ ] Title block complete: project, revision, author, date.
- [ ] BOM parts available, correctly footprinted, with MPNs.

### 13.11 From schematic to PCB

The schematic produces a **netlist** (every net and its connected `refdes.pin` — see the
project's `examples/*.net`). The PCB tool imports the netlist and enforces it: the layout must
match the schematic's connectivity. Keep them synchronized — change the schematic, re-import,
never hand-edit connectivity on the board. A schematic can be **visualized as a connection graph**
(chips = nodes, nets = edges) to review topology before layout.

### 13.12 EDA tools & formats

| Tool | Schematic file | Netlist export |
|------|----------------|----------------|
| KiCad | `.kicad_sch` | `.net` (S-expression) |
| Altium Designer | `.SchDoc` | various |
| Eagle / Fusion | `.sch` | `.net`, scripts |
| OrCAD / Allegro | `.dsn` | `.net` |
| SPICE (simulation) | netlist `.cir`/`.net` | — |

> Cross-reference: the [Schematic Symbol Quick Reference](#11-schematic-symbol-quick-reference)
> lists the common component symbols, and §12 covers diode/protection design used heavily above.

---

## Component Classification Summary

```
Electric Circuit Components
├── Passive ........ Resistors, Capacitors, Inductors, Transformers
├── Active ......... Transistors, Op-Amps, Regulators
├── Semiconductor .. Diodes, BJTs, FETs, Thyristors
├── Sources ........ Batteries, Supplies, Solar, Generators
├── Electromech .... Relays, Motors, Solenoids, Speakers
├── Protection ..... Fuses, Breakers, MOVs, TVS
├── Sensors ........ Thermistors, Hall, Photo, MEMS
├── Connectors ..... Headers, Terminals, Cables, Traces
├── ICs ............ MCUs, Logic, Memory, ADC/DAC
└── Optoelectronic . LEDs, Optocouplers, Displays, Lasers
```

---

*Reference document — generated for the `d:\Embedded` workspace. Units follow SI conventions.*
