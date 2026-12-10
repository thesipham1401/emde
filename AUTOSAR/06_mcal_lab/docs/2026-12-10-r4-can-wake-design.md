# R4: the CAN wake path: a TJA1463 partner node wakes the TCAN2451, the MCU reboots

Status: approved by the user on 2026-12-10. Parent specs:
- `2026-12-08-tcan2451-model-design.md`: its R4 row reads "minimal CAN bus (wake-up pattern only), TJA1463 partner node, MCU power-off and reboot, a wake exercise step";
- `2026-12-09-real-board-design.md`.

User decisions:
- **Reboot:** both a power-on (VCC1 back after a wake) and an ESR0 reset reboot the MCU; neither ends the run.
- **Step 14:** the learner writes Sleep entry plus the wake reason.

## Approach

A minimal CAN bus model carries dominant/recessive levels only, with no frames:
- The partner's TJA1463 drives the ISO 11898-2 wake-up pattern (WUP) on it.
- The TCAN2451 in Sleep checks the pattern with its own timing. A pattern with the wrong timing does not wake it.

This replaces the R1 test hook `DevTcan_InjectWake(CAN)` as the way a CAN wake happens. `InjectWake(LOCAL)` stays.

Data-sheet sources:
- `D:/Embedded/datasheet/SBC/TJA1463.pdf`
- `D:/Embedded/datasheet/SBC/tcan2451-q1.pdf`

Every timing and register value below is read from them and cited where it appears: in code comments, on pages, in the README. If a figure cannot be found, it is left out, not guessed. A wrong data-sheet fact is a defect.

## R4-1: the bus, the partner, the detector, the power cycle

### 1. CAN bus (`vmcu/can_bus.c`, `can_bus.h`)

- One bus per bench. Its level is wired-AND: dominant while any node drives dominant.
- **Nodes:**
  - add or release a dominant drive at a simulated time;
  - register as listeners and get each edge with its time;
  - plan future edges through the vmcu event timeline (`CanBus_NextEvent` / `CanBus_ProcessEvent`), like the wire and the board.
- `CanBus_Level()` and the last edge time are available for tests and the dashboard.

### 2. TJA1463 partner node (`vmcu/dev_tja1463.c`, `.h`)

- `DevTja_SendWup(at_ns)` plans the wake-up pattern on the bus: dominant, recessive, dominant. The phase lengths are inside the limits the TJA1463 data sheet gives for a transmitted WUP, and inside the TCAN2451's acceptance window.
- `DevTja_SendPattern(dom1_ns, rec_ns, dom2_ns, at_ns)` exists for tests: a too-short phase, a too-long gap.
- Out of scope: frames, the TJA1463's own sleep and wake, and its other modes.

### 3. TCAN2451 wake detection (`vmcu/dev_tcan2451.c`)

- In Sleep, the chip listens to the bus. It applies the data sheet's WUP rules:
  - each dominant phase at least the wake filter time (t_WK_FILTER or equivalent);
  - the whole pattern inside the wake timeout (t_WK_TIMEOUT or equivalent).
- A valid pattern sets INT_1.CANINT_1 and wakes exactly as `InjectWake(CAN)` did: Restart, then Standby with VCC1 on.
- An invalid pattern changes nothing.
- The detector runs only in Sleep. Outside Sleep the bus is ignored, as today.
- Model tests:
  - a valid WUP wakes the chip;
  - each phase too short does not wake it;
  - a gap beyond the timeout does not wake it;
  - a WUP outside Sleep is ignored;
  - a WUP still produces CANINT_1 and the nRST/Restart sequence.

### 4. MCU power cycle and reboot (vmcu, app)

- **`Vmcu_PowerOff`** no longer ends the run. The MCU is off:
  - no CPU time and no MCAL calls;
  - pads float (outputs released) and register state is lost;
  - the board, the SPI wire, the CAN bus and the chips keep running in simulated time.
- **Power back on.** VCC1 coming back (the TCAN2451 leaving Sleep through Restart to Standby) powers the MCU on again and marks a reboot.
- **ESR0 reset.** `Vmcu_ExternalReset` (ESR0) marks a reboot.
- **Pending reboot.** `Vmcu_Running()` returns 0 so the app's loop ends; `Vmcu_Reboot()` then returns 1 once the MCU has power. `Vmcu_Reboot()` resets the MCU registers as at power-on, keeps simulated time and the board, and counts the boot.
- **`app/main.c`** loops:

  ```c
  do { App_Init(); while (Vmcu_Running()) Vmcu_WaitForInterrupt(); } while (Vmcu_Reboot());
  ```

- **When a run ends:** at `--max-ms`, on `quit`, or when no event can ever happen again, for example an MCU powered off with no partner wake planned.
- **Counters and events:**
  - `Vmcu_BootCount()` is new; `Vmcu_ResetCount()` and `Vmcu_PowerOffCount()` stay.
  - The event stream gains `power` (off/on) and `boot` events.
  - The dashboard shows "MCU off" while off and logs each boot.
- **Tests:**
  - those that relied on a reset or power-off ending the run assert the counters instead;
  - the C test harness can run an app-style loop with reboots.
- **Partner in the variant (optional):** `"partner": { "part": "TJA1463", "wupAtMs": N }` plans one WUP at N ms after start. Format 2 AURIX only.
  - The shipped boards and seeds get no `partner`, so app output stays unchanged.
  - Tests and the dashboard send WUPs on demand.

## R4-2: step 14, tools, pages, docs

### 5. Step 14: sleep and wake reason (mcal)

- **`mcal/include/BoardUp.h`** gains:
  - `Std_ReturnType BoardUp_Sleep(void)`: clears the TCAN2451 wake/interrupt flags, then requests Sleep with VCC1 off through Spi, using SBC_MODE_SEL and the VCC1 configuration bits from the data sheet. If the chip refuses Sleep because a wake flag is pending (data sheet rule, already in the model), it returns E_NOT_OK.
  - `BoardUp_WakeReasonType BoardUp_WakeReason(void)`: called after a boot. It reads INT_1 and returns `BOARDUP_WAKE_CAN`, `_LOCAL`, `_POWER_ON` (PWRON) or `_NONE`, then clears the flags it read.
  - Both use the `BoardUp_ConfigType` from step 13.
- **Reference:** `mcal/reference/BoardUp.c`.
- **Learner skeleton:** `mcal/src/BoardUp.c` gains stubs that return E_NOT_OK / `_NONE`, with TODOs. The controller leaves mcal/src changes uncommitted for the user.
- **`tests/test_wake_aurix.c`** (step 14, about 8 cases):
  - a cold start gives POWER_ON;
  - Sleep powers the MCU off (PowerOffCount 1);
  - a partner WUP reboots the MCU (BootCount 2) and the reason is CAN;
  - a too-short pattern gives no reboot;
  - Sleep is refused while a flag is pending;
  - the flags are cleared after they are read;
  - an ESR0 reset (watchdog, jumper off) reboots and does not report CAN.
- `tests/test_main.c` runs step 14.
- **No door-lock demo** (decided while building, 2026-12-10). The spec first listed an optional `sleepWhenIdleMs` demo in the door-lock app. The app uses neither Spi nor BoardUp, so the demo would bring the whole SPI configuration into it. Step 14 is exercised by `tests/test_wake_aurix.c` and the dashboard's partner button; the app is unchanged.

### 6. Tools, pages, dashboard, docs

- **`tools/variants.py`:** validates `partner` (part TJA1463, `wupAtMs` ≥ 0) and emits it into the generated bench.
- **Board page:** lists the CAN bus (TCAN2451 CANH/CANL, the partner node) when a partner is present, and otherwise notes the CAN bus as present with no partner.
  - The bench always has a TJA1463 node on the bus of any board whose TCAN2451 is on the wire (`vmcu/board.c` adds it at reset), whether or not the variant has a `partner`. The variant's `partner` field only plans one wake-up pattern at `wupAtMs`; without it the node sends nothing until the dashboard's `wup` command or a test asks. "This variant has no partner" on the Board page therefore means no planned wake, not no node.
  - The dashboard's `wup` command takes none or all three phases, each a whole number of ns from 1 to 100 000 000; anything else is refused with a warning and nothing is sent. A pattern is planned whole (4 bus edges) or, if the bus has no room, refused with a warning.
- **Requirements page:** a "CAN wake" section with the WUP timing the TCAN2451 accepts and what the TJA1463 sends, cited.
- **Dashboard:** a "Partner ECU: send wake-up" button sends `wup` (and a test-only `wup <dom1> <rec> <dom2>`). It shows MCU off and on, and boots.
- **README:**
  - exercise table row 14;
  - the reboot behaviour: a power-off and an ESR0 reset reboot, and a run ends at `--max-ms`;
  - the partner field.
- **Milestones doc:** R4 done.

## Done when

- ref suites green on aurix-1, aurix-2, aurix-fx-q1 and seed 6, with the new tests; SPC58 ref unchanged (436);
- TCAN2451 and L9966 suites green;
- `build.py seeds` 20/20;
- dashboards green with the new button test;
- `build.py run --ref` on aurix unchanged (no partner, no sleep);
- no wrong data-sheet fact;
- the learner build fails step 14 as expected.

The controller never commits mcal/src. The user's `Port.c` and `aurix/Port_Hw.c` are never touched.
