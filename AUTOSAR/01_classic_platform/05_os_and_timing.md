# Classic Platform 05 — AUTOSAR OS & Timing

## 1. Origins: OSEK/VDX
AUTOSAR OS is an extension of **OSEK/VDX OS**, a statically configured real-time operating system. "Static" means all tasks, resources, alarms, and events are defined at build time via **OIL/ARXML** and fixed — no dynamic creation. This determinism is what lets safety cases be made.

## 2. Core objects
- **Task:** the schedulable unit. Two kinds:
  - **Basic task** — runs to completion or self-terminates; cannot block/wait. States: suspended → ready → running → suspended.
  - **Extended task** — can `WaitEvent()` and block; adds a *waiting* state.
- **ISR:** interrupt service routine. **Category 1** = no OS interaction, lowest latency. **Category 2** = may call OS services (activate tasks, set events).
- **Event:** a signaling mechanism for extended tasks (`SetEvent`/`WaitEvent`/`ClearEvent`).
- **Resource:** mutual-exclusion object using the **Priority Ceiling Protocol (OSEK PCP)** to prevent priority inversion and deadlock. `GetResource`/`ReleaseResource`.
- **Alarm:** attached to a **Counter** (often a hardware timer tick). When the counter reaches the alarm's value it can activate a task, set an event, or call a callback. Alarms are how periodic activation is built.
- **Schedule Table:** a more deterministic alternative to alarms — a statically defined sequence of expiry points with actions, good for time-triggered systems and easier to synchronize.

## 3. Scheduling
- **Priority-based, fixed-priority scheduling.** Higher-priority ready task preempts.
- **Scheduling policy per task:** *preemptive* (can be preempted at any point) or *non-preemptive* (runs to a scheduling point). Mixed systems are common.
- **Conformance classes** describe capability combinations: **BCC1/BCC2** (Basic), **ECC1/ECC2** (Extended). BCC = basic tasks only; ECC = includes extended tasks with events; the "2" variants allow multiple task activations / more than one task per priority.

## 4. Protection (why AUTOSAR OS ≠ plain OSEK)
AUTOSAR added protection features needed for safety (ISO 26262):
- **Timing protection:** budgets for execution time, inter-arrival time, and lock time; a task overrunning its budget is caught.
- **Memory protection:** uses the MPU to isolate **OS-Applications** (groups of tasks/ISRs) so a fault in one partition cannot corrupt another. Trusted vs non-trusted OS-Applications.
- **Service protection:** checks that OS calls are legal from the current context.
- **Protection hook:** invoked on a protection violation to decide recovery (kill task, shut down OS-Application, reset).

## 5. Multi-core
AUTOSAR OS supports **multi-core** microcontrollers: tasks are statically assigned to cores; cross-core activation and spinlocks (`GetSpinlock`) provide coordination. The **IOC (Inter-OS-application Communicator)** handles data exchange across cores/partitions when the RTE needs it.

## 6. How timing gets built (typical)
1. A hardware timer drives a **Counter** with a fixed tick (e.g. 1 ms).
2. **Alarms** or a **Schedule Table** expire at multiples of the tick and **activate tasks** (e.g. a 10 ms task, a 100 ms task).
3. The RTE maps **runnables** onto these tasks; a periodic runnable ends up in the task whose period matches its `TimingEvent`.
4. Interrupts (Cat 2) from the COM/driver layers activate tasks or set events for event-driven processing.

So an SWC's "run every 10 ms" becomes: timer → counter → alarm → activate Task_10ms → RTE task body calls your runnable.

## Self-check
1. Difference between a basic and an extended task; which can block?
2. What protocol does AUTOSAR OS use for resources, and what problem does it solve?
3. What is an alarm attached to, and what three actions can it perform on expiry?
4. Name two protection features AUTOSAR OS adds beyond OSEK and why they matter for ISO 26262.
