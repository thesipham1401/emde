# Adaptive Platform 02 — Functional Clusters

The Adaptive Platform is organized into **Functional Clusters (FCs)** rather than BSW stacks. Each FC provides a group of `ara::` services. Two families: **Adaptive Platform Foundation** (always present) and **Adaptive Platform Services** (application-level platform services).

## 1. Foundation clusters (the runtime substrate)
- **EM — Execution Management (`ara::exec`):** starts, stops, and sequences applications; enforces startup/shutdown order and **Function Groups** (sets of apps that transition states together, e.g. "Driving", "Parking", "Update"). It's the AP analogue of EcuM/BswM.
- **State Management (`ara::sm`):** owns the machine's operational states and requests Function Group state changes from EM. (In older releases this was folded into EM.)
- **COM — Communication Management (`ara::com`):** the service-oriented communication API (offer/find service, method calls, events, fields). Backed by SOME/IP or DDS bindings. Covered in file 03.
- **Persistency (`ara::per`):** durable storage — key-value stores and file storage — the AP analogue of NvM.
- **Diagnostics (`ara::diag`):** UDS/OBD diagnostic services (analogue of Dcm/Dem).
- **Platform Health Management (`ara::phm`):** supervision — alive/deadline/logical supervision and health channels (analogue of WdgM).
- **IAM — Identity & Access Management:** authorizes which app may access which service/resource.
- **Log & Trace (`ara::log`):** standardized logging (often DLT).
- **Core Types (`ara::core`):** foundational types — `Result`, `ErrorCode`, `Future`, `Optional`, `StringView`, `Vector`, `InstanceSpecifier`.
- **OS interface:** POSIX PSE51 profile; time (`ara::tsync`), etc.

## 2. Services clusters (higher-level platform services)
- **UCM — Update & Configuration Management:** the OTA engine. Installs, updates, and removes software packages and reports the version state. Central to "software-defined vehicle" workflows.
- **NM — Network Management:** coordinates network wake/sleep (analogue of the Classic Nm).
- **Time Synchronization (`ara::tsync`):** distributes a synchronized time base (e.g. gPTP) across the vehicle.
- **Cryptography (`ara::crypto`):** crypto primitives and key management (analogue of Csm/CryIf).
- **Vehicle/Signal-to-Service, NetworkBinding helpers:** bridge classic signals to adaptive services where needed.

## 3. Mapping mental model (Classic ↔ Adaptive)
| Concern | Classic module | Adaptive FC |
|---------|----------------|-------------|
| Bring-up / lifecycle | EcuM + BswM | Execution Mgmt + State Mgmt |
| Communication | RTE + Com/PduR | `ara::com` |
| Non-volatile storage | NvM | Persistency (`ara::per`) |
| Diagnostics | Dcm/Dem | `ara::diag` |
| Supervision/watchdog | WdgM | PHM (`ara::phm`) |
| Crypto | Csm/CryIf | `ara::crypto` |
| Network mgmt | ComM/Nm | NM (Adaptive) |
| Reflash/update | Bootloader + UDS | UCM (OTA) |

Learning tip: whenever you already know a Classic concept, find its Adaptive counterpart in this table — most of the AP is "the same responsibilities, POSIX/C++/service-oriented implementation."

## Self-check
1. What does Execution Management do, and what is a Function Group?
2. Which cluster handles OTA updates?
3. Give the Adaptive counterpart of NvM, WdgM, and Dcm.
4. What is `ara::core::Result` used for?
