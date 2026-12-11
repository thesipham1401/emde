# MCAL lab — milestones

Status on 2026-12-10, branch `feat/mcal-lab`. Each milestone has a design (spec) and one or more plans in this folder; "done" means the plan was executed, reviewed and its final checks passed.

## Done

| # | Milestone | What it gives the learner | Spec / plan | Final state |
|---|---|---|---|---|
| S1 | Virtual MCU and Mcu/Port/Dio/Gpt | AURIX TC3xx-style and SPC58-style register models, the door-lock app, dashboard (pins, registers, scope), exercise steps 0–7 | `2026-12-06-mcal-lab-design.md`, `-plan.md` | done |
| M1a | SPI wire and peripherals | `spi_wire.c`, QSPI and DSPI models, LSBC (SBC) and LEE25 (EEPROM) device models | `2026-12-08-spi-lab-design.md`, `-m1a-plan.md` | ref 151/151, 152/152 |
| M1b | Spi driver | variants with module clock, step 8 (wire the SPI pins, checked), steps 9–12: Init, IB/EB, channels and jobs, async polling | `-m1b-plan.md` | ref 236/236, 237/237 |
| M2a | Random boards and data sheets | `--seed` variant sets, reference configurations, six generated data-sheet pages, `/datasheet/` on the dashboard | `-m2a-plan.md` | ref 280/280, 281/281 |
| R1 | TCAN2451 model | SPI and registers, Sleep/Restart/wake, watchdog | `2026-12-08-tcan2451-model-design.md`, `2026-12-09-tcan2451-model-plan.md` | ref 320/320, 321/321 |
| R2a | L9966 model, part 1 | several chips per CS (wired-AND), SPI layer, modes, registers, IO pins, DIG_IN | `2026-12-09-l9966-model-design.md`, `-l9966-r2a-plan.md` | ref 363/363, 364/364 |
| R2b | L9966 model, part 2 | ADCs, single conversion, INT pin, sequencer, SYNC | `-l9966-r2b-plan.md` | L9966 72/72; ref 397/397, 398/398 |
| R3a-0 | Real board: walking skeleton | TC36x pin table from the data sheet, variant format 2, `aurix-1` on real QSPI0 pins, port model on real pins, L9966 RST/SYNC/INT nets and a switch sensor, Board page, step 8 checks one RST/INT pair | `2026-12-09-real-board-design.md`, `-real-board-r3a0-plan.md` | ref 447/447, 438/438 |
| R3a-1 slice 1 | QSPI array, sensor kinds, chips panel | QSPI0..QSPI3 and `SpiLabModule`, test boards on QSPI1–3 and `build.py test --test-mcu`, NTC and pot sensors (`aurix-1`: CoolantTemp, PedalPos), `chips`/`chip`/`sensor` events, the `sensor` command, the dashboard chips panel | `2026-12-09-r3a1-qspi-sensors-panel-design.md`, `-plan.md` | ref 473/473, 454/454; dashboard 29/29, 24/24 |
| R3a-1 slice 2 | TC33x and real-board formats | TC33x TQFP-144 pin table (91 port pins); `aurix-2` on the TC33x, QSPI3; input-only pins (P20.2) refused as outputs; ports P12, P32, P34; one MCU page builder | `2026-12-10-r3a1-s2-tc33x-design.md`, `-plan.md` | ref 491/491 (aurix-1, aurix-2), 470/470; dashboard 29/29, 24/24 |
| R3a-1 slice 3 | Real board fill-in | seeded real boards (`seed:N:aurix` on TC36x/TC33x, `build.py seeds`); format 1 retired for AURIX; step 8 checks every RST/SYNC/INT line; Requirements §3 board chips; MCU page pin-option extract | `2026-12-10-r3a1-s3-real-fill-in-design.md` | ref 526/526 (aurix-1, aurix-2, seed 6), 505/505; seeds 20/20; dashboard 29/29, 24/24 |
| R3b-1 | Chips on the SPI wire | 16 CS lines; board.c attaches its chips to the wire (generated benches keep them off); INT edges of on-wire chips reach the MCU pin; TCAN2451 nINT net and nRST → ESR0; `tcanNint`/`tcanNrst` in the variants, step 8 and the Board page | `2026-12-10-r3b1-chips-on-wire-design.md` | ref 546/546 (aurix-1, aurix-2, seed 6), 515/515; seeds 20/20; dashboard 30/30, 25/25 |
| R3b-2 | Switch-over | steps 9–12 on the TCAN2451 and the L9966s (`test_spi_aurix.c`); step 13 board bring-up (`BoardUp`); LSBC/LEE25 retired; SPC58 has no SPI steps (DSPI retired, NULL bench); a variant set is one MCU name; TCAN watchdog jumper in `config/aurix/board.json` | `2026-12-10-r3b2-switch-over-design.md` | ref 530/530 (aurix-1, aurix-2, aurix-fx-q1, seed 6), 436/436; seeds 20/20; dashboard 32/32, 23/23 |
| R4 | CAN wake path | CAN bus model (wired-AND levels); a TJA1463 partner node on every board with the TCAN2451 (the variant `partner` field plans a wake); TCAN2451 wake-up pattern detection (tWK_FILTER, tWK_TIMEOUT); the MCU powers off with VCC1 and boots again at nRST release, drivers reset through `*_Lab_Reset`; step 14 `BoardUp_Sleep` / `BoardUp_WakeReason`; dashboard wake button and `wup` | `2026-12-10-r4-can-wake-design.md` | ref 587/587 (aurix-1, aurix-2, aurix-fx-q1), 469/469; seeds 20/20; dashboard 51/51, 31/31 |
| R5-1 | Checker: ARXML and snapshot | `tools/chipspec.py` (chip SPI facts shared by the Requirements page and the checker); `build.py snapshot` (QSPI registers and the frames the wire measured); `tools/check_config.py` (frame, timing, CS line, pins, clock, source agreement; names the layer; `--reveal`); step 15 | `2026-12-10-r5-checker-design.md` | ref 661/661 (aurix-1, aurix-2, aurix-fx-q1, seed 6), 540/540; seeds 20/20; dashboard 51/51, 31/31 |
| R5-2 | Checker: configuration image | `build.py image` (Spi_PBcfg.c cross-built for arm-none-eabi at 0x80000000: ELF, HEX, map, `config_layout.json` with static-assert check); `tools/image.py` (ELF32 and Intel HEX readers); the image as the checker's third source, ELF = HEX rule; step 15 with three sources | `2026-12-10-r5-checker-design.md` | ref 692/692 (aurix-1, aurix-2, aurix-fx-q1, seed 6), 571/571; seeds 20/20; dashboard 51/51, 31/31 |
| M3a | SPI interrupt mode | SRC priority dispatch (SRPN, SRR, CLRR, TOS; a request raised while SRE = 0 waits), QSPI TX/RX/PT/ERR requests behind GLOBALCON1; `SpiLabIrqPriority`; MCU page Interrupts; Spi interrupt mode, hang timeout (Det runtime error as a Dem stand-in); step 16 | `2026-12-11-m3a-interrupt-mode-design.md` | ref 749/749 (aurix-1, aurix-2, aurix-fx-q1, seed 6), 577/577; seeds 20/20; dashboard 51/51, 31/31 |
| M3b | SPI DMA mode | lab DMA RAM (local and global aliases), 16 DMA channels (lab layout, TC3xx names), SRC TOS 1 routing to channel SRPN, circular buffers, bus errors; `SpiLabDmaEnable/TxChannel/RxChannel`; MCU page DMA; Spi DMA mode (one CPU interrupt per job, RX FIFO drained after a failed job); step 17 | `2026-12-11-m3b-dma-mode-design.md` | ref 810/810 (aurix-1, aurix-2, aurix-fx-q1, seed 6), 582/582; seeds 20/20; dashboard 51/51, 31/31 |
| M3c | Bus load and the Comms app | `vmcu/load.c` (bus load per CS and total, ISR time, `load` events per 10 ms window); `tools/traffic.py` and Requirements §4 SPI traffic; checker rules Interrupt routing and Bus load estimate; snapshot in interrupt mode; `app/Comms.c` (TCAN2451 status, L9966 inputs and ADC every 10/100 ms, `job` events, `Spi_MainFunction_Handling` as hang supervisor); step 18. Traffic is light: a slow clock fails deadlines, not the 30 % budget | `2026-12-11-m3c-bus-load-comms-design.md` | ref 861/861 (aurix-1, aurix-2, aurix-fx-q1, seed 6), 616/616; seeds 20/20; dashboard 51/51, 31/31; run: 617 sequences ok, 0 late/failed/missed, bus ≤ 0.28 % |
| M3d | Dashboard SPI tab | `spi` events carry a per-frame `viol` mask, the Comms app sends a `comms` event (traffic table, budgets); `tools/spi_view.mjs` (CS windows, bit timing, TCAN2451 and L9966 decoders, triggers, latency and load statistics); the dashboard's SPI tab: logic analyzer (CS lines, SCLK, MOSI, MISO, decoded fields, zoom/pan, two cursors, single-shot triggers), decoded-windows table, bus-load and ISR charts with the budgets, latency table; late pages get the statistics and the newest 4000 frames; `dashboard.mjs --app` | `2026-12-11-m3d-dashboard-spi-tab-design.md` | ref 866/866 (aurix-1, aurix-2, aurix-fx-q1, seed 6), 620/620; spi_view 42/42; dashboard 63/63, 39/39; run unchanged |

Learner builds fail the steps the starter code in `mcal/src` leaves to the learner: steps 1–5 on both flavours, and steps 8–18 on AURIX (the step 8 configuration, the Spi driver and `BoardUp`). After R3b-2 the SPC58 learner build passes 391/436. The AURIX count depends on the learner's own work in `mcal/src`.

## In progress

None.

The real-board track R1–R4, the checker R5 and M3 (M3a–M3d) are done (2026-12-11). Next is M4 (scenarios).

## Next

| # | Milestone | Scope |
|---|---|---|
| M4 | Scenarios | the scenario format and commands, the 21 scenarios and their tests |

Flavours: S1 and M1–M2 cover AURIX and SPC58; the real-board track (R1–R4) is AURIX only. From the R3b switch-over, SPC58 keeps steps 1–7 and has no SPI steps.
