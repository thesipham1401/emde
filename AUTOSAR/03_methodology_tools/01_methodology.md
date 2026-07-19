# Methodology 01 — The AUTOSAR Development Workflow

The **AUTOSAR Methodology** is the standardized process that takes you from an abstract system design to compilable ECU code. Everything is described in **ARXML** and transformed step by step. Understanding this flow is what separates "knows the modules" from "can work on a real project."

## 1. The big picture (Classic)
```
        System-level design                 ECU-level design
 ┌───────────────────────────┐     ┌──────────────────────────────────┐
 │ 1 Define SWCs & interfaces │     │ 4 ECU Extract of System Desc.    │
 │ 2 Define System (topology, │ ──► │ 5 Configure BSW (ECU Config)     │
 │   ECUs, buses, comm matrix)│     │ 6 Generate RTE                   │
 │ 3 Map SWCs → ECUs          │     │ 7 Generate BSW code + compile    │
 └───────────────────────────┘     └──────────────────────────────────┘
                                                    │
                                                    ▼
                                          ECU executable (.hex/.elf)
```

## 2. Step by step (Classic)
1. **Define Software Components & Interfaces** — SWC types, ports, port interfaces (S/R, C/S), data types. Output: *SWC descriptions* (ARXML). Tools: DaVinci Developer, Artop-based editors.
2. **Define the System** — the vehicle/network view: ECUs, buses (CAN/LIN/FlexRay/Ethernet), the **communication matrix** (which signals in which frames), timing. Output: *System Description* (ARXML), often importing a `.dbc`/FIBEX comm matrix.
3. **Map SWCs to ECUs** — decide which component runs where. The mapping plus the system view is enough to slice out each ECU's needs.
4. **Generate the ECU Extract of System Description** — a per-ECU subset: only the SWCs, signals, and frames relevant to *this* ECU. This is the handoff from system design to ECU integration.
5. **Configure the BSW (ECU Configuration)** — set every BSW parameter (Com, PduR, CanIf, Os, NvM, Dcm, EcuM, BswM...). Output: *ECU Configuration Description* (ARXML). Tools: EB tresos Studio, DaVinci Configurator, Vector/KPIT config tools. This is where most integration effort goes.
6. **Generate the RTE** — Contract phase (SWC headers) then Generation phase (full `Rte.c`) mapping runnables to OS tasks.
7. **Generate BSW code and compile** — module generators emit `*_Cfg.c/.h`; compile SWC + RTE + BSW + MCAL into the ECU image.

## 3. The four ARXML "templates" (categories of description)
AUTOSAR exchanges everything as ARXML that conforms to these logical templates:
- **Software Component Template** — SWCs, ports, interfaces, internal behavior.
- **System Template** — topology, ECUs, communication matrix, timing, mapping.
- **ECU Configuration (EcuC)** — the concrete BSW parameter values for one ECU.
- **Basic Software Module Description (BSWMD)** — what a BSW module provides/requires and its configurable parameters.
Plus supporting: **ECU Resource Template** (hardware description) and the **Diagnostic Extract** (diagnostic data).

## 4. Adaptive methodology (how it differs)
Adaptive uses the same ARXML backbone but the outputs are **manifests** (execution, service instance, machine) and **service interface descriptions** rather than a monolithic RTE + BSW config. The flow: define service interfaces → design adaptive applications → define deployment (manifests) → integrate onto machines. There is no RTE generation; instead code generators produce the `ara::com` proxies/skeletons from service interfaces, and the platform reads manifests at startup.

## 5. Roles in a real project
- **OEM** owns the System Description / comm matrix and hands ECU extracts to suppliers.
- **Tier-1 supplier** integrates: takes the extract, configures BSW, integrates SWCs, generates RTE, builds.
- **BSW/MCAL vendor** (Vector, EB, NXP, Infineon...) supplies the stack and generators.
- **SWC developers** write application logic against RTE contract headers.

## Self-check
1. Put in order: Generate RTE, Configure BSW, ECU Extract, Define System, Map SWCs to ECUs.
2. What is the ECU Extract and why does it exist?
3. Name the four core ARXML template categories.
4. How does the Adaptive methodology's output differ from Classic's?
