# Classic Platform 02 — Basic Software (BSW) Layers in Detail

The BSW is everything below the RTE. It is organized into **stacks** (functional columns) that cut across the three horizontal layers. Learning the BSW = learning these stacks and the module abbreviations.

## 1. The functional stacks
| Stack | Purpose | Example modules |
|-------|---------|-----------------|
| Communication (COM) | Move signals/PDUs on/off the network | Com, PduR, CanIf, CanTp, Can, LinIf, FrIf, SoAd, DoIP |
| Memory (MEM) | Non-volatile storage abstraction | NvM, MemIf, Fee, Ea, Fls, Eep |
| Diagnostics (DIAG) | UDS services, fault memory | Dcm, Dem, FiM |
| System / Services | OS, mode & state management, timing | Os, EcuM, BswM, ComM, WdgM, WdgIf, Wdg, Det, Det |
| I/O | Read/write sensors & actuators uniformly | IoHwAb, Adc, Pwm, Dio, Port, Icu, Ocu |
| Crypto | Security services | Csm, CryIf, Crypto (driver), SecOC |

Within each stack the same three-layer pattern repeats: a **service** module (top), an **interface** module (ECU abstraction), and a **driver** (MCAL). Example, CAN: `Com/PduR` (service) → `CanIf` (interface) → `Can` (MCAL driver).

## 2. Memory stack, layer by layer
- **NvM (NVRAM Manager):** service layer. Gives applications a block-oriented API (`NvM_ReadBlock`, `NvM_WriteBlock`) with redundancy, CRC, and defaults. Applications never know if data sits in internal Flash or external EEPROM.
- **MemIf:** thin abstraction so NvM can talk to either Fee or Ea.
- **Fee (Flash EEPROM Emulation):** emulates EEPROM behavior on Flash (wear leveling, sectors). Sits on **Fls** (Flash driver, MCAL).
- **Ea (EEPROM Abstraction):** for real external/internal EEPROM. Sits on **Eep** (EEPROM driver, MCAL).

Trace: `App → RTE → NvM → MemIf → Fee → Fls → internal Flash`.

## 3. System services worth knowing
- **EcuM (ECU State Manager):** brings the ECU up and down — startup (init BSW), run, sleep, shutdown, wakeup handling. Newer designs split this into EcuM + BswM responsibilities.
- **BswM (BSW Mode Manager):** arbitrates *modes* (e.g. "communication allowed", "diagnostic session active") using configurable rules and action lists. It is essentially a rule engine that reacts to mode requests and drives other BSW modules.
- **ComM (Communication Manager):** manages who is allowed to communicate on which channel and coordinates with network management (Nm) to keep buses awake/asleep.
- **WdgM / WdgIf / Wdg:** watchdog supervision — alive supervision (is a task running?), deadline, and logical (program-flow) supervision. Escalates to reset if the program misbehaves.
- **Det (Development Error Tracer):** collects development-time errors (like assertions). **Dem (Diagnostic Event Manager):** collects production faults → DTCs. Don't confuse Det (dev) with Dem (diagnostics).

## 4. MCAL — the hardware floor
The MCAL is the only BSW layer that reads/writes microcontroller registers. It is delivered by the silicon vendor (NXP, Infineon, Renesas, ST...) for a specific device family and configured by their generator (e.g. NXP's S32 Config Tools, Infineon's plugins for EB tresos). Typical drivers:

`Mcu` (clocks/reset), `Port` (pin muxing), `Dio` (digital I/O), `Adc`, `Pwm`, `Gpt` (general-purpose timer), `Spi`, `Can`, `Lin`, `Fr` (FlexRay), `Fls`, `Wdg`, `Icu` (input capture).

Porting a project to a new microcontroller means re-generating/reconfiguring the MCAL; the layers above are meant to stay untouched. In practice CDDs and some ECU-abstraction tweaks leak, which is why minimizing CDDs pays off.

## 5. How BSW is configured
Every BSW module ships with:
- **Implementation** (the C code, often partly generated).
- A **BSW Module Description (BSWMD)** and a parameter definition (**EcucParamDef**) describing every tunable parameter.
- Your project's chosen values live in an **ECU Configuration Description** (ARXML). A generator turns that config + templates into the compilable module + its `*_Cfg.c/.h` files.

So "configuring the BSW" = editing thousands of parameters in a config tool (EB tresos, DaVinci Configurator, Vector's tools, KPIT/Mentor, etc.), which serialize to ARXML, from which code is generated.

## Self-check
1. Give the full driver-to-service path for writing a calibration value to internal Flash.
2. What is the difference between Det and Dem?
3. Which module is a rule engine reacting to mode requests, and what does it drive?
4. Who supplies the MCAL and why is it the only hardware-dependent layer?
