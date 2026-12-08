# MCAL Lab: virtual MCU + Mcu, Port, Dio, Gpt

Write AUTOSAR Classic MCAL drivers in C against a **virtual microcontroller** that runs on your PC. It has two switchable flavours, **AURIX TC3xx-style** and **SPC58-style**, so you can see the main idea of the MCAL: the application and the MCAL API stay the same while the registers underneath change.

Tests guide you step by step. A complete reference implementation is in `mcal/reference/`. A browser dashboard shows pins, registers, interrupts and DET reports live.

Design: [docs/2026-12-06-mcal-lab-design.md](docs/2026-12-06-mcal-lab-design.md).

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
```

Use `--flavor spc58` for the ST flavour. `--ref` links `mcal/reference` instead of your code in `mcal/src`.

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
│   └── spc58/            regs.h, spc58.c, meta.c
├── det/                  Det_ReportError -> dashboard + test spy
├── mcal/
│   ├── include/          Std_Types.h, Mcu.h, Port.h, Dio.h, Gpt.h, Mcal_Hw.h (provided)
│   ├── src/              YOUR drivers: skeletons with TODO comments
│   └── reference/        complete drivers, for comparison
├── config/<flavour>/     Mcal.arxml + board.json for the door-lock app (yours to edit)
├── app/                  App.c, DoorLock.c, main.c: the same source for both chips
├── tests/                C test suites, test_gen.py, test_dashboard.mjs, fixture configs
└── tools/                build.py, gen_config.py, dashboard.mjs, dashboard.html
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

Background notes for each step: [MCAL in the BSW layers](../01_classic_platform/02_bsw_layers.md#4-mcal--the-hardware-floor). The SWS chapters are named at the top of each skeleton file.

`--step N` runs the tests of steps 0..N. Without it, every step runs. Every test resets the virtual MCU and the drivers first, so one failing test does not affect the next.

## Register sheet: AURIX TC3xx-style

Lab pin ID = port × 16 + pin (P00.5 = 5, P20.8 = 328). Ports P00, P02, P10, P11, P13, P14, P15, P20, P21, P22, P23, P33, each with 16 pins.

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
| `SRC_STMxSRy.SRE` | bit 10: the interrupt reaches the CPU |
| `SCU_SYSPLLCON0/1` | `NDIV`, `PDIV`, `PLLPWD` / `K2DIV`; fPLL = 20 MHz × (NDIV+1) / ((PDIV+1) × (K2DIV+1)); VCO 400–800 MHz |
| `SCU_SYSPLLSTAT.PLOCK` | 1 about 50 µs after a valid `SYSPLLCON0` write |
| `SCU_CCUCON0` | `CLKSEL` 0 = back-up 100 MHz, 1 = PLL; `STMDIV` 1..15 |

A compare matches once: a continuous Gpt channel must move `CMPx` forward by one period in its ISR.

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

Lab parameters use definition paths under `/Lab/EcucDefs/...`; standard ones use `/AUTOSAR/EcucDefs/...`. Modes are `PORT_PIN_MODE_DIO` and `PORT_PIN_MODE_ALT1`..`ALT15`. Lab pin capabilities: AURIX P00 and P33 pins have ALT1–ALT3, other ports ALT1–ALT7; SPC58 PA–PD have ALT1–ALT4, PE–PH ALT1–ALT2.

The generator computes the PLL dividers from the target frequency and encodes each pin's pad register value (`PCx` or `MSCR`). It stops with `ERROR <ARXML path>: <message>` for: duplicate pin, Dio or Gpt IDs; a pin that does not exist; an initial mode that is not in the mode list; an alternate mode the pin does not have; an output without a level; a Dio channel without a Port pin; a channel-group mask that is not one run of bits starting at the offset; a Gpt tick frequency different from the timer clock; a Gpt maximum above 32 bits; a Gpt mode other than CONTINUOUS or ONESHOT; an unknown Gpt hardware channel; a PLL frequency that cannot be reached within 0.5 %; and an empty notification name.

`board.json` is the lab wiring (not AUTOSAR): LEDs (`pin`, `activeHigh`) and switches (`pin`, `pullsTo` GND or VDD, `closed` at start). An open switch on a pin without a pull leaves it **floating**: reads are random and the dashboard warns.

## Dashboard

`node tools/dashboard.mjs --flavor aurix [--ref] [--port 8090]` builds the app, runs it in real time and serves the page at `http://127.0.0.1:8090/` (local only).

- **Board**: the LEDs light up; click a switch to close or open it.
- **Pins**: every pin's level (high, low, floating), direction and alternate function.
- **Registers**: pick a peripheral to see each register with decoded fields and the `function:line` of the last write.
- **Clock**: system clock, timer clock, PLL lock.
- **Events**: Gpt notifications, interrupts, DET reports, warnings, switch changes and register writes, with filters.
- **Controls**: pause, speed ×1/×10/×100, restart.

## Commands

| Command | What it does |
|---|---|
| `python tools/build.py test --flavor F [--ref] [--step N]` | generate the fixture config, build and run the C tests, the source checks and (step 7) `tests/test_gen.py` |
| `python tools/build.py run --flavor F [--ref] [--ms N]` | build the app and run N virtual ms (default 2000) without pacing; prints a summary |
| `python tools/build.py app --flavor F [--ref]` | build `build/F/app.exe` only |
| `python tools/build.py gen --flavor F` | run the generator only (both configurations) |
| `node tools/dashboard.mjs --flavor F [--ref]` | the live dashboard |
| `node tests/test_dashboard.mjs --flavor F` | smoke test of the dashboard bridge (builds with `--ref`) |
| `python tests/test_gen.py` | generator tests only |

The program itself, `build/F/app.exe`, takes `--events` (JSON event stream on stdout), `--pace x` (real-time factor) and `--max-ms n`.

## Simplifications

- Pins per port, pin capabilities, the bit positions marked *lab layout* in `regs.h`, and the clock formulas are simplified. Register names and the encodings above follow the manuals, and **the manual wins** wherever they differ. The SIUL2 `MSCR` bit positions were converted from the manual's PowerPC numbering; check them against the SPC58 reference manual before relying on them.
- No AURIX ENDINIT or safety-ENDINIT protection, no supervisor mode, no pad driver strength or hysteresis.
- Interrupts have no priorities and no nesting. They are dispatched only at register accesses and waits, so every run is deterministic.
- STM compares only against `TIM0`. PIT has no chaining and no freeze. On SPC58 the GPDO/GPDI registers are one byte per pin.
- No multicore, low-power modes, Gpt wake-up, `Gpt_SetMode`, `Mcu_SetMode`, RAM sections or reset reasons.
- Register addresses are not real.
- The floating-input warning is given only for pins wired to a board switch: reading a port register samples all 16 pins, and unused pins float on real chips too.

### Differences from the design document

- The program loop is `Vmcu_Start` / `Vmcu_Running` / `Vmcu_WaitForInterrupt` / `Vmcu_Finish` (in `app/main.c`) instead of `Vmcu_Run(mainLoop)`.
- Generated files go to `build/<flavour>/gen/app` and `build/<flavour>/gen/test`, not `config/gen`. The generator also writes `Dio_Lcfg.c` (the configured channel, port and group lists used for DET checks) and `Board_Cfg.c|h` from `board.json`.
- `GptHwChannel` is a lab parameter of `GptChannelConfiguration`. The Gpt tick frequency is checked against the timer clock of clock setting 0. `GptConf_TickFrequency_<Name>` is a lab symbol so the app can compute ticks for 10 ms on both chips.
- `Gpt_Init(NULL)` reports `GPT_E_INIT_FAILED` (0x0E) and `Port_Init(NULL)` reports `PORT_E_INIT_FAILED`.
- The event stream also has `meta` (register and pin names), `clock`, `switch` and `end` events.
- Each driver exposes `<Module>_Lab_Reset()` so the tests can start every case from an uninitialised driver.

## References (public)

- AUTOSAR Classic R4.4 SWS: Port Driver, DIO Driver, GPT Driver, MCU Driver, Default Error Tracer (autosar.org).
- Infineon AURIX TC3xx User Manual: Ports, STM and SCU/CCU chapters.
- ST SPC58 reference manual: SIUL2, PIT, PLLDIG, MC_ME and MC_CGM chapters.
