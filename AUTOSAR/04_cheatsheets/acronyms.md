# Cheat Sheet — Acronyms & Module Abbreviations

## Platforms & big picture
| Term | Meaning |
|------|---------|
| AUTOSAR | AUTomotive Open System ARchitecture |
| CP / AP / FO | Classic Platform / Adaptive Platform / Foundation |
| VFB | Virtual Function Bus (logical bus connecting SWC ports) |
| SWC | Software Component |
| RTE | Runtime Environment (realizes the VFB per ECU) |
| BSW | Basic Software |
| MCAL | Microcontroller Abstraction Layer |
| CDD | Complex Device Driver |
| ECU | Electronic Control Unit |
| SOA | Service-Oriented Architecture |

## Classic BSW modules
| Abbr | Module | Layer/Stack |
|------|--------|-------------|
| Com | Communication (signal↔PDU) | Services / COM |
| PduR | PDU Router | Services / COM |
| CanIf / LinIf / FrIf | Bus Interface | ECU Abstraction |
| CanTp / LinTp / FrTp | Transport Protocol (segmentation) | Services |
| Can / Lin / Fr / Eth | Bus driver | MCAL |
| SoAd | Socket Adaptor (Ethernet) | Services |
| DoIP | Diagnostics over IP | Services |
| Nm / CanNm | Network Management | Services |
| ComM | Communication Manager | Services |
| NvM | NVRAM Manager | Services / MEM |
| MemIf | Memory Abstraction Interface | ECU Abstraction |
| Fee / Ea | Flash EEPROM Emulation / EEPROM Abstraction | ECU Abstraction |
| Fls / Eep | Flash / EEPROM driver | MCAL |
| Dcm | Diagnostic Communication Manager (UDS) | Services / DIAG |
| Dem | Diagnostic Event Manager (DTCs) | Services / DIAG |
| FiM | Function Inhibition Manager | Services / DIAG |
| Det | Development Error Tracer | Services |
| EcuM | ECU State Manager | Services |
| BswM | BSW Mode Manager | Services |
| WdgM / WdgIf / Wdg | Watchdog Manager / Interface / driver | Services→MCAL |
| Os | AUTOSAR Operating System | Services |
| Csm / CryIf / Crypto | Crypto Service Mgr / Interface / driver | Services→MCAL |
| SecOC | Secure Onboard Communication | Services / COM |
| Adc/Pwm/Dio/Port/Icu/Gpt/Spi/Mcu | I/O & core drivers | MCAL |
| IoHwAb | I/O Hardware Abstraction | ECU Abstraction |

## Ports & interfaces
| Term | Meaning |
|------|---------|
| P-Port / R-Port | Provide port / Require port |
| S/R | Sender-Receiver (data) |
| C/S | Client-Server (operation) |
| Runnable | SWC function called by the RTE |
| RTE event | Trigger for a runnable (timing, data-received, op-invoked, mode) |

## Communication data units
| Term | Meaning |
|------|---------|
| Signal | Application data element |
| I-PDU | Interaction-layer PDU (packed signals) |
| N-PDU | Network-layer PDU (transport/segmentation) |
| L-PDU / Frame | Data-link frame on the bus |
| SOME/IP | Scalable service-Oriented MiddlewarE over IP |
| SOME/IP-SD | SOME/IP Service Discovery |
| DDS | Data Distribution Service (alt. binding) |

## OS
| Term | Meaning |
|------|---------|
| OSEK/VDX | Standard AUTOSAR OS derives from |
| Basic / Extended task | Run-to-completion / can block on events |
| Cat 1 / Cat 2 ISR | No-OS / OS-aware interrupt |
| PCP | Priority Ceiling Protocol (resources) |
| Alarm / Counter / Schedule Table | Periodic activation mechanisms |
| BCC / ECC | Basic / Extended Conformance Class |
| IOC | Inter-OS-application Communicator (multicore) |

## Adaptive (`ara::` clusters)
| Term | Meaning |
|------|---------|
| ara::com | Communication Management |
| ara::exec | Execution Management |
| ara::sm | State Management |
| ara::per | Persistency |
| ara::diag | Diagnostics |
| ara::phm | Platform Health Management |
| ara::crypto | Cryptography |
| ara::log | Log & Trace |
| ara::core | Core types (Result, Future, ErrorCode) |
| UCM | Update & Configuration Management (OTA) |
| IAM | Identity & Access Management |
| Function Group | Set of apps that change state together |
| Manifest | ARXML deployment/config artifact |
| Skeleton / Proxy | Server-side / client-side generated service object |

## Safety & security
| Term | Meaning |
|------|---------|
| ISO 26262 | Automotive functional safety standard |
| ASIL A–D / QM | Automotive Safety Integrity Level (D highest) |
| E2E | End-to-End protection (CRC + counter + Data ID) |
| SecOC | Secure Onboard Communication (MAC + freshness) |
| HSM | Hardware Security Module |
| MPU | Memory Protection Unit (partitioning) |
| DTC | Diagnostic Trouble Code |
| UDS | Unified Diagnostic Services (ISO 14229) |

## Format & process
| Term | Meaning |
|------|---------|
| ARXML | AUTOSAR XML exchange format |
| EcuC | ECU Configuration (description) |
| BSWMD | Basic Software Module Description |
| ECU Extract | Per-ECU slice of the System Description |
| Artop | Eclipse AUTOSAR Tool Platform (free) |
