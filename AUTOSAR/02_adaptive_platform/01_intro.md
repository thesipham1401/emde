# Adaptive Platform 01 — Introduction

## 1. Why a second platform
The Classic Platform is superb for deterministic, resource-constrained control ECUs, but it can't easily host the high-performance, frequently-updated software that ADAS, autonomous driving, and connected/infotainment functions need: big multicore SoCs, cameras and lidar, machine-learning stacks, Ethernet backbones, and over-the-air updates. The **Adaptive Platform (AP)**, introduced in **R17-03 (2017)**, targets exactly this.

Headline differences vs Classic:

| Aspect | Classic Platform | Adaptive Platform |
|--------|------------------|-------------------|
| OS | OSEK-derived RTOS, static | POSIX (PSE51 profile) — Linux, QNX, PikeOS, etc. |
| Language | C | C++ (modern C++, standardized `ara::` API) |
| Configuration | Fully static at build time | Statically deployed but **dynamically** managed at runtime |
| Scheduling | Fixed-priority tasks | POSIX processes/threads, can start/stop apps |
| Communication | Signal/PDU (VFB via RTE) | **Service-oriented (SOA)** via `ara::com` over SOME/IP or DDS |
| Memory | Often no MMU; MPU partitions | Full MMU, process isolation |
| Typical HW | Microcontroller (AURIX, S32K) | Microprocessor/SoC (multi-core A-profile, GPUs) |
| Use cases | Powertrain, body, chassis | ADAS/AD, domain & zonal controllers, connectivity |

They are complementary, not competitors — a modern car runs many Classic ECUs plus a few Adaptive ones, bridged by Ethernet/SOME/IP and the Foundation standard.

## 2. Core concepts
- **Adaptive Application:** a process running on the POSIX OS, using the `ara::*` APIs. Applications are relatively independent and can be updated individually.
- **Service-Oriented Architecture (SOA):** instead of hard-wired signals, applications **offer** and **find** services at runtime. A service has methods, events, and fields. Discovery is dynamic (Service Discovery).
- **Manifest:** the deployment/configuration artifact (ARXML-based) that tells the platform how to start an application, what services it provides/consumes, resource limits, machine mapping, etc. There are execution manifests, service-instance manifests, and machine manifests.
- **ara (AUTOSAR Runtime for Adaptive applications):** the standardized C++ API surface. Everything an app uses — communication, state, logging, persistence — is an `ara::` interface.

## 3. Deployment model
Adaptive is "adaptive" because software can be **integrated and even changed after production**: apps are loadable, updatable over the air, and the platform manages their lifecycle. It is still *deterministic where it needs to be* — safety-relevant apps run under controlled resource budgets — but it trades some static rigidity for flexibility.

## 4. Language note
The Adaptive API is modern C++ and leans on value-based error handling (`ara::core::Result`, `ara::core::Future`) rather than exceptions in many paths. As of **R25-11**, AUTOSAR also released **Rust** support for the Adaptive Platform, reflecting the industry's move toward memory-safe systems languages for safety-critical code.

## Self-check
1. Give three concrete differences between Classic and Adaptive (OS, language, communication).
2. What is a Manifest and what does it configure?
3. What does SOA mean here, and how do apps find each other?
4. Are Classic and Adaptive competitors? Explain.
