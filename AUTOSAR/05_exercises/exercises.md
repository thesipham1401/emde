# AUTOSAR Exercises

Work these as you finish each roadmap phase. Try to answer from memory first, then check `answers.md`. Written answers beat multiple-choice for retention — for the "explain" prompts, write a few sentences in your own words.

---

## Set A — Orientation (Phase 0)
A1. In one sentence each, state what AUTOSAR is and the core problem it solves.
A2. Name the three AUTOSAR platforms and one-line purpose of each.
A3. True/false: In the Classic Platform, tasks and PDUs can be created dynamically at runtime. Explain.
A4. What does "Cooperate on standards, compete on implementation" mean in practice?

## Set B — Layered architecture (Phase 1)
B1. List the Classic 5-layer stack top to bottom (Application down to microcontroller), including the RTE.
B2. Place each in the right BSW layer: `Can`, `Com`, `CanIf`, `NvM`, `Fls`, `Dcm`, `Port`.
B3. Which is the only hardware-dependent BSW layer, and who supplies it?
B4. What is a Complex Device Driver allowed to do, and why use one sparingly?
B5. You move a project to a new microcontroller. In principle, which layer(s) must you re-port?

## Set C — VFB, SWCs, ports (Phase 1)
C1. Define: SWC, Runnable, RTE event, Composition.
C2. Contrast Sender-Receiver and Client-Server ports; give an automotive example of each.
C3. For a P-Port providing a Sender-Receiver interface, which RTE call sends data? For an R-Port, which reads it?
C4. Why are there two RTE generation phases (contract vs generation)?
C5. Explain the difference between `Rte_Read` and `Rte_IRead`.

## Set D — Communication & OS (Phase 2)
D1. Put in TX order: `CanIf`, `Com`, `Can`, `PduR`, `RTE`.
D2. Distinguish signal, I-PDU, N-PDU, and frame.
D3. When is CanTp involved, and name the three frame types it uses for a multi-frame transfer.
D4. For Automotive Ethernet, which module replaces CanIf, and what carries service-oriented communication?
D5. Difference between a basic task and an extended task — which can block on an event?
D6. What problem does the Priority Ceiling Protocol solve for OS resources?
D7. Describe the chain from a hardware timer to a runnable running every 10 ms.

## Set E — ARXML (Phase 3) — open `sample.arxml`
E1. What is the full `SHORT-NAME` path of the data type that `VehicleSpeedIf.Speed` references?
E2. Which component provides the interface and on what port kind? Which requires it?
E3. In `SpeedSensor`, what triggers `SpeedSensor_Run`, and how often?
E4. In the composition, trace the connector: which port is wired to which?
E5. Change request: make the sensor run every 20 ms instead of 10 ms. Which element and value do you edit? (You may edit a copy and re-open it.)
E6. Bonus (coding): write a short Python snippet using `xml.etree.ElementTree` to print every `SHORT-NAME` in the file. (Hint: the default namespace means you match `{http://autosar.org/schema/r4.0}SHORT-NAME`.)

## Set F — Adaptive Platform (Phase 4)
F1. Give three concrete Classic-vs-Adaptive differences (OS, language, communication model).
F2. What are the three member kinds of a service interface, and their Classic analogues?
F3. Walk the offer/find/subscribe lifecycle between a skeleton and a proxy.
F4. Which functional cluster handles OTA updates? Which handles application lifecycle?
F5. You must move a service to a different ECU's IP address. Do you change source code or a manifest? Why?
F6. What does SOME/IP-SD do, and why is SOME/IP a bridge between Classic and Adaptive?

## Set G — Safety, security & mixed review (Phase 5)
G1. What does ASIL stand for; what three factors determine it; which is most stringent?
G2. E2E: what failure modes does it protect against, and what three fields does it add to a data element?
G3. Contrast E2E and SecOC in one line each.
G4. Give the crypto stack top to bottom (three modules).
G5. Rapid fire — expand: RTE, MCAL, PduR, NvM, Dcm, Dem, BswM, SOME/IP, UCM, IAM.
G6. Synthesis: describe end-to-end how pressing a button on ECU-A results in ECU-B acting, naming every layer the signal crosses on both ECUs.

---

### Practical mini-projects (optional, high value)
1. **ARXML parser:** extend E6 into a script that lists all interfaces, their data elements, and each element's data type. Use it on `sample.arxml`.
2. **SOME/IP hello-world:** using the open **vsomeip** stack, write a service that offers one event and a client that subscribes and prints it. This makes Adaptive communication concrete.
3. **Signal-path diagram:** draw (by hand or in any tool) the full TX and RX path for one CAN signal across two ECUs, labelling every module. Keep it in this folder and refine it as you learn.
