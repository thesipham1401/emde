# CAN Simulator · BodyNet

A self-contained practice tool for **classic CAN**: you see every bit of a frame, how signals become bytes, how ECUs fight for the bus, and how errors drive an ECU to bus-off. No hardware, no Vector license, no install.

It uses the **BodyNet** network from Week 1 (BCM, DDM, IPC; 6 messages, 23 signals) at 500 kbit/s.

## Open it

Double-click **`can_simulator.html`** (Edge, Chrome or Firefox). It works offline.

## The screen

| Area | What it shows |
|---|---|
| **Bus view** (top) | The ECUs with their **TEC/REC** error counters and state: green = error-active, amber = error-passive, red = bus-off. The bar below is the bus: dark = dominant (0), light = recessive (1). |
| **Tabs 1–4** | The four practice areas (below). Each ends with **challenges** and a Check button. |
| **What just happened?** | A plain-language explanation of the latest bus event. |
| **Hover help** | Hover over dotted-underlined terms (TEC, REC, DLC, CRC, error-passive, ...), over ECU names, messages and signals to see what they mean. The descriptions of ECUs, messages and signals come from the `CM_` comments in the DBC. |
| **Trace** | Every frame, error frame, lost arbitration and state change, like CANalyzer's Trace window. Click a frame to see its decoded signals. |
| **Header** | Speed, **Cyclic** (periodic DBC traffic), Pause bus, **Load .dbc**, Reset. |

## Guided practice (about 2 hours)

Do one session at a time and keep [Week 1 · 01 CAN fundamentals](../week01_can_and_dbc/01_can_fundamentals.md) open next to it.

**Session 1: Frame anatomy (30 min, tab 1)**
1. Pick `BCM_Status` and press **Send**. Find SOF, the 11 ID bits, DLC, the 8 data bytes, CRC, ACK and EOF in the strip. Hover each name in the legend.
2. Press **Step** through the first 15 bits. Where is the first hatched **stuff bit**, and why is it there?
3. Choose **Custom frame…** and try ID `000`, DLC 0, then ID `7FF`, DLC 8, data `FF FF FF FF FF FF FF FF`. Compare bits on the wire, stuff bits and µs.
4. Solve challenges f1–f5.

**Session 2: Signals (40 min, tab 2, with [02 DBC and signals](../week01_can_and_dbc/02_dbc_and_signals.md))**
1. `DDM_DoorStatus`: set `DDM_WindowPosition` to 50 and find it in byte 1 of the bit grid.
2. `BCM_VehicleInfo`: set `BCM_VehicleSpeed` to 123.45. It is **Motorola**: see how it starts at bit 7 of byte 0 and continues into byte 1.
3. Type bytes into the hex boxes and watch the values change. Try `BCM_OutsideTemp` (offset −40).
4. `DDM_Info`: switch the multiplexer page between 0 and 1 and see which signals exist.
5. Solve challenges s1–s5.

**Session 3: Arbitration (20 min, tab 3)**
1. Press the **BCM vs DDM** preset. Read the table column by column: who sends 1 while the bus shows 0?
2. Press **Three-way**, then try your own custom IDs. Predict the winner before you press **Start together**.
3. Press **Same ID clash** and follow the Trace: why does each attempt end in a bit error at first, and what changes once both ECUs are error-passive?
4. Solve challenges a1–a4.

**Session 4: Errors and bus-off (30 min, tab 4)**
1. Inject each fault (bit, stuff, CRC, form, no ACK) once. In the Trace, note who detects it and how TEC/REC change.
2. Turn on **Faulty ECU** for BCM. Count the attempts until error-passive and until bus-off, then press **Recover**.
3. **Unplug** DDM. Why does its TEC stop at 128 instead of reaching bus-off?
4. Turn on **Cyclic** in the header and watch normal traffic. Then make an ECU faulty and watch its TEC climb until it is bus-off; after that the others keep going.
5. Solve challenges e1–e5.

## Use your own DBC

When you finish the Week 1 lab, press **Load .dbc** and pick `week01_can_and_dbc/my_work/BodyNet.dbc`. If your file has a mistake, the simulator names the line, and BodyNet stays loaded. BodyNet-specific challenges hide while another DBC is loaded. Supported: classic CAN messages with 11-bit IDs, Intel/Motorola, signed, factor/offset, value tables, simple multiplexing, `GenMsgCycleTime` and `CM_` comments (`CM_ BU_`, `CM_ BO_`, `CM_ SG_`). To see descriptions for your own ECUs, add lines such as `CM_ BU_ BCM "Body Control Module - central body ECU";` to your file: the text before the first " - " is shown under the ECU name, and the full text appears on hover.

## Glossary

| Term | Meaning |
|---|---|
| Dominant / recessive | Bus level 0 / 1. If any ECU sends 0, the bus is 0 (wired-AND). |
| Arbitration | ECUs send their ID bit by bit; whoever sends 1 but reads 0 stops. The lowest ID wins. |
| Bit stuffing | After 5 equal bits the sender inserts one opposite bit, so receivers stay in sync. |
| CRC | 15-bit checksum over the frame start to the data end; receivers recompute it. |
| ACK | Receivers overwrite the sender's recessive ACK slot with dominant to say "received". |
| Error frame | 6-bit error flag + 8-bit delimiter. An active error flag (6 dominant bits) destroys the current frame for everyone; a passive flag (6 recessive bits) does not (but a sender that flags still abandons its own frame). |
| TEC / REC | Transmit / receive error counters: +8 per error as sender, +1 as receiver, −1 per good frame (a receiver above 127 drops straight to 119). |
| Error-passive | TEC or REC ≥ 128: the ECU may only send recessive error flags and waits 8 extra bits before retrying. |
| Bus-off | TEC > 255: the ECU disconnects itself until it is recovered (128 × 11 recessive bits). |

**Simplification:** the 8-bit suspend time of an error-passive sender is counted in the bus time, but the other ECUs do not get the bus during it: the failing sender joins the next arbitration straight away, so it still blocks every frame with a higher ID until it succeeds or goes bus-off.

## For developers

```bash
node tests/run_tests.mjs        # core logic: DBC parser, codec (vs cantools), frame engine, bus model
node tests/ui_smoke.mjs         # opens the page headless (Edge/Chrome) with ?selftest and runs its built-in UI checks
python tests/make_vectors.py    # regenerate tests/vectors.json if the BodyNet reference DBC changes
```

Everything lives in `can_simulator.html`: `<script id="can-core">` holds the pure CAN logic (`CanCore`) and `<script id="can-ui">` holds the page. The design is in [docs/2026-12-05-can-simulator-design.md](docs/2026-12-05-can-simulator-design.md).

**Next (Stage 2):** a Python virtual CAN bus with `python-can` and `cantools`, where BodyNet ECUs run as scripts and you write your own monitor and test scripts.
