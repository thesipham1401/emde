# Classic Platform 04 — The Communication Stack

This is the most-tested topic in interviews and the best exercise for understanding the layering. Goal: walk a signal from an application all the way to the CAN wire and back.

## 1. Vocabulary: signal vs PDU vs frame
- **Signal:** an application-level data element (e.g. `VehicleSpeed`, 16 bits). Defined by the OEM's communication matrix (`.dbc`/`.arxml`/FIBEX).
- **I-PDU (Interaction Layer PDU):** a group of signals packed together into a payload that the COM module assembles. This is what gets scheduled for transmission.
- **N-PDU (Network Layer PDU):** the transport-layer unit (used by CanTp for segmented messages > 8 bytes, e.g. diagnostics).
- **L-PDU / Frame:** the actual bus frame with header + payload sent by the driver.

Rule of thumb: **COM works with signals and I-PDUs; the transport (Tp) and interface layers work with N-/L-PDUs.**

## 2. The CAN transmit path (memorize)
```
App SWC
  │  Rte_Write_...(speed)
RTE
  │  Com_SendSignal(SignalId, &value)
Com            (Interaction layer: packs signals into an I-PDU on a timer or on change)
  │  PduR_ComTransmit(PduId, PduInfo)
PduR           (PDU Router: routes the I-PDU to the correct interface by config)
  │  CanIf_Transmit(CanIfTxPduId, PduInfo)
CanIf          (CAN Interface: maps PDU→HW mailbox, handles TxConfirmation)
  │  Can_Write(Hth, PduInfo)
Can (MCAL)     (writes the frame to the CAN controller mailbox)
  │
CAN controller ──► CAN bus
```
The confirmation flows back up: controller TX interrupt → `Can` → `CanIf_TxConfirmation` → `PduR` → `Com_TxConfirmation`.

## 3. The CAN receive path
```
CAN bus ──► CAN controller (RX interrupt)
Can (MCAL)  → CanIf_RxIndication(Mailbox, PduInfo)
CanIf       → PduR_CanIfRxIndication(PduId, PduInfo)     (routes by PDU)
PduR        → Com_RxIndication(PduId, PduInfo)
Com         → unpacks I-PDU into signals, applies invalidation/timeout
RTE         → Rte_Read_...() delivers signal to the SWC
App SWC
```

For messages larger than a single frame (mostly diagnostics), the **Transport Protocol** sits between PduR and the interface: `PduR ↔ CanTp ↔ CanIf`. CanTp segments/reassembles using flow control (First Frame, Consecutive Frame, Flow Control frame).

## 4. Other buses, same shape
The pattern *service → interface → driver* repeats:
- **LIN:** Com → PduR → LinIf (+ LinTp) → Lin driver.
- **FlexRay:** Com → PduR → FrIf (+ FrTp) → Fr driver.
- **Ethernet / Automotive Ethernet:** Com → PduR → **SoAd** (Socket Adaptor) → TcpIp → EthIf → Eth driver. Diagnostics over IP use **DoIP**. Service-oriented comms use **SOME/IP** over SoAd. This is the bridge toward the Adaptive Platform's world.

## 5. Network Management (Nm)
- **CanNm / FrNm / UdpNm** implement a token-less, message-based coordination so all nodes on a bus agree to stay awake or go to sleep together. **Nm** (generic) sits above the bus-specific Nm and is coordinated by **ComM**. This is how a car's buses power down cleanly without one ECU keeping everything awake.

## 6. Key modules recap
`Com` (signal↔PDU packing, timeouts, gateway), `PduR` (routing & gatewaying PDUs between buses), `CanIf/LinIf/FrIf/SoAd` (interface), `CanTp/LinTp/FrTp` (segmentation), `Can/Lin/Fr/Eth` (MCAL drivers), `ComM`+`Nm` (wake/sleep coordination).

## Self-check
1. Order these on the TX path: CanIf, Com, Can, PduR, RTE.
2. When is the Transport Protocol (CanTp) involved, and what three frame types does it use for a multi-frame message?
3. What is the difference between an I-PDU and an N-PDU?
4. For Automotive Ethernet, which module replaces CanIf, and what carries service-oriented communication?
