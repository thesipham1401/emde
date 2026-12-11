# M4: Scenarios: design

Status: done (2026-12-11), branch `feat/mcal-lab`. Milestone table: `2026-12-10-milestones.md`.

## 1. Goal

The learner gets a board that misbehaves and a symptom, not a step that fails. Each scenario plants one fault (or two that act together) in the configuration, the drivers, the application or the board file, builds and runs the lab, and asks the learner to find the cause with the tools of M3: the dashboard (Board and SPI tabs), the checker, the register snapshot, the event stream and the data sheets. The faults are never shown; a diagnosis is checked by name.

## 2. Decisions (picked without a check-in, as for M3)

| Question | Decision | Why |
|---|---|---|
| Where the commands live | a standalone `tools/scenario.py` CLI, not `build.py --scenario` | `build.py` is already long; the scenario flow (hints, answers, progress) has nothing to do with the test runner |
| Which drivers | the reference drivers (`mcal/reference`) and the reference ARXML of the variant | a scenario must behave the same for every learner, whatever state `mcal/src` is in |
| Where the faults go | copies in `build/scenario/NN/` | the learner's `config/`, `mcal/src` and `app/` are never touched |
| How many | 14, not the 21 of the milestone plan | every candidate was built and run; seven showed no symptom or could not be built (§5). A scenario that shows nothing teaches nothing |
| Image (stale HEX) scenario | none | it needs the LLVM tools, which are often absent; the image is still built when they are there and the checker command names it |
| Answer check | exact match of a normalised token (lowercase, letters and digits only) against a list | no fuzzy matching: "trail" must not accept "trail_short_somewhere"; each scenario lists the parameter, the container-qualified name and the data-sheet names |

## 3. Scenario format

`scenarios/NN_<name>.json`:

| Key | Meaning |
|---|---|
| `id`, `title` | number (file prefix) and a short title naming the symptom |
| `variant` | the board (`aurix-1`, `aurix-2`) |
| `symptom` | what the learner is told. Never names the fault (a test checks that no fault parameter, value or file appears in it) |
| `faults` | list, see below |
| `expect` | the symptom check of the tests, see below |
| `runMs` | virtual time of the run (1000; 2000 for the watchdog) |
| `tools` | where to look, printed by `show` |
| `hints` | three levels, from "what to measure" to the data-sheet limit |
| `answer` | accepted tokens |
| `explanation` | the full story, printed by `--give-up` |

Fault kinds:

- `arxml`: `container`, `param`, `value` (`null` removes the parameter). Edited with ElementTree on the container's own `PARAMETER-VALUES` / `REFERENCE-VALUES`, never in a sub-container.
- `driver`, `app`: `file`, `find`, `replace` on a copy of `mcal/reference` or `app/`. `find` must occur exactly once (checked by the tests and at build time).
- `board`: `key`, `value` on a copy of `tests/config/aurix/board.json`.

`expect` is a list of event matchers over the run's `--events` stream: `type`, `where` (field values: equal, `"~regex"`, `{"and": mask}` non-zero, `{"ne": v}`; the computed field `late` on job events), `min` (count, default 1) and `absent` (no such event). The symptom shows when every matcher holds.

## 4. Commands

```
python tools/scenario.py --list
python tools/scenario.py N              build, run, print the symptom, a run summary and where to look
python tools/scenario.py N --hint       next hint (three levels, remembered in build/scenario/progress.json)
python tools/scenario.py N --answer T   check a diagnosis
python tools/scenario.py N --give-up    the answer and the explanation
python tools/scenario.py N --verify     (tests) the symptom shows
python tools/scenario.py N --build-only (dashboard) build only
node tools/dashboard.mjs --scenario N   the live dashboard on the scenario's build; a banner shows title and symptom
```

The build of a scenario (`build_scenario`) generates the configuration (`build.gen(..., board=...)`), compiles `app.exe` and `snapshot.exe` from the copies, writes the data sheets, and tries the image (`build.build_image(..., gendir=...)`); a missing toolchain skips the image. `show` prints the checker command with the scenario's ARXML, snapshot and image, so the learner runs it as they would on their own board. `--scenario` refuses `--variant`, `--seed`, `--ref` and `--flavor`: the scenario fixes the build. The bridge sends a `scenario` event (id, title, symptom, variant; no fault) right after `meta`, also to late pages.

## 5. The scenarios

| # | Symptom (short) | Fault | Checker |
|---|---|---|---|
| 1 | board does not come up | TCAN2451 SCLK 10 MHz (max 4) | Timing |
| 2 | MISO contention on the pair | L9966 pair 20 MHz (max 10) | Timing |
| 3 | nobody answers on the pair | L9966 pair lead 100 ns (min 180) | Timing |
| 4 | L9966 C reads shifted | L9966 C shift edge TRAILING (CPHA 0) | Frame |
| 5 | every read the same (aurix-2) | `SpiLabMisoSelect` wrong (PISEL) | Pins |
| 6 | INT_3 in every TCAN reply | TCAN2451 trail 20 ns (min 100) | Timing |
| 7 | resets with the watchdog jumper off | jumper off and TCAN trail short: the watchdog trigger is lost | Timing |
| 8 | chip C never sees a frame | L9966 C on CS1 | CS line |
| 9 | `l9966_c_inputs` late now and then | all three devices at 166.7 kHz | clean |
| 10 | two items always missed | `SpiSeqEndNotification` of the pair sequence removed | clean |
| 11 | ARXML right, chips confused | `Spi_Hw.c` inverts CPHA | Frame, Sources ×3 (snapshot) |
| 12 | DMA bus errors | DMA address without the global alias | clean |
| 13 | jobs hang, no DMA error | SRE missing in the DMA end node | Interrupts |
| 14 | everything late, nothing failed | 1.5 ms busy loop in the 10 ms task | clean |

"Clean" scenarios are on purpose: the checker validates the configuration against the data sheets, and these faults are in timing, the application or the driver's DMA path. The learner has to use the latency table, the analyzer and the event log.

Candidates built and dropped (no symptom, or not buildable):

| Candidate | Result |
|---|---|
| TCAN2451 SPI mode or CPOL wrong | `viol` 16 on every frame but the data still arrives |
| L9966 C idle too short | no effect at the lab's frame rate |
| EB length 4 | no effect |
| L9966 C slow clock alone | never late |
| watchdog jumper off alone | `BoardUp` disables the watchdog, no reset (kept as scenario 7 with a second fault) |
| `SpiLabIrqPriority` 1 | no effect (interrupts do not nest) |
| DMA RX channel = TX channel | the generator rejects it (a configuration error, not a scenario) |

## 6. Tests

- `tests/test_scenarios.py` (fast, in `build.py test` as "Scenarios"): the format, every fault target exists (container and parameter, file and unique `find`, board key), no symptom names its fault, the ARXML edit, the matcher, the answers, the hint / answer / give-up / list flow.
- `tests/test_scenario_runs.py` (slow, builds and runs all 14; not in `build.py test`): each symptom shows, the snapshot builds, the checker's rule list matches the table above; the clean reference build of each variant shows no symptom and no comms problem.
- `tests/test_dashboard.mjs`: `--scenario` refuses `--ref`; `--scenario 8` builds, serves, sends the `scenario` event after `meta` without the fault, and serves the board's data sheets.

## 7. Not in M4

- Scenarios on seed boards or SPC58.
- An image (stale HEX) scenario (§2).
- Grading or scoring beyond the progress file.
