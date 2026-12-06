# CAN Simulator (Stage 1: Visual Browser Simulator) — Design

Date: 2026-12-05
Status: approved in brainstorming, awaiting spec review

## 1. Purpose

A learner with no prior CAN knowledge needs to practice classic CAN transmission without hardware or a Vector license. Stage 1 is a visual, interactive simulator that teaches **frame anatomy, signal encoding, arbitration, and error handling/bus-off** using the **BodyNet** network from `Vector_Tools/week01_can_and_dbc`.

Stage 2 (a Python virtual CAN bus with python-can + cantools) is a separate design, done after Stage 1.

### Success criteria
- Opens by double-clicking one HTML file, fully offline, no install, no server.
- Every number it shows (bytes, bit stream, CRC, stuff bits, error counters) matches real CAN rules. The signal codec gives byte-identical results to cantools for all BodyNet signals.
- A beginner can finish the guided practice path in the README (~2 h) and pass every in-tool challenge.

### Out of scope (Stage 1)
CAN FD, 29-bit extended IDs, remote frames, overload frames, bit timing/sample point, real hardware, DBC attributes other than `GenMsgCycleTime`, signal groups, extended multiplexing.

## 2. Files

```
Vector_Tools/can_simulator/
├── can_simulator.html        the whole tool (HTML + CSS + JS, no external dependencies)
├── README.md                 how to use + guided practice path + glossary
├── docs/
│   └── 2026-12-05-can-simulator-design.md   this file
└── tests/
    ├── make_vectors.py       generates cantools reference vectors → vectors.json
    ├── vectors.json          generated, committed
    └── run_tests.mjs         Node test runner for the core logic
```

Also: add links from `Vector_Tools/README.md` (folder map) and `week01_can_and_dbc/README.md`.

## 3. Architecture

`can_simulator.html` holds two script blocks:

1. `<script id="can-core">`: pure logic, no DOM access. Exposes one global object `CanCore` with the modules below. The Node test runner extracts this block's text and evaluates it.
2. `<script id="can-ui">`: DOM, rendering, animation, challenges. Calls only `CanCore`; holds no CAN rules.

### 3.1 `CanCore.dbc`: DBC parser
- `parse(text) → { nodes, nodeComments, messages, warnings }` where `nodeComments` is `{ node: text }` and each message is `{ id, name, dlc, sender, cycleMs|null, comment: string|null, signals[] }` and each signal is `{ name, startBit, length, byteOrder: 'intel'|'motorola', signed, factor, offset, min, max, unit, receivers[], mux: null|'M'|<int>, values: {raw→label}, comment: string|null }`.
- Reads `BU_`, `BO_`, ` SG_`, `VAL_`, `BA_ "GenMsgCycleTime" BO_` and the descriptions `CM_ BU_ <node>`, `CM_ BO_ <id>` and `CM_ SG_ <id> <signal>` (text in quotes, may span several lines, `\"` is an escaped quote; the id is decimal and matched to `message.id` like `VAL_`). Network comments (`CM_ "..."`) and `CM_ EV_` are ignored, and so is a comment for an unknown node, message or signal. A malformed `CM_` never throws: comments are optional decoration. Ignores everything else.
- Messages with `id > 0x7FF` (extended) are skipped and listed in `warnings[]`.
- Malformed `BO_`/`SG_` lines throw `DbcError` with the line number and text. The UI shows the error and keeps the previous network.
- `BODYNET_DBC`: built-in text copy of `week01_can_and_dbc/reference/BodyNet_reference.dbc`.

### 3.2 `CanCore.codec`: signal codec
- `encode(message, physValues, muxValue?) → Uint8Array(dlc)`: raw = round((phys − offset) / factor), clamped to the signal's raw range. Two's complement for signed signals. Only signals whose `mux` is null, `'M'`, or equal to the mux value are written.
- `decode(message, bytes) → { signalName: { raw, phys, label|null } }`: applies the same mux rule, using the decoded multiplexer value.
- `bitPositions(signal) → [ {byte, bit} ]` in LSB→MSB order, for the bit grid. Intel: consecutive bits upward from `startBit`. Motorola (DBC "sawtooth" numbering): start bit is the MSB; walk downward within the byte, then to bit 7 of the next byte.

### 3.3 `CanCore.frame`: frame engine
- `build({ id, dlc, data }) → { fields[], bits[], stuffedBits[], stats }`.
- `fields`: SOF(1), ID(11), RTR(1), IDE(1), r0(1), DLC(4), DATA(8·dlc), CRC(15), CRC delimiter(1), ACK slot(1), ACK delimiter(1), EOF(7), IFS(3). Each field records its unstuffed bit range.
- CRC‑15: polynomial 0x4599, initial value 0, computed over SOF through DATA (unstuffed).
- Bit stuffing over SOF through CRC: after 5 identical consecutive bits, insert the complement. Each output bit carries `{ value, field, isStuff }`. Stuff bits count toward the next run.
- `stats`: total bits on the wire (including IFS), stuff-bit count, duration at 500 kbit/s in µs.
- `destuff(bits)`: removes stuff bits and reports a stuff error (6 identical bits) with its position.

### 3.4 `CanCore.bus`: bus model
Discrete-time, one step = one bit time.
- Nodes: `{ name, tec, rec, state: 'active'|'passive'|'busoff', txQueue[] }`.
- Bus level each bit = AND of all transmitting nodes' bits (0 dominant, 1 recessive). Idle = 1.
- **Arbitration** (ID + RTR bits): a node that sends 1 and reads 0 stops, becomes a receiver, and keeps its frame queued for retry after the IFS. Two nodes with the same ID pass arbitration together. Their data differs, so a bit error follows, which shows why same-ID transmitters are a configuration error. Once every sender of a 1 at the first differing bit is error-passive, its passive (recessive) error flag does not disturb the bus: only it counts TEC += 8 and retries later, while the other frame completes, is acknowledged and lowers its sender's TEC, so the clash no longer drives both nodes to bus-off.
- **ACK**: the transmitter sends recessive in the ACK slot. Any connected, error-free receiver drives dominant. No receiver means an ACK error.
- **Errors detected**: bit error (outside arbitration and ACK slot), stuff error, CRC error, form error (fixed-form bit is dominant), ACK error.
- **Error frame**: 6 dominant bits (active flag) or 6 recessive bits (passive flag), then an 8-bit recessive delimiter. The transmitter retries automatically.
- **Counters**:
  - Transmitter error: TEC += 8. Exception: an error-passive transmitter with an ACK error does not increment while no node ever acknowledges.
  - Receiver error: REC += 1.
  - Successful transmission: TEC −= 1, not below 0.
  - Successful reception: REC −= 1 when REC ≤ 127. When REC > 127, set REC to 119.
- **States**: active when TEC and REC ≤ 127. Passive when either counter ≥ 128. Bus-off when TEC > 255. A bus-off node recovers after `recover(node)` plus 128 × 11 recessive bits, then resets to TEC = REC = 0, active. The UI fast-forwards this.
- **Fault injection** `inject(kind, target)` with kinds `bit`, `stuff`, `crc`, `form`, `noAck`, `unplug`, plus `faultyNode(name, on)`, which corrupts every frame that node sends.
- Each step emits events (`arbLost`, `frameOk`, `errorDetected`, `stateChange`, …). The UI uses them for the trace, animation and the "What just happened?" text.

## 4. UI

Header: title, network name, bitrate, **Load .dbc** (file picker, parsed by `CanCore.dbc`), **Reset**.

Persistent areas:
- **Bus view**: three ECU boxes (from the DBC's nodes) on a bus line. Each box shows a TX/RX indicator, TEC/REC and state color (green active, amber passive, red bus-off). The bus line shows the current level.
- **Trace**: time, ID (hex), name, sender, DLC, data hex, plus an expand arrow showing decoded signals. Error frames appear as red rows. Buttons: clear and pause.
- **"What just happened?"**: a plain-language sentence for the latest event.

Tabs:
1. **Frame anatomy**: choose a BodyNet message or enter a custom ID, DLC and data. **Send**. Bit strip colored by field, stuff bits hatched. Play/Step/Speed controls with a bus cursor. Tooltip per field. Stats: bits, stuff bits, µs.
2. **Signals**: choose a message. Per signal: dropdown if it has a value table, otherwise a slider or number in physical units. 8×8 bit grid colored per signal. Hex bytes are editable both ways. Each signal shows `raw = (phys − offset) / factor`. A mux selector for multiplexed messages.
3. **Arbitration**: pick 2–3 nodes and a message each, then **Start together**. Rows show each node's TX bit and the bus bit per arbitration bit. The losing bit is highlighted, the loser greys out and retries. Presets: "BCM vs DDM", "three-way", "same ID clash".
4. **Errors and bus-off**: fault buttons, a "Faulty ECU" toggle per node, a TEC/REC chart over time, and a **Recover** button for bus-off nodes.

Global: **Cyclic mode** toggle sends DBC-periodic messages at their cycle times, slowed down ×20 (the header's Speed selector changes how fast the simulation runs). BCM_Status, DDM_DoorStatus, BCM_VehicleInfo and DDM_Info are periodic. DDM_Switches and IPC_UserSettings are event messages, sent by button.

**Challenges**: 3–5 per tab, each with an input and a **Check** button. Answers are computed by `CanCore`, never hard-coded, so they stay correct for a loaded DBC where applicable. BodyNet-specific challenges are hidden when another DBC is loaded. Completion is saved in `localStorage`.

## 5. Error handling
- Invalid custom frame input (ID > 0x7FF, DLC > 8, bad hex): the field is highlighted with a message, and nothing is sent.
- DBC parse error: show the line number and text. The previous network stays loaded.
- `localStorage` unavailable (some `file://` setups): challenges still work, without persistence, plus a one-line notice.

## 6. Testing
- `tests/make_vectors.py` (cantools): for every BodyNet signal, encode at min, max, 0 (if in range) and two middle values, and decode random byte patterns. Covers Motorola, signed and both mux pages. Writes `vectors.json`.
- `tests/run_tests.mjs` (Node, no dependencies). Extracts `#can-core` from the HTML and runs it in `vm`, then asserts:
  - the codec matches every vector byte-for-byte and value-for-value;
  - the DBC parser on `BodyNet_reference.dbc` equals the built-in network, and malformed input throws `DbcError`;
  - CRC‑15 matches independently computed values. Stuffing never leaves 6 equal bits, `destuff(build())` round-trips, and a frame with a known stuff count gives that count;
  - arbitration: the lowest ID wins in 2- and 3-node cases, the loser's frame goes out next, and a same-ID clash produces a bit error;
  - error counters: scripted sequences give exact TEC/REC and state transitions (16 transmit errors lead to error-passive, 32 lead to bus-off, recovery resets).
- Manual: open in a browser and exercise every tab, preset and fault button. Check the console has no errors.

Done when `node tests/run_tests.mjs` reports all passing and the manual pass is clean.
