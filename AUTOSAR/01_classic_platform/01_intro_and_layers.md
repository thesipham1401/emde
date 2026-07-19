# Classic Platform 01 — Introduction & Layered Architecture

## 1. Why AUTOSAR exists
AUTOSAR (AUTomotive Open System ARchitecture) is a global development partnership founded in 2003 by OEMs and Tier-1 suppliers. Before it, every ECU's software was tightly coupled to its microcontroller and its supplier's stack, so application code could not be reused across projects, suppliers, or silicon. AUTOSAR standardizes the software architecture and interfaces so that **application software becomes independent of the underlying hardware**. The slogan is *"Cooperate on standards, compete on implementation."*

Three platforms exist today:
- **Classic Platform (CP):** deeply embedded, real-time, statically configured, runs on microcontrollers (e.g. Infineon AURIX, NXP S32) with an OSEK-derived RTOS. This is the bulk of body, powertrain, and chassis ECUs.
- **Adaptive Platform (AP):** POSIX-based (typically running on a POSIX PSE51 profile OS/Linux/QNX), C++, service-oriented, dynamically deployable. For high-performance ECUs — ADAS, infotainment, domain/zonal controllers.
- **Foundation (FO):** shared requirements and specifications that keep CP and AP interoperable (methodology, protocols like SOME/IP, data types).

The key architectural idea in Classic is the **Virtual Function Bus (VFB)**: application components talk to each other through abstract "ports" as if on one logical bus, without knowing whether the partner is on the same ECU or across a CAN/Ethernet network. At configuration time the VFB is realized concretely by the RTE.

## 2. The layered architecture (memorize this)
The Classic Platform stack has, top to bottom:

```
+-------------------------------------------------------------+
|              Application Layer (Software Components)         |
|   SWC   SWC   SWC   ...   (Sensor/Actuator SWCs, App SWCs)  |
+-------------------------------------------------------------+
|                  RTE  (Runtime Environment)                 |  <- realizes the VFB
+-------------------------------------------------------------+
|                Basic Software (BSW)                         |
|   +-----------------------------------------------------+   |
|   | Services Layer  (COM, Diag, NVM, OS, Watchdog, ...) |   |
|   +-----------------------------------------------------+   |
|   | ECU Abstraction Layer   (uniform access to periph.) |   |
|   +-----------------------------------------------------+   |
|   | Microcontroller Abstraction Layer  (MCAL, drivers) |   |
|   +-----------------------------------------------------+   |
|   | Complex Device Drivers (CDD) span all layers        |   |
|   +-----------------------------------------------------+   |
+-------------------------------------------------------------+
|                     Microcontroller (uC)                    |
+-------------------------------------------------------------+
```

Five things to hold onto:
1. **Application Layer** — hardware-independent SWCs. Your actual functionality lives here.
2. **RTE** — the glue. Generated per-ECU. Every call between SWCs, and between SWCs and BSW services, goes through the RTE. It makes the VFB real.
3. **BSW** — three horizontal layers plus one vertical:
   - **Services Layer** (top of BSW): OS, communication services (COM, PDU Router), diagnostics (DCM/DEM), memory services (NvM), system services (ECU State Manager, BSW Mode Manager, Watchdog Manager).
   - **ECU Abstraction Layer** (middle): abstracts *which pin/peripheral* — provides a uniform API to upper layers regardless of whether a device is on-chip or external. Contains interface modules like CanIf, the I/O Hardware Abstraction.
   - **MCAL — Microcontroller Abstraction Layer** (bottom of BSW): the only layer that touches microcontroller registers. Contains the low-level drivers (Can, Adc, Pwm, Spi, Port, Dio, Mcu, Gpt, Fls). Supplied by the silicon vendor for their specific chip.
   - **Complex Device Drivers (CDD):** a vertical module allowed to bypass the layering to meet hard timing or access non-standard hardware directly (e.g. an injection-timing driver). Use sparingly — it breaks portability.

4. **Layering rule:** a module may use the layer directly below it (and, via defined interfaces, the services layer). MCAL depends on hardware; everything above MCAL is hardware-independent. Move to a new microcontroller → in principle you only re-port the MCAL.
5. **Configuration is static.** In Classic, the whole system (tasks, PDUs, ports, memory) is fixed at build time. There is no dynamic loading. This is what makes it deterministic and certifiable for safety.

## 3. How a signal flows (preview)
Application SWC writes a value → RTE → COM (packs signal into an I-PDU) → PDU Router → CanIf → Can driver (MCAL) → CAN controller → bus. Receiving ECU reverses it. You'll trace this in detail in `04_com_stack.md`; being able to walk this path is the single best test of whether you understand the Classic stack.

## Key terms introduced here
VFB, SWC, RTE, BSW, MCAL, ECU Abstraction, Services Layer, CDD, static configuration, OSEK.

## Self-check
1. What does the RTE realize, and when is it generated?
2. Which is the *only* hardware-dependent BSW layer?
3. Why is Classic statically configured, and what benefit does that give?
4. What is a Complex Device Driver allowed to do that a normal module isn't?
