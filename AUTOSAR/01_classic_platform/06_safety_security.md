# Classic Platform 06 — Safety & Security (cross-cutting)

## 1. Functional safety context (ISO 26262)
Automotive functional safety is governed by **ISO 26262**. Risk is classified by **ASIL** (Automotive Safety Integrity Level): QM < ASIL A < B < C < **D** (most stringent). ASIL is derived from **Severity × Exposure × Controllability** of a hazard. AUTOSAR provides mechanisms that help build a safety case, but AUTOSAR compliance ≠ ISO 26262 compliance by itself — you still argue the safety case.

## 2. AUTOSAR safety mechanisms
- **Memory partitioning** (OS + MPU): isolate software of different ASIL so a lower-ASIL fault cannot corrupt higher-ASIL data (*freedom from interference*). Realized by **OS-Applications** and the MPU.
- **Timing protection** (OS): execution-time and inter-arrival budgets catch runaway tasks.
- **Program-flow / logical supervision** (WdgM): checks that checkpoints are hit in the right order and within deadlines; escalates to reset via the watchdog stack (WdgM → WdgIf → Wdg).
- **End-to-End (E2E) protection** (**E2E library / E2E Transformer**): protects *safety-relevant data in transit* against corruption, loss, delay, masquerading, and repetition. It adds a **CRC**, a rolling **sequence counter**, and a **Data ID** to a data element; the receiver checks them. This lets you claim integrity across a "black channel" (untrusted COM/network) without qualifying the whole stack to the data's ASIL. E2E profiles (P01, P02, P04, P05, P06, P07, P11, P22...) differ in CRC width, counter, and layout — P04/P06 for larger/Ethernet payloads, P05/P11 for smaller.
- **Development Error Tracer (Det)** and defensive checks catch integration bugs early.

## 3. Security (SecOC and the crypto stack)
- **SecOC (Secure Onboard Communication):** authenticates PDUs on the bus. It appends a **MAC (Message Authentication Code)** plus a **freshness value** (counter/timestamp) to a PDU so a receiver can verify authenticity and reject replays. SecOC sits in the COM stack near PduR.
- **Crypto stack:** `Csm` (Crypto Service Manager, service API) → `CryIf` (Crypto Interface) → `Crypto` driver (software or HSM-backed). Provides hashing, MAC, signature, encryption, random numbers, key management.
- **HSM (Hardware Security Module):** a separate secure core/peripheral (e.g. EVITA-profile) that stores keys and accelerates crypto; the Crypto driver targets it.
- **Secure boot / secure flashing:** verify firmware authenticity at startup and during updates (bootloader + crypto).

## 4. How E2E and SecOC relate
Both add bytes to a PDU and both use a counter, but they solve different problems:
- **E2E = safety/integrity** (accidental corruption, ISO 26262). Uses CRC + sequence counter.
- **SecOC = security/authenticity** (deliberate attack). Uses MAC + freshness value with a secret key.
A safety-and-security-relevant message can carry both.

## 5. Where safety touches the toolchain
Safety-relevant BSW modules ship as **safety qualified** variants with safety manuals stating assumptions of use. Configuration tools produce **safety extract** documentation. Your ASIL decomposition drives which partitions, which E2E profiles, and which qualified modules you must use.

## Self-check
1. What does ASIL stand for and what three factors determine it?
2. What five failure modes does E2E protect against, and what three fields does it add?
3. Contrast E2E and SecOC in one line each.
4. Give the three modules of the crypto stack in order, top to bottom.
