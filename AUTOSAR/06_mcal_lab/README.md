# MCAL Lab: virtual MCU + Mcu, Port, Dio, Gpt, Spi

Write AUTOSAR Classic MCAL drivers in C against a **virtual microcontroller** that runs on your PC. It has two switchable flavours, **AURIX TC3xx-style** and **SPC58-style**, so you can see the main idea of the MCAL: the application and the MCAL API stay the same while the registers underneath change.

Tests guide you step by step. A complete reference implementation is in `mcal/reference/`. A browser dashboard shows pins, registers, interrupts and DET reports live.

Design: [docs/2026-12-06-mcal-lab-design.md](docs/2026-12-06-mcal-lab-design.md). SPI lab: [docs/2026-12-08-spi-lab-design.md](docs/2026-12-08-spi-lab-design.md).

## What you need

- **clang** (any recent version; on Windows the Visual Studio Build Tools headers are used)
- **Python 3** (standard library only)
- **Node 22** (no npm packages), for the dashboard only

## Quick start

```
cd AUTOSAR/06_mcal_lab
python tools/build.py test --flavor aurix --ref        # the reference drivers: everything passes
python tools/build.py test --flavor aurix --step 1     # your drivers, tests of steps 0..1
node tools/dashboard.mjs --flavor aurix --ref          # the door-lock app live in the browser
python tools/build.py sheets --flavor aurix            # the datasheets of the SPI chips and board (AURIX only)
```

Use `--flavor spc58` for the ST flavour (steps 1–7 only: SPC58 has no SPI board, no SPI driver, no datasheets and no variant sets). `--ref` links `mcal/reference` instead of your code in `mcal/src`.

The dashboard has a 4-channel **oscilloscope** that plots any pins against simulated time. CH1/CH2 start on the board's LED and switch. Set *Trigger* to *rising edge* to hold the LED blink steady. The table shows frequency, period, high time and duty. To measure any interval by hand, click the trace to set a marker, then hover. The scope records only after the page opens: earlier history is not replayed.

Test output is one line per test plus a summary per step:

```
PASS  [1] Port  init_configures_every_pad
FAIL  [1] Port  set_mode_selects_the_alternate_function: pad(FLEX) == PAD_ALT: got 16 (0x10), expected 21 (0x15) (test_port.c:121)
Step 1 · Port: 11/12 passed
RESULT (aurix): 30/31 passed
```

## Files

```
06_mcal_lab/
├── vmcu/                 the virtual MCU
│   ├── vmcu.h, vmcu.c    time, register access hooks, interrupts, pins and board, event stream
│   ├── aurix/            regs.h (register sheet), aurix.c (behaviour), meta.c (dashboard names)
│   ├── spc58/            regs.h, spc58.c, meta.c
│   └── spi_wire.c, dev_tcan2451.c, dev_l9966.c, board.c   the SPI bus, the two real chips on it and the board around them
├── devices/              mcu/<flavour>-*.json: the variants (board wiring)
├── det/                  Det_ReportError -> dashboard + test spy
├── mcal/
│   ├── include/          Std_Types.h, Mcu.h, Port.h, Dio.h, Gpt.h, Spi.h, BoardUp.h, Mcal_Hw.h (provided)
│   ├── src/              YOUR drivers: skeletons with TODO comments
│   └── reference/        complete drivers, for comparison
├── config/<flavour>/     Mcal.arxml + board.json for the door-lock app (yours to edit)
├── app/                  App.c, DoorLock.c, main.c: the same source for both chips
│   └── os/               the application on the OS (integration lab): main_os.c, Runnables.h/.c, Rte_Ea.h/.c, Tasks.c (YOURS), reference/Tasks.c
├── os/                   the lab mini OS (provided, like a vendor OS): Os.h (API), Os.c (kernel), Os_Trace.c (events, statistics), Os_Race.c (race detector)
├── scenarios/            NN_<name>.json: the fault scenarios (symptom, faults, hints, answers)
├── tests/                C test suites, test_gen.py, test_variants.py, test_datasheet.py, test_scenarios.py, test_scenario_runs.py, test_dashboard.mjs, test_spi_view.mjs, test_os_aurix.c, test_os_gen.py, test_timing.py, test_os_steps.py, test_timeline_view.mjs, fixture configs
└── tools/                build.py, gen_config.py, variants.py, refcfg.py, datasheet.py, scenario.py, dashboard.mjs, dashboard.html, spi_view.mjs (SPI tab logic), oscfg.py (Os module), timing.py (timing report), timeline_view.mjs (Timeline tab logic)
```

Each driver has two parts, joined by `mcal/include/Mcal_Hw.h`:

- **Generic part** (`mcal/src/Port.c`, ...): parameter checks, DET reports, state. It never touches a register.
- **Chip part** (`mcal/src/aurix/Port_Hw.c`, `mcal/src/spc58/Port_Hw.c`, ...): the register accesses.

Porting to the other chip (step 6) means rewriting only the chip parts.

**Register access rule.** Drivers read and write registers only with `VMCU_READ32`, `VMCU_WRITE32`, `VMCU_MODIFY32`, `VMCU_READ8` and `VMCU_WRITE8`. Each access runs the peripheral model, costs 10 ns of virtual time, and is logged with the function and line that made it. A source check fails if a driver touches a register field directly. Infineon's production MCAL writes registers through access macros in the same way.

## Exercise path

| Step | Work | Files | Tests |
|---|---|---|---|
| 0 | Read the register sheet of your flavour (`vmcu/<flavour>/regs.h`, summary below). Run `--ref` and the dashboard to see the goal | – | Vmcu |
| 1 | `Port_Init`, `Port_SetPinDirection`, `Port_SetPinMode`, `Port_RefreshPortDirection` | `Port.c`, `<flavour>/Port_Hw.c` | Port, source check |
| 2 | All Dio APIs. On AURIX, write through `OMR`, never read-modify-write `OUT` | `Dio.c`, `<flavour>/Dio_Hw.c` | Dio |
| 3 | Mcu: PLL set-up, lock status, switch to the PLL | `Mcu.c`, `<flavour>/Mcu_Hw.c` | Mcu |
| 4 | Gpt: start/stop, ISR, continuous vs one-shot, elapsed/remaining | `Gpt.c`, `<flavour>/Gpt_Hw.c` | Gpt |
| 5 | Run the door-lock app: `python tools/build.py run` and the dashboard. Watch the debounce and the blink | – | App, app source check |
| 6 | Port your drivers to the **other** flavour without changing `app/` or the generic parts | the other `<flavour>/*_Hw.c` | all, with the other `--flavor` |
| 7 | Move the LED to another pin in `config/<flavour>/Mcal.arxml` and `board.json` only. Then break the configuration on purpose and read the generator's errors | `config/` | Gen |
| 8 | Wire the SPI unit: add a `PortPin` for SCLK, MOSI and each chip-select line (the three CS lines of the board's TCAN2451 and L9966 chips, which must differ modulo 8) (output, initial mode the board's ALTn) and MISO (input, DIO) of the MCU variant, and set `SpiLabMisoSelect` and `SpiLabModuleClockHz`. On a real board (every AURIX board) also wire every side line of Board §4 that reaches an MCU pin (the L9966 lines and the TCAN2451's nINT; its nRST goes to ESR0, which needs no pin): each RST net (a shared RST pin is one net and one `PortPin`) and the SYNC net as a Dio output `PortPin`, initial mode DIO, initial level low (the chips stay in reset until a driver releases them; SYNC idles low), and each INT net (the three L9966 INT lines and TCAN_nINT) as a Dio input, mode DIO, no pull (the board has the pull-up); each line also needs a `DioChannel` on its pin. The values are on the MCU and Board datasheets (`python tools/build.py sheets`; the side pins are in Board §4, the ALT of each SPI pin in MCU §3.1) | `config/aurix/Mcal.arxml` | config check |
| 9 | `Spi_Init`, `Spi_DeInit`, the status and result calls; the unit's set-up registers | `Spi.c`, `aurix/Spi_Hw.c` | Spi |
| 10 | `Spi_WriteIB`, `Spi_ReadIB`, `Spi_SyncTransmit` of one frame: read the TCAN2451's `DEVICE_ID` | `Spi.c`, `aurix/Spi_Hw.c` | Spi |
| 11 | Channels and jobs: IB and EB buffers, several channels in one CS window, default data; the TCAN2451's 24-bit two-byte frame and the L9966's 32-bit in-frame protocol and burst | `Spi.c`, `aurix/Spi_Hw.c` | Spi |
| 12 | Asynchronous polling: `Spi_AsyncTransmit`, `Spi_MainFunction_Handling`, job priorities, interruptible sequences, `Spi_Cancel`, notifications | `Spi.c` | Spi |
| 13 | Board bring-up, with the Dio and Spi drivers only (contract in `mcal/include/BoardUp.h`): read the TCAN2451 `DEVICE_ID` and switch its watchdog off (the step 13 tests run with the lab watchdog jumper off), release every L9966 RST, wait the blanking time PB (160 µs) before the first L9966 frame, check that each L9966 answers (it does only in NORMAL), drive SYNC; then serve nINT (read and clear the TCAN2451 interrupt flags) and read a switch (DIG_IN_STAT), an NTC (ADC2) and a pot (ADC1) through the L9966. Timing and SPI limits are on the Requirements page; registers and frame layouts are in the chip data sheets | `BoardUp.c` | BoardUp |
| 14 | Sleep and wake reason (contract in `mcal/include/BoardUp.h`): `BoardUp_Sleep` clears the TCAN2451 wake and interrupt flags, sets `VCC1_CFG` so VCC1 is off in Sleep, requests Sleep and reads the mode back (the MCU then loses its supply, so on the lab board the call returns with an undefined result); after the next boot `BoardUp_WakeReason` reads INT_1 and INT_2 and returns `BOARDUP_WAKE_CAN`, `_LOCAL`, `_POWER_ON` or `_NONE`, and clears the flags it read. The partner ECU's wake-up pattern is on the CAN bus (Board §5, Requirements §3 give the pattern the TCAN2451 accepts). The step 14 tests run with the watchdog jumper off | `BoardUp.c` | BoardUp |
| 15 | The configuration checker (nothing to write): run `python tools/build.py snapshot`, then `python tools/check_config.py` until it reports no errors, reading each finding (area, layer, the sources side by side) to see what to change; then repeat on a random board with `--seed N` (`build.py snapshot --variant seed:N:aurix`, `check_config.py --variant seed:N:aurix`). Run `python tools/build.py image` too if you want the image source in your report. Step 15 runs the same checker (ARXML, image, snapshot, wire) on your drivers and `config/aurix/Mcal.arxml`; it fails with the first findings until the checker is clean (`python tools/check_config.py --reveal` shows the expected values: use it last; step 15 keeps its own snapshot and image in `build/aurix/step15/`, so your `build/aurix/snapshot.json` and `build/aurix/image/` are left alone, and its FAIL line ends with the command for the full report). See Reading a checker report | `config/aurix/Mcal.arxml`, `Spi.c`, `Spi_Hw.c` | Src |
| 16 | Spi interrupt mode (AURIX only; the interrupt rules are on the MCU page §5): `Spi_SetAsyncMode(SPI_INTERRUPT_MODE)` turns on the QSPI RX request of the board's module, in the order vector, node, peripheral: `Irq_Install` the RX ISR first, then clear a stale request (`SRC_CLRR` on the node `SRC_QSPInRX`, so it cannot fire the moment `SRE` is set), then set the node (`SRPN` = `IrqPriority` from `SpiLabIrqPriority`, `SRE` = 1, `TOS` = 0), then `GLOBALCON1.RXEN`; so that each received frame runs `Spi_Lab_FrameIrq` and the sequence advances with no `Spi_MainFunction_Handling` call; `SPI_POLLING_MODE` turns it off again. `Spi_SetAsyncMode` returns `E_NOT_OK` while a sequence is pending. In both modes a frame that is not done within max(1 ms, 10 × its duration) fails its job and sequence (`SPI_JOB_FAILED`, `SPI_SEQ_FAILED`; the jobs of the sequence that were never sent end `SPI_JOB_FAILED` too), calls the end notifications and reports `SPI_E_HARDWARE_ERROR` with service 0x10 (`Det_ReportRuntimeError`; see Differences: AUTOSAR sends it to the Dem, the lab value is 0x5A). This is a lab extension: `Spi_MainFunction_Handling` supervises; in interrupt mode it does nothing else. The time source is `Vmcu_Now()` (`vmcu.h`); the frame duration is its `DataWidth` divided by the device's configured `BaudrateHz` (the real SCLK can be a little slower, the factor 10 covers it); the timeout starts when the frame is put on the unit; check the frame's done flag before the timeout (polling with a slow main period depends on it). Each of the three enables you forget (RXEN, SRE, TOS, or the vector) ends in that timeout. The learner hooks are `Spi_Hw_SetInterruptMode` (`Spi_Hw.c`) and `Spi_Lab_FrameIrq` (`Spi.c`; contract in `mcal/include/Mcal_Hw.h`) | `Spi.c`, `Spi_Hw.c` | SpiIrq |
| 17 | Spi DMA mode (AURIX only; the DMA rules are on the MCU page §4, and they are **lab layout, not verified against a TC3xx user manual**, which is not in the repo): with `SpiLabDmaEnable` true, `Spi_SetAsyncMode(SPI_INTERRUPT_MODE)` runs a whole job by DMA, so the CPU takes one interrupt per job instead of one per frame, and `SPI_POLLING_MODE` turns it off again (`Spi_SyncTransmit` and polling stay CPU-driven). The job is staged as one `{BACON, data}` pair per frame (the last with `LAST`) in the lab DMA RAM, then two channels run it: the TX channel (`SpiLabDmaTxChannel`) moves pairs from the table to `BACONENTRY` and `DATAENTRY`, the RX channel (`SpiLabDmaRxChannel`) moves each reply from `RXEXIT` to a receive table. What you learn: (1) a request is routed to the DMA in the node of the request: `SRC.TOS` = 1 and its `SRPN` is the number of the DMA channel it triggers (the nodes `SRC_QSPInTX` and `SRC_QSPInRX`), while the end interrupt of the RX channel is the node `SRC_DMACH<rx>` with `TOS` = 0 and `SRPN` = `IrqPriority`; (2) the DMA needs the **global** address of a buffer (`0x70000000` for CPU0's DSPR), while `(uint32)&buf` gives the CPU's local alias (`0xD0000000`): the local alias is a bus error (`ERRSR`) and the job hangs until the timeout; (3) circular buffers keep a register address fixed (`RXEXIT`, 4 bytes) or alternate between two registers (`BACONENTRY` then `DATAENTRY`, 8 bytes, 2 transfers per move); (4) the job ends on the **RX** channel (`TCOUNT` reaches 0, `INTCT` = 2), never on TX-done: the TX channel finishes one frame before the last reply is in; (5) a stale request must be cleared before the channels are enabled: the TX request raised after the last frame of a job finds the TX channel done and waits, and would shift the next job. A node register is written as a whole, so clear it with `CLRR` **together with the node's routing** (`SRPN` = channel, `SRE`, `TOS` = 1, `CLRR`, or a read-modify-write that adds `CLRR`): `CLRR` alone also zeroes `SRPN`/`SRE`/`TOS`, un-routes the node and the job hangs until the timeout. The order in `Spi_Hw_DmaStart` is: RX channel, TX channel, `CLRR` on `SRC_QSPInTX` and `SRC_QSPInRX`, `TSR.ECH` on RX then TX, then `CHCSR.SCH` on TX (nothing else starts the first frame: the TX request comes only at a frame end). `Spi_Hw_SetDmaMode` sets `GLOBALCON1.TXEN` together with `RXEN` (step 16 set `RXEN` only, and a multi-frame job would hang after the first pair), and the DMA ISR clears `ICH` with `CICH`. The same hang timeout as step 16 applies (a job not done within max(1 ms, 10 × the sum of its frames' durations) fails with `SPI_E_HARDWARE_ERROR`; the driver turns the channels' hardware requests off first). A job may have at most 64 frames in DMA mode (the generator checks it). The learner hooks are `Spi_Hw_SetDmaMode`, `Spi_Hw_DmaBegin`, `Spi_Hw_DmaAddFrame`, `Spi_Hw_DmaStart`, `Spi_Hw_DmaRx`, `Spi_Hw_DmaAbort` (`Spi_Hw.c`) and `Spi_Lab_JobDmaDone` (`Spi.c`; contract in `mcal/include/Mcal_Hw.h`) | `Spi.c`, `Spi_Hw.c` | SpiDma |
| 18 | The application's SPI traffic meets the requirements (AURIX only; nothing to write but the configuration). `app/Comms.c` brings the board up at boot (`BoardUp_Init`, the switch pulls, the L9966 sequencer; the dashboard shows NORMAL, and `run` warns `Comms: ...` until your SPI configuration works), then every 10 ms starts the items of the **traffic table**: the table is in the Requirements page §4, and `tools/traffic.py` holds the same values as `app/Comms.h`. Step 18 builds the application in `build/aurix/step18/`, runs 1000 ms and passes when every item has an ok sequence, none is late, failed or missed, and every 10 ms window is within the budgets. A FAIL line names the item and its slowest latency against the deadline (or the window and its percentage) and points at `python tools/check_config.py` with the board options for the estimate from the configuration. **Deadline**: from the 10 ms tick that starts the period to the sequence's end notification (`l9966_c_inputs` is started from the end of `l9966_inputs` because they share one IB channel, so its wait counts). **Budgets**: bus load 30 % and Spi and DMA interrupt time 5 %, per 10 ms window. Bus load is the union of the times the CS lines are active (lead time, bits, trail time; two frames at once count once; the idle gap is not counted), divided by the window and truncated to 1/100 % (a frame across a window boundary counts in both windows). Interrupt time counts only the virtual time spent inside the Spi and DMA interrupt handlers; the reference handlers take no virtual time of their own, so the reference shows 0.00 %. **The traffic is light**: no reachable SCLK breaks the 30 % bus budget (the reference takes about 0.28 %, the slowest clocks the generator accepts, TCAN2451 SCLK / 12 and L9966 SCLK / 60, about 13 %); a slow clock fails the deadlines (`l9966_c_inputs` first), not the budget. In interrupt mode the app calls `Spi_MainFunction_Handling` every 10 ms **only as the supervisor** of the hang timeout: a missing RX or DMA end interrupt fails the sequence (the item counts failed and `SPI_E_HARDWARE_ERROR` 0x5A appears) instead of leaving it pending and then "missed" forever. `config/aurix/Mcal.arxml` must keep `SpiSeqEndNotification` = `Comms_End_TcanSeq`, `Comms_End_PairSeq`, `Comms_End_CSeq` and `Comms_End_PairBurstSeq` on the four traffic sequences (the app defines them). The app links `BoardUp_Init` (step 13), so `mcal/src/BoardUp.c` must build. In the event stream a `load` event can follow events with a later time stamp from the same advance, so read events by their own `t`, not by their order | `Mcal.arxml`, `Spi_Hw.c`, `Spi.c` | App |
| 19 | **Integration lab** (AUTOSAR OS; AURIX only; see [Integration lab](#integration-lab)): run the application on the OS. Add the tasks, the alarms that activate them and an OsIsr for every interrupt the application uses to the Os module of `config/aurix/Mcal.arxml` (the counter `SystemTimer` is given), and write a `TASK()` body for every task in `app/os/Tasks.c` that calls the runnables of `app/os/Runnables.h` and ends with `TerminateTask()`. Passes when the OS application builds, runs 1000 ms with no OS error and every runnable ran once per period (±1 for the run's edges) | `Mcal.arxml` (Os), `app/os/Tasks.c` | Os |
| 20 | Meet the timing requirements (Requirements page §5): every runnable within its deadline, no lost activation, the CPU load of every 10 ms window at or below 60 %. Choose the mapping, the priorities, FULL or NON preemption and the alarm offsets. `python tools/build.py timing` prints the report; the dashboard's Timeline tab (`node tools/dashboard.mjs --os`) shows it | `Mcal.arxml` (Os), `app/os/Tasks.c` | Os |
| 21 | Protect the shared data (I2; Requirements §5): `DiagData` (Diag writes, Ctrl reads) and `Sample` (the Gpt 10 ms interrupt writes, Ctrl reads) are accessed inside the exclusive areas `EA_DiagData` and `EA_Sample`; choose each area's mechanism in the **Rte** module (`RteExclusiveAreaImplementation`, `RteExclusiveAreaImplMechanism`) and, for OS_RESOURCE, add the `OsResource` and the `OsTaskResourceRef`/`OsIsrResourceRef` of every user. Passes when the race detector finds no unprotected or torn access, every interrupt lock is at most 20 µs and every resource is held at most 200 µs | `Mcal.arxml` (Os, Rte) | Os |
| 22 | Classify the ISRs and size the stacks (I3; Requirements §5): `IsrSpiDmaRx` must start within 5 µs of its request in the worst case, but a category 2 ISR waits behind `SuspendOSInterrupts` (EA_Sample, 8 µs): make it `CATEGORY_1`, which the OS does not mask (and which must not call the OS), at a priority above every category 2 ISR and the OS tick; its priority is the SRPN its driver sets (`SpiLabIrqPriority` in the Spi module) and `OsIsrLabPriority` must say the same. Then size each task's stack (`OsTaskLabStackSize`) and the interrupt stack (`OsOS/OsLabIsrStackSize`, every ISR nested) from the measured peaks: at least 20 % free, all of them within 2048 bytes. `python tools/build.py timing` prints the latencies and the stacks | `Mcal.arxml` (Os, Spi) | Os |

Steps 8–18 run on AURIX only: SPC58 keeps steps 1–7 and has no SPI driver, `Spi_Hw.c`, `BoardUp.c`, SPI test or checker.

Background notes for each step: [MCAL in the BSW layers](../01_classic_platform/02_bsw_layers.md#4-mcal--the-hardware-floor). The SWS chapters are named at the top of each skeleton file.

`--step N` runs the tests of steps 0..N. Without it, every step runs. Every test resets the virtual MCU and the drivers first, so one failing test does not affect the next.

## Register sheet: AURIX TC3xx-style

Lab pin ID = port × 16 + pin (P00.5 = 5, P20.8 = 328). The model has ports P00, P02, P10, P11, P12, P13, P14, P15, P20, P21, P22, P23, P32, P33 and P34, with 16 pin slots each; which pins exist depends on the board's chip (P12 and P32 are TC36x ports, P34 a TC33x port, and a pin the package lacks reads 0).

| Register | Meaning |
|---|---|
| `Pn_OUT` | output latch, bit i = pin i |
| `Pn_OMR` | write bit i to set pin i, bit i+16 to clear it, both to toggle; reads 0 |
| `Pn_IOCR0/4/8/12` | 5-bit `PCx` per pin in bits [7:3], [15:11], [23:19], [31:27] |
| `PCx` codes | 0x00 input, 0x01 input pull-down, 0x02 input pull-up, 0x10+n output (ALTn, 0 = GPIO), +0x08 open-drain |
| `Pn_IN` | pad levels, read-only |
| `STMx_TIM0` | 32-bit up-counter at fSTM = fSOURCE / `CCUCON0.STMDIV` |
| `STMx_CMP0/1`, `CMCON` | compare values; `MSIZEx` must be 31 and `MSTARTx` 0 |
| `STMx_ICR`, `ISCR` | `CMPxEN` (bit 0 / 4), `CMPxIR` flag (bit 1 / 5); `ISCR` clears/sets the flags |
| `SRC_STMxSRy`, `SRC_QSPInTX/RX/PT/ERR` | service request node (*lab layout*, MCU page §5): `SRPN` 7:0 priority (higher wins), `SRE` 10 enable (a request raised while `SRE` = 0 stays in `SRR` and reaches the CPU as soon as `SRE` is set; clear an old one with `CLRR` before setting `SRE`), `TOS` 12:11 (0 = CPU0), `SRR` 24 pending (read-only), `CLRR` 25 write 1 clears `SRR` |
| `SCU_SYSPLLCON0/1` | `NDIV`, `PDIV`, `PLLPWD` / `K2DIV`; fPLL = 20 MHz × (NDIV+1) / ((PDIV+1) × (K2DIV+1)); VCO 400–800 MHz |
| `SCU_SYSPLLSTAT.PLOCK` | 1 about 50 µs after a valid `SYSPLLCON0` write |
| `SCU_CCUCON0` | `CLKSEL` 0 = back-up 100 MHz, 1 = PLL; `STMDIV` 1..15 |

A compare matches once: a continuous Gpt channel must move `CMPx` forward by one period in its ISR.

**QSPI0..QSPI3** (master only; fQSPI is fixed by the MCU variant). `QSPI(n)` is module n; the board (MCU variant `board.qspi`) fixes which module is on the wire, `SpiLabModule` must match it, and a write to another one warns once:

| Register | Meaning |
|---|---|
| `GLOBALCON` | `EN` 24 runs the unit, `MS` 26:25 = 0 master, `TQ` 7:0 time quantum |
| `GLOBALCON1` | *lab layout*, request enables: `TXEN` 0, `RXEN` 1, `PT1EN` 2, `ERREN` 3 (TX FIFO empty, reply in the RX FIFO, a `LAST` frame ended, an ERRORFLAGS bit set); a request is raised only if its enable is set |
| `ECONz` | per CS line z: `Q` 5:0, `A` 7:6, `B` 9:8, `C` 11:10 (SCLK = fQSPI / ((TQ+1)(Q+1)(A+B+C+1))), `CPH` 12 = 1 latches on the leading edge (SPI CPHA 0), `CPOL` 13 |
| `SSOC` | `AOLz` bit z = CS z active high, `OENz` bit 16+z = the unit drives CS z |
| `PISEL.MRIS` | 2:0: which pin is MISO |
| `BACONENTRY` | one frame's format: `LAST` 0, `IDLE` 6:4, `LEAD` 12:10, `TRAIL` 18:16 (each +1 units of (Q+1) clocks), `MSB` 21, `DL` 27:23 = bits − 1, `CS` 31:28 |
| `DATAENTRY` | the frame's data, written after its BACON entry |
| `RXEXIT` | the oldest reply |
| `STATUS`, `FLAGSCLEAR` | `TXF` 9, `RXF` 10, `PT1F` 11 (end of a LAST frame), RX level 20:18, TX level 26:24; write flags to `FLAGSCLEAR` to clear them |

## Register sheet: SPC58-style

Lab pin ID = MSCR index = port × 16 + pin (PA0 = 0, PB1 = 17). Ports PA..PH.

| Register | Meaning |
|---|---|
| `SIUL2_MSCR[n]` | `OBE` 25 output buffer, `ODE` 24 open-drain, `IBE` 19 input buffer, `PUS` 17 pull-up (else down), `PUE` 16 pull enable, `SSS` 3:0 source (0 = GPIO) |
| `SIUL2_GPDO[n]` | output level, one byte per pin |
| `SIUL2_GPDI[n]` | pad level, one byte per pin; reads 0 unless `IBE` = 1 |
| `PIT_MCR.MDIS` | 1 after reset: the PIT is off |
| `PIT_LDVALx`, `CVALx` | period = LDVAL + 1 ticks of fPER; CVAL counts down and reloads by itself |
| `PIT_TCTRLx`, `TFLGx` | `TEN` start, `TIE` interrupt; `TIF` flag, write 1 to clear |
| `INTC_PSR[x]` | priority; 0 = the interrupt never reaches the CPU |
| `PLLDIG_PLL0DV` | `PREDIV`, `MFD`, `RFDPHI`; fPHI = 40 MHz × MFD / (PREDIV × RFDPHI); VCO 600–1200 MHz |
| `PLLDIG_PLL0SR.LOCK` | 1 about 50 µs after a valid `PLL0DV` write |
| `MC_CGM_SC_DC0` | `DE`, `DIV`: fPER = fSYS / (DIV + 1) |
| `MC_ME_DRUN_MC.SYSCLK` | 0 = IRC 16 MHz, 2 = PLL_PHI; applied by a mode change |
| `MC_ME_MCTL` | mode change: target DRUN with key 0x5AF0, then with key 0xA50F |
| `MC_ME_GS` | `S_MTRANS` is 1 for 10 µs during the change; `S_SYSCLK` is the clock in use |

## Configuration

`tools/gen_config.py` reads EcuC values from `config/<flavour>/Mcal.arxml` and writes `build/<flavour>/gen/app/*.c|h`. Tests use the fixture in `tests/config/<flavour>/` instead, so editing your configuration never breaks a test.

| Module | Containers and parameters |
|---|---|
| Mcu | `McuModuleConfiguration/McuClockSettingConfig`: `McuClockSettingId`, lab `McuTargetFrequency` (Hz), lab `McuTimerClockDivider` |
| Port | `PortConfigSet/PortContainer/PortPin`: `PortPinId` (lab pin ID), `PortPinDirection`, `PortPinDirectionChangeable`, `PortPinInitialMode`, `PortPinMode` (repeatable), `PortPinModeChangeable`, `PortPinLevelValue`, lab `PortPinPull` (NONE, UP, DOWN), lab `PortPinOutputType` (PUSH_PULL, OPEN_DRAIN) |
| Dio | `DioConfig/DioPort`: `DioPortId`, then `DioChannel` (`DioChannelId` = pin inside the port) and `DioChannelGroup` (`DioPortMask`, `DioPortOffset`) |
| Gpt | `GptChannelConfigSet/GptChannelConfiguration`: `GptChannelId`, `GptChannelMode`, `GptChannelTickFrequency`, `GptChannelTickValueMax`, `GptNotification`, lab `GptHwChannel` (STM0_CMP0..STM1_CMP1 or PIT_CH0..PIT_CH3) |
| Spi | `SpiGeneral`: `SpiLevelDelivered` (2), `SpiChannelBuffersAllowed` (2 = IB and EB), `SpiInterruptibleSeqAllowed`, `SpiHwStatusApi`, `SpiCancelApi`. `SpiDriver`: lab `SpiLabModule` (0..3; must equal the MCU variant's QSPI module, step 8 checks it), lab `SpiLabModuleClockHz`, lab `SpiLabMisoSelect`, lab `SpiLabIrqPriority` (1..255: the `SRPN` of the module's RX request in interrupt mode; step 8 reports it missing or out of range), lab `SpiLabDmaEnable` (true or false: interrupt mode runs jobs by DMA, step 17), lab `SpiLabDmaTxChannel` and `SpiLabDmaRxChannel` (DMA channels 0..15, different; the shipped configuration uses enabled, 4 and 5; the generator and step 8 report a missing or invalid value, and with DMA enabled the generator refuses a job of more than 64 frames, the sum of its channels' `SpiIbNBuffers` or `SpiEbMaxLength`), then `SpiExternalDevice` (`SpiHwUnit`, `SpiCsIdentifier` CS0..CS15 (the three devices of a board must differ modulo 8: the QSPI keeps one ECON per line & 7), `SpiBaudrate`, `SpiCsPolarity`, `SpiDataShiftEdge`, `SpiShiftClockIdleLevel`, `SpiEnableCs`, `SpiTimeClk2Cs`, lab `SpiLabTimeCs2ClkNs`, lab `SpiLabTimeCsIdleNs`), `SpiChannel` (`SpiChannelId`, `SpiChannelType` IB/EB, `SpiDataWidth`, `SpiDefaultData`, `SpiTransferStart`, `SpiIbNBuffers` or `SpiEbMaxLength`), `SpiJob` (`SpiJobId`, `SpiJobPriority` 0..3, `SpiDeviceAssignment`, `SpiChannelAssignment` repeated in order, `SpiJobEndNotification`), `SpiSequence` (`SpiSequenceId`, `SpiInterruptibleSequence`, `SpiJobAssignment` repeated in order, `SpiSeqEndNotification`) |

Lab parameters use definition paths under `/Lab/EcucDefs/...`; standard ones use `/AUTOSAR/EcucDefs/...`. Modes are `PORT_PIN_MODE_DIO` and `PORT_PIN_MODE_ALT1`..`ALT15`. Lab pin capabilities: on a real-chip MCU variant (`aurix-1`, TC36x LFBGA-292; `aurix-2`, TC33x TQFP-144) only the pins of the chip's package exist and each has the ALT functions of its data-sheet row (`devices/mcu/pins/tc36x.json`, `tc33x.json`); an input-only pin (no O0 row, such as P20.2 TESTMODE) cannot be an output, and the model drives nothing on it. The random `--seed` AURIX boards are real-chip boards too (TC36x or TC33x). SPC58 PA–PD have ALT1–ALT4, PE–PH ALT1–ALT2. SPC58 has no Spi module: the generator refuses one with `SPC58 has no SPI steps`.

The generator computes the PLL dividers from the target frequency and encodes each pin's pad register value (`PCx` or `MSCR`). It stops with `ERROR <ARXML path>: <message>` for: duplicate pin, Dio or Gpt IDs; a pin that does not exist; an initial mode that is not in the mode list; an alternate mode the pin does not have; an output without a level; a Dio channel without a Port pin; a channel-group mask that is not one run of bits starting at the offset; a Gpt tick frequency different from the timer clock; a Gpt maximum above 32 bits; a Gpt mode other than CONTINUOUS or ONESHOT; an unknown Gpt hardware channel; a PLL frequency that cannot be reached within 0.5 %; and an empty notification name.

For Spi the generator turns `SpiBaudrate` and the CS times into the unit's prescalers (QSPI `ECON` and `BACON` delays), choosing the fastest SCLK not above the request and the shortest delays not below it, and writes `Spi_Cfg.h` (`SpiConf_SpiChannel_<Name>`, `SpiConf_SpiJob_<Name>`, `SpiConf_SpiSequence_<Name>`) and `Spi_PBcfg.c`. It stops for: a level other than 2; channel, job or sequence IDs that are not 0..n−1; a `SpiHwUnit` other than the chip's unit; a data width the unit cannot send (QSPI 2..32); default data wider than the frame; IB channels that need more than 64 buffer elements together; a job priority outside 0..3; a missing reference or one to the wrong kind of container; a job twice in one sequence; an interruptible sequence when `SpiInterruptibleSeqAllowed` is false; a notification without a function name; a baud rate that cannot be reached within 50 %; a CS time longer than the QSPI can delay; a module clock or MISO select out of range; and an `SpiLabModule` outside 0..3, whose `QSPIn` every `SpiHwUnit` must name.

**SPI variants.** A variant set is one MCU board (`devices/mcu/aurix-1|2.json`, or `seed:N:aurix`); SPC58 has none; the chips on it are fixed parts, not variant files (the LSBC system basis chip and the LEE25 EEPROM are retired: the AURIX board carries a TCAN2451 and three L9966). The MCU board file describes a real chip: `chip` (`tc36x` or `tc33x`, whose pin table `devices/mcu/pins/<chip>.json` gives every pin's ALT functions and MRST inputs), `spiClockHz`, `fifoDepth` and `board` with `qspi` (the module), the pins `sclk`, `mtsr`, `mrst` and `cs` (`tcan`, `l9966Pair`, `l9966C`: SLSO pins of the module), the L9966 side pins `pins` (`l9966Rst`, three entries, two of them equal when A and B share a line; `l9966Sync`; `l9966Int`, three entries; `tcanNint`, the TCAN2451's nINT, a pin of the table that no other line uses and that may be input-only; `tcanNrst`, which must be `"ESR0"`, the MCU reset input, no pin of the table), the `l9966` CTRL_CFG straps, the `sensors` and `misoPull`; the ALT numbers and the MISO select follow from the pin table. A board without `chip` is refused (the lab-MCU format 1, which SPC58 used, is retired). `aurix-1` and `aurix-2` are real boards: a TC36x on QSPI0 and a TC33x on QSPI3, whose pins come from their data sheets, each with a TCAN2451 and three L9966 beside the bench; the SPI bus carries the TCAN2451 and the L9966, together with the side pins (the L9966 RST, SYNC and INT, the TCAN2451's nINT and its nRST to ESR0) and three sensors on L9966 IO pins (a switch, an NTC thermistor and a pot). The board has a development-board jumper, `tcanWatchdogJumper` in `config/aurix/board.json` (default on), that holds the TCAN2451 watchdog off so the ECU is not reset at 600 ms while you bring up the SPI driver; it is an aid of this lab's board, not a TCAN2451 feature. Set it to false to see the real chip reset the ECU through nRST and ESR0 when the watchdog is not served. **Partner ECU.** A variant may carry an optional `partner` field, `"partner": { "part": "TJA1463", "wupAtMs": 250 }`: a TJA1463 on the CAN bus that sends one wake-up pattern (dominant, recessive, dominant, 5 µs each, a lab choice) at that simulated time; the field is checked (`part` TJA1463, `wupAtMs` 0 to 3 600 000) and written into the bench. The shipped boards have none. The TJA1463 node itself is on the bus of every board with a TCAN2451; without `partner` it sends nothing until the dashboard or a test asks. The Board page (§5) lists the CAN bus and the partner, and the Requirements page (§3) gives the wake-up pattern the TCAN2451 accepts in Sleep. `--variant aurix-2` builds the app for that board; the step 8 check then holds your configuration against it. An old three-name set such as `SBC-A,EE-A,aurix-1` is refused with a message naming the new form. Change the variant and find what your configuration must change with it.

**Chip-select lines and BoardUp (step 13).** `SpiCsIdentifier` is `CS0`..`CS15`: the number of the QSPI's SLSO line. The MCU variant file's `board.cs` names the SLSO pin of each chip, and the generator writes the line numbers into the bench: `cs.tcan` is the TCAN2451's line, `cs.l9966Pair` the one line that L9966 A and B share (told apart by the chip address in each frame, from their CTRL_CFG strap), `cs.l9966C` chip C's own line. Your three `SpiExternalDevice` therefore carry `SpiCsIdentifier` = the SLSO number of those three pins (MCU §3.1 and Board §4 give each pin's SLSO), and the three must differ modulo 8, because the QSPI keeps one `ECON` per line & 7. `mcal/include/BoardUp.h` is the contract of step 13. `BoardUp_Init` takes a `BoardUp_ConfigType` that names what the board bring-up uses: the Dio channel of every L9966 RST, of SYNC and of the TCAN2451 nINT (Dio channel IDs are pin IDs; the Dio channels of step 8), the IB channel and the sequence of a 16-bit TCAN2451 frame, the IB channel of a 32-bit L9966 frame with its sequence on the pair's device and on chip C's device, the chip address strap of each L9966 and a `DelayUs` timer the application provides (BoardUp has no clock of its own). `BoardUp_Poll`, `BoardUp_ReadSwitch`, `BoardUp_ReadNtc` and `BoardUp_ReadPot` do the rest. Step 14 adds `BoardUp_Sleep` and `BoardUp_WakeReason`. The whole API of `BoardUp.h` is `BoardUp_Init`, `BoardUp_Poll`, `BoardUp_Sleep`, `BoardUp_WakeReason`, `BoardUp_ReadSwitch`, `BoardUp_ReadNtc` and `BoardUp_ReadPot`. `tests/test_boardup_aurix.c` builds that structure from the fixture configuration; the door-lock application does not use BoardUp. The watchdog jumper decides whether BoardUp has anything to do about the TCAN2451 watchdog: with `tcanWatchdogJumper` on (the default in `config/aurix/board.json`) the lab board holds the watchdog off and nothing has to serve it; the step 13 tests turn it off, so the chip's initial long window (600 ms after power-up) runs and `BoardUp_Init` must write `WD_CONFIG_1.WD_CONFIG = 00b` while the chip is in Standby, or the TCAN2451 resets the ECU through nRST and ESR0. The jumper is a lab development-board aid, not a TCAN2451 feature.

**Random sets.** `--seed N` (with `--flavor`) draws a whole board, `seed:N:<flavour>`, from the ranges of the shipped files: the module clock, the SPI pins and their ALT functions, the MISO select and the board wiring. The same N always gives the same set. An AURIX seed (`seed:N:aurix`) is a format 2 board drawn from the pin tables: a TC36x or TC33x, a QSPI module with an SCLK, an MTSR, an MRST and three SLSO outputs on distinct pins, one random option for each SPI pin, RST lines (one each, or L9966 A and B sharing one), a SYNC, three INT pins and the TCAN2451's nINT pin (never a pin of `SEED_RESERVED` in `tools/variants.py`: the step 7 LED and switch P00.5 and P00.7, the test Dio bus P13.0–P13.3, the fixture's P00.6, P00.8, P00.9 and P10.5, the JTAG pins P21.6 and P21.7, and TESTMODE P20.2), CTRL_CFG straps and 3–5 sensors. Every set is proven solvable before you see it: `tools/refcfg.py` writes the configuration the datasheets ask for into a copy of the test fixture and runs the generator and the step 8 check on it (`python tools/refcfg.py seed:7:aurix` shows that proof for one set).

**Datasheets.** `python tools/build.py sheets --flavor F [--variant S | --seed N]` writes four printable pages for a set to `build/F/datasheet/`: `index.html`, MCU (clocks, SPI unit registers and formulas, pin mux), Board (schematic and nets) and Requirements (on a real board: §1 Board chips, what the TCAN2451 and L9966 need from the MCU, and §2 the TCAN2451 watchdog service, with the lab jumper; each figure cited from its data sheet). On a real chip, MCU §3.1 lists every output option of the board's QSPI module with its ALT and data-sheet row; find the board's own pins on the Board page, then their ALT there. `build.py app` writes them too, and the dashboard serves them at `/datasheet/`. Section numbers are the same for every variant, so a hint can say "Board §4". Configure from these pages: the JSON files are the lab's source, not something a real project would have.

`board.json` is the lab wiring (not AUTOSAR): LEDs (`pin`, `activeHigh`) and switches (`pin`, `pullsTo` GND or VDD, `closed` at start). An open switch on a pin without a pull leaves it **floating**: reads are random and the dashboard warns.

## Dashboard

`node tools/dashboard.mjs --flavor aurix [--variant S | --seed N] [--ref] [--port 8090] [--app]` builds the app, runs it in real time and serves the page at `http://127.0.0.1:8090/` (local only). `--app` also opens it in an Edge or Chrome app window (the default browser when neither is installed). The **Datasheets** link in the header opens the datasheets of the variant set. The header has two tabs, **Board** (below) and **SPI** (AURIX only; `http://127.0.0.1:8090/#spi` opens it directly).

- **Board**: the LEDs light up; click a switch to close or open it. On a real board (`aurix-1`) each L9966 shows its mode and its RST, SYNC and INT levels (an INT pulse lasts 16 µs; its lamp holds it for 300 ms), and each sensor has a control: a toggle for a switch, a °C slider for an NTC, an mV slider for a pot.
- **Pins**: every pin's level (high, low, floating), direction and alternate function.
- **Registers**: pick a peripheral to see each register with decoded fields and the `function:line` of the last write.
- **Clock**: system clock, timer clock, PLL lock.
- **Events**: Gpt notifications, interrupts, DET reports, warnings, switch changes and register writes, with filters.
- **Partner ECU**: on a board with a TCAN2451 the Board panel has a **Partner ECU: send wake-up** button. It sends the command `wup`, which makes the TJA1463 partner send a valid wake-up pattern now (5, 5, 5 µs): a TCAN2451 in Sleep wakes and the MCU boots again. In Standby or Normal the pattern changes nothing. The test-only command `{"cmd":"wup","dom1":N,"rec":N,"dom2":N}` (nanoseconds) sends any pattern, for example one that is too short.
- **MCU off**: while the MCU has lost its supply (the TCAN2451 in Sleep with VCC1 off) the header shows **MCU off**. Each power-off, power-on and boot is in the Events log (`power`, `boot`, `partner`); the badge goes away at the boot.
- **Controls**: pause, speed ×1/×10/×100, restart.

The **SPI** tab draws the traffic of the Comms app (step 18) from the program's `spi`, `job`, `load` and `dma` events:

- **Logic analyzer**: one line per CS (low while its window is open), SCLK, MOSI and MISO (dashed while no chip drives it, red when two do), and two decode rows. Zoomed in, the decode rows show each byte or word (TCAN2451: R/W and register, INT_GLOBAL, data; L9966: chip by its address, R/W, register, TRANS_F, each data word, burst addresses counted up); zoomed out, one summary per window. Wheel zooms, drag pans, **Live** follows the newest frame. Click sets cursor A, shift-click or right-click cursor B; the line below shows Δt. A frame that broke a chip's timing (CS lead, trail or idle, SCLK above the chip's maximum, SPI mode) or a decode problem (parity, TRANS_F, INT_3, wrong length, no answer) is red; hover names the problem. Edges are placed by the lab model: first SCLK edge one lead time after CS falls, one bit per SCLK period.
- **Trigger** (single shot): pick a CS line, a timing violation or MISO contention, TCAN2451 INT_GLOBAL.INT_3, an L9966 TRANS_F or parity error, a DMA bus error, or a late, failed or missed job, then **Arm**: the analyzer stops on the first match with it 20 % from the left and cursor A on it.
- **Decoded windows**: the newest 200 CS windows with their decode and problems; filter by CS or problems only; click a row to zoom to it.
- **Load**: the bus load per CS of the last 100 windows of 10 ms, stacked, and the interrupt time (all ISRs, Spi and DMA ISRs) with the Requirements §4 budgets; the axis grows with the data, so a budget far above it is shown as "off scale". The transfer mode reads DMA once `dma` events arrive.
- **Latency**: per traffic item the done, late, failed and missed sequences, the last and the longest latency against the deadline; a row with any late, failed or missed sequence is red.

A page that opens late gets the statistics so far and the newest 4000 frames (the bridge keeps them); counts start again at each `Comms_Init` (a reboot).

`node tools/dashboard.mjs --scenario N [--port P] [--app]` runs scenario N (below) instead of your build; a banner under the header shows its title and symptom.

`node tools/dashboard.mjs --os [--ref] [--variant S] [--app]` runs the application on the OS (`build/aurix/os_app.exe`, steps 19–20) and adds the **Timeline** tab (`#timeline` opens it directly; the tab shows once the OS has started):

- **Chart**: one row per ISR (the system timer first), one per task, the most urgent first, and Idle. A solid bar is running, a pale bar is ready (activated and waiting, or preempted), grey is idle; a task's bar has a gap wherever an ISR or a more urgent task ran. A white line under a task's bar is a runnable (its name inside when it fits). ▲ an activation, red ▼ a deadline miss, ✕ a lost activation, ! an OS error. Wheel zooms, drag pans, **Live** follows the newest event, **10 ms** and **100 ms** set the span; click sets cursor A, shift-click or right-click cursor B, and the line below shows B − A and what the row under the mouse was doing.
- **Tasks**, **ISRs**, **Runnables**: the last `osStats` (every 100 ms): activations, lost, preemptions, execution and response maxima, CPU share; runs against the expected count, missed deadlines, the slowest response against the deadline (red when a requirement fails); the CPU load of the 10 ms windows against the budget.
- **Locks and shared data** (I2): each lock's count and longest hold against its budget, each shared item's accesses, unprotected and torn accesses. The **Stacks** table (I3) shows each stack's size, peak, need (the interrupt stack: every ISR nested) and use, red below the 20 % margin, and the RAM they take against the budget; the ISR table shows each ISR's category. On the chart a resource held is an orange line and an interrupt lock a pink line on top of the row that held it; a race is a red ◆ (once per pair of contexts; every one is in the Events log as `race`).
- **OS errors**: the newest 20 `oserr` events (also in the Board tab's Events log).

A page that opens late gets the statistics so far and the newest 6000 OS events (about 2 s).

## Scenarios

A scenario is a board that misbehaves: one planted fault (or two that act together) in the configuration, a driver, the application or the board file, and a symptom to explain. The faults go into copies in `build/scenario/NN/`, built on the reference drivers and the reference configuration of the board, so your `config/` and `mcal/src` are never touched and every learner sees the same thing. You are told the symptom, never the fault.

```
python tools/scenario.py --list
python tools/scenario.py 6               build and run scenario 6, print the symptom and where to look
node tools/dashboard.mjs --scenario 6    watch it live (the SPI tab is the main tool)
python tools/scenario.py 6 --hint        a hint; three levels, each call gives the next
python tools/scenario.py 6 --answer trail
python tools/scenario.py 6 --give-up     the answer and the full explanation
```

An answer is the parameter, register field or file that is wrong (`SpiTimeClk2Cs`, `ECON.CPH`, `Spi_Hw.c`), or the data-sheet name of the limit (`tnCSH`); case and punctuation are ignored. `scenario.py N` also prints the checker command for the scenario's ARXML, snapshot and image: some faults are caught by the checker, some only by the analyzer, the latency table or the event log.

| # | Symptom | Best caught with |
|---|---|---|
| 1 | the board does not come up; the L9966s look fine | checker, analyzer |
| 2 | MISO contention on the L9966 pair's line | checker, analyzer |
| 3 | nobody answers on the pair's line | analyzer cursors, checker |
| 4 | L9966 C reads shifted, the pair works | analyzer (SPI mode), checker |
| 5 | (aurix-2) every read returns the same bits | register snapshot, checker (Pins) |
| 6 | every TCAN2451 reply carries INT_3 | analyzer trigger on INT_3, checker |
| 7 | with the watchdog jumper off the ECU keeps resetting | Events (reset, boot), analyzer |
| 8 | PedalPos on L9966 C never changes what is read | analyzer CS lines, decoded windows |
| 9 | `l9966_c_inputs` late now and then, bus load low | latency table, analyzer (checker is clean) |
| 10 | two items missed every period | latency table, ARXML (checker is clean) |
| 11 | the checker finds nothing in the ARXML, yet `BoardUp_Init` fails | register snapshot, checker with `--snapshot` |
| 12 | DMA bus errors, every job fails | `dma` events, MCU page DMA (checker is clean) |
| 13 | frames go out, jobs hang and fail, no DMA error | register snapshot, checker (Interrupts) |
| 14 | three items late every period, nothing failed | latency table, Events (checker is clean) |

Scenarios 15 to 21 (I5) are integration faults of the application on the OS (`"os": true` in the file): the program is the OS application of the integration lab built on the faulty configuration, `scenario.py N` prints the run's timing report (tasks, ISRs with their latency, runnables, locks, shared data, stacks, OS errors) as a customer's trace would show it, and `node tools/dashboard.mjs --scenario N` opens it with the **Timeline** tab. Do steps 19 to 22 first; an answer is the Os, Rte or Spi parameter that is wrong (`OsTaskSchedule`, `RteExclusiveAreaImplMechanism`, `SpiLabIrqPriority`), or its container (`Task_100ms`, `EA_Sample`).

| # | Symptom | Best caught with |
|---|---|---|
| 15 | the control loop overruns every 100 ms | timing report (priorities), Timeline |
| 16 | the control loop overruns, the priorities are right | timing report (sched), Timeline |
| 17 | sensor samples half old, half new; never on the bench | shared-data table, Timeline (◆), Requirements §5 |
| 18 | every interrupt sometimes 80 µs late, no race | lock table, Timeline (pink lines) |
| 19 | the diagnostic record is never written | OS errors, Stacks table |
| 20 | an OS warning about the SPI DMA interrupt after an MCAL update | warnings, ISR table (configured!real priority) |
| 21 | the sensor sample stopped updating | OS errors, ISR counts |

The tests: `python tests/test_scenarios.py` (format, fault targets, answers; part of `build.py test`) and `python -m unittest tests.test_scenario_runs` (builds and runs all 21 and checks each symptom, and the checker verdict of 1 to 14 or the failing integration step of 15 to 21; slow, not part of `build.py test`).

## Integration lab

The integration lab is the integrator's side of the same board: the OS is given, like a vendor OS (`os/`, read it but do not change it), and you configure it, map the runnables to tasks and make the timing work. Design: `docs/2026-12-22-integration-lab-design.md`. AURIX only.

**The OS** (I1) is an OSEK/AUTOSAR subset on the virtual MCU: basic tasks (`OsTaskPriority` 0..255, higher is more urgent, equal priorities in activation order; `OsTaskSchedule` FULL or NON; `OsTaskActivation` 1..8 queued activations, one more is `E_OS_LIMIT` and is lost), one hardware counter on an STM compare channel (1 ms tick), alarms that activate tasks (autostart with an offset and a cycle, or `SetRelAlarm`/`SetAbsAlarm`), and an OsIsr (category 2) for every interrupt source: ISRs nest by priority, and the task switch happens at the end of the outermost ISR. An interrupt without an OsIsr is dropped and reported (`oserr` E_OS_ID). Tasks run on one stack as C calls: `TerminateTask` and `ChainTask` leave the task; a task that just returns is `E_OS_MISSINGEND`. Every runnable costs its configured CPU time (`Vmcu_Compute`: time spent in ISRs and in preempting tasks does not count), so a preempted runnable is late by the time it was preempted.

**The Os module** in `config/aurix/Mcal.arxml`:

| Container | Parameters |
|---|---|
| `OsCounter` (given: `SystemTimer`) | `OsCounterType` HARDWARE, `OsSecondsPerTick` 0.001, `OsCounterMaxAllowedValue`, `OsCounterMinCycle`, `OsCounterTicksPerBase`, lab: `OsCounterLabHwChannel` (STM1_CMP0), `OsCounterLabIsrPriority` |
| `OsTask` | `OsTaskPriority`, `OsTaskSchedule` FULL/NON, `OsTaskActivation` |
| `OsAlarm` | `OsAlarmCounterRef`; `OsAlarmAction/OsAlarmActivateTask/OsAlarmActivateTaskRef`; `OsAlarmAutostart` with `OsAlarmAlarmTime` (the offset, ticks), `OsAlarmCycleTime`, `OsAlarmAutostartType` RELATIVE |
| `OsIsr` | `OsIsrCategory` CATEGORY_2, lab: `OsIsrLabSource` (an interrupt source of the MCU page, e.g. `DMA_CH5`), `OsIsrLabPriority` (the SRPN the driver sets; the OS warns once when they differ) |

The generator checks every value and reference and names the parameter (duplicate names, a counter channel a Gpt channel uses, an unknown source or two OsIsrs on one, a cycle below the minimum) and writes `os/Os_Cfg.h` and `os/Os_Cfg.c`.

**The application** (`app/os/`): the driver initialisation of the door-lock app and `Comms_Init`, then `StartOS`. The runnables and their requirements (Requirements page §5, `app/os/Runnables.h`):

| Runnable | Period | CPU cost | Deadline |
|---|---|---|---|
| `RE_Ctrl_5ms` | 5 ms | 400 µs | 1 ms |
| `RE_Comms_10ms` | 10 ms | `Comms_MainFunction` | 1 ms |
| `RE_DoorLock_10ms` | 10 ms | 50 µs + `DoorLock_MainFunction` | 5 ms |
| `RE_Diag_100ms` | 100 ms | 4 ms | 50 ms |

A deadline runs from the activation of the task job that runs the runnable (the alarm expiry) to the runnable's end. CPU load budget: 60 % of every 10 ms window.

**Shared data** (I2, step 21). The OS adds resources with the priority ceiling protocol (`GetResource`/`ReleaseResource`; `OsResource` STANDARD, referenced by the tasks with `OsTaskResourceRef` and by the ISRs with `OsIsrResourceRef`: the generator computes the ceiling and the interrupt mask; `RES_SCHEDULER` is built in) and the interrupt locks (`DisableAllInterrupts`/`EnableAllInterrupts`, `SuspendAllInterrupts`/`ResumeAllInterrupts`, `SuspendOSInterrupts`/`ResumeOSInterrupts`; in I2 every ISR is category 2, so SuspendOS masks them all). An OS service called with interrupts locked is `E_OS_DISABLEDINT`; a task or ISR that ends holding a resource or a lock gets it released with an error. The application shares two items, each accessed inside an exclusive area (`app/os/Rte_Ea.h`, the lab's stand-in for the RTE's `Rte_Enter`/`Rte_Exit`):

| Data | Written by | Read by | Exclusive area |
|---|---|---|---|
| `DiagData` (8 words) | `RE_Diag_100ms`, 80 µs | `RE_Ctrl_5ms`, 8 µs | `EA_DiagData` |
| `Sample` (4 words) | the Gpt 10 ms interrupt (STM0_SR0, priority 0: it needs an OsIsr), 8 µs | `RE_Ctrl_5ms`, 8 µs | `EA_Sample` |

The integrator chooses each area's mechanism in the **Rte** module of the configuration: one `RteExclusiveAreaImplementation` named after the area (AUTOSAR nests it in `RteSwComponentInstance`; the lab keeps it flat) with `RteExclusiveAreaImplMechanism` ALL_INTERRUPT_BLOCKING, OS_INTERRUPT_BLOCKING, OS_RESOURCE (with `RteExclusiveAreaOsResourceRef`) or COOPERATIVE_RUNNABLE_PLACEMENT (no lock; the default of an area without one). The lab's **race detector** (`os/Os_Race.c`) checks every access: could another context that uses the same data (one of the two writing) preempt this one now? If so the access is unprotected, whether or not the preemption happens in this run, as a static analysis would; an access that really overlapped another's is counted as torn. Lock budgets: an interrupt lock at most 20 µs (it delays every ISR), a resource at most 200 µs (it delays every task up to its ceiling). Try the wrong answers: no area configured (both data are races), an interrupt lock around DiagData (80 µs, over budget), a resource Ctrl's task or the Gpt ISR does not reference (E_OS_ACCESS), Diag's task NON preemptive (no race on DiagData, but Ctrl misses its deadline). Design: §12 of the design document.

**ISRs and stacks** (I3, step 22). `OsIsrCategory` is CATEGORY_1 or CATEGORY_2. A category 1 ISR is not masked by `SuspendOSInterrupts` or by resources (those mask only the category 2 ISRs and the OS tick), so nothing in the OS delays it; in exchange it must not call the OS (only the four All-interrupt services): the lab refuses any other service with `E_OS_CALLEVEL` (AUTOSAR leaves it undefined) and the generator refuses a category 1 ISR at or below the highest category 2 priority or the counter's (`OsCounterLabIsrPriority`), or with an `OsIsrResourceRef`. The worst-case latency of an ISR is the longest lock that masks it plus every more urgent ISR once; `build.py timing` computes it from the measured hold and execution times. Stacks: the host runs everything on its own stack, so the lab counts bytes: a task starts with 96 bytes used, an ISR adds 64 to the one interrupt stack (nested ISRs add up), and the runnables declare what they use (`Os_Lab_StackPush/Pop`; the table is Requirements §5). Past the end is a stack fault, found at the push as a guard region would: `ProtectionHook(E_OS_STACKFAULT)` (in `app/os/main_os.c`) answers `PRO_TERMINATETASKISR`, so the task's job ends there (its runnables never finish); in an ISR the lab OS shuts down. Try the wrong answers: DMA left category 2 (latency 8 µs, the requirement is 5), category 1 at priority 10 (generator: below the counter), EA_Sample as ALL_INTERRUPT_BLOCKING (the category 1 ISR waits behind it too), the default stacks (1024 bytes each: 4096 of RAM, the budget is 2048), Task_100ms at 512 bytes (stack fault every job), an interrupt stack for one ISR (240 bytes nested). Design: §13 of the design document.

**Measure**: `python tools/build.py timing [--ref] [--ms N]` builds and runs the OS application (default 2000 ms) and prints the tasks, ISRs, runnables and load against §5 with PASS/FAIL, the locks against their budgets, the shared data (accesses, unprotected, torn, and the first race in words), each ISR's category and worst-case latency, the stacks (size, peak, need, use) and the RAM they take, and the OS errors. The reference gives: every runnable PASS, `RE_Ctrl_5ms` 400 µs, `RE_Diag_100ms` 4.4 ms (preempted by the 5 ms task), CPU load max 48.6 %, average 12.6 %; no race, `Res_DiagData` held 80 µs, `OSInterrupts` 8 µs; `IsrSpiDmaRx` category 1 at 60, latency 0; stacks 336/424, 400/504, 544/680 and 240/304 (nested), 1912 bytes. Try a wrong mapping on purpose: Diag above Ctrl in priority, or Diag's task NON preemptive, and Ctrl misses its 1 ms deadline (1.4 ms); a missing OsIsr for the DMA interrupt fails step 19 with `has no OsIsr: the OS drops it`.

`python tools/build.py app --os [--ref]` builds `build/aurix/os_app.exe` only; `python tools/build.py run --os [--ref] [--ms N]` runs it without pacing. Milestone I4 (EcuM/BswM start-up) is planned in the design document; I5, the integration scenarios, are 15 to 21 under Scenarios.

## Reading a checker report

`python tools/check_config.py` compares the sources of the SPI unit against the data sheets of the chips on the board: the **ARXML** (what you configured), the **image** (the configuration as it would sit in flash: `Spi_Config` and its tables read from `config.elf`, from `build.py image`), the **snapshot** (the QSPI registers your `Spi` driver wrote, from `build.py snapshot`) and the **wire** (the frames the unit sent, measured in the snapshot run). Only errors and warnings are printed, one block per finding (device, area, rule and the data-sheet section, then one line per source):

```
ERROR Board  Pins  SPI module (MCU §1, §3; Board §4)
  ARXML        SpiLabModule = 0                                               MISMATCH: configuration
```

- **Area** (second column): the kind of rule: `Configuration` (the generator rejects the ARXML), `Driver` (a sequence did not complete), `Pins`, `Clock`, `Wiring` (chip-select line), `Frame` (mode, bit order, word width), `Timing` (SCLK, lead, trail, idle), `Interrupts` (the routing of the interrupt or DMA mode), `Load` (the bus load estimate) or `Sources` (the sources disagree with each other). The device is the chip the rule belongs to, or `Board`.
- **Layer**: the first source that is wrong names where to look. `configuration`: the ARXML is wrong. `the driver wrote <register>`: the ARXML is right but your `Spi_Hw.c` wrote a wrong value into that register. `the driver sent <frame>`: the registers are right but the wire differs. `image built from another configuration`: the ARXML is right but `config.elf` holds something else (rebuild it with `build.py image`). `stale HEX`: `config.hex` is not the bytes of `config.elf`.
- **MISMATCH** is a broken rule or a disagreement; the cited section is the data-sheet limit. The expected value is hidden on purpose: `--reveal` prints it as well.
- **NOT MEASURED** (the snapshot holds `null`) counts as an error, never a pass: a rule that cannot be verified is not met. Typical causes: a chip-select driven as a GPIO, a frame never transmitted, no second window.
- **Run `build.py snapshot` again after every change** to `Spi.c`, `Spi_Hw.c` or the ARXML: a stale snapshot against a new ARXML is blamed on the driver (`the driver wrote ...`). Run `build.py image` again after every change to the ARXML for the same reason: an old image is blamed as `image built from another configuration`.
- **The image source.** `python tools/build.py image [--ref] [--variant S | --test-mcu M] [--out DIR]` compiles the generated `Spi_PBcfg.c` for a 32-bit target (clang `--target=arm-none-eabi`, which stands in for TriCore), links it at flash address `0x80000000` with `ld.lld` and writes `config.elf`, `config.hex` (Intel HEX), `config.map` and `config_layout.json` (offset and size of every field the checker reads) to `build/aurix/image/` (or `--out DIR`). It needs `clang`, `ld.lld` and `llvm-objcopy`; without them it prints `SKIPPED` and exits 2. `tools/image.py` reads the ELF and the HEX in plain Python (no tools needed), finds `Spi_Config`, follows its pointers and decodes devices, channels and jobs; the real SCLK and CS times come from `HwTiming` and `HwDelays` with the formula of the MCU page and `Spi_Config.TimeQuantum`. In a report the image line starts with the file and the address of the field: `config.elf 0x80000168: Cpol = 0, Cpha = 1`.
- **The ELF = HEX rule.** Every byte of the loadable data of `config.elf` must be in `config.hex` at the same address, and the HEX must hold no other byte. If not, the finding `ELF and HEX contents identical` names the first differing address and the layer `stale HEX` (you flashed an old file, or edited one of them).
- **A damaged file is an error, a missing one is a note.** A source that exists but cannot be read (a corrupt ARXML, snapshot or ELF, or a HEX with a bad checksum, cut short, or named by `--hex` but missing) is an error finding with the file and the reason, and exit code 1; a HEX that cannot be read is reported under `ELF and HEX contents identical` as `stale HEX` and the ELF is still checked. Only a source that is absent (not built, not given) is skipped with a note.
- `--image F` names the ELF (default `build/aurix/image/config.elf`); the HEX is `config.hex` next to it, or `--hex F`; a `NOTE image: ...` line says which files were read. A missing ELF is skipped (`image skipped`; only an absent file: an unreadable one is an error), a missing HEX skips only the ELF = HEX rule (`HEX skipped`); `RESULT` says `partial` in both cases.
- **Step 15 uses all three sources.** It builds its own snapshot and image in `build/aurix/step15/` (your `build/aurix/snapshot.json` and `build/aurix/image/` are left alone) and checks ARXML, image, snapshot and wire. Without the LLVM tools the step still checks the other sources and its PASS or FAIL line says `(image skipped: ...)`.
- **Interrupt routing** (area `Interrupts`, MCU §4, §5; snapshot). The snapshot calls `Spi_SetAsyncMode(SPI_INTERRUPT_MODE)` after its transmissions, as the Comms app does, and records the service request nodes and `GLOBALCON1`. With `SpiLabDmaEnable` false, `SRC_QSPI<n>RX` must have `SRE` = 1, `TOS` = 0 and `SRPN` = `SpiLabIrqPriority`, and `GLOBALCON1.RXEN` must be set. With it true, `SRC_QSPI<n>TX` and `SRC_QSPI<n>RX` must have `SRE` = 1, `TOS` = 1 and `SRPN` = `SpiLabDmaTxChannel` and `SpiLabDmaRxChannel`, `SRC_DMACH<rx>` must have `SRE` = 1, `TOS` = 0 and `SRPN` = `SpiLabIrqPriority`, and `GLOBALCON1` must have `TXEN` and `RXEN`. A wrong node is named `the driver wrote SRC_...` (your ARXML is right); if `Spi_SetAsyncMode` fails the one finding `interrupt mode switched on` says so.
- **Bus load estimate** (area `Load`, Requirements §4; ARXML and, when given, the image). For each item of the SPI traffic table (`tools/traffic.py`, Requirements §4) the checker adds, for every job of the item's sequence, the lead time, all its bits (`SpiIbNBuffers` or `SpiEbMaxLength` elements of `SpiDataWidth` bits) at the real SCLK, and the trail time. The items of a period start in the same 10 ms window, so the busiest window holds all four items; the finding shows that estimate (it is not hidden by `--reveal`) against the 30 % bus budget, and over budget is an error. The idle gap after a frame is not counted and no deadline is estimated. A traffic sequence your ARXML lacks is left out of the estimate with a note.
- A missing source is skipped with a note and the `RESULT` line says `(partial: ... skipped)`.
- **Exit code** 0: no errors; 1: at least one error; 2: nothing to check.

Options: `--variant SET` (the board, e.g. `aurix-2` or `seed:7:aurix`; default `aurix-1`), `--test-mcu M` (the reference test setup on board M), `--arxml F`, `--snapshot F`, `--image F`, `--hex F`, `--reveal`. `build.py snapshot [--ref] [--variant S | --test-mcu M] [--out FILE]` writes `build/aurix/snapshot.json` (without `--ref`: your drivers on `config/aurix/Mcal.arxml`).

## Commands

| Command | What it does |
|---|---|
| `python tools/build.py test --flavor F [--ref] [--step N] [--variant S \| --seed N]` | generate the fixture config, build and run the C tests, the source checks, `tests/test_variants.py`, `tests/test_datasheet.py`, `tests/test_checker.py`, `tests/test_image.py`, (step 7) `tests/test_gen.py` (step 8) the SPI wiring check of `config/F` against the variant set and (step 15, AURIX) the configuration checker |
| `python tools/build.py test --ref --test-mcu aurix-fx-q2` | the whole suite on a test-only board (`tests/devices/mcu/`: `aurix-fx-q1..q3` on QSPI1..QSPI3) or a seed board (`--test-mcu seed:6:aurix`), with the fixture config moved onto its pins |
| `python tools/build.py app --variant aurix-2` | build the app for another board (the MCU variant picks the flavour); `--seed N --flavor F` for a random set |
| `python tools/build.py sheets --flavor F [--variant S \| --seed N] [--out DIR]` | write the datasheets of the set to `build/F/datasheet/` (or to `--out DIR`) |
| `python tools/build.py seeds [--count N] [--start S]` | prove the AURIX seed boards S..S+N−1 (default 20 from 0): for each, the reference configuration of `seed:N:aurix` and the reference suite on its board; one line per seed (`seed 3 (tc33x QSPI1): p/t` with p of t tests passed, the step 15 checker line included), then `RESULT seeds: k/N passed`. Not part of `test` |
| `python tools/build.py snapshot [--ref] [--variant S \| --test-mcu M] [--out FILE]` | build and run the register snapshot of the SPI unit (AURIX): the QSPI registers, the interrupt routing after `Spi_SetAsyncMode(SPI_INTERRUPT_MODE)` and the frames on the wire, written to `build/aurix/snapshot.json`; input of the checker |
| `python tools/build.py image [--ref] [--variant S \| --test-mcu M] [--out DIR]` | build the configuration image (AURIX): `config.elf`, `config.hex`, `config.map`, `config_layout.json` in `build/aurix/image/`; input of the checker (needs clang, ld.lld, llvm-objcopy; else `SKIPPED`, exit 2) |
| `python tools/check_config.py [--variant S] [--test-mcu M] [--arxml F] [--snapshot F] [--image F] [--hex F] [--reveal]` | the configuration checker: ARXML, image, snapshot and wire against the chip data sheets; exit code 1 on errors. `build.py test` runs it as step 15 |
| `python tools/refcfg.py S [--out FILE]` | prove a set solvable; `--out` writes its reference ARXML (the answer: only for checking) |
| `python tools/build.py run --flavor F [--ref] [--ms N]` | build the app and run N virtual ms (default 2000) without pacing; prints a summary. AURIX adds the comms counts; the reference baseline is `ran 2000 ms of virtual time: 199 Gpt notifications, 144 pin changes, 0 DET reports, 0 warnings; comms: 617 sequences ok (0 late), 0 failed, 0 missed, bus load at most 0.28 %, Spi and DMA interrupt time at most 0.00 % per 10 ms window` |
| `python tools/build.py app --flavor F [--ref]` | build `build/F/app.exe` only |
| `python tools/build.py gen --flavor F` | run the generator only (both configurations) |
| `node tools/dashboard.mjs --flavor F [--variant S \| --seed N] [--ref]` | the live dashboard, with the datasheets at `/datasheet/` |
| `python tools/scenario.py [--list \| N [--hint \| --answer T \| --give-up]]` | the fault scenarios (see Scenarios); `node tools/dashboard.mjs --scenario N` shows one live |
| `node tests/test_dashboard.mjs --flavor F` | smoke test of the dashboard bridge (builds with `--ref`) |
| `node tests/test_spi_view.mjs` | the SPI tab's windows, timing, decoders, triggers and statistics (`tools/spi_view.mjs`) |
| `python tools/build.py timing [--ref] [--ms N]` | integration lab: build and run the application on the OS and print the timing report (steps 19–20) |
| `python tools/build.py app --os [--ref]`, `run --os` | build (and run) `build/aurix/os_app.exe` |
| `node tools/dashboard.mjs --os [--ref]` | the live dashboard with the Timeline tab |
| `node tests/test_timeline_view.mjs` | the Timeline tab's bars, preemption, marks, late-page replay and statistics (`tools/timeline_view.mjs`) |
| `python -m unittest tests.test_os_steps` | steps 19 to 22 on the reference and on wrong configurations (builds the OS app, so it is not part of `build.py test`) |
| `python tests/test_gen.py` | generator tests only |
| `python -m unittest discover -s tests -p "test_comms.py"` | step 18 on the reference build and at the slowest SPI clocks (builds the app, so it is not part of `build.py test`; `tests/test_traffic.py`, the table check, is) |

The program itself, `build/F/app.exe`, takes `--events` (JSON event stream on stdout), `--pace x` (real-time factor) and `--max-ms n`.

**Power-off, reset and reboot.** The virtual MCU does not stop when the application's loop ends. If the TCAN2451 cuts VCC1 (Sleep with VCC1 off) the MCU is powered off; if ESR0 falls (a TCAN2451 reset, for example a missed watchdog with the jumper off) it is held in reset. Either way the application's loop ends, the registers are lost, and the virtual MCU reboots once it has power and nRST is high again: the board, the chips, the CAN bus and simulated time keep running meanwhile, `main` calls `Vmcu_Reboot()` and runs the application again, which re-initialises every driver. A boot is reported as `{"type":"boot","t":..,"n":..}` and a power change as `{"type":"power","state":"off"|"on",...}`. A run ends at `--max-ms`, at the `quit` command, or when nothing more can happen (no pending event can ever wake the MCU).

## Simplifications

- Pins per port, pin capabilities, the bit positions marked *lab layout* in `regs.h`, and the clock formulas are simplified. Register names and the encodings above follow the manuals, and **the manual wins** wherever they differ. The SIUL2 `MSCR` bit positions were converted from the manual's PowerPC numbering; check them against the SPC58 reference manual before relying on them.
- No AURIX ENDINIT or safety-ENDINIT protection, no supervisor mode, no pad driver strength or hysteresis.
- Interrupts have no nesting. They are dispatched only at register accesses and waits, so every run is deterministic. On SPC58 they have no priorities (source order). On AURIX the pending request with the highest `SRPN` runs first and equal priorities run in source order; `SRPN` 0 is serviced (on silicon it never wins); `TOS` 2..3 reaches no CPU0 interrupt (one warning per source); `TOS` 1 hands the request to DMA channel `SRPN` (step 17); there is one CPU.
- STM compares only against `TIM0`. PIT has no chaining and no freeze. On SPC58 the GPDO/GPDI registers are one byte per pin.
- No multicore, low-power modes, Gpt wake-up, `Gpt_SetMode`, `Mcu_SetMode`, RAM sections or reset reasons.
- Register addresses are not real.
- The floating-input warning is given only for pins wired to a board switch: reading a port register samples all 16 pins, and unused pins float on real chips too.
- DMA (AURIX, `SpiLabDma*`, step 17): 16 channels; a move takes no virtual time; the register layout and the `INTCT`/`BLKM` encodings are lab layout with TC3xx names, and the TC3xx facts behind them (`TOS` = 1 selects the DMA and `SRPN` the channel, one move per request, circular buffers, the QSPI and DSPR addresses) are from the user manual as remembered, not verified against a document in the repo; `RROAT` = 0 only (one move per request); 32-bit transfers only; no linked descriptors; no data cache; only lab DMA RAM and the QSPI registers are reachable; SPC58 has no DMA.
- SPI: one unit on the wire (the board's QSPIn, AURIX only), master only, up to 16 CS lines; interrupt mode only through the RX request (`SpiLabIrqPriority`, step 16): `Spi_MainFunction_Handling` only supervises there, a frame not done within max(1 ms, 10 × its duration) fails its sequence (a lab extension, see Differences), and a failed multi-frame job may leave the chip select asserted until the next frame (a real driver would restart the unit with `Spi_DeInit`/`Spi_Init`); the reference drops one late reply from the RX FIFO, not one still on the wire. The SPI module clock is a fixed frequency per MCU variant instead of coming from the clock tree. QSPI has no long-frame (`BACON.BYTE`) mode and `GLOBALCON.TQ` stays 0.
- TCAN2451-Q1 model (`vmcu/dev_tcan2451.c`, real-board track R1, tested by `tests/test_dev_tcan2451.c`; not on the lab board until R3): a driver-focused subset of TI SLLSFO8C. Where the datasheet is silent or the model is simpler: a frame that breaks a timing limit (SCLK, tnCSS, tnCSH, tnCSD) is ignored and sets INT_3.SPIERR; watchdog times are nominal (no oscillator tolerance); the Q&A watchdog (WD_CONFIG = 11b) behaves as disabled; a write other than FFh to WD_INPUT_TRIG (15h) is ignored; every Restart holds nRST low for 2 ms (typical tNRST_TOG); there is no fail-safe mode, so a restart count past RSRT_CNTR_SEL sets INT_3.RSRT_CNT and the chip goes to Sleep. The watchdog periods follow Table 8-16 as printed, including its uneven WD_TIMER = 011b row (256/384/512/768 ms) and 20240 ms at WD_TIMER = 110b, WD_PRE = 01b; reserved entries run as 256 ms. SBC_CONFIG reads back the current mode in SBC_MODE_SEL.
- TCAN2451 datasheet inconsistency: §8.4 says the modes are selected in 8'h10[2:0], but §9.1.6 places SBC_MODE_SEL in SBC_CONFIG (0Ch) bits [3:2], and 10h is CAN_CNTRL_1. The model follows the register table.
- L9966 FlexInput model (`vmcu/dev_l9966.c`, real-board track R2, tested by `tests/test_dev_l9966.c`; not on the lab board until R3): ST DS12459 Rev 10, three chips, two of them on one CS line told apart by the chip address. It covers the SPI layer, the operating modes without SLEEP/POLLING/FAULT, soft reset, the current sources and DIG_IN_STAT, the two ADCs with the single conversion, the sequencer (EU1, EU2, the copy command), the INT pin and the SYNC pin. Where the datasheet is silent or the model is simpler: a transfer that breaks a timing limit (fSPICLK, tlead, tlag, tSPICS-high) is invalid and sets TRANS_F; thresholds are the typical values of Tables 30–31 with their hysteresis; supplies are fixed (UBSW 12 V, VPRE 11.8 V, 5V_REF 5 V); a CLK_MON = 1 write longer than 32 bits repeats the first reply word on MISO; a floating pin reads 0 V and is reported only when something was connected to it (`DevL9966_SetIo`); the ADCs are ideal (ADC1 code ⌊V / full scale × 4096⌋, at most 4095); ADC2 takes CT_PUx × 200 µs + 40 µs (the datasheet gives no ADC2 time); INT is an active-low 16 µs pulse (the datasheet gives the time, not the polarity); after a copy command an ADC2 sequencer result that was read and has nothing new reads 0; a unit set going again during its last conversion starts over at INIT_PC_EUx after it; a second interrupt during an INT pulse neither extends nor repeats it; the chip acts on a SYNC edge in NORMAL only; SC_CONF ignores every write while ADC_RUN = 1; the copy command sets NEW_RESULT when there is a new measurement since the last copy or the flag is still set (not read), so a line that was read and copied once is not flagged again by a later copy with no new data (Table 25 read literally would flag it; Figure 19 step 4 agrees with the model). §9.2.1 says SQNCR_CTRL ignores writes while a unit runs, but Figure 20 step 7 sets EU1_SYNC_EN while EU2 runs: the model follows §9.2.1, so a write while a unit runs can only clear EUx_EN and EUx_SYNC_EN, and while one unit runs the other can only be started by SYNC or by starting both units in one write, not by a later SPI write. Table 39 is read from the printed page 58 (tlead 180 ns, tlag 45 ns, tSPICS-high 400 ns): the PDF's text layer shifts those rows.
- SPI wire: several chips can share one CS line (`SpiWire_Add`). Two chips driving MISO at once read as wired-AND and give a contention warning.

### Differences from the design document

- The program loop is `Vmcu_Start` / `Vmcu_Running` / `Vmcu_WaitForInterrupt` / `Vmcu_Finish` (in `app/main.c`) instead of `Vmcu_Run(mainLoop)`.
- Generated files go to `build/<flavour>/gen/app` and `build/<flavour>/gen/test`, not `config/gen`. The generator also writes `Dio_Lcfg.c` (the configured channel, port and group lists used for DET checks) and `Board_Cfg.c|h` from `board.json`.
- `GptHwChannel` is a lab parameter of `GptChannelConfiguration`. The Gpt tick frequency is checked against the timer clock of clock setting 0. `GptConf_TickFrequency_<Name>` is a lab symbol so the app can compute ticks for 10 ms on both chips.
- `Gpt_Init(NULL)` reports `GPT_E_INIT_FAILED` (0x0E) and `Port_Init(NULL)` reports `PORT_E_INIT_FAILED`.
- The event stream also has `meta` (register and pin names), `clock`, `switch` and `end` events.
- Each driver exposes `<Module>_Lab_Reset()` so the tests can start every case from an uninitialised driver.
- Spi: `Spi_DataBufferType` is `uint32`, one element per frame (the SWS leaves frames wider than 8 bits to the implementation). A job lists its channels with repeated `SpiChannelAssignment` references. The MISO input select is the lab parameter `SpiLabMisoSelect` of `SpiDriver`, and the module clock the lab parameter `SpiLabModuleClockHz`. `Spi_SetAsyncMode(SPI_INTERRUPT_MODE)` switches on the QSPI RX interrupt (step 16) and returns `E_NOT_OK` while a sequence is pending; with `SpiLabDmaEnable` it runs each job by DMA, with one interrupt per job (step 17). `SPI_E_HARDWARE_ERROR` (step 16): AUTOSAR reports it to the Dem as an extended production error; the lab has no Dem, so the reference reports it with `Det_ReportRuntimeError` and the lab value 0x5A (the dashboard shows it as a runtime error). In interrupt mode `Spi_MainFunction_Handling` only supervises the hang timeout, and the jobs of a failed sequence that were never sent end `SPI_JOB_FAILED` (`Spi_Cancel` marks them `OK`). `Spi_SyncTransmit` calls no notifications and gives up on a frame after 100000 status polls (job and sequence `FAILED`). In polling mode each `Spi_MainFunction_Handling` call moves the transmission by at most one frame. `Spi_Cancel` lets the job on the unit finish, then marks the sequence `SPI_SEQ_CANCELED` without its notification. `SPI_E_SEQ_PENDING` and `SPI_E_SEQ_IN_PROCESS` are reported as development errors here (R4.4 classifies them as runtime errors).
- Datasheets: the variant files hold parameters only; the page text is written by `tools/datasheet.py`. MCU §4 (DMA) gives the lab DMA RAM and its two addresses, the channel registers (lab layout, TC3xx names, not verified against a user manual: the page says so), the routing (`TOS` = 1, `SRPN` = channel), the moves and circular buffers and the bus errors; §5 (Interrupts) gives the service request nodes (the `DMACH` nodes too), the QSPI requests and the dispatch rule. A random set is named `seed:N:aurix` and its board `aurix-sN`; seed boards are throwaway, and a seed may give a different board after a change to the draws (the retired SBC and EEPROM draws were dropped in R3b-2).

## References (public)

- AUTOSAR Classic R4.4 SWS: Port Driver, DIO Driver, GPT Driver, MCU Driver, SPI Handler/Driver, Default Error Tracer (autosar.org).
- Infineon AURIX TC3xx User Manual: Ports, STM, SCU/CCU and QSPI chapters.
- ST SPC58 reference manual: SIUL2, PIT, PLLDIG, MC_ME and MC_CGM chapters.
