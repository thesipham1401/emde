# Exercise Answers & Explanations

> Peek only after attempting. Explanations matter more than the one-liners.

## Set A
**A1.** AUTOSAR is a standardized automotive software architecture and set of interfaces. Core problem: it decouples application software from hardware and suppliers, so software can be reused across ECUs, chips, and vendors.
**A2.** Classic (deeply embedded, real-time control ECUs), Adaptive (high-performance, POSIX/C++, service-oriented ECUs), Foundation (shared specs keeping CP and AP interoperable).
**A3.** False. Classic is statically configured — all tasks, PDUs, resources are fixed at build time. This gives determinism needed for safety/certification.
**A4.** Companies jointly define the standard interfaces/architecture (so parts interoperate) but each still writes its own implementation and competes on quality, price, features.

## Set B
**B1.** Application (SWCs) → RTE → BSW [Services → ECU Abstraction → MCAL, with CDD spanning] → Microcontroller.
**B2.** Services: `Com`, `NvM`, `Dcm`. ECU Abstraction: `CanIf`. MCAL: `Can`, `Fls`, `Port`.
**B3.** The MCAL; supplied by the silicon vendor (NXP, Infineon, Renesas, ST...) for a specific device family.
**B4.** A CDD may bypass the standard layering to access hardware directly or meet hard timing. Use sparingly because it breaks portability — the thing AUTOSAR exists to provide.
**B5.** In principle only the MCAL (and its config). Everything above is hardware-independent; in practice some ECU-abstraction/CDD rework may leak.

## Set C
**C1.** SWC: unit of application functionality communicating only via ports. Runnable: a C function the RTE calls. RTE event: what triggers a runnable (timing, data-received, op-invoked, mode-switch). Composition: a container grouping and wiring SWCs (not runtime code).
**C2.** S/R = data-oriented (P sends, R receives last/queued value), e.g. broadcasting vehicle speed. C/S = operation-oriented RPC (client calls server operation), e.g. "read DTC" service. 
**C3.** Send: `Rte_Write_<port>_<elem>` (or `Rte_Send` for queued). Read: `Rte_Read_<port>_<elem>`.
**C4.** Contract phase generates SWC application headers so SWC code compiles independently of the whole system; generation phase produces the full `Rte.c` once the ECU is fully configured. Enables parallel development.
**C5.** `Rte_Read` reads the current value immediately (explicit). `Rte_IRead` reads a coherent copy taken at runnable start (implicit) — data can't change mid-runnable, giving consistency.

## Set D
**D1.** RTE → Com → PduR → CanIf → Can.
**D2.** Signal = application data element. I-PDU = packed signals scheduled for TX by Com. N-PDU = transport-layer unit used by TP for segmentation. Frame (L-PDU) = actual bus frame with header+payload.
**D3.** When a message exceeds a single frame's payload (mainly diagnostics). Frame types: First Frame, Consecutive Frame, Flow Control frame.
**D4.** SoAd (Socket Adaptor) replaces CanIf (with TcpIp/EthIf/Eth below); SOME/IP carries service-oriented communication (DoIP for diagnostics).
**D5.** Basic task runs to completion, cannot block. Extended task can `WaitEvent()` and block. The extended task can block.
**D6.** Priority inversion and deadlock: raising a task's priority to the resource's ceiling while it holds the resource prevents a lower-priority holder from being preempted by a mid-priority task.
**D7.** HW timer → drives a Counter (fixed tick) → an Alarm/Schedule Table expiring at 10 ms → activates Task_10ms → the RTE task body calls the runnable mapped to that 10 ms TimingEvent.

## Set E (from `sample.arxml`)
**E1.** `/Vehicle/DataTypes/Speed_kmh_T`.
**E2.** `SpeedSensor` provides it on a **P-Port** (`SpeedOut`); `Dashboard` requires it on an **R-Port** (`SpeedIn`).
**E3.** A `TIMING-EVENT` (`Trig_10ms`) with `PERIOD` 0.01 s — every 10 ms.
**E4.** `ASSEMBLY-SW-CONNECTOR Speed_Conn`: provider `SensorInst`→`SpeedSensor.SpeedOut` wired to requester `DashInst`→`Dashboard.SpeedIn`.
**E5.** Edit the `<PERIOD>` element of `Trig_10ms` from `0.01` to `0.02` (optionally rename the event).
**E6.** Example:
```python
import xml.etree.ElementTree as ET
ns = "{http://autosar.org/schema/r4.0}"
tree = ET.parse("sample.arxml")
for e in tree.iter(ns + "SHORT-NAME"):
    print(e.text)
```

## Set F
**F1.** OS: OSEK RTOS (Classic) vs POSIX (Adaptive). Language: C vs C++. Communication: static signal/PDU via RTE vs dynamic service-oriented via `ara::com` (SOME/IP/DDS). (Also: static vs runtime-managed deployment.)
**F2.** Methods (↔ Client-Server), Events (↔ Sender-Receiver / publish-subscribe), Fields (readable/writable value with change notification — hybrid).
**F3.** Skeleton offers a service instance → proxy finds instances (directly or via handler) → Service Discovery matches them at runtime → proxy subscribes to events / calls methods / accesses fields.
**F4.** OTA: UCM (Update & Configuration Management). Lifecycle: Execution Management (`ara::exec`).
**F5.** Change a manifest (service instance manifest). The API is binding-independent, so deployment details live in manifests, not source.
**F6.** SOME/IP-SD performs service discovery (offer/find/subscribe) over IP. SOME/IP is used by both Classic (via SoAd) and Adaptive, so it bridges the two platforms' communication.

## Set G
**G1.** Automotive Safety Integrity Level; determined by Severity × Exposure × Controllability; ASIL D is most stringent (QM = no safety requirement).
**G2.** Protects against corruption, loss, delay/incorrect timing, masquerading (wrong source), and repetition/incorrect sequence. Adds CRC, sequence counter, and Data ID.
**G3.** E2E = safety/integrity vs accidental corruption (CRC + counter). SecOC = security/authenticity vs deliberate attack (MAC + freshness value).
**G4.** `Csm` (Crypto Service Manager) → `CryIf` (Crypto Interface) → `Crypto` driver (SW or HSM-backed).
**G5.** RTE = Runtime Environment; MCAL = Microcontroller Abstraction Layer; PduR = PDU Router; NvM = NVRAM Manager; Dcm = Diagnostic Communication Manager; Dem = Diagnostic Event Manager; BswM = BSW Mode Manager; SOME/IP = Scalable service-Oriented MiddlewarE over IP; UCM = Update & Configuration Management; IAM = Identity & Access Management.
**G6.** Button on ECU-A: I/O driver → IoHwAb → SWC → `Rte_Write` → Com (pack into I-PDU) → PduR → CanIf → Can → controller → CAN bus → ECU-B controller (IRQ) → Can → CanIf_RxIndication → PduR → Com_RxIndication (unpack) → RTE → `Rte_Read` → SWC acts → (optionally) → IoHwAb → actuator driver → output.
