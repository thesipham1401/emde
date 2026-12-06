# MCAL Lab, Sub-project 1: Virtual MCU + Mcu/Port/Dio/Gpt — Design

Date: 2026-12-06
Status: approved in brainstorming. Awaiting review of this spec.

## 1. Purpose

The learner knows AUTOSAR concepts and some CAN. They now want to practise **MCAL work in C** without hardware and without a licensed vendor MCAL. Infineon and ST MCAL source is delivered only under licence, so the lab provides two things:

- A **virtual microcontroller** that runs on the PC. Its register models are simplified from the public reference manuals, and it has two switchable flavours: **AURIX TC3xx-style** and **ST SPC58-style**.
- The public **AUTOSAR Classic R4.4 MCAL APIs** for Mcu, Port, Dio and Gpt. The learner implements these drivers against the virtual registers, guided by a test suite. A complete reference implementation is kept separately.

The main lesson is that the application and the MCAL API stay identical while the hardware underneath changes. That is why MCAL exists.

This is sub-project 1 of 3:
1. Virtual MCU core + Mcu/Port/Dio/Gpt. This document covers it.
2. Can driver + an M_CAN-style controller, joined to a virtual CAN bus with the BodyNet ECUs.
3. Adc, Pwm, Spi, Wdg and Fls.

Sub-projects 2 and 3 get their own design documents.

### Success criteria
- One command builds and runs on this machine with **clang**, **Python 3** (standard library only) and **Node 22** (no npm packages). No other installs are needed.
- The reference drivers pass the whole test suite in **both flavours**.
- The same `app/` source compiles and behaves identically in both flavours. Only `vmcu/` and the low-level parts of the drivers differ.
- The configuration generator turns EcuC ARXML into config C files. It rejects every invalid configuration listed in §7.3 with a message that names the ARXML path.
- The dashboard shows pin levels, decoded registers (with the function and line that wrote them), Gpt notifications and DET reports live. Clicking a switch changes the input pin.
- A learner can follow the exercise path in §9 from empty skeletons to a working door-lock app in both flavours.

## 2. Files

```
AUTOSAR/06_mcal_lab/
├── README.md                    setup, guided exercise path, simplifications, references
├── docs/2026-12-06-mcal-lab-design.md   this file
├── vmcu/
│   ├── vmcu.h / vmcu.c          time, register access hooks, event stream, Irq, board model
│   ├── aurix/                   regs.h (register structs, field masks), aurix.c (peripheral behaviour), meta.c (register metadata for the dashboard)
│   └── spc58/                   regs.h, spc58.c, meta.c
├── det/Det.h, Det.c             Det_ReportError, forwarded to the event stream and a test spy
├── mcal/
│   ├── include/                 Std_Types.h, Mcu.h, Port.h, Dio.h, Gpt.h (provided)
│   ├── src/                     the learner's drivers: skeletons with TODO markers per step
│   └── reference/               complete reference drivers (aurix/ and spc58/ low-level parts)
├── config/
│   ├── aurix/Mcal.arxml, spc58/Mcal.arxml      the learner's EcuC configuration
│   ├── aurix/board.json, spc58/board.json      lab wiring: which pins have LEDs and switches
│   └── gen/                     generated output (git-ignored)
├── app/main.c, app/DoorLock.c   the exercise application (flavour-independent)
├── tests/
│   ├── tlib.h                   single-header test framework
│   └── test_mcu.c, test_port.c, test_dio.c, test_gpt.c, test_gen.py, test_app.c
└── tools/
    ├── build.py                 generate → compile → link → run tests
    ├── gen_config.py            ARXML → C, with validation
    ├── dashboard.mjs            local bridge: spawns the program, serves the page
    └── dashboard.html           the dashboard page
```

## 3. Architecture

- **Native host program.** A run links the vmcu, Det, either the learner's or the reference drivers, the generated config and the app into one `.exe` built by clang (`-std=c99`).
- **Register access goes through macros**:
  - `VMCU_READ32(reg)`, `VMCU_WRITE32(reg, v)` and `VMCU_MODIFY32(reg, clearMask, setMask)`, plus 8-bit variants for SPC58 byte registers.
  - The macros pass `__func__` and `__LINE__`.
  - Each call runs the peripheral's behaviour immediately. For example, writing `OMR` updates `OUT`, and writing 1 to `TFLG.TIF` clears it.
  - Each call emits a `reg` event and advances virtual time by `VMCU_ACCESS_NS` (10 ns).
  - Infineon's production MCAL also writes registers through access macros, so this pattern is realistic.
  - Drivers must not touch the register structs directly. A test greps the learner's sources for direct struct writes and fails with a hint.
- **Flavour selection** happens at build time with `-DVMCU_AURIX` or `-DVMCU_SPC58`. Each flavour's `regs.h` defines the register blocks and named field masks. Bit positions are converted to LSB = 0 numbering, including for SPC58, whose manuals number bits PowerPC-style.
- **Register blocks live in host memory.** Addresses are not meaningful, and tests never depend on them. Field names and encodings follow the manuals as listed in §4. Where the spec says *lab layout*, the bit position is the lab's own and `regs.h` marks it with `/* lab layout */`.

### 3.1 Virtual time and interrupts
- Time is a `uint64_t` in nanoseconds.
- It advances in two ways:
  - by `VMCU_ACCESS_NS` on each register access, so polling loops such as PLL lock end;
  - in `Vmcu_WaitForInterrupt()`, which jumps to the next scheduled peripheral event.
- **Interrupt points.** The vmcu dispatches pending, enabled interrupts only at register accesses and in `Vmcu_WaitForInterrupt()`, never in the middle of a statement. Results are therefore deterministic.
- There is no nesting and no priority. Interrupts pending at the same time run in source order.
- `Irq_Install(Irq_SourceType src, void (*isr)(void))` stands in for the OS vector table.
- An interrupt reaches its ISR only when it is enabled in the flavour's interrupt-enable register: `SRC_STMxSRy.SRE` on AURIX, `INTC_PSR[n]` greater than 0 on SPC58.
- `Vmcu_Run(void (*mainLoop)(void))` drives the program. The app's `main()` initialises, then loops on `Vmcu_WaitForInterrupt()`. It ends when the bridge sends `quit`, or when a test's time limit is reached.

### 3.2 Board model (`board.json`, lab-specific, not AUTOSAR)
- `leds`: pin and `activeHigh`. A LED lights when its pin is an output driving the active level.
- `switches`: a pin, a direction to pull to (`GND` or `VDD`), and a start state (open or closed).
- When a switch is open and the pin has no pull configured, the input is **floating**. It reads a seeded pseudo-random level and the dashboard warns `floating input`.
- An input pin with no board connection behaves the same way.
- If a pin is driven by both an output and a closed switch, the vmcu reports `contention` and the output wins.

### 3.3 Event stream and the dashboard
The program writes one JSON object per line to stdout:

| Event | Fields |
|---|---|
| `reg` | `t, periph, reg, old, new, func, line` |
| `pin` | `t, pin, dir, level, mode` |
| `irq` | `t, source` |
| `gpt` | `t, channel, kind ('notification')` |
| `det` | `t, module, instance, api, error` (decoded names) |
| `warn` | `t, text` (floating input, contention, unsupported encoding) |
| `time` | `t`, once per real-time frame |

Commands are read from stdin as JSON lines: `{"cmd":"switch","pin":"P00.7","closed":true}`, `{"cmd":"speed","x":10}`, `{"cmd":"pause"}`, `{"cmd":"resume"}`, `{"cmd":"quit"}`.

`tools/dashboard.mjs [--flavor aurix]` does the following:
1. Builds if needed and spawns the program.
2. Serves `dashboard.html` on `127.0.0.1` only.
3. Relays events to the page with Server-Sent Events, and relays commands from the page with POST.
4. Paces virtual time against real time at ×1 by default (×10 and ×100 are selectable). Tests run without pacing.

The page has five areas:
- **Pin map** by port. Each pin shows its direction, level and mode. Board LEDs and switches are drawn on their pins, and switches are clickable.
- **Register view.** Pick a peripheral and see each register with decoded fields. The last write is highlighted with `func:line`.
- **Event log** of Gpt notifications, IRQs, DET reports and warnings, filterable.
- **Clock panel** showing the oscillator, the PLL locked or unlocked state, the system clock and the timer clock.
- **Controls**: pause, speed and restart.

## 4. Register models

### 4.1 AURIX TC3xx-style
- **Ports.** P00, P02, P10, P11, P13, P14, P15, P20, P21, P22, P23 and P33, each with 16 pins. This is a simplification: real ports have fewer pins.
  - The lab pin ID is `port × 16 + pin`, for example P00.5 = 5 and P33.4 = 532.
  - **`Pn_OUT`**: output latch.
  - **`Pn_OMR`**: bits 0..15 are `PSx` (set) and bits 16..31 are `PCLx` (clear). Writing both bits of a pin toggles it. Reads return 0.
  - **`Pn_IOCR0/4/8/12`**: four pins per register. The 5-bit `PCx` field sits in bits [7:3], [15:11], [23:19] and [31:27].
  - **PCx codes modelled**:
    - `0b00000`: input, no pull
    - `0b00001`: input, pull-down
    - `0b00010`: input, pull-up
    - `0b10000`: output, GPIO, push-pull
    - `0b10001`–`0b10111`: output, alternate function 1–7, push-pull
    - `0b11000`: output, GPIO, open-drain
    - `0b11001`–`0b11111`: output, alternate function 1–7, open-drain
    - Any other code is accepted but emits `warn: unsupported PCx code`, and the pin behaves as input with no pull.
  - **`Pn_IN`**: the pad level of every pin, whether input or output.
  - An open-drain output drives low or releases. A released pin follows the board or a pull, and floats otherwise.
- **STM0 and STM1.**
  - The clock is `fSTM = fSOURCE / CCUCON0.STMDIV`.
  - `TIM0` is a 32-bit free-running up-counter, the low word of the 64-bit timer.
  - `CMP0`/`CMP1` are compared against `TIM0`. `CMCON` must hold `MSIZEx = 31` and `MSTARTx = 0`; any other value emits `warn`.
  - **`ICR`**: `CMP0EN` bit 0, `CMP0IR` bit 1 (status), `CMP1EN` bit 4, `CMP1IR` bit 5. The `CMPxOS` output selection is not modelled. Lab interrupt sources are `STMx_SR0` for CMP0 and `STMx_SR1` for CMP1.
  - **`ISCR`**: `CMP0IRR` bit 0 clears CMP0IR, `CMP0IRS` bit 1 sets it, `CMP1IRR` bit 2 clears CMP1IR, and `CMP1IRS` bit 3 sets it.
  - A compare match sets `CMPxIR`. It requests an interrupt if `CMPxEN` is set and `SRC_STMxSRy.SRE = 1`.
  - Compare happens **once**. For continuous Gpt mode the driver must add the period to `CMPx` in its ISR.
- **SCU clock.** Lab layout for bit positions; field names follow the manual.
  - `OSCCON` holds a fixed 20 MHz crystal, which is read-only in the lab.
  - `SYSPLLCON0` has `NDIV`, `PDIV` and `PLLPWD`. `SYSPLLCON1` has `K2DIV`.
  - `fPLL0 = fOSC × (NDIV+1) / ((PDIV+1) × (K2DIV+1))`.
  - `SYSPLLSTAT.PLOCK` becomes 1 **50 µs** after a valid `SYSPLLCON0` write, and 0 immediately on any change.
  - `CCUCON0.CLKSEL` selects back-up 100 MHz (0) or PLL0 (1). Selecting the PLL while it is unlocked emits `warn` and keeps back-up.
  - `CCUCON0.STMDIV` is 1..15.
  - ENDINIT protection is **not modelled** (see §10).

### 4.2 SPC58-style
- **Pins.** 128 pins, PA0..PH15, with lab pin ID = MSCR index (PA0 = 0, PB0 = 16, …).
  - **`SIUL2_MSCR[n]`** (LSB = 0 numbering): `OBE` bit 25, `ODE` bit 24, `IBE` bit 19, `PUS` bit 17 (1 = up), `PUE` bit 16, `SSS` bits 3:0.
    - These positions are converted from the manual and must be **verified against the SPC58 reference manual during implementation**. If they differ, the manual wins and this table is updated.
  - **Output.** `OBE = 1`. With `SSS = 0` the pin outputs `GPDO`; with `SSS = 1..15` the alternate function drives it, though no alternate peripherals exist in sub-project 1. `ODE = 1` makes the output open-drain.
  - **`SIUL2_GPDO[n]`**: one byte per pin, with `PDO` in bit 0. Writes are naturally atomic.
  - **`SIUL2_GPDI[n]`**: one byte per pin, with `PDI` in bit 0. It reads the pad **only if `IBE = 1`**, and 0 otherwise.
- **PIT.**
  - `PIT_MCR` has `MDIS` bit 1; the PIT counts only when `MDIS = 0`. `FRZ` is not modelled.
  - There are 4 channels. Each has `LDVAL`, `CVAL` (read-only, counts down), `TCTRL` (`TEN` bit 0, `TIE` bit 1; `CHN` is not modelled) and `TFLG` (`TIF` bit 0, cleared by writing 1).
  - When `CVAL` reaches 0, `TIF` is set and the counter **reloads `LDVAL` automatically**. An interrupt is requested if `TIE` is set and `INTC_PSR[PIT_CHx] > 0`.
  - For one-shot Gpt mode the driver must clear `TEN` in its ISR.
  - The clock is `fPER`. Lab layout: `fPER = fSYS / MC_CGM_SC_DC0.DIV`, with DIV 1..16.
- **Clock.** Lab layout for bit positions; field names follow the manual.
  - `XOSC` is a fixed 40 MHz.
  - `PLLDIG_PLL0DV` has `PREDIV`, `MFD` and `RFDPHI`. `fPLL_PHI = fXOSC × MFD / (PREDIV × RFDPHI)`. This is a lab simplification of the PLLDIG chain.
  - `PLLDIG_PLL0SR.LOCK` becomes 1 **50 µs** after a valid `PLL0DV` write.
  - **Mode change**:
    - Write `MC_ME_DRUN_MC.SYSCLK` (0 = 16 MHz IRC, 2 = PLL_PHI).
    - Write `MC_ME_MCTL` with target mode DRUN and key `0x5AF0`, then target mode DRUN with inverted key `0xA50F`.
    - `MC_ME_GS.S_MTRANS` is 1 for **10 µs**, then `S_SYSCLK` reports the new source.
    - A wrong key sequence emits `warn: MC_ME invalid key` and changes nothing.

## 5. MCAL APIs (provided headers, R4.4 signatures)

| Module (ID) | APIs in scope |
|---|---|
| Mcu (101) | `Mcu_Init`, `Mcu_InitClock`, `Mcu_GetPllStatus`, `Mcu_DistributePllClock` |
| Port (124) | `Port_Init`, `Port_SetPinDirection`, `Port_RefreshPortDirection`, `Port_SetPinMode` |
| Dio (120) | `Dio_ReadChannel`, `Dio_WriteChannel`, `Dio_ReadPort`, `Dio_WritePort`, `Dio_ReadChannelGroup`, `Dio_WriteChannelGroup`, `Dio_FlipChannel` |
| Gpt (100) | `Gpt_Init`, `Gpt_StartTimer`, `Gpt_StopTimer`, `Gpt_GetTimeElapsed`, `Gpt_GetTimeRemaining`, `Gpt_EnableNotification`, `Gpt_DisableNotification` |

**DET.** Development error detection is always on. The service IDs and error IDs below come from the R4.4 SWS documents, and the SWS wins if any value differs:

| Module | Errors |
|---|---|
| Port | `PORT_E_PARAM_PIN` 0x0A, `PORT_E_DIRECTION_UNCHANGEABLE` 0x0B, `PORT_E_INIT_FAILED` 0x0C, `PORT_E_PARAM_INVALID_MODE` 0x0D, `PORT_E_MODE_UNCHANGEABLE` 0x0E, `PORT_E_UNINIT` 0x0F, `PORT_E_PARAM_POINTER` 0x10 |
| Dio | `DIO_E_PARAM_INVALID_CHANNEL_ID` 0x0A, `DIO_E_PARAM_INVALID_PORT_ID` 0x14, `DIO_E_PARAM_INVALID_GROUP` 0x1F, `DIO_E_PARAM_POINTER` 0x20 |
| Gpt | `GPT_E_UNINIT` 0x0A, `GPT_E_BUSY` 0x0B, `GPT_E_ALREADY_INITIALIZED` 0x0D, `GPT_E_PARAM_CHANNEL` 0x14, `GPT_E_PARAM_VALUE` 0x15, `GPT_E_PARAM_POINTER` 0x16 |
| Mcu | `MCU_E_PARAM_CONFIG` 0x0A, `MCU_E_PARAM_CLOCK` 0x0B, `MCU_E_PLL_NOT_LOCKED` 0x0E, `MCU_E_UNINIT` 0x0F, `MCU_E_PARAM_POINTER` 0x10 |

**Behaviour that the tests and the reference must follow:**
- **Port**
  - `Port_SetPinDirection`/`Port_SetPinMode` report `*_UNCHANGEABLE` when the pin's config forbids the change.
  - `Port_RefreshPortDirection` restores the configured direction of every pin that is **not** direction-changeable.
  - Port APIs called before `Port_Init` report `PORT_E_UNINIT`.
- **Dio**
  - Reads return the pad level.
  - A write to an input channel has no effect on the pad. It does update the output latch, which matches hardware on both chips.
  - On AURIX, `Dio_WriteChannel`/`Dio_FlipChannel` must use `OMR`. A test fails if they read-modify-write `OUT`.
  - Channel groups use a mask and offset within one port.
  - `Dio_WritePort` writes all 16 pins: `OMR` on AURIX, the 16 `GPDO` bytes of that port on SPC58.
- **Gpt**
  - `GPT_CH_MODE_CONTINUOUS` and `GPT_CH_MODE_ONESHOT` are supported.
  - Starting a running channel reports `GPT_E_BUSY`.
  - A value of 0, or above `GptChannelTickValueMax`, reports `GPT_E_PARAM_VALUE`.
  - A one-shot channel that has expired reports elapsed = target and remaining = 0.
  - Notifications are called from the ISR only when enabled and configured.
- **Mcu**
  - `Mcu_DistributePllClock` while unlocked reports `MCU_E_PLL_NOT_LOCKED` and changes nothing.
  - On SPC58 it performs the `MC_ME` mode change and waits for `S_MTRANS` to clear.

## 6. Application (`app/`)
- `main.c` runs `Mcu_Init` → `Mcu_InitClock` → wait for lock → `Mcu_DistributePllClock` → `Port_Init` → `Gpt_Init` → start a continuous 10 ms channel → enable its notification → loop on `Vmcu_WaitForInterrupt()`.
- `DoorLock.c` is a 10 ms task called from the Gpt notification:
  - It debounces the door switch: the switch is active-low with a pull-up, and a change is accepted after 3 equal samples (30 ms).
  - It drives the lock LED: on when locked, and blinking at 500 ms on / 500 ms off when unlocked.
  - The switch toggles the lock state on each debounced press.
- It uses only Dio/Gpt APIs and the `DioConf_…`/`GptConf_…` symbols. **No flavour-specific code is allowed in `app/`**, and a test enforces this.

## 7. Configuration
### 7.1 ARXML subset (EcuC values)
- The root is `AUTOSAR/AR-PACKAGES/AR-PACKAGE/ELEMENTS/ECUC-MODULE-CONFIGURATION-VALUES`, one per module.
- Each module has `CONTAINERS`/`ECUC-CONTAINER-VALUE` with a `SHORT-NAME`, a `DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF"`, `PARAMETER-VALUES` (`ECUC-NUMERICAL-PARAM-VALUE`/`ECUC-TEXTUAL-PARAM-VALUE` with `DEFINITION-REF` and `VALUE`), `REFERENCE-VALUES` and `SUB-CONTAINERS`.
- Standard definitions are under `/AUTOSAR/EcucDefs/<Module>/…`.
- Lab extensions are under `/Lab/EcucDefs/<Module>/…`:
  - `Port/…/PortPin/PortPinPull` (`NONE`, `UP`, `DOWN`)
  - `PortPinOutputType` (`PUSH_PULL`, `OPEN_DRAIN`)
  - `Mcu/…/McuClockSettingConfig/McuTargetFrequency`
- **Parameters used**:
  - **Mcu**: `McuClockSettingConfig` with `McuClockSettingId`, `McuTargetFrequency` (lab) and `McuTimerClockDivider` (lab: STMDIV or DC0.DIV).
  - **Port**: `PortConfigSet/PortContainer/PortPin` with `PortPinId`, `PortPinDirection`, `PortPinDirectionChangeable`, `PortPinInitialMode`, `PortPinMode` (allowed modes, multiple), `PortPinModeChangeable`, `PortPinLevelValue`, plus the lab extensions.
  - **Dio**: `DioConfig/DioPort` with `DioPortId`, then `DioChannel` with `DioChannelId`, and `DioChannelGroup` with `DioPortMask`/`DioPortOffset`.
  - **Gpt**: `GptChannelConfigSet/GptChannelConfiguration` with `GptChannelId`, `GptChannelMode`, `GptChannelTickFrequency`, `GptChannelTickValueMax` and `GptNotification` (a C function name). `GptDriverConfiguration/GptHwChannel` is lab: `STM0_CMP0`… or `PIT_CH0`…
- Symbolic names follow the R4.4 convention: `PortConf_PortPin_<ShortName>`, `DioConf_DioChannel_<ShortName>`, `DioConf_DioChannelGroup_<ShortName>`, `GptConf_GptChannelConfiguration_<ShortName>`, `McuConf_McuClockSettingConfig_<ShortName>`.

### 7.2 Generator output (`config/gen/`)
| File | Contents |
|---|---|
| `Mcu_Cfg.h`, `Mcu_PBcfg.c` | Clock settings with **computed** divider values (§4) and the resulting frequencies |
| `Port_Cfg.h`, `Port_PBcfg.c` | Pin table, already encoded per flavour: `PCx` and `OUT` bits for AURIX, `MSCR` fields and `GPDO` for SPC58. Also the changeable flags and the allowed-mode list |
| `Dio_Cfg.h` | Channel, port and group IDs, plus a group table |
| `Gpt_Cfg.h`, `Gpt_PBcfg.c` | Channel table: hardware channel, mode, target clock, maximum ticks, notification pointer |

The drivers consume this data, and writing the register-writing loops is the learner's work.

### 7.3 Validation
The generator stops with `ERROR <ARXML path>: <message>` and exit code 1 for each of these:
- duplicate `PortPinId`
- a pin ID outside the flavour's range
- `PortPinInitialMode` not in `PortPinMode`
- an alternate mode not supported by that pin (lab pin-capability table per flavour)
- an output pin without `PortPinLevelValue`
- a `DioChannelId` with no matching configured Port pin
- duplicate Dio or Gpt IDs
- a Dio group mask that is not contiguous with its offset
- a `GptChannelTickFrequency` that differs from the channel's timer clock (`fSTM` or `fPER`, from the Mcu clock setting). Neither STM nor PIT has a per-channel prescaler, so the tick frequency must equal the timer clock
- a Gpt maximum above the timer width (32-bit)
- a Gpt mode other than CONTINUOUS or ONESHOT
- a target frequency the PLL cannot reach within ±0.5 % using legal divider ranges
- a missing notification function name where notification is configured

## 8. Build and tests
- `python tools/build.py [run|test|gen] --flavor aurix|spc58 [--ref] [--step N]`
  - `gen` runs the generator.
  - `run` builds `build/<flavor>/app.exe`.
  - `test` builds and runs the C tests and `tests/test_gen.py`.
  - `--ref` links `mcal/reference` instead of `mcal/src`.
  - `--step N` limits the run to tests up to exercise step N.
  - Compile flags are `clang -std=c99 -Wall -Wextra`. Reference builds add `-Werror`.
- `tests/tlib.h` provides `TEST(step, name)`, `EXPECT_EQ`/`EXPECT_TRUE`, the Det spy (`DetSpy_Count`, `DetSpy_Last`), a register-write log query (`RegLog_WritesTo(&P00->OUT)`) and `Vmcu_Reset()` between tests.
  - Output is one line per test plus a per-step summary, for example `Step 2 · Dio: 5/7 passed`.
  - The exit code is 0 only if every test passes.
- **Test content**:
  - **Registers.** IOCR codes and MSCR fields after `Port_Init`, `OMR` usage, `IBE` set on readable pins, and PLL divider values.
  - **Behaviour.** Pad levels, notification times exact to the nanosecond, one-shot vs continuous, and elapsed/remaining.
  - **DET.** Every error listed in §5, with the correct module, API and error ID.
  - **Generator.** Every rule in §7.3, with a minimal bad ARXML fixture for each.
  - **App.** Exact LED timing from switch events in both flavours, and no flavour symbols in `app/`.
- The learner's skeletons compile and fail their tests cleanly (`TODO`). They never crash the runner.

## 9. Exercise path (README)
| Step | Work | Tests unlock |
|---|---|---|
| 0 | Read the vmcu register sheet for your flavour. Run `--ref` to see everything pass | — |
| 1 | `Port_Init`, `Port_SetPinDirection`, `Port_SetPinMode`, `Port_RefreshPortDirection` | Port |
| 2 | All the Dio APIs | Dio |
| 3 | Mcu: PLL setup, lock, distribution | Mcu |
| 4 | Gpt: start/stop, ISR, continuous vs one-shot, elapsed/remaining | Gpt |
| 5 | Run the door-lock app in the dashboard and watch the debounce and blink | App |
| 6 | Port your drivers to the **other** flavour, without changing `app/` | All, in the other flavour |
| 7 | Move the LED pin in ARXML only; break the configuration and read the generator errors | Generator |

Each step links to the matching notes in `../01_classic_platform/02_bsw_layers.md` and the relevant SWS chapter.

## 10. Simplifications (listed in the README)
- Pins per port, pin capabilities, bit positions marked *lab layout*, and clock formulas are simplified. Register names and the encodings in §4 follow the manuals, and **the manual wins** wherever they differ.
- There is no AURIX ENDINIT or safety-ENDINIT protection, no supervisor mode, and no pad driver strength or hysteresis.
- Interrupts have no priorities or nesting. They are dispatched only at register accesses and waits.
- STM compares only against `TIM0`. PIT has no chaining or freeze.
- There is no multicore, no low-power mode, no Gpt wakeup or `Gpt_SetMode`, and no `Mcu_SetMode`, RAM sections or reset reasons.
- Register addresses are not real.

## 11. Out of scope
- Can, Adc, Pwm, Icu, Spi, Wdg, Fls, Lin and Eth.
- OS integration.
- MISRA checking.
- Real hardware, flashing and debuggers.
- Running real vendor MCAL or iLLD code.

## 12. References (public)
- AUTOSAR Classic R4.4 SWS: Port Driver, DIO Driver, GPT Driver, MCU Driver, Default Error Tracer (autosar.org).
- Infineon AURIX TC3xx User Manual: Ports, STM and SCU/CCU chapters.
- ST SPC58 reference manual: SIUL2, PIT, PLLDIG, MC_ME and MC_CGM chapters.
