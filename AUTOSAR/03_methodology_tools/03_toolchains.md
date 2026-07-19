# Methodology 03 — Toolchains & Ecosystem

You don't need to buy tools to learn, but you should recognize the landscape so job descriptions and docs make sense. Categories below; specific product availability changes, so treat names as representative.

## 1. Categories of tool
1. **SWC / architecture authoring** — design SWCs, ports, interfaces, internal behavior.
2. **BSW / ECU configuration + code generation** — configure the stack and generate `*_Cfg` + RTE.
3. **MCAL configuration** — silicon-vendor generators for the low-level drivers.
4. **Communication design** — author/inspect the communication matrix (signals, PDUs, frames).
5. **Bus analysis / test** — simulate and trace CAN/LIN/FlexRay/Ethernet traffic.
6. **Adaptive** — design service interfaces and manifests, generate `ara::com` proxies/skeletons.

## 2. Representative products by category
- **Vector:** DaVinci Developer (SWC design), DaVinci Configurator (BSW/RTE config & generation), MICROSAR (the BSW stack), CANoe/CANalyzer (bus analysis), PREEvision (E/E architecture). Vector Adaptive MICROSAR for AP.
- **Elektrobit (EB):** EB tresos Studio (BSW config & generation), EB tresos AutoCore (BSW), EB corbos for Adaptive.
- **ETAS:** ISOLAR (AUTOSAR authoring), RTA-BSW / RTA-OS (stack and OS), RTA-VRTE for Adaptive.
- **Silicon vendors (MCAL + config):** NXP (S32 Design Studio / RTD + EB), Infineon (AURIX + plugins), Renesas, ST, TI — supply the MCAL and a generator for their chips.
- **Open / free:** **Artop** (Eclipse AUTOSAR Tool Platform, free for AUTOSAR members), **openDDS/vsomeip** (an open SOME/IP stack from COVESA) for experimenting with service-oriented comms, and Python libraries (e.g. the `autosar` package) for reading/writing ARXML.

## 3. A realistic "who does what" for one CAN signal
1. OEM authors the comm matrix (PREEvision / DBC / FIBEX) → exports System Description.
2. Tier-1 imports the ECU Extract into **DaVinci Configurator / EB tresos**.
3. Integrator configures Com, PduR, CanIf, Os to route that signal to a runnable.
4. **MCAL generator** (NXP/Infineon) configures the Can driver + Port pins.
5. Configurator generates RTE + BSW; compiler (GHS, Tasking, GCC for the target) builds the image.
6. **CANoe** simulates the rest of the bus so the ECU can be tested on the bench.

## 4. What you can actually try for free
- **Read ARXML** with a text editor + the `sample.arxml` in `05_exercises/`. Parse it with Python (`pip install autosar` or plain `xml.etree`).
- **Experiment with SOME/IP** using the open **vsomeip** stack + a couple of Linux processes to feel service discovery, offer/find, and events — this is the cheapest way to internalize Adaptive communication.
- **Study the specs** at autosar.org (free PDFs) alongside these notes.
- Optionally explore **Artop** if you can access it, to open real ARXML in a proper model editor.

## 5. Compilers & targets
Classic ECUs are cross-compiled for the target microcontroller with vendor compilers — **Green Hills (GHS)**, **Tasking**, **IAR**, **Wind River Diab**, or GCC ports — because safety toolchains must be qualified. Adaptive apps compile with standard C++ toolchains (GCC/Clang) for the SoC's Linux/QNX.

## Self-check
1. Which two tool categories do EB tresos and DaVinci Configurator sit in?
2. Who supplies and configures the MCAL, and with what?
3. Name a free way to experiment with SOME/IP and a free way to read ARXML.
4. Why are Classic ECU compilers often specialized (qualified) rather than plain GCC?
