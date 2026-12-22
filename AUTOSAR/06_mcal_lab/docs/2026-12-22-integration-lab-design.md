# Integration lab: design (I1–I5) and I1 in detail

Status 2026-12-22, branch `feat/integration-lab` (from `feat/mcal-lab` 34c1104). Decisions made with the user in brainstorming on
2026-12-22; the user then asked for the rest to be done without check-ins, following the recommended options.

## 1. Purpose

The MCAL lab teaches driver writing. The integration lab teaches the **integrator's** work on the same virtual MCU and board:
configure an AUTOSAR-style OS, map runnables to tasks, choose priorities and offsets, protect shared data, size stacks, order the
start-up, and debug the faults that come from getting these wrong. The OS is provided, like a vendor OS: the learner reads it,
configures it and integrates against it, but does not write it.

User decisions (2026-12-22):

| Question | Decision |
|---|---|
| Role | Integrator: the OS is given; the learner configures, maps, measures and debugs |
| Topics | Tasks and timing; shared data; ISRs and stack; start-up (EcuM/BswM): all four |
| How to observe | A Timeline tab on the dashboard (Gantt of tasks and ISRs) plus a timing report on the command line |
| OS implementation | A lab mini OS inside the virtual MCU (approach A), single stack, basic tasks, virtual time |

## 2. Milestones

| # | Milestone | Learner steps |
|---|---|---|
| **I1** | OS core: counter and alarms on an STM compare, basic tasks with priorities, full and non preemption, multiple activation, ISR nesting by priority, every interrupt framed by the OS (OsIsr), OS errors as events. Os module in the ARXML, generator. Timeline tab and `build.py timing` | 19: run the application on the OS. 20: meet the timing requirements |
| **I2** | Shared data: `GetResource`/`ReleaseResource` (priority ceiling, task and ISR resources), `SuspendAll/OSInterrupts`, `DisableAllInterrupts`, lock-time measurement, a race detector, RTE exclusive areas (§12) | 21: protect the shared data within the lock budgets |
| **I3** | ISR category 1 and 2 rules, worst-case ISR latency, stack model per task and one interrupt stack with watermarks, stack overflow, ProtectionHook (§13) | 22: classify the ISRs, size the stacks |
| **I4** | Start-up: EcuM init lists from the configuration around StartOS, OsTaskAutostart, the RTE start after StartOS from an init task (BswM left out: §15) | 23: order the start-up |
| **I5** | Integration scenarios (planted faults, the M4 framework): scenarios 15 to 21 (§14), 22 to 24 for the start-up (§15) | debugging |

Each milestone has its own spec section or file and plan. This file holds the overall design and I1.

## 3. I1: scope

- **AURIX only**, as steps 8–18 (SPC58 has no SPI and no Comms).
- **In I1**: basic tasks (priority, `OsTaskSchedule` FULL or NON, `OsTaskActivation`), one hardware counter on an STM compare
  channel, cyclic or single alarms whose action is ActivateTask (autostart with an offset, or SetRelAlarm/SetAbsAlarm),
  every CPU interrupt framed by the OS: an OsIsr per interrupt source (category 2), nesting by priority, task switch at the end of
  the outermost ISR, OS errors reported as events, trace events and statistics, the Timeline tab and the timing report.
- **Not in I1**: resources and interrupt locks (I2), category 1 ISRs and stacks (I3), EcuM and BswM (I4), scenarios (I5),
  extended tasks and events, schedule tables, timing protection, OS-Applications, multicore, hooks written by the learner.

## 4. I1: architecture

```
06_mcal_lab/
├── os/                       the OS (provided: read it, do not change it)
│   ├── Os.h                  the API (an OSEK/AUTOSAR OS subset) and the configuration types
│   ├── Os.c                  kernel: ready queue, single-stack preemption, counter and alarms, ISR frame, errors
│   └── Os_Trace.c            context switches -> events, execution and response times, CPU load, runnable statistics
├── app/os/                   the application on the OS (the application in app/ stays as it is)
│   ├── main_os.c             EcuM_Init (I4: the init lists, then StartOS); before I4 it started the drivers by hand
│   ├── Runnables.c|h         the runnables RE_<Name>_<period> the learner maps to tasks, with their CPU cost and lab trace hooks
│   ├── Tasks.c               LEARNER: the TASK() bodies that call the runnables
│   └── reference/Tasks.c     the reference mapping
├── config/aurix/Mcal.arxml   + module Os (the learner's: OsCounter given, tasks, alarms and OsIsrs to add)
└── tools/                    gen_config.py writes gen/os/Os_Cfg.c|h; build.py --os, timing, steps 19 and 20;
                              timing.py (requirements §5 and the report); timeline_view.mjs and the Timeline tab
```

Two builds side by side. `build.py run` / `app` / `test` and the dashboard without `--os` link `app/` exactly as before, so steps
1–18 and the 14 scenarios do not change. `--os` links `os/` and `app/os/` (not `app/App.c` and `app/main.c`) into
`build/aurix/os_app.exe`. Interrupt nesting is switched on by `StartOS` only; a reset of the virtual MCU switches it off again.

The generated OS configuration goes to `gen/<kind>/os/` (not globbed by the other builds: `Os_Cfg.c` names the task functions,
which only the OS build has). The C test program links `os/` too, for the kernel's own suite, but never `Os_Cfg.c`: the kernel
tests build their configurations in C and hand them to the kernel with `Os_Lab_UseConfig`.

## 5. I1: the virtual MCU changes

1. **Interrupt nesting** (`Vmcu_SetIrqNesting(1)`). Off (default, and after every reset): unchanged, one ISR at a time. On: a
   pending request is taken while it has a higher priority (SRPN) than the ISR that is running, so ISRs nest by priority; equal or
   lower requests wait until the running one returns. A request is never taken by the ISR of the same priority level.
2. **ISR gate** (`Vmcu_SetIsrGate(enter, leave)`): with a gate set, `enter(src, prio)` runs before an ISR and decides whether
   the installed handler runs (0: the request is dropped, the OS reports it); `leave(src)` runs after the handler, after the
   priority level is back to the interrupted one. The OS's leave hook switches tasks at the end of the outermost ISR. Without a
   gate, unchanged.
3. **CPU work** (`Vmcu_Compute(ns)`): the CPU executes ns of code. Unlike `Vmcu_RunFor`, which waits ns of wall time, time spent
   in interrupts (and, with the OS, in preempting tasks) does not count, so a preempted runnable still takes its whole cost.
4. **ISR time with nesting**: `vmcu/load.c` keeps a small stack of open ISRs, so nested ISRs are counted once.

## 6. I1: the kernel

**Tasks.** Basic tasks (BCC1 and BCC2): suspended, ready, running. `OsTaskPriority` 0..255, a higher number is more urgent;
equal priorities run in activation order. `OsTaskActivation` 1..8 activations are queued; one more is `E_OS_LIMIT` and is lost.
`OsTaskSchedule` FULL: preemptable; NON: preempted by ISRs only, rescheduling at TerminateTask, ChainTask and Schedule.

**Single-stack preemption.** A task runs as a C call. When a higher-priority task becomes ready, the kernel calls it on top of the
running one at the next preemption point: the end of the outermost ISR (the ISR gate's leave hook), ActivateTask or ChainTask
called by a task, Schedule. The preempted task resumes when the call returns. Interrupts are taken only when virtual time moves
(a register access, `Vmcu_RunFor`, `Vmcu_Compute`, idle), so every run is the same, preemption included.

**TerminateTask and ChainTask** do not return: the kernel `longjmp`s back to the frame that started the task. A task function that
returns without TerminateTask is terminated by the kernel and reported as `E_OS_MISSINGEND` (AUTOSAR behaviour).

**Services** (OSEK names and return codes): `StartOS`, `ShutdownOS`, `ActivateTask`, `TerminateTask`, `ChainTask`, `Schedule`,
`GetTaskID`, `GetTaskState`, `GetActiveApplicationMode`, `GetCounterValue`, `GetElapsedValue`, `SetRelAlarm`, `SetAbsAlarm`,
`CancelAlarm`, `GetAlarm`, `GetAlarmBase`, `GetISRID`. Status codes `E_OS_ACCESS` 1 .. `E_OS_VALUE` 8 (OSEK), and the
AUTOSAR `E_OS_MISSINGEND`. A failing service returns its code and emits an `oserr` event (the lab's stand-in for ErrorHook;
learner hooks are not in I1). Task-only services called from an ISR return `E_OS_CALLEVEL`.

**Counter.** One hardware counter, `OsCounterType` HARDWARE, driven by an STM compare channel (`OsCounterLabHwChannel`,
STM0_CMP0..STM1_CMP1, which no Gpt channel may use). `OsSecondsPerTick` (1e-4..1e-2 s) sets the OS tick; the generator turns it into
STM ticks from the Mcu clock setting, so an OS started before `Mcu_InitClock` ticks at the wrong rate: StartOS warns when the STM
does not run at the configured frequency. The counter's own ISR is framed like any other, as `Os_SystemTimer` with priority
`OsCounterLabIsrPriority`.

**Alarms.** `OsAlarmAction` ActivateTask only (I1). `OsAlarmAutostart`: `OsAlarmAlarmTime` (the first expiry, relative to StartOS;
at least 1 tick) and `OsAlarmCycleTime` (0 = single, else at least `OsCounterMinCycle`). Alarms that expire at the same tick act in
alarm order.

**ISRs.** Every CPU interrupt the drivers install is framed by the OS. `OsIsr` names the source (`OsIsrLabSource`, the lab
interrupt name, for example `QSPI0_RX` or `DMA_CH5`), its category (`CATEGORY_2` only in I1) and `OsIsrLabPriority`, the priority
the OS was told the ISR has. A request from a source with no OsIsr is dropped and reported (`oserr` "no OsIsr"): the driver's
handler does not run, as with a vendor OS's default handler. When the source's SRC priority (set by the driver from its own
configuration) is not the OsIsr priority, the OS warns once: the two configurations disagree (it matters for I2's
SuspendOSInterrupts).

**Lab deviations from AUTOSAR, written in the header:** StartOS returns when the simulation ends (it is the run's idle loop);
the drivers' `Irq_Install` stands in for the vector table entries an OS generator writes, and the driver's handler stands in for the
body of `ISR(name)`; errors are events, not ErrorHook calls.

## 7. I1: configuration (Os module in the ARXML)

```
Os (ECUC-MODULE-CONFIGURATION-VALUES)
├── OsCounter SystemTimer   OsCounterType HARDWARE, OsSecondsPerTick 0.001, OsCounterMaxAllowedValue, OsCounterMinCycle,
│                           OsCounterTicksPerBase, /Lab: OsCounterLabHwChannel STM1_CMP0, OsCounterLabIsrPriority
├── OsTask <name>           OsTaskPriority, OsTaskSchedule FULL|NON, OsTaskActivation
├── OsAlarm <name>          OsAlarmCounterRef -> counter
│   ├── OsAlarmAction/OsAlarmActivateTask    OsAlarmActivateTaskRef -> task
│   └── OsAlarmAutostart    OsAlarmAlarmTime, OsAlarmCycleTime, OsAlarmAutostartType RELATIVE
└── OsIsr <name>            OsIsrCategory CATEGORY_2, /Lab: OsIsrLabSource, OsIsrLabPriority
```

The generator checks every value and reference and names the parameter on error, as for the MCAL modules: duplicate names, a
counter channel that a Gpt channel also uses, a source that is not an interrupt of the MCU or two OsIsrs on one source, a cycle
below the minimum cycle. It writes `os/Os_Cfg.h` (task, alarm, ISR and counter IDs named by their SHORT-NAME, `DeclareTask`,
the tick in ns) and `os/Os_Cfg.c` (`Os_Config`). An ARXML without an Os module generates no OS files; `--os` then stops with
"no Os module in the configuration (step 19)".

## 8. I1: the application on the OS

`app/os/Runnables.c` defines the runnables, each a thin wrapper with a lab trace hook (begin, end) and a CPU cost:

| Runnable | Period | CPU cost | Deadline (from the period's alarm) | Calls |
|---|---|---|---|---|
| `RE_Ctrl_5ms` | 5 ms | 400 µs | 1 ms | a control-loop stand-in |
| `RE_Comms_10ms` | 10 ms | Comms_MainFunction | 1 ms | `Comms_MainFunction` (starts the due SPI items) |
| `RE_DoorLock_10ms` | 10 ms | 50 µs + DoorLock | 5 ms | `DoorLock_MainFunction` |
| `RE_Diag_100ms` | 100 ms | 4 ms | 50 ms | a diagnostic-job stand-in |

The same table is §5 Timing of the Requirements page (`tools/timing.py`); a Python test checks that the C table and the page agree.
A runnable must run once per period (no lost activations, no runs too many). The CPU load of every 10 ms window must stay at or
below 60 %. The deadline runs from the activation of the task job that runs the runnable (for an alarm-activated task, the alarm
expiry) to the runnable's end.

`app/os/main_os.c`: the reboot loop of `app/main.c`, the same driver initialisation as `App_Init` minus the 10 ms Gpt channel,
`Comms_Init`, `Os_Lab_DeclareRunnables`, `Os_Lab_UseConfig(&Os_Config)` and `StartOS(OSDEFAULTAPPMODE)`.

`app/os/Tasks.c` (learner): `TASK(<name>) { RE_...(); ...; TerminateTask(); }` for every OsTask. The starter file explains the
macro and has no task. The reference maps Ctrl to a 5 ms task (priority 30), Comms then DoorLock to a 10 ms task (priority 20),
Diag to a 100 ms task (priority 10), all FULL, alarms 5/10/100 ms with offsets 1, 2 and 3 ticks.

The reference OS application runs on `os_app_arxml` (tools/refcfg.py): the reference application's configuration (the fixture on
the board, with the Comms notifications) minus the test-only Gpt channels, plus the reference Os module.

## 9. I1: observation

**Events** (JSON lines, `--events`):

- `osMeta` once at StartOS: tasks (name, priority, schedule, activations), ISRs (name, source, priority; `Os_SystemTimer` first),
  runnables (name, period, deadline), the tick, the load window.
- `task` {t, id, ev}: `act`, `start`, `pre` (preempted), `res` (resumed), `end`, `lost`.
- `isr` {t, id, ev}: `enter`, `leave`; a dropped request is an `oserr`.
- `run` {t, id, ev, act}: runnable `begin` and `end`, act = the activation time of its job.
- `oserr` {t, service, error, text}.
- `osStats` every 100 ms and when StartOS returns: per task (activations, lost, exec max, response max, preemptions), per ISR
  (count, exec max, total ns), per runnable (runs, response max, deadline misses), CPU load (max and average of the 10 ms windows),
  error count.

**Timing report** `python tools/build.py timing [--ref] [--ms N] [--variant ...]`: builds and runs the OS application, prints
the tables of the last `osStats` against §5 Timing with a PASS/FAIL per requirement, and the OS errors.

**Timeline tab** (dashboard `--os`): one row per ISR and per task (by priority) and an Idle row; bars for running, light bars for
ready or preempted, an arrow for each activation, a red mark for a deadline miss or a lost activation; zoom, pan, follow, pause,
two cursors with the time between them; the statistics tables of the last `osStats`. The logic (segments from the events,
statistics, scales) is `tools/timeline_view.mjs`, tested by `tests/test_timeline_view.mjs`; `dashboard.html` draws.

## 10. I1: learner steps and checks

- **Step 19, run the application on the OS**: add the Os module (tasks, alarms, OsIsrs; the counter is given) to
  `config/aurix/Mcal.arxml` and write `app/os/Tasks.c`. Check `os_app_runs` (kind Os): the OS application builds, runs 1000 ms
  with no `oserr`, and every runnable ran once per period (±1 for the run's edges).
- **Step 20, meet the timing requirements**: choose priorities, preemption and offsets. Check `os_timing_meets_requirements`:
  every runnable within its deadline, no lost activation, CPU load at or below the budget, in a 1000 ms run.

With `--ref` both checks run the reference Tasks.c on the reference configuration.

## 11. I1: tests

- `tests/test_os_aurix.c` (step 0, provided code): the kernel on configurations built in C: alarms and periods, preemption
  order, FIFO at equal priority, non-preemptive tasks and Schedule, task-level ActivateTask, E_OS_LIMIT and multiple activation,
  TerminateTask from a nested call, ChainTask, E_OS_MISSINGEND, E_OS_CALLEVEL, ISR nesting by priority, task switch only at the
  outermost ISR's end, `Vmcu_Compute` with preemption, a source without OsIsr, a priority mismatch, SetRelAlarm/CancelAlarm/GetAlarm,
  the timer-frequency warning, statistics.
- vmcu: nesting off is unchanged (the whole existing suite), nested ISR load counted once.
- `tests/test_gen.py`: the Os module (valid configuration, each error).
- `tests/test_timing.py`: §5 table agrees with `Runnables.h`, report formatting, the requirement evaluation.
- `tests/test_timeline_view.mjs`: segments, preemption, statistics, scales.
- The reference passes steps 19 and 20; a configuration with Diag above Ctrl fails step 20 on Ctrl's deadline.

## 12. I2: shared data (done 2026-12-22, autonomous run)

Written and built in the same autonomous run as I1, following the recommended options; no separate plan file. What the learner
learns: which data is shared between contexts that can preempt each other, the three ways to protect it (interrupt lock, OS
resource, placement), what each costs (interrupt latency, blocking), and how to prove the result rather than hope for it.

**Virtual MCU.** `Vmcu_SetIrqMask(level)`: a request whose priority is below the level waits pending (0 none, 256 all); lowering
the mask takes the waiting requests at once. A request at priority 0 (the Gpt driver's SRPN) can be masked too, hence "below".

**Kernel** (`os/Os.c`):

- Resources (OSEK priority ceiling): `OsResource` (STANDARD), referenced by `OsTaskResourceRef` and `OsIsrResourceRef`. The
  generator computes the ceiling (the highest priority of the referencing tasks) and the interrupt mask (1 + the highest priority
  of the referencing ISRs). `GetResource` raises the caller to the ceiling (a task is not preempted by tasks up to it) and the CPU
  mask to the resource's mask (the ISRs that share it wait). `RES_SCHEDULER` (fixed ID 0xFE) has every task's priority.
  Errors: E_OS_ID, E_OS_ACCESS (held already, or the caller does not reference it), E_OS_NOFUNC (not held, or not the last one
  taken: release in reverse order), E_OS_CALLEVEL (RES_SCHEDULER from an ISR). TerminateTask, ChainTask and Schedule with a
  resource held: E_OS_RESOURCE, the task carries on. A task or ISR that ends holding one: the OS releases it, E_OS_RESOURCE.
- Interrupt locks: DisableAll/EnableAll (not nestable), SuspendAll/ResumeAll and SuspendOS/ResumeOS (nestable). SuspendOS masks the
  category 2 ISRs: in I2 every ISR (category 1 comes with I3). OS services with interrupts locked: E_OS_DISABLEDINT. A task or ISR
  that ends with a lock: the OS restores it, E_OS_DISABLEDINT. Enable/Resume without its pair, DisableAll twice: refused with
  E_OS_NOFUNC (AUTOSAR ignores them silently; the lab reports them).
- Trace: a `lock` event {t, id, ev get|rel, hold} per lock change; locks are the resources, RES_SCHEDULER, `AllInterrupts`
  (DisableAll and SuspendAll) and `OSInterrupts`; `osMeta.locks` names them, `osStats.locks` counts them and gives the longest hold.

**Race detector** (`os/Os_Race.c`). The application declares its shared data and frames each access (`Os_Lab_DataBegin/End`). At
each access: for every other context known to access the item, one of the two writing, could it preempt the running context now?
(An ISR: not masked and above the running ISR. A task: the running context is a preemptive task, the counter's ISR is not masked,
and the other's priority is above the running task's priority, raised by the ceilings it holds.) If so the access is unprotected:
counted, and a `race` event once per pair of contexts. An access that really overlapped another context's unfinished access is
counted as torn (and a `race` event of kind torn). The check does not depend on the preemption happening in this run, as a static
analysis would; the first access of a context is checked against the contexts seen so far.

**Exclusive areas** (the RTE's job, lab stand-in `app/os/Rte_Ea.h`). The runnables call `Rte_Enter(EA_x)`/`Rte_Exit(EA_x)`. The
integrator picks the mechanism in a new module **Rte**: one `RteExclusiveAreaImplementation` per area, named after it (AUTOSAR nests
it in `RteSwComponentInstance`; the lab keeps it flat), with `RteExclusiveAreaImplMechanism` ALL_INTERRUPT_BLOCKING,
OS_INTERRUPT_BLOCKING, OS_RESOURCE (+ `RteExclusiveAreaOsResourceRef`) or COOPERATIVE_RUNNABLE_PLACEMENT (nothing). An area with no
implementation is COOPERATIVE_RUNNABLE_PLACEMENT. The generator writes `os/Rte_Ea_Cfg.h`.

**The application.** `main_os.c` now starts the Gpt 10 ms channel; its notification runs in the Gpt interrupt (STM0_SR0, SRPN 0),
which needs an OsIsr. Two shared items:

| Data | Writer | Reader | Area | Right answer | Wrong answers and what they show |
|---|---|---|---|---|---|
| `DiagData` (8 words) | RE_Diag_100ms, 80 µs | RE_Ctrl_5ms, 8 µs | EA_DiagData | OS_RESOURCE, referenced by both tasks | none: races; an interrupt lock: 80 µs over the 20 µs budget; a resource Ctrl's task does not reference: E_OS_ACCESS; Diag NON preemptive: no race but Ctrl misses its deadline (step 20) |
| `Sample` (4 words) | Gpt 10 ms ISR, 8 µs | RE_Ctrl_5ms, 8 µs | EA_Sample | OS_INTERRUPT_BLOCKING (or OS_RESOURCE referenced by the task and the ISR) | none: races; a resource the ISR does not reference: E_OS_ACCESS in the ISR and the race stays |

The CPU costs of Ctrl and Diag are unchanged (the accesses are part of them), so the step 20 timing stays as in I1.

**Step 21, protect the shared data**: check `os_shared_data_protected` (kind Os), same run as steps 19 and 20: no unprotected and no
torn access, every interrupt lock at most 20 µs, every resource held at most 200 µs (Requirements §5, `OS_APP_*_BUDGET_US` in
`Runnables.h`, `tools/timing.py`).

**Observation.** `build.py timing` adds the Locks and Shared data tables and the first race of each kind. The Timeline tab draws a
resource held as an orange line and an interrupt lock as a pink line on top of the row that held it, a race as a red ◆, and adds
the Locks and shared data tables.

**Tests.** `test_os_aurix.c` +19 (ceiling, above-ceiling preemption, unreferenced resource, TerminateTask with a resource, release at
the end, reverse order, ISR resource mask, ISR GetResource, ISR end, SuspendAll, DisableAll, SuspendOS, E_OS_DISABLEDINT, lock
restored at a task's end, Resume without Suspend, race and torn, resource-protected data, ISR-shared data with and without
SuspendOS, one race event per pair); `test_os_gen.py` +9; `test_timing.py` +6; `test_os_steps.py` +4 cases (no areas, NON Diag
needs no lock, interrupt lock over budget, Sample resource with and without the ISR reference); `test_timeline_view.mjs` +7.

## 13. I3: ISR categories and stacks (done 2026-12-22, autonomous run)

**Goal.** The integrator decides which ISR may bypass the OS and how much RAM each stack gets, from measurements, as on a
real ECU (a latency requirement, a stack watermark with a margin, a RAM budget).

**Kernel** (`os/Os.c`). `OsIsrCategory` CATEGORY_1 or CATEGORY_2. `SuspendOSInterrupts` and the resources mask only the
category 2 ISRs and the counter's ISR (`os_isr_mask` skips category 1). A category 1 ISR that calls an OS service other than
the four All-interrupt services gets `E_OS_CALLEVEL` (lab; AUTOSAR: undefined). The lab still frames category 1 ISRs at the
virtual MCU's gate, so the Timeline shows them (a real OS does not see them).

Stack model: the host runs every task and ISR on its own C stack, so the OS counts bytes. A task starts with
`OS_LAB_TASK_FRAME_BYTES` (96) used on its own stack (`OsTaskLabStackSize`, default 1024); each ISR adds
`OS_LAB_ISR_FRAME_BYTES` (64) to the one interrupt stack (`OsOS/OsLabIsrStackSize`, default 1024), so nested ISRs add up; the
application declares the rest with `Os_Lab_StackPush/Pop`. Watermarks: per task, the interrupt stack, and what each ISR used
itself (for the worst-case nesting). Past the end is a stack fault, caught at the push as a guard region or the MPU would:
`ProtectionHook(E_OS_STACKFAULT)`; `PRO_TERMINATETASKISR` ends a task (longjmp to its frame; resources and locks given back
with errors, its open shared-data accesses closed); in an ISR, or for any other answer, `ShutdownOS(E_OS_STACKFAULT)` (the lab
cannot end an ISR halfway). The lab always calls the hook (AUTOSAR: only with `OsProtectionHook`).

**Application.** `app/os/Runnables.h`: the stack each runnable and the Gpt sampler use (240, 304, 112, 448, 48 bytes), the
DMA latency requirement (5 µs), the margin (20 %) and the RAM budget (2048 bytes). `main_os.c` provides the ProtectionHook.

**Configuration.** Os: `OsIsrCategory`, `OsTaskLabStackSize`, `OsOS/OsLabIsrStackSize` (128..16384, multiple of 8, optional).
The generator refuses a category 1 ISR at or below the highest category 2 ISR or the counter, or with an `OsIsrResourceRef`.
The DMA's priority is the Spi driver's `SpiLabIrqPriority`: the learner changes it in the Spi module too (`tools/oscfg.py`
patches it for the reference: `spi_irq_priority`).

**Reference.** `IsrSpiDmaRx` CATEGORY_1 at 60 (the counter is 50); Task_5ms 424, Task_10ms 504, Task_100ms 680, interrupt stack
304 bytes: peaks 336, 400, 544 and 240 nested (64 + 64 + 112), at most 80 % each, 1912 bytes in all.

**Checks** (`tools/timing.py`, step 22 `os_isrs_and_stacks`). Latency: the longest lock that masks the ISR (DisableAll/SuspendAll
always, SuspendOS for category 2, a resource whose mask is above its priority) plus every more urgent ISR's longest execution
once, from the run's measurements. Stacks: need (the peak; the interrupt stack: the larger of its peak and the sum of the ISRs'
own peaks) at most 80 % of the size; the sizes within 2048 bytes; an overflow is reported as such.

**Observation.** `build.py timing`: the ISR table gains category, latency, requirement; a Stacks table. Timeline tab: the ISR
table's category column, a Stacks table and the RAM line (osMeta `stacks`, `stackBudget`, ISR `cat`, lock `mask`; osStats
`stacks`, ISR `stack`).

**Tests.** Kernel 51 (6 new: category 1 not masked by SuspendOS, category 1 calling the OS, task peak, nested ISRs, task
overflow through the hook, interrupt-stack overflow shuts down); OsGen 37; Timing 27; os_steps 13 (5 new wrong answers);
timeline_view 62.

**Lab deviations.** Category 1 ISRs are traced; the OS refuses their services instead of leaving them undefined; stack use is
declared, not measured from memory; the hook is always called; an ISR cannot be ended by `PRO_TERMINATETASKISR`.

## 14. I5: integration scenarios (done 2026-12-22, autonomous run, before I4)

**Goal.** The integrator's daily job: a customer report, a configuration, a trace; find the parameter. I5 came before I4 because
it needs only I1 to I3 and reuses the M4 framework (`tools/scenario.py`).

**Framework.** A scenario file may say `"os": true`: its faults apply to `refcfg.os_app_arxml` (the app on the OS with the
reference Os and Rte modules), and `build_scenario` builds the OS application (`build.build_os_app(..., appdir=<the copy of
app/>)`) as `build/scenario/NN/app.exe`, so `dashboard.mjs --scenario N` runs it and the page opens the Timeline tab on its
osMeta. `scenario.py N` prints the timing report of the run instead of the SPI summary (no register snapshot, no checker:
those are MCAL tools). The symptom matcher gains `{"gt": n}`. Each scenario's fault fails one integration step
(`test_scenario_runs.OS_STEP`).

**Scenarios.**

| # | Fault | Symptom | Step |
|---|---|---|---|
| 15 | `Task_100ms/OsTaskPriority` 40 | Ctrl misses every 100 ms | 20 |
| 16 | `Task_100ms/OsTaskSchedule` NON | the same, priorities right | 20 |
| 17 | `EA_Sample` COOPERATIVE_RUNNABLE_PLACEMENT | torn samples | 21 |
| 18 | `EA_DiagData` ALL_INTERRUPT_BLOCKING | every ISR 80 µs late | 21 |
| 19 | `Task_100ms/OsTaskLabStackSize` 512 | no diagnostic record, stack faults | 19 |
| 20 | `SpiDriver/SpiLabIrqPriority` 10 | OS warning; the category 1 DMA ISR masked by SuspendOS | 22 |
| 21 | `IsrGpt10ms/OsIsrLabSource` STM0_SR1 | the sample stops, E_OS_ID every 10 ms | 19 |

**ISR priorities.** Scenario 20 made the configured and the real priority differ: osMeta's ISRs carry `hw`, the SRPN the
driver set before StartOS, and `timing.latency` uses it (SuspendOS masks every ISR up to the highest category 2 one, whatever
its category); the report prints `60!10` (configured!real).

**Tests.** test_scenarios 15 (21 files, 7 OS); test_scenario_runs builds all 21 and a clean OS build, each OS scenario shows its
symptom and fails its step, the clean builds show no symptom.

## 15. I4: start-up (done 2026-12-22, autonomous run)

**Goal.** The integrator owns the start-up order: which init function runs where, before or after the OS. Customer reports
like "the chips do not answer after a configuration change" or "a Det error at every start-up" are often an order problem.

**Scope.** EcuM's two halves, no BswM (the user chose to start with EcuM): `EcuM_Init` runs `EcuMDriverInitListZero`, then
`EcuMDriverInitListOne`, then `StartOS`; `EcuM_StartupTwo`, called from an autostart task, runs the lab container
`EcuMLabDriverInitListTwo`, the stand-in for what BswM's start-up rules do after StartOS (the RTE start). No sleep, shutdown,
wake-up validation or post-build selection (one configuration; ListZero still may not hold a `POSTBUILD_PTR` function).
A reduced BswM (rules, mode requests) can follow as its own milestone.

**Code.**
- `ecum/EcuM.h|c` (given): the item table type `{ Name, Init }`, `EcuM_Init`, `EcuM_StartupTwo` (once per start-up; a second
  call warns), one wrapper per init function (`EcuM_Lab_<Module>_<Service>`), each returning `Std_ReturnType`. Events:
  `ecumMeta {configured, lists}` first, then `ecum {list, item, t, ns, ok}` per function; `E_NOT_OK` also warns.
- OS: `OsTaskAutostart` (sub-container of `OsTask`; `Os_TaskConfigType.Autostart`): StartOS activates those tasks after the
  alarms and dispatches before it idles. One application mode.
- `app/os/main_os.c`: resets, `Runnables_Declare`, `EcuM_Init` in the reboot loop; `Rte_Start` (the Gpt 10 ms sampling) moved
  out of the old `drivers_init`.
- Generator: module `EcuM`, items by `EcuMModuleID` + `EcuMModuleService` (+ optional `EcuMModuleParameter`), in document
  order; errors: unknown function, a function twice, a parameter that is not the function's, `POSTBUILD_PTR` in ListZero, an
  EcuM module without Os. Writes `os/EcuM_Cfg.c`; without the module, `ECUM_DEFAULT` (the pre-I4 order, `Configured` FALSE).
- `tools/oscfg.py`: `ecum_module(spec)`; REFERENCE gains `Task_Init` (last, so the other tasks keep their ids; priority 40,
  autostart, 128 bytes) and `"ecum"`.

**The order (Requirements §6, `timing.ECUM_ORDER`).** Det first; Mcu Init → InitClock → WaitPllLocked → DistributePllClock;
Port after Mcu.Init; Gpt after DistributePllClock; Spi after Port and DistributePllClock; DoorLock after Port; Comms after Spi
and Port; Rte.Start after Gpt.Init, after StartOS. Drivers before StartOS. Step 23 (`timing.startup_problems`) reads the
executed order (an item is after StartOS when an osMeta came between the ecumMeta and it): EcuM configured, every function
once (a ListTwo function that never ran: no autostart task calls `EcuM_StartupTwo`), Det first, every pair, ListTwo not
before StartOS, no driver after it, no function failed.

**What a wrong order does in the lab.** Port after Comms: `BoardUp_Init` gets no answer, Comms `E_NOT_OK`, no SPI traffic
(and the DMA ISR never runs). DistributePllClock before WaitPllLocked: Det `MCU_E_PLL_NOT_LOCKED`, the MCU stays on the
oscillator. No init task: the Gpt 10 ms channel never starts; RE_Ctrl_5ms reads the same sample (steps 19–22 pass). Gpt or
Spi before the PLL, DoorLock before Port, Rte.Start before StartOS: no symptom in the virtual MCU; step 23 names the rule.

**Observation.** The timing report's Start-up table (StartOS between the lists, the verdict and the reasons; `scenario.py`
hides the reasons); the Timeline tab's Start-up table (`timeline_view.startupRows`; late pages get `ecumHistory` from
`dashboard_state.mjs`).

**Scenarios.** 22: `Port_Init` and `Comms_Init` swap their `EcuMModuleID` (Port after Comms); 23: `Mcu_WaitPllLocked` and
`Mcu_DistributePllClock` swap their `EcuMModuleService`; 24: the reference `Task_Init` no longer calls `EcuM_StartupTwo`
(an app fault). Each fails step 23.

**Tests.** Kernel: autostart tasks run at start by priority (Os 52). Generator: reference and default `EcuM_Cfg.c`, the
autostart row, four EcuM errors and EcuM without Os (OsGen 44). Timing: the catalog equals the generator's, the reference
order, every rule on synthetic events, the report (Timing 41). OS steps: the reference passes 19–23; no EcuM module; Port
late; no init task (16). Datasheet §6. Timeline 67, dashboard 77/48. Scenarios 24 files, runs 24.

## 16. I6: modes, a reduced BswM (done 2026-12-22)

**Goal.** The integrator configures the ECU's life: run while the ignition (KL15) is on, a post-run after it goes off, then
an orderly shutdown to sleep, and a wake-up over CAN. Customer reports like "the ECU drains the battery after ignition off" or
"it never sleeps" are mode problems: a rule, a mode value, an action list or a main function.

**Scope (reduced).** BswM with generic and EcuM-indication mode request ports and the lab's timer ports, EQUALS/EQUALS_NOT
conditions, AND/OR/NAND/XOR expressions, rules with true and false action lists (TRIGGER or CONDITION), actions user callout,
timer start/stop and `EcuMGoDownHaltPoll`. One shutdown target, OFF (the TCAN2451 cuts VCC1). Not done: ComM, NvM, the other
BswM sources and actions, EcuM's wake-up validation and sleep targets other than OFF, post-build BswM selection. BswM does not
take over the start-up rules (ListTwo stays EcuM's, I4).

**Code.**
- `bswm/BswM.h|c` (given): tables `{Ports, Conditions, Expressions, Rules, Lists, Actions, Timers}`; `BswM_Init` (from
  `EcuM_StartupTwo`, before ListTwo; `BswM_EcuM_CurrentState(RUN)` after it), `BswM_RequestMode`, `BswM_EcuM_CurrentState`,
  `BswM_MainFunction`. A request sets the port's mode and arbitrates every rule that uses the port (IMMEDIATE) or marks it
  for the main function (DEFERRED; a request from inside an arbitration is deferred too). A port without `BswMModeInitValue`
  is `BSWM_MODE_UNDEFINED` until its first request; a rule that uses it is not arbitrated. Timers measure time (expired in the
  first main function call at which the value has passed, to half a period): a real BswM counts calls, which makes a timer
  started just before the call in the same job one period short. Events `bswmMeta`, `bswm {ev: main, mode, rule, list,
  action, abort}`; an unknown requester or a mode above `BswMRequestedModeMax` warns once (AUTOSAR's Det codes in the text).
- `ecum/EcuM.c`: `EcuM_GoDownHaltPoll(caller)`: `ecumDown` event, `ShutdownOS(E_OK)` (an `osDown` event, not an error),
  `BoardUp_Sleep`; if the board is still powered a warning (the zombie case); then `Os_Lab_Halt`.
- `os/Os.c`: `Os_Lab_Halt` ends the running task's job by its jmp_buf, as if the code after the call never ran (AUTOSAR's
  GoDown does not return); the dispatcher stops once the OS is down. `vmcu`: a pin read while the MCU has no supply gives no
  floating-input warning (the CPU reads nothing); `--at <ms> <json>` plays a command at a virtual time (`stimulus` event).
- `app/Comms.c`: `Comms_Stop`, `Comms_Start`, `Comms_IsStopped` (stopped and no item in flight). `app/os/Modes.c`: the KL15
  request (debounced over three samples, the first counts; without a `Kl15` Dio channel KL15 is always on) from
  `RE_DoorLock_10ms`, the Comms request from `RE_Comms_10ms`, and the callouts. The reference `Task_10ms` calls
  `BswM_MainFunction` last.
- Generator: module BswM; writes `os/BswM_Cfg.c` (without the module, `Configured` FALSE: nothing is arbitrated). Errors: a
  reference to nothing or the wrong kind, a name twice, an expression or a list that contains itself, an unknown callout, a mode
  value out of range or not a state/timer name, a timer port that is not DEFERRED, two ports for one requester, the main period
  not a whole number of ms, BswM without Os. `tools/oscfg.py BSWM_REFERENCE`; sub-containers are named after their parent so a
  scenario finds them by name. `tools/refcfg.py os_app_arxml` renames the fixture's `Sense` (Port, Dio) to `Kl15`;
  `tests/config/aurix/board_os.json` has `Kl15Switch` closed; the learner's OS build adds it to a copy of their board.

**Why two phases.** `BoardUp_Sleep` talks to the TCAN2451 with `Spi_SyncTransmit`, which is refused while an asynchronous
sequence (Comms' items) is in flight. So the post-run ends by stopping Comms, and only Comms' STOPPED report (no item in
flight) lets GoDown run. Mixing up the STOPPED value makes GoDown run right after `Comms_MainFunction` started its items:
`SPI_E_SEQ_IN_PROCESS`, no Sleep, the OS down and the ECU powered.

**Step 24 (`tools/modes.py`).** A 2500 ms run with the script (KL15 off 200, on 400, off 600, CAN wake-up 1400, KL15 on 2100,
wake-up 2150). Each time KL15 is off while the ECU is up (from the switch, or from a boot that found it off), the ECU must
be asleep within `POST_RUN_MS + SLEEP_MARGIN_MS` (500 + 60 ms) and not before 500 ms; no sleep with KL15 on; every GoDown
ends in power off; a wake-up while asleep boots within 10 ms; no warning, Det or OS error; BswM configured and its main
function running. Reference: asleep 532.5 ms and 512.5 ms after KL15 off (debounce 20, Comms stop one period later).
`build.py modes` prints the timeline (repeats merged) and the table; `scenario.py` hides the reasons.

**Observation.** The Timeline tab's **Modes** log (`timeline_view.modeText/addMode`; late pages get `modesHistory`);
`dashboard.mjs --os --modes` plays the script; a modes scenario plays it too.

**Scenarios.** 25: `C_CommsStopped` compares with 0 (RUNNING): GoDown at once, the zombie ECU. 26: `AL_PostRun` as
`BSWM_CONDITION`: the timer restarts every 10 ms, never sleeps. 27: no `BswM_MainFunction` in `Task_10ms`: the post-run
never expires. Each fails §7.

**Tests.** `tests/test_bswm_aurix.c` (12: undefined ports, TRIGGER/CONDITION, the timer, deferred requests, init value, warnings,
nested lists, abort, EcuM indication, unconfigured). Os: shutdown and halt from a task (53). OsGen 56 (reference, default,
Kl15 channel, nine BswM errors). `tests/test_modes.py` (15, synthetic runs). OS steps: reference §7, no BswM, GoDown early (19).
Datasheet §7 (58). Timeline 71, dashboard. Scenarios 27 files, runs 27.
