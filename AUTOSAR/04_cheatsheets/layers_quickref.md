# Cheat Sheet — Layers & Flows (quick recall)

## Classic 5-layer stack (top → bottom)
```
Application (SWCs)
      │
     RTE
      │
  ┌── BSW ──────────────────────────┐
  │ Services Layer                  │  Os, Com, PduR, Dcm, Dem, NvM, EcuM, BswM, ComM, WdgM, Csm
  │ ECU Abstraction Layer           │  CanIf, MemIf, Fee/Ea, IoHwAb, WdgIf, CryIf
  │ Microcontroller Abstraction     │  Can, Lin, Fr, Eth, Adc, Pwm, Dio, Port, Spi, Fls, Mcu, Wdg
  └─ Complex Device Drivers (span) ─┘
      │
Microcontroller
```
Only the **MCAL** touches hardware registers. CDD may bypass layers.

## CAN TX flow
`SWC → Rte_Write → Com (pack signals→I-PDU) → PduR → CanIf → Can(MCAL) → controller → bus`
Confirmation back up: `Can → CanIf_TxConfirmation → PduR → Com_TxConfirmation`

## CAN RX flow
`bus → controller(IRQ) → Can → CanIf_RxIndication → PduR → Com_RxIndication (unpack) → RTE → Rte_Read → SWC`

## Multi-frame (diagnostics) inserts TP
`... PduR ↔ CanTp (First/Consecutive/Flow-Control frames) ↔ CanIf ...`

## Ethernet variant
`Com → PduR → SoAd → TcpIp → EthIf → Eth`; discovery/service comms via **SOME/IP**; diagnostics via **DoIP**.

## Memory write flow
`SWC → Rte → NvM → MemIf → Fee → Fls → internal Flash`  (or `→ Ea → Eep → EEPROM`)

## Periodic activation chain
`HW timer → Counter → Alarm / Schedule Table → activate Task → RTE task body → Runnable`

## Classic ↔ Adaptive quick map
| Concern | Classic | Adaptive |
|---|---|---|
| Lifecycle | EcuM+BswM | ara::exec (+ara::sm) |
| Comm | RTE + Com | ara::com (SOME/IP/DDS) |
| Storage | NvM | ara::per |
| Diag | Dcm/Dem | ara::diag |
| Supervision | WdgM | ara::phm |
| Crypto | Csm/CryIf | ara::crypto |
| Update | Bootloader/UDS | UCM (OTA) |
| OS | OSEK RTOS (C) | POSIX (C++) |

## Port decision
- Continuous data / signal-like → **Sender-Receiver** (P sends, R receives).
- Request an action / RPC → **Client-Server** (server provides, client calls).
- Communicate a mode → **Mode-Switch**. Calibration constant → **Parameter**. NvM as port → **NV-Data**.

## E2E vs SecOC
- **E2E** = safety/integrity → CRC + sequence counter + Data ID.
- **SecOC** = security/authenticity → MAC + freshness value (secret key).
