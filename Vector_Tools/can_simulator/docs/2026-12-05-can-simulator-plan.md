# CAN Simulator (Stage 1) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build `Vector_Tools/can_simulator/can_simulator.html`, a single offline page that teaches classic CAN (frame anatomy, signal encoding, arbitration, errors/bus-off) on the BodyNet network.

**Architecture:** One HTML file with two script blocks. `#can-core` is pure logic (DBC parser, signal codec, frame engine, bus model) exposed as the global `CanCore`. A Node test runner extracts and tests it, and the codec is cross-checked against cantools vectors. `#can-ui` holds the DOM, tabs, trace and challenges, and calls only `CanCore`. A built-in self-test (`?selftest`) runs in headless Edge/Chrome for UI checks.

**Tech Stack:** Vanilla HTML/CSS/JS (ES2020, no dependencies), Node 22 (`node:vm`) for tests, Python 3.13 + cantools 44 for reference vectors, headless Edge for the UI smoke test.

## Global Constraints

- Classic CAN only: 11-bit IDs (0x000–0x7FF), DLC 0–8, data frames. No CAN FD, extended IDs, remote or overload frames.
- Bitrate 500 kbit/s, so 2 µs per bit.
- CRC-15 polynomial 0x4599, initial value 0, computed over SOF through DATA (unstuffed). Bit stuffing over SOF through CRC.
- Counters: transmitter error TEC += 8 (an error-passive transmitter with an ACK error does not increment). Receiver error REC += 1. Good transmission TEC −= 1, not below 0. Good reception REC −= 1, or REC = 119 if it was above 127. Error-passive when TEC or REC ≥ 128. Bus-off when TEC > 255. Recovery takes 128 × 11 bits and resets TEC = REC = 0.
- The page works offline from `file://` with no external requests, fonts or libraries.
- The BodyNet reference is `Vector_Tools/week01_can_and_dbc/reference/BodyNet_reference.dbc`. That folder is not tracked in git: when the file is missing, `tests/run_tests.mjs` prints `SKIP: reference DBC not found at …`, skips only the test that compares the file with the built-in `BODYNET_DBC` (every other test parses the built-in text instead), and reports it as skipped in its summary.
- All paths below are relative to `D:\Embedded\Vector_Tools\can_simulator\` unless stated otherwise. The git repository root is `D:\Embedded`. Commit only files under `Vector_Tools/can_simulator/`.

## Plan mechanics: how code blocks reach the files

Each code block that becomes file content has an info string:
- ```` ```js id=T1-runner create=tests/run_tests.mjs ```` creates the file with the block's content.
- ```` ```js id=T1-dbc insert=can_simulator.html@CORE ```` inserts the block's content **before** the line containing `@@CORE@@` in that file. Markers stay in place until Task 11, so later blocks keep appending in order.

The executor may copy blocks by hand, or use this helper (keep it in the scratchpad, not in the project):

```python
# apply_block.py <plan.md> <root-dir> <block-id> [<block-id> ...]
import re, sys
from pathlib import Path
plan, root = Path(sys.argv[1]).read_text(encoding="utf-8").splitlines(), Path(sys.argv[2])
def find(bid):
    for i, line in enumerate(plan):
        m = re.match(r"^(`{3,})\w*\s+id=(\S+)\s+(create|insert)=(\S+)\s*$", line)
        if m and m.group(2) == bid:
            fence, j = m.group(1), i + 1
            while plan[j] != fence: j += 1
            return m.group(3), m.group(4), "\n".join(plan[i + 1:j]) + "\n"
    sys.exit(f"block {bid} not found")
for bid in sys.argv[3:]:
    mode, target, body = find(bid)
    if mode == "create":
        p = root / target; p.parent.mkdir(parents=True, exist_ok=True); p.write_text(body, encoding="utf-8")
    else:
        rel, marker = target.split("@"); p = root / rel
        lines = p.read_text(encoding="utf-8").splitlines(keepends=True)
        k = next(n for n, l in enumerate(lines) if f"@@{marker}@@" in l)
        lines[k:k] = [body]; p.write_text("".join(lines), encoding="utf-8")
    print(f"applied {bid} ({mode} {target})")
```

Commands below assume the shell is in `D:\Embedded\Vector_Tools\can_simulator`.

---

### Task 1: Page skeleton, test runner, DBC parser

**Files:**
- Create: `can_simulator.html`, `tests/run_tests.mjs`
- Test: `tests/run_tests.mjs`

**Interfaces:**
- Produces: global `CanCore` (built from an `api` object inside an IIFE). `CanCore.dbc.parse(text) → { nodes: string[], messages: Message[], warnings: string[] }`, where Message is `{ id, name, dlc, sender, cycleMs|null, signals: Signal[] }` and Signal is `{ name, startBit, length, byteOrder:'intel'|'motorola', signed, factor, offset, min, max, unit, receivers: string[], mux: null|'M'|number, values: {raw: label} }`. Also `CanCore.dbc.BODYNET_DBC` (string), the `DbcError` (name `'DbcError'`, `.lineNo`), and the internal helper `bitPositions(sig) → [{byte, bit}]` in LSB→MSB order, exposed in Task 2.
- Markers created: in HTML `/*@@CSS@@*/`, `<!--@@BODY@@-->`, `/*@@CORE@@*/`, `/*@@UI@@*/`, `/*@@UI-INIT@@*/`. In the runner: `/*@@TESTS@@*/`.

- [ ] **Step 1: Create the page skeleton**

```html id=T1-html create=can_simulator.html
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>CAN Simulator · BodyNet</title>
<style>
/*@@CSS@@*/
</style>
</head>
<body>
<!--@@BODY@@-->
<script id="can-core">
"use strict";
var CanCore = (function () {
  var api = {};
  /*@@CORE@@*/
  return api;
})();
</script>
<script id="can-ui">
"use strict";
(function () {
  /*@@UI@@*/
  /*@@UI-INIT@@*/
})();
</script>
</body>
</html>
```

- [ ] **Step 2: Create the test runner with the DBC tests**

```js id=T1-runner create=tests/run_tests.mjs
// Runs the pure CAN logic (<script id="can-core">) of can_simulator.html in Node.
// Usage (from Vector_Tools/can_simulator):  node tests/run_tests.mjs
import fs from 'node:fs';
import path from 'node:path';
import vm from 'node:vm';
import { fileURLToPath } from 'node:url';

const here = path.dirname(fileURLToPath(import.meta.url));
const root = path.resolve(here, '..');
const html = fs.readFileSync(path.join(root, 'can_simulator.html'), 'utf8');
const block = html.match(/<script id="can-core">([\s\S]*?)<\/script>/);
if (!block) throw new Error('<script id="can-core"> not found in can_simulator.html');
const ctx = {};
vm.createContext(ctx);
vm.runInContext(block[1], ctx, { filename: 'can-core' });
const CanCore = ctx.CanCore;
// The reference DBC lives in the (untracked) Week 1 folder. Without it, only the file-vs-built-in comparison is skipped;
// every other test parses the built-in BODYNET_DBC instead.
const REF_PATH = path.resolve(root, '../week01_can_and_dbc/reference/BodyNet_reference.dbc');
const REF_DBC = fs.existsSync(REF_PATH) ? fs.readFileSync(REF_PATH, 'utf8') : null;

const tests = [];
function test(name, fn) { tests.push([name, fn, false]); }
function refTest(name, fn) { tests.push([name, fn, true]); }      // compares against the reference DBC file
function eq(a, b, msg) {
  const A = JSON.stringify(a), B = JSON.stringify(b);
  if (A !== B) throw new Error(`${msg || 'not equal'}\n  got:      ${A}\n  expected: ${B}`);
}
function ok(c, msg) { if (!c) throw new Error(msg || 'assertion failed'); }
function near(a, b, msg) { if (!(Math.abs(a - b) <= 1e-9)) throw new Error(`${msg}: ${a} != ${b}`); }
function throws(fn, check, msg) {
  try { fn(); } catch (e) {
    if (check && !check(e)) throw new Error(`${msg}: wrong error: ${e.name}: ${e.message}`);
    return;
  }
  throw new Error(`${msg}: did not throw`);
}
const bodyNet = () => CanCore.dbc.parse(REF_DBC || CanCore.dbc.BODYNET_DBC);
const msgOf = (net, name) => net.messages.find(m => m.name === name);
const sigOf = (m, name) => m.signals.find(s => s.name === name);

// ---------- DBC ----------
refTest('dbc: built-in BodyNet equals the reference DBC file', () => {
  const a = CanCore.dbc.parse(CanCore.dbc.BODYNET_DBC), b = bodyNet();
  eq(a.nodes, b.nodes); eq(a.messages, b.messages);
});
test('dbc: BodyNet has 3 nodes, 6 messages, 23 signals', () => {
  const net = bodyNet();
  eq(net.nodes, ['BCM', 'DDM', 'IPC']);
  eq(net.messages.map(m => m.name), ['BCM_Status', 'DDM_DoorStatus', 'DDM_Switches', 'BCM_VehicleInfo', 'IPC_UserSettings', 'DDM_Info']);
  eq(net.messages.reduce((n, m) => n + m.signals.length, 0), 23);
});
test('dbc: signal fields (Motorola, factor/offset, unit, receivers)', () => {
  const vi = msgOf(bodyNet(), 'BCM_VehicleInfo');
  eq([vi.id, vi.dlc, vi.sender, vi.cycleMs], [0x200, 4, 'BCM', 20]);
  const t = sigOf(vi, 'BCM_OutsideTemp');
  eq([t.startBit, t.length, t.byteOrder, t.signed, t.factor, t.offset, t.min, t.max, t.unit], [23, 8, 'motorola', false, 0.5, -40, -40, 87.5, 'degC']);
  eq(t.receivers, ['IPC']);
});
test('dbc: value tables, cycle times, multiplexing, signed', () => {
  const net = bodyNet();
  const st = msgOf(net, 'BCM_Status');
  eq(st.cycleMs, 100);
  eq(sigOf(st, 'BCM_LockCmd').values, { 0: 'NoRequest', 1: 'Lock', 2: 'Unlock', 3: 'Invalid' });
  eq(msgOf(net, 'DDM_Switches').cycleMs, null);
  const info = msgOf(net, 'DDM_Info');
  eq(info.signals.map(s => s.mux), ['M', 0, 0, 1, 1]);
  eq(sigOf(info, 'DDM_BoardTemp').signed, true);
});
test('dbc: malformed input throws DbcError with the line number', () => {
  const isDbc = n => e => e.name === 'DbcError' && (n === undefined || e.lineNo === n);
  throws(() => CanCore.dbc.parse('BU_: A\nBO_ 100 Msg: 8 A\n SG_ Broken : 0|8@1+ (1,0) [0|255]\n'), isDbc(3), 'bad SG_');
  throws(() => CanCore.dbc.parse('BO_ abc Msg: 8 A\n'), isDbc(1), 'bad BO_');
  throws(() => CanCore.dbc.parse('BO_ 100 Msg: 12 A\n'), isDbc(1), 'DLC > 8');
  throws(() => CanCore.dbc.parse('BO_ 100 Msg: 1 A\n SG_ Big : 0|16@1+ (1,0) [0|1] "" B\n'), isDbc(2), 'signal outside DLC');
  throws(() => CanCore.dbc.parse('VERSION ""\n'), isDbc(), 'no messages');
});
test('dbc: extended IDs are skipped with a warning', () => {
  const net = CanCore.dbc.parse('BU_: A\nBO_ 100 Ok: 1 A\n SG_ S : 0|8@1+ (1,0) [0|255] "" A\nBO_ 2147483905 Ext: 8 A\n SG_ E : 0|8@1+ (1,0) [0|255] "" A\n');
  eq(net.messages.map(m => m.name), ['Ok']);
  eq(net.warnings.length, 1);
});

/*@@TESTS@@*/

if (!REF_DBC) console.log(`SKIP: reference DBC not found at ${REF_PATH}; skipping the file comparison, the other tests use the built-in BodyNet.\n`);
let pass = 0, fail = 0, skip = 0;
for (const [name, fn, needsRef] of tests) {
  if (needsRef && !REF_DBC) { skip++; console.log('  SKIP ' + name); continue; }
  try { fn(); pass++; console.log('  ok   ' + name); }
  catch (e) { fail++; console.log('  FAIL ' + name + '\n       ' + String(e.message).replace(/\n/g, '\n       ')); }
}
console.log(`\n${pass} passed, ${fail} failed` + (skip ? `, ${skip} skipped (reference DBC not found)` : ''));
process.exit(fail ? 1 : 0);
```

- [ ] **Step 3: Run the tests to verify they fail**

Run: `node tests/run_tests.mjs`
Expected: FAIL. All 6 tests report `Cannot read properties of undefined (reading 'parse')`, and the last line is `0 passed, 6 failed`.

- [ ] **Step 4: Implement the DBC parser**

```js id=T1-dbc insert=can_simulator.html@CORE
  // ================= DBC parser =================
  class DbcError extends Error {
    constructor(lineNo, line, reason) {
      super('DBC line ' + lineNo + ': ' + reason + (line ? ' -> "' + String(line).trim() + '"' : ''));
      this.name = 'DbcError';
      this.lineNo = lineNo;
    }
  }

  // Bit positions of a signal, LSB first, as {byte, bit}.
  // Intel (@1): consecutive bits upward from the start bit.
  // Motorola (@0): the start bit is the MSB; walk down inside a byte, then jump to bit 7 of the next byte.
  function bitPositions(sig) {
    var list = [], i, pos;
    if (sig.byteOrder === 'intel') {
      for (i = 0; i < sig.length; i++) list.push(sig.startBit + i);
    } else {
      pos = sig.startBit;
      for (i = 0; i < sig.length; i++) { list.push(pos); pos = (pos % 8 === 0) ? pos + 15 : pos - 1; }
      list.reverse();
    }
    return list.map(function (p) { return { byte: Math.floor(p / 8), bit: p % 8 }; });
  }

  var NUM = '([-+]?[0-9]*\\.?[0-9]+(?:[eE][-+]?[0-9]+)?)';
  var RE_BO = /^BO_\s+(\d+)\s+(\w+)\s*:\s*(\d+)\s+(\w+)\s*$/;
  var RE_SG = new RegExp('^SG_\\s+(\\w+)\\s*(M|m\\d+)?\\s*:\\s*(\\d+)\\|(\\d+)@([01])([+-])\\s*\\(\\s*' + NUM +
    '\\s*,\\s*' + NUM + '\\s*\\)\\s*\\[\\s*' + NUM + '\\s*\\|\\s*' + NUM + '\\s*\\]\\s*"([^"]*)"\\s*(.*)$');
  var RE_CYCLE = /^BA_\s+"GenMsgCycleTime"\s+BO_\s+(\d+)\s+(\d+)\s*;/;
  var RE_VAL = /^VAL_\s+(\d+)\s+(\w+)\s+(.*);\s*$/;

  function parseDbc(text) {
    var lines = String(text).split(/\r?\n/);
    var net = { nodes: [], messages: [], warnings: [] };
    var byId = {}, cur = null, skipping = false, m, i;
    for (i = 0; i < lines.length; i++) {
      var raw = lines[i], line = raw.trim(), n = i + 1;
      if (line === '') continue;
      if (/^SG_\s/.test(line)) {
        if (skipping) continue;
        if (!cur) throw new DbcError(n, raw, 'SG_ (signal) line outside a BO_ (message)');
        m = RE_SG.exec(line);
        if (!m) throw new DbcError(n, raw, 'malformed SG_ (signal) line');
        var sig = {
          name: m[1], startBit: Number(m[3]), length: Number(m[4]),
          byteOrder: m[5] === '1' ? 'intel' : 'motorola', signed: m[6] === '-',
          factor: Number(m[7]), offset: Number(m[8]), min: Number(m[9]), max: Number(m[10]), unit: m[11],
          receivers: m[12].split(',').map(function (s) { return s.trim(); }).filter(Boolean),
          mux: !m[2] ? null : (m[2] === 'M' ? 'M' : Number(m[2].slice(1))), values: {}
        };
        if (sig.length < 1 || sig.length > 64) throw new DbcError(n, raw, 'signal length must be 1..64');
        if (sig.factor === 0) throw new DbcError(n, raw, 'factor must not be 0');
        if (bitPositions(sig).some(function (p) { return p.byte >= cur.dlc; })) {
          throw new DbcError(n, raw, 'signal does not fit in the ' + cur.dlc + ' data bytes of ' + cur.name);
        }
        cur.signals.push(sig);
        continue;
      }
      cur = null; skipping = false;
      if (/^BU_\s*:/.test(line)) {
        net.nodes = line.replace(/^BU_\s*:/, '').trim().split(/\s+/).filter(Boolean);
      } else if (/^BO_\s/.test(line)) {
        m = RE_BO.exec(line);
        if (!m) throw new DbcError(n, raw, 'malformed BO_ (message) line');
        var id = Number(m[1]), dlc = Number(m[3]);
        if (id > 0x7FF) { net.warnings.push('Skipped ' + m[2] + ': extended (29-bit) IDs are not supported'); skipping = true; continue; }
        if (dlc > 8) throw new DbcError(n, raw, 'DLC ' + dlc + ' > 8 (CAN FD is not supported)');
        if (byId[id]) throw new DbcError(n, raw, 'duplicate message ID ' + id);
        cur = { id: id, name: m[2], dlc: dlc, sender: m[4], cycleMs: null, signals: [] };
        byId[id] = cur;
        net.messages.push(cur);
      } else if (/^BA_\s/.test(line)) {
        m = RE_CYCLE.exec(line);
        if (m && byId[Number(m[1])]) byId[Number(m[1])].cycleMs = Number(m[2]) || null;
      } else if (/^VAL_\s/.test(line)) {
        m = RE_VAL.exec(line);
        if (!m) throw new DbcError(n, raw, 'malformed VAL_ line');
        var msg = byId[Number(m[1])];
        var s = msg && msg.signals.find(function (x) { return x.name === m[2]; });
        if (!s) continue;
        var re = /(-?\d+)\s+"([^"]*)"/g, v;
        while ((v = re.exec(m[3]))) s.values[v[1]] = v[2];
      }
    }
    if (!net.messages.length) throw new DbcError(0, '', 'no messages (BO_) with 11-bit IDs found');
    net.messages.forEach(function (msg) {
      if (msg.sender !== 'Vector__XXX' && net.nodes.indexOf(msg.sender) < 0) net.nodes.push(msg.sender);
    });
    net.nodes = net.nodes.filter(function (x) { return x !== 'Vector__XXX'; });
    return net;
  }

  var BODYNET_DBC = [
    'BU_: BCM DDM IPC',
    'BO_ 257 BCM_Status: 8 BCM',
    ' SG_ BCM_IgnitionState : 0|2@1+ (1,0) [0|3] "" DDM,IPC',
    ' SG_ BCM_LockCmd : 2|2@1+ (1,0) [0|3] "" DDM',
    ' SG_ BCM_InteriorLight : 4|1@1+ (1,0) [0|1] "" IPC',
    ' SG_ BCM_AliveCounter : 48|4@1+ (1,0) [0|15] "" DDM,IPC',
    ' SG_ BCM_Checksum : 56|8@1+ (1,0) [0|255] "" DDM,IPC',
    'BO_ 288 DDM_DoorStatus: 8 DDM',
    ' SG_ DDM_DoorOpen : 0|1@1+ (1,0) [0|1] "" BCM,IPC',
    ' SG_ DDM_LockState : 1|2@1+ (1,0) [0|3] "" BCM,IPC',
    ' SG_ DDM_WindowPosition : 8|7@1+ (1,0) [0|100] "%" BCM',
    ' SG_ DDM_AliveCounter : 48|4@1+ (1,0) [0|15] "" BCM,IPC',
    ' SG_ DDM_Checksum : 56|8@1+ (1,0) [0|255] "" BCM,IPC',
    'BO_ 384 DDM_Switches: 1 DDM',
    ' SG_ DDM_LockSwitch : 0|2@1+ (1,0) [0|3] "" BCM',
    ' SG_ DDM_WindowSwitch : 2|2@1+ (1,0) [0|3] "" BCM',
    ' SG_ DDM_MirrorFold : 4|1@1+ (1,0) [0|1] "" BCM',
    'BO_ 512 BCM_VehicleInfo: 4 BCM',
    ' SG_ BCM_VehicleSpeed : 7|16@0+ (0.01,0) [0|655.35] "km/h" DDM,IPC',
    ' SG_ BCM_OutsideTemp : 23|8@0+ (0.5,-40) [-40|87.5] "degC" IPC',
    ' SG_ BCM_BatteryVoltage : 31|8@0+ (0.1,0) [0|25.5] "V" IPC',
    'BO_ 768 IPC_UserSettings: 2 IPC',
    ' SG_ IPC_AutoLockSpeed : 0|8@1+ (1,0) [0|250] "km/h" BCM',
    ' SG_ IPC_LightDelay : 8|4@1+ (5,0) [0|75] "s" BCM',
    'BO_ 1024 DDM_Info: 8 DDM',
    ' SG_ DDM_InfoMux M : 0|8@1+ (1,0) [0|255] "" IPC',
    ' SG_ DDM_SwVersionMajor m0 : 8|8@1+ (1,0) [0|255] "" IPC',
    ' SG_ DDM_SwVersionMinor m0 : 16|8@1+ (1,0) [0|255] "" IPC',
    ' SG_ DDM_MotorCurrent m1 : 8|12@1+ (0.01,0) [0|40.95] "A" IPC',
    ' SG_ DDM_BoardTemp m1 : 24|8@1- (1,0) [-128|127] "degC" IPC',
    'BA_ "GenMsgCycleTime" BO_ 257 100;',
    'BA_ "GenMsgCycleTime" BO_ 288 50;',
    'BA_ "GenMsgCycleTime" BO_ 512 20;',
    'BA_ "GenMsgCycleTime" BO_ 1024 1000;',
    'VAL_ 257 BCM_IgnitionState 3 "START" 2 "ON" 1 "ACC" 0 "OFF" ;',
    'VAL_ 257 BCM_LockCmd 3 "Invalid" 2 "Unlock" 1 "Lock" 0 "NoRequest" ;',
    'VAL_ 257 BCM_InteriorLight 1 "On" 0 "Off" ;',
    'VAL_ 288 DDM_DoorOpen 1 "Open" 0 "Closed" ;',
    'VAL_ 288 DDM_LockState 3 "Error" 2 "Moving" 1 "Locked" 0 "Unlocked" ;',
    'VAL_ 384 DDM_LockSwitch 3 "Invalid" 2 "Unlock" 1 "Lock" 0 "Idle" ;',
    'VAL_ 384 DDM_WindowSwitch 3 "AutoDown" 2 "Down" 1 "Up" 0 "Idle" ;',
    'VAL_ 384 DDM_MirrorFold 1 "Fold" 0 "Unfold" ;',
    'VAL_ 768 IPC_AutoLockSpeed 0 "Disabled" ;'
  ].join('\n');

  api.dbc = { parse: parseDbc, BODYNET_DBC: BODYNET_DBC, DbcError: DbcError };
```

- [ ] **Step 5: Run the tests to verify they pass**

Run: `node tests/run_tests.mjs`
Expected: `6 passed, 0 failed`. If the "built-in equals reference" test fails, compare the two parse results. The reference file is the source of truth, so update `BODYNET_DBC` to match it.

- [ ] **Step 6: Commit**

```bash
cd /d/Embedded && git add Vector_Tools/can_simulator/can_simulator.html Vector_Tools/can_simulator/tests/run_tests.mjs Vector_Tools/can_simulator/docs/2026-12-05-can-simulator-plan.md && git commit -m "feat(can-sim): khung trang, test runner va bo phan tich DBC

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 2: Signal codec, cross-checked against cantools

**Files:**
- Create: `tests/make_vectors.py`, `tests/vectors.json` (generated)
- Modify: `can_simulator.html` (at `@@CORE@@`), `tests/run_tests.mjs` (at `@@TESTS@@`)

**Interfaces:**
- Consumes: `bitPositions(sig)` and the Message/Signal shapes from Task 1.
- Produces `CanCore.codec`:
  - `encode(message, physValues, muxValue?) → Uint8Array(dlc)`. Missing signals are raw 0. If `muxValue` is omitted it comes from `physValues[muxSignal.name]`.
  - `decode(message, bytes) → { name: { raw, phys, label|null } }`, active signals only.
  - `bitPositions(sig)`, `activeSignals(message, muxValue)`, `muxSignal(message) → Signal|null`, `muxPages(message) → number[]` (sorted).
  - `physToRaw(sig, phys) → int` (rounded, clamped), `rawToPhys(sig, raw)`, `rawRange(sig) → [lo, hi]`.

- [ ] **Step 1: Write the vector generator**

```python id=T2-gen create=tests/make_vectors.py
"""Generate reference encode/decode vectors for the JS signal codec with cantools.

Run from Vector_Tools/can_simulator:   python tests/make_vectors.py
Writes tests/vectors.json. Re-run only when the BodyNet reference DBC changes.
"""
import json
import random
from pathlib import Path

import cantools

HERE = Path(__file__).resolve().parent
DBC = HERE.parents[1] / "week01_can_and_dbc" / "reference" / "BodyNet_reference.dbc"
OUT = HERE / "vectors.json"


def raw_range(sig):
    if sig.is_signed:
        return -(1 << (sig.length - 1)), (1 << (sig.length - 1)) - 1
    return 0, (1 << sig.length) - 1


def mux_pages(msg):
    pages = sorted({p for s in msg.signals if s.multiplexer_ids for p in s.multiplexer_ids})
    return pages or [None]


def active(msg, page):
    return [s for s in msg.signals if s.is_multiplexer or not s.multiplexer_ids or page in s.multiplexer_ids]


def decoded(msg, data):
    raw = msg.decode(data, decode_choices=False, scaling=False)
    phys = msg.decode(data, decode_choices=False, scaling=True)
    return {k: {"raw": raw[k], "phys": phys[k]} for k in raw}


def main():
    db = cantools.database.load_file(str(DBC))
    rng = random.Random(1234)
    encode_vectors, decode_vectors = [], []
    for msg in db.messages:
        for page in mux_pages(msg):
            sigs = active(msg, page)
            for case in ("min", "max", "zero", "mid1", "mid2"):
                raws = {}
                for s in sigs:
                    lo, hi = raw_range(s)
                    if s.is_multiplexer:
                        raws[s.name] = page
                    elif case == "min":
                        raws[s.name] = lo
                    elif case == "max":
                        raws[s.name] = hi
                    elif case == "zero":
                        raws[s.name] = 0
                    else:
                        raws[s.name] = rng.randint(lo, hi)
                # bytes come from the exact raw values; the JS side must reach them from physical values
                data = msg.encode(raws, scaling=False, strict=False)
                phys = {s.name: raws[s.name] * s.scale + s.offset for s in sigs}
                encode_vectors.append({"message": msg.name, "mux": page, "phys": phys,
                                       "bytes": list(data), "decoded": decoded(msg, data)})
        for _ in range(10):
            while True:
                data = bytes(rng.randrange(256) for _ in range(msg.length))
                try:
                    dec = decoded(msg, data)
                    break
                except Exception:  # unknown multiplexer value: draw again
                    continue
            decode_vectors.append({"message": msg.name, "bytes": list(data), "decoded": dec})
    OUT.write_text(json.dumps({"source": DBC.name, "encode": encode_vectors, "decode": decode_vectors}, indent=1),
                   encoding="utf-8")
    print(f"wrote {len(encode_vectors)} encode + {len(decode_vectors)} decode vectors to {OUT.name}")


if __name__ == "__main__":
    main()
```

- [ ] **Step 2: Generate the vectors**

Run: `python tests/make_vectors.py`
Expected: `wrote 35 encode + 60 decode vectors to vectors.json`. That is 5 non-mux messages × 5 cases, plus DDM_Info's 2 pages × 5, giving 35; and 6 × 10 = 60.

- [ ] **Step 3: Write the failing codec tests**

```js id=T2-tests insert=tests/run_tests.mjs@TESTS
// ---------- Codec ----------
const VEC = JSON.parse(fs.readFileSync(path.join(here, 'vectors.json'), 'utf8'));
test('codec: Intel and Motorola bit positions', () => {
  const net = bodyNet();
  eq(CanCore.codec.bitPositions(sigOf(msgOf(net, 'BCM_Status'), 'BCM_LockCmd')), [{ byte: 0, bit: 2 }, { byte: 0, bit: 3 }]);
  const speed = CanCore.codec.bitPositions(sigOf(msgOf(net, 'BCM_VehicleInfo'), 'BCM_VehicleSpeed'));
  eq(speed[0], { byte: 1, bit: 0 }); eq(speed[7], { byte: 1, bit: 7 });
  eq(speed[8], { byte: 0, bit: 0 }); eq(speed[15], { byte: 0, bit: 7 });
});
test('codec: VehicleSpeed 123.45 km/h -> 30 39 (Motorola)', () => {
  const vi = msgOf(bodyNet(), 'BCM_VehicleInfo');
  eq(Array.from(CanCore.codec.encode(vi, { BCM_VehicleSpeed: 123.45 })).slice(0, 2), [0x30, 0x39]);
});
test('codec: out-of-range values are clamped to the raw range', () => {
  const vi = msgOf(bodyNet(), 'BCM_VehicleInfo');
  eq(Array.from(CanCore.codec.encode(vi, { BCM_VehicleSpeed: 1000 })).slice(0, 2), [0xFF, 0xFF]);
  eq(CanCore.codec.physToRaw(sigOf(vi, 'BCM_OutsideTemp'), -100), 0);
});
test('codec: encode matches cantools for every vector', () => {
  const net = bodyNet();
  for (const v of VEC.encode) {
    const got = Array.from(CanCore.codec.encode(msgOf(net, v.message), v.phys, v.mux === null ? undefined : v.mux));
    eq(got, v.bytes, `${v.message} mux=${v.mux} ${JSON.stringify(v.phys)}`);
  }
});
test('codec: decode matches cantools (raw exact, phys within 1e-9)', () => {
  const net = bodyNet();
  for (const v of VEC.encode.concat(VEC.decode)) {
    const got = CanCore.codec.decode(msgOf(net, v.message), v.bytes);
    eq(Object.keys(got).sort(), Object.keys(v.decoded).sort(), `${v.message} ${v.bytes} signal set`);
    for (const k of Object.keys(v.decoded)) {
      eq(got[k].raw, v.decoded[k].raw, `${v.message}.${k} raw`);
      near(got[k].phys, v.decoded[k].phys, `${v.message}.${k} phys`);
    }
  }
});
test('codec: vectors cover all 23 signals and both DDM_Info pages', () => {
  const seen = new Set(); VEC.encode.forEach(v => Object.keys(v.decoded).forEach(k => seen.add(k)));
  eq(seen.size, 23);
  eq([...new Set(VEC.encode.filter(v => v.message === 'DDM_Info').map(v => v.mux))], [0, 1]);
});
test('codec: labels, mux helpers', () => {
  const net = bodyNet(), st = msgOf(net, 'BCM_Status'), info = msgOf(net, 'DDM_Info');
  eq(CanCore.codec.decode(st, [4, 0, 0, 0, 0, 0, 0, 0]).BCM_LockCmd.label, 'Lock');
  eq(CanCore.codec.muxPages(info), [0, 1]);
  eq(CanCore.codec.muxSignal(info).name, 'DDM_InfoMux');
  eq(CanCore.codec.activeSignals(info, 1).map(s => s.name), ['DDM_InfoMux', 'DDM_MotorCurrent', 'DDM_BoardTemp']);
  eq(CanCore.codec.decode(info, [1, 0xF4, 1, 0xE7, 0, 0, 0, 0]).DDM_BoardTemp.phys, -25);
});

```

- [ ] **Step 4: Run to verify the new tests fail**

Run: `node tests/run_tests.mjs`
Expected: the 6 DBC tests pass. The 7 codec tests FAIL with `Cannot read properties of undefined (reading 'bitPositions')` (or `'encode'`, etc.). Last line: `6 passed, 7 failed`.

- [ ] **Step 5: Implement the codec**

```js id=T2-codec insert=can_simulator.html@CORE
  // ================= Signal codec =================
  function rawRange(sig) {
    if (sig.signed) return [-Math.pow(2, sig.length - 1), Math.pow(2, sig.length - 1) - 1];
    return [0, Math.pow(2, sig.length) - 1];
  }
  function physToRaw(sig, phys) {
    var r = Math.round((phys - sig.offset) / sig.factor), rr = rawRange(sig);
    return Math.min(rr[1], Math.max(rr[0], r));
  }
  function rawToPhys(sig, raw) { return raw * sig.factor + sig.offset; }
  function muxSignal(message) { return message.signals.find(function (s) { return s.mux === 'M'; }) || null; }
  function muxPages(message) {
    var seen = {};
    message.signals.forEach(function (s) { if (typeof s.mux === 'number') seen[s.mux] = true; });
    return Object.keys(seen).map(Number).sort(function (a, b) { return a - b; });
  }
  function isActive(sig, muxValue) { return sig.mux === null || sig.mux === 'M' || sig.mux === muxValue; }
  function activeSignals(message, muxValue) {
    return message.signals.filter(function (s) { return isActive(s, muxValue); });
  }
  function writeRaw(bytes, sig, raw) {
    var u = BigInt(raw);
    if (u < 0n) u += (1n << BigInt(sig.length));          // two's complement
    bitPositions(sig).forEach(function (p, i) {
      if ((u >> BigInt(i)) & 1n) bytes[p.byte] |= (1 << p.bit);
      else bytes[p.byte] &= ~(1 << p.bit);
    });
  }
  function readRaw(bytes, sig) {
    var u = 0n;
    bitPositions(sig).forEach(function (p, i) { if ((bytes[p.byte] >> p.bit) & 1) u |= (1n << BigInt(i)); });
    if (sig.signed && ((u >> BigInt(sig.length - 1)) & 1n)) u -= (1n << BigInt(sig.length));
    return Number(u);
  }
  function encode(message, physValues, muxValue) {
    var vals = physValues || {}, bytes = new Uint8Array(message.dlc), ms = muxSignal(message);
    if (!ms) muxValue = null;
    else if (muxValue === undefined || muxValue === null) muxValue = (ms.name in vals) ? physToRaw(ms, vals[ms.name]) : 0;
    message.signals.forEach(function (s) {
      if (s === ms) { writeRaw(bytes, s, muxValue); return; }
      if (!isActive(s, muxValue)) return;
      writeRaw(bytes, s, (s.name in vals) ? physToRaw(s, vals[s.name]) : 0);
    });
    return bytes;
  }
  function decode(message, bytes) {
    var out = {}, ms = muxSignal(message), muxValue = ms ? readRaw(bytes, ms) : null;
    message.signals.forEach(function (s) {
      if (!isActive(s, muxValue)) return;
      var raw = readRaw(bytes, s);
      out[s.name] = { raw: raw, phys: rawToPhys(s, raw), label: s.values[raw] !== undefined ? s.values[raw] : null };
    });
    return out;
  }
  api.codec = {
    encode: encode, decode: decode, bitPositions: bitPositions, activeSignals: activeSignals,
    muxSignal: muxSignal, muxPages: muxPages, physToRaw: physToRaw, rawToPhys: rawToPhys, rawRange: rawRange
  };
```

- [ ] **Step 6: Run the tests to verify they pass**

Run: `node tests/run_tests.mjs`
Expected: `13 passed, 0 failed`.

- [ ] **Step 7: Commit**

```bash
cd /d/Embedded && git add Vector_Tools/can_simulator/can_simulator.html Vector_Tools/can_simulator/tests && git commit -m "feat(can-sim): bo ma hoa/giai ma tin hieu, doi chieu voi cantools

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 3: Frame engine (bit stream, CRC-15, bit stuffing)

**Files:**
- Modify: `can_simulator.html` (at `@@CORE@@`), `tests/run_tests.mjs` (at `@@TESTS@@`)

**Interfaces:**
- Produces `CanCore.frame`:
  - `build({id, dlc, data}, {ack=true}?) → { id, dlc, data:number[], crc, fields:[{name,start,length}], unstuffed:number[], bits:[{value, field, isStuff}], stats:{totalBits, stuffBits, durationUs} }`. Field names, in order: `SOF ID RTR IDE r0 DLC DATA CRC CRC_DEL ACK ACK_DEL EOF IFS`. `ack:false` gives the bits as the sender transmits them (ACK slot = 1).
  - `crc15(bits) → int`, `destuff(values) → { bits, error: null|{position} }`, `STUFFED_FIELDS`, `FIELD_ORDER`, `BITRATE` (500000).
  - The internal `checkFrame(f) → data[]` throws `RangeError`. Task 4 uses it.

- [ ] **Step 1: Write the failing frame tests**

```js id=T3-tests insert=tests/run_tests.mjs@TESTS
// ---------- Frame engine ----------
function crcByDivision(bits) {           // independent check: polynomial long division by 0xC599
  const poly = [1, 1, 0, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1];
  const a = bits.concat(new Array(15).fill(0));
  for (let i = 0; i < bits.length; i++) if (a[i]) for (let j = 0; j < 16; j++) a[i + j] ^= poly[j];
  return parseInt(a.slice(-15).join(''), 2);
}
function lcg(seed) { let s = seed >>> 0; return () => { s = (Math.imul(s, 1664525) + 1013904223) >>> 0; return s / 4294967296; }; }
function sampleFrames() {
  const r = lcg(42);
  const out = [{ id: 0, dlc: 0, data: [] }, { id: 0x7FF, dlc: 8, data: [255, 255, 255, 255, 255, 255, 255, 255] },
    { id: 0, dlc: 8, data: [0, 0, 0, 0, 0, 0, 0, 0] }, { id: 0x101, dlc: 8, data: [1, 0, 0, 0, 0, 0, 0, 0] }];
  for (let i = 0; i < 200; i++) {
    const dlc = Math.floor(r() * 9);
    out.push({ id: Math.floor(r() * 0x800), dlc, data: Array.from({ length: dlc }, () => Math.floor(r() * 256)) });
  }
  return out;
}
test('frame: field order and lengths, ID sent MSB first', () => {
  const b = CanCore.frame.build({ id: 0x123, dlc: 2, data: [1, 2] });
  eq(b.fields.map(f => [f.name, f.length]), [['SOF', 1], ['ID', 11], ['RTR', 1], ['IDE', 1], ['r0', 1], ['DLC', 4], ['DATA', 16],
    ['CRC', 15], ['CRC_DEL', 1], ['ACK', 1], ['ACK_DEL', 1], ['EOF', 7], ['IFS', 3]]);
  eq(b.unstuffed.length, 47 + 16);
  eq(b.unstuffed.slice(1, 12), [0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 1]);
});
test('frame: CRC-15 equals polynomial long division', () => {
  for (const f of sampleFrames()) {
    const b = CanCore.frame.build(f);
    const covered = b.unstuffed.slice(0, b.fields.find(x => x.name === 'CRC').start);
    eq(b.crc, crcByDivision(covered), `crc of ${JSON.stringify(f)}`);
    eq(CanCore.frame.crc15(covered), b.crc);
  }
});
test('frame: all-zero frame has 6 stuff bits, 53 bits, 106 us', () => {
  const b = CanCore.frame.build({ id: 0, dlc: 0, data: [] });
  eq([b.crc, b.stats.stuffBits, b.stats.totalBits, b.stats.durationUs], [0, 6, 53, 106]);
});
test('frame: never 6 equal bits in the stuffed region; destuff round-trips', () => {
  const region = new Set(CanCore.frame.STUFFED_FIELDS);
  for (const f of sampleFrames()) {
    const b = CanCore.frame.build(f);
    const wire = b.bits.filter(x => region.has(x.field)).map(x => x.value);
    let run = 1;
    for (let i = 1; i < wire.length; i++) { run = wire[i] === wire[i - 1] ? run + 1 : 1; ok(run <= 5, `6 equal bits in ${JSON.stringify(f)}`); }
    const d = CanCore.frame.destuff(wire);
    eq(d.error, null);
    eq(d.bits, b.unstuffed.slice(0, wire.length - b.stats.stuffBits));
    eq(b.stats.totalBits, b.unstuffed.length + b.stats.stuffBits);
  }
});
test('frame: destuff reports a stuff error at the 6th equal bit', () => {
  eq(CanCore.frame.destuff([1, 0, 0, 0, 0, 0, 0]).error, { position: 6 });
});
test('frame: ACK slot is 0 when acknowledged, 1 as transmitted', () => {
  const f = { id: 0x101, dlc: 1, data: [5] };
  const ackOf = b => b.bits.find(x => x.field === 'ACK').value;
  eq([ackOf(CanCore.frame.build(f)), ackOf(CanCore.frame.build(f, { ack: false }))], [0, 1]);
});
test('frame: invalid frames throw RangeError', () => {
  for (const bad of [{ id: 0x800, dlc: 0, data: [] }, { id: 1, dlc: 9, data: [] }, { id: 1, dlc: 2, data: [1] }, { id: 1, dlc: 1, data: [256] }]) {
    throws(() => CanCore.frame.build(bad), e => e.name === 'RangeError', JSON.stringify(bad));
  }
});

```

- [ ] **Step 2: Run to verify the new tests fail**

Run: `node tests/run_tests.mjs`
Expected: `13 passed, 7 failed`. The frame tests fail with `Cannot read properties of undefined (reading 'build')`, or `'STUFFED_FIELDS'`/`'destuff'`.

- [ ] **Step 3: Implement the frame engine**

```js id=T3-frame insert=can_simulator.html@CORE
  // ================= Frame engine =================
  var BITRATE = 500000;
  var STUFFED_FIELDS = ['SOF', 'ID', 'RTR', 'IDE', 'r0', 'DLC', 'DATA', 'CRC'];
  var FIELD_ORDER = ['SOF', 'ID', 'RTR', 'IDE', 'r0', 'DLC', 'DATA', 'CRC', 'CRC_DEL', 'ACK', 'ACK_DEL', 'EOF', 'IFS'];

  function crc15(bits) {
    var crc = 0;
    for (var i = 0; i < bits.length; i++) {
      var nxt = bits[i] ^ ((crc >> 14) & 1);
      crc = (crc << 1) & 0x7FFF;
      if (nxt) crc ^= 0x4599;
    }
    return crc;
  }
  function toBits(value, width) {
    var a = [];
    for (var i = width - 1; i >= 0; i--) a.push((value >> i) & 1);
    return a;
  }
  function checkFrame(f) {
    if (!f || !Number.isInteger(f.id) || f.id < 0 || f.id > 0x7FF) throw new RangeError('ID must be 0x000..0x7FF');
    if (!Number.isInteger(f.dlc) || f.dlc < 0 || f.dlc > 8) throw new RangeError('DLC must be 0..8');
    var data = Array.from(f.data || []);
    if (data.length < f.dlc) throw new RangeError('DLC ' + f.dlc + ' needs ' + f.dlc + ' data bytes');
    data = data.slice(0, f.dlc);
    data.forEach(function (b) { if (!Number.isInteger(b) || b < 0 || b > 255) throw new RangeError('data bytes must be 0..255'); });
    return data;
  }
  function stuff(raw) {
    var out = [], last = -1, run = 0;
    raw.forEach(function (b) {
      out.push({ value: b.value, field: b.field, isStuff: false });
      if (STUFFED_FIELDS.indexOf(b.field) < 0) return;
      if (b.value === last) run++; else { last = b.value; run = 1; }
      if (run === 5) {
        var s = 1 - last;
        out.push({ value: s, field: b.field, isStuff: true });
        last = s; run = 1;                       // the stuff bit starts the next run
      }
    });
    return out;
  }
  function destuff(values) {
    var out = [], last = -1, run = 0;
    for (var i = 0; i < values.length; i++) {
      var v = values[i];
      if (run === 5) {
        if (v === last) return { bits: out, error: { position: i } };
        last = v; run = 1;                       // drop the stuff bit
        continue;
      }
      out.push(v);
      if (v === last) run++; else { last = v; run = 1; }
    }
    return { bits: out, error: null };
  }
  function buildFrame(f, opts) {
    var ack = !(opts && opts.ack === false);
    var data = checkFrame(f), fields = [], raw = [];
    function add(name, bits) {
      fields.push({ name: name, start: raw.length, length: bits.length });
      bits.forEach(function (b) { raw.push({ value: b, field: name }); });
    }
    add('SOF', [0]); add('ID', toBits(f.id, 11)); add('RTR', [0]); add('IDE', [0]); add('r0', [0]);
    add('DLC', toBits(f.dlc, 4));
    var d = []; data.forEach(function (b) { d.push.apply(d, toBits(b, 8)); });
    add('DATA', d);
    var crc = crc15(raw.map(function (b) { return b.value; }));
    add('CRC', toBits(crc, 15)); add('CRC_DEL', [1]); add('ACK', [ack ? 0 : 1]); add('ACK_DEL', [1]);
    add('EOF', [1, 1, 1, 1, 1, 1, 1]); add('IFS', [1, 1, 1]);
    var bits = stuff(raw);
    var stuffBits = bits.filter(function (b) { return b.isStuff; }).length;
    return {
      id: f.id, dlc: f.dlc, data: data, crc: crc, fields: fields,
      unstuffed: raw.map(function (b) { return b.value; }), bits: bits,
      stats: { totalBits: bits.length, stuffBits: stuffBits, durationUs: bits.length * 1e6 / BITRATE }
    };
  }
  api.frame = {
    build: buildFrame, crc15: crc15, destuff: destuff, BITRATE: BITRATE,
    STUFFED_FIELDS: STUFFED_FIELDS, FIELD_ORDER: FIELD_ORDER
  };
```

- [ ] **Step 4: Run the tests to verify they pass**

Run: `node tests/run_tests.mjs`
Expected: `20 passed, 0 failed`.

- [ ] **Step 5: Commit**

```bash
cd /d/Embedded && git add Vector_Tools/can_simulator/can_simulator.html Vector_Tools/can_simulator/tests/run_tests.mjs && git commit -m "feat(can-sim): bo dung frame (CRC-15, bit stuffing)

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 4: Bus model (arbitration, ACK, errors, counters, bus-off)

**Files:**
- Modify: `can_simulator.html` (at `@@CORE@@`), `tests/run_tests.mjs` (at `@@TESTS@@`)

**Interfaces:**
- Consumes: `buildFrame`, `checkFrame`, `BITRATE` from Task 3.
- Produces `CanCore.bus.create(nodeNames) → bus` with:
  - `bus.nodes[name] = { name, tec, rec, state:'active'|'passive'|'busoff', connected, faulty, txQueue:[{id,dlc,data,name}] }`, and `bus.time` (µs).
  - `send(name, frame)` validates the frame and throws `RangeError`/`Error`. `inject(kind, target?)` takes kind `bit|stuff|crc|form|noAck|unplug`. Also `replug(name)`, `faultyNode(name, on)`, `setCounters(name, tec, rec)`, `advanceTo(us)`.
  - `step() → events[]` (empty when idle), `runUntilIdle(max=1000) → events[]`, `recover(name) → events[]`.
  - Events:
    - `{type:'arbitration', t, contenders:[{node,id}], winners:[name], lost:[{node,bitIndex}], trace:[{bit, field, isStuff, bus, tx:{name:0|1}}]}`, only when 2 or more nodes contend.
    - `{type:'arbLost', t, node, id, bitIndex, winner}`
    - `{type:'frameOk', t, node, frame, receivers:[name], bits}`
    - `{type:'errorDetected', t, kind:'bit'|'stuff'|'crc'|'form'|'ack', nodes:[name], frame, position, field, detectedBy:'transmitter'|'receivers', flag:'active'|'passive', receivers:[name], clash, tecUnchanged, survivors?:[name]}`
    - `{type:'stateChange', t, node, from, to, recovered?}`
  - Same-ID winners whose frames differ: at the first differing bit the sender(s) of a 1 see a bit error. If one of them is error-active, its active flag destroys the frame for all (one `errorDetected` with `clash:true`, every same-ID sender TEC +8, receivers REC +1). If all of them are error-passive, their recessive flag does not disturb the bus: one `errorDetected` with `clash:true`, `flag:'passive'`, `receivers:[]` and `survivors` (the senders that carry on); only they get TEC +8 and keep their frame queued. This repeats until one sender is left or the frames are identical, then the frame completes (`frameOk`).
  - `CanCore.bus.stateOf(node)`, `US_PER_BIT` (2), `RECOVERY_BITS` (1408).

- [ ] **Step 1: Write the failing bus tests**

```js id=T4-tests insert=tests/run_tests.mjs@TESTS
// ---------- Bus model ----------
const frameOf = (id, data = [0]) => ({ id, dlc: data.length, data });
const bodyBus = () => CanCore.bus.create(['BCM', 'DDM', 'IPC']);
const ofType = (evs, t) => evs.filter(e => e.type === t);
test('bus: a lone frame succeeds, receivers listed, time advances by its bits', () => {
  const b = bodyBus(); b.send('BCM', frameOf(0x101, [1, 2]));
  const ev = b.step(), okEv = ofType(ev, 'frameOk');
  eq(okEv.map(e => [e.node, e.receivers]), [['BCM', ['DDM', 'IPC']]]);
  eq(b.time, CanCore.frame.build(frameOf(0x101, [1, 2])).stats.totalBits * 2);
  eq(b.step(), []);
});
test('bus: lowest ID wins; loser lost at bit 6 (ID5) and goes next', () => {
  const b = bodyBus(); b.send('DDM', frameOf(0x120)); b.send('BCM', frameOf(0x101));
  const ev = b.step();
  eq(ofType(ev, 'arbLost').map(e => [e.node, e.bitIndex, e.winner]), [['DDM', 6, 'BCM']]);
  eq(ofType(ev, 'frameOk').map(e => e.node), ['BCM']);
  const arb = ofType(ev, 'arbitration')[0];
  eq(arb.trace.length, 14);              // SOF + 11 ID + RTR + 1 stuff bit (after five 0s)
  eq(arb.trace[9].isStuff, true);
  eq(arb.trace[6].tx, { BCM: 0, DDM: 1 });
  eq(ofType(b.step(), 'frameOk').map(e => e.node), ['DDM']);
  eq([b.nodes.BCM.tec, b.nodes.DDM.tec, b.nodes.IPC.rec], [0, 0, 0]);
});
test('bus: three-way race is served in ID order', () => {
  const b = bodyBus(); b.send('BCM', frameOf(0x200)); b.send('DDM', frameOf(0x120)); b.send('IPC', frameOf(0x300));
  eq(ofType(b.runUntilIdle(), 'frameOk').map(e => e.frame.id), [0x120, 0x200, 0x300]);
});
test('bus: same ID from two ECUs -> bit error, both TEC +8, receiver REC +1', () => {
  const b = bodyBus(); b.send('BCM', frameOf(0x101, [1])); b.send('DDM', frameOf(0x101, [2]));
  const ev = b.step(), err = ofType(ev, 'errorDetected');
  eq(err.map(e => [e.kind, e.clash, e.nodes]), [['bit', true, ['BCM', 'DDM']]]);
  eq(ofType(ev, 'arbLost'), []);
  eq([b.nodes.BCM.tec, b.nodes.DDM.tec, b.nodes.IPC.rec], [8, 8, 1]);
});
test('bus: same-ID clash between error-passive senders -> the dominant frame gets through', () => {
  const b = bodyBus(); b.setCounters('BCM', 130, 0); b.setCounters('DDM', 130, 0);
  b.send('BCM', frameOf(0x101, [1])); b.send('DDM', frameOf(0x101, [2]));   // first difference: BCM 0, DDM 1
  const ev = b.step();
  eq(ofType(ev, 'errorDetected').map(e => [e.kind, e.clash, e.nodes, e.flag, e.survivors, e.receivers]),
    [['bit', true, ['DDM'], 'passive', ['BCM'], []]]);
  eq(ofType(ev, 'frameOk').map(e => [e.node, e.frame.data, e.receivers]), [['BCM', [1], ['IPC']]]);
  eq([b.nodes.BCM.tec, b.nodes.DDM.tec, b.nodes.IPC.rec], [129, 138, 0]);
  eq(b.time, CanCore.frame.build(frameOf(0x101, [1])).stats.totalBits * 2);
  const rest = b.runUntilIdle();
  eq(ofType(rest, 'frameOk').map(e => [e.node, e.frame.data]), [['DDM', [2]]]);
  eq(ofType(rest, 'errorDetected'), []);
  eq([b.nodes.BCM.tec, b.nodes.DDM.tec], [129, 137]);
  ok(Object.values(b.nodes).every(n => n.state !== 'busoff'), 'nobody may go bus-off');
});
test('bus: mixed same-ID clash, active sender dominant -> the passive sender drops out and keeps its frame queued', () => {
  const b = bodyBus(); b.setCounters('DDM', 130, 0);
  b.send('BCM', frameOf(0x101, [0x00])); b.send('DDM', frameOf(0x101, [0x80]));
  const ev = b.step();
  eq(ofType(ev, 'errorDetected').map(e => [e.kind, e.position, e.clash, e.nodes, e.flag, e.survivors, e.receivers]),
    [['bit', 21, true, ['DDM'], 'passive', ['BCM'], []]]);
  eq(ofType(ev, 'frameOk').map(e => [e.node, e.frame.data, e.receivers]), [['BCM', [0], ['IPC']]]);
  eq([b.nodes.BCM.tec, b.nodes.DDM.tec, b.nodes.DDM.txQueue.length], [0, 138, 1]);
  eq(ofType(b.step(), 'frameOk').map(e => [e.node, e.frame.data]), [['DDM', [0x80]]]);
});
test('bus: mixed same-ID clash, passive sender dominant -> the active flag destroys the frame, both TEC +8', () => {
  const b = bodyBus(); b.setCounters('DDM', 130, 0);
  b.send('BCM', frameOf(0x101, [0x80])); b.send('DDM', frameOf(0x101, [0x00]));
  const ev = b.step(), err = ofType(ev, 'errorDetected');
  eq(err.map(e => [e.kind, e.position, e.clash, e.nodes, e.flag, e.receivers]), [['bit', 21, true, ['BCM', 'DDM'], 'active', ['IPC']]]);
  ok(!err[0].survivors, 'an active flag leaves no survivors');
  eq(ofType(ev, 'frameOk'), []);
  eq([b.nodes.BCM.tec, b.nodes.DDM.tec, b.nodes.IPC.rec], [8, 138, 1]);
});
test('bus: same-ID clash of three error-passive senders -> they drop out one by one, the last frame gets through', () => {
  const b = CanCore.bus.create(['BCM', 'DDM', 'IPC', 'GW']);
  ['BCM', 'DDM', 'IPC'].forEach(n => b.setCounters(n, 130, 0));
  b.send('BCM', frameOf(0x101, [0x80])); b.send('DDM', frameOf(0x101, [0x40])); b.send('IPC', frameOf(0x101, [0x00]));
  const ev = b.step();
  eq(ofType(ev, 'errorDetected').map(e => [e.kind, e.position, e.nodes, e.flag, e.survivors, e.receivers]),
    [['bit', 21, ['BCM'], 'passive', ['DDM', 'IPC'], []], ['bit', 22, ['DDM'], 'passive', ['IPC'], []]]);
  eq(ofType(ev, 'frameOk').map(e => [e.node, e.frame.data, e.receivers]), [['IPC', [0], ['GW']]]);
  eq([b.nodes.BCM.tec, b.nodes.DDM.tec, b.nodes.IPC.tec, b.nodes.GW.rec], [138, 138, 129, 0]);
});
test('bus: same-ID clash, one passive sender drops out and two identical frames remain -> both are delivered', () => {
  const b = CanCore.bus.create(['BCM', 'DDM', 'IPC', 'GW']);
  ['BCM', 'DDM', 'IPC'].forEach(n => b.setCounters(n, 130, 0));
  b.send('BCM', frameOf(0x101, [0x80])); b.send('DDM', frameOf(0x101, [0x00])); b.send('IPC', frameOf(0x101, [0x00]));
  const ev = b.step();
  eq(ofType(ev, 'errorDetected').map(e => [e.nodes, e.flag, e.survivors]), [[['BCM'], 'passive', ['DDM', 'IPC']]]);
  eq(ofType(ev, 'frameOk').map(e => [e.node, e.frame.data, e.receivers]), [['DDM', [0], ['GW']], ['IPC', [0], ['GW']]]);
  eq([b.nodes.BCM.tec, b.nodes.DDM.tec, b.nodes.IPC.tec], [138, 129, 129]);
});
test('bus: ACK error of an error-passive sender -> its recessive flag is invisible, receivers keep REC, TEC unchanged', () => {
  const b = bodyBus(); b.setCounters('BCM', 130, 0); b.inject('noAck', 'BCM'); b.send('BCM', frameOf(0x101, [1]));
  const err = ofType(b.step(), 'errorDetected');
  eq(err.map(e => [e.kind, e.nodes, e.flag, e.tecUnchanged, e.receivers]), [['ack', ['BCM'], 'passive', true, ['DDM', 'IPC']]]);
  eq([b.nodes.BCM.tec, b.nodes.DDM.rec, b.nodes.IPC.rec], [130, 0, 0]);
  const c = bodyBus(); c.inject('noAck', 'BCM'); c.send('BCM', frameOf(0x101, [1])); c.step();
  eq([c.nodes.BCM.tec, c.nodes.DDM.rec, c.nodes.IPC.rec], [8, 1, 1]);   // an error-active sender's flag still counts for receivers
});
test('bus: BCM/DDM same-ID 0x101 clash (Tab 3 preset) runs to idle without bus-off', () => {
  const st = CanCore.dbc.parse(CanCore.dbc.BODYNET_DBC).messages.find(m => m.name === 'BCM_Status');
  const data = Array.from(CanCore.codec.encode(st, {})), other = data.slice(); other[0] ^= 0xFF;
  const b = bodyBus(); b.send('BCM', { id: 0x101, dlc: 8, data }); b.send('DDM', { id: 0x101, dlc: 8, data: other });
  const ev = b.runUntilIdle(), errs = ofType(ev, 'errorDetected');
  eq(errs.length, 17);
  ok(errs.slice(0, 16).every(e => e.clash && e.flag === 'active' && e.nodes.join() === 'BCM,DDM'), 'attempts 1-16: active bit errors');
  eq([errs[16].nodes, errs[16].flag, errs[16].survivors], [['DDM'], 'passive', ['BCM']]);
  eq(ofType(ev, 'frameOk').map(e => e.node), ['BCM', 'DDM']);
  eq(ofType(ev, 'stateChange').filter(e => e.to === 'busoff'), []);
  eq([b.nodes.BCM.tec, b.nodes.DDM.tec, b.nodes.BCM.state, b.nodes.DDM.state, b.nodes.IPC.rec], [127, 135, 'active', 'passive', 14]);
});
test('bus: faulty sender -> error-passive after 16 attempts, bus-off after 32', () => {
  const b = bodyBus(); b.faultyNode('BCM', true); b.send('BCM', frameOf(0x101));
  const changes = [];
  for (let i = 1; i <= 40; i++) {
    ofType(b.step(), 'stateChange').filter(e => e.node === 'BCM').forEach(e => changes.push([i, e.from, e.to]));
  }
  eq(changes, [[16, 'active', 'passive'], [32, 'passive', 'busoff']]);
  eq([b.nodes.BCM.tec, b.nodes.DDM.rec, b.nodes.IPC.rec, b.nodes.DDM.state], [256, 32, 32, 'active']);
});
test('bus: recovery from bus-off takes 128 x 11 bits and resets counters', () => {
  const b = bodyBus(); b.faultyNode('BCM', true); b.send('BCM', frameOf(0x101)); b.runUntilIdle();
  const t = b.time, ev = b.recover('BCM');
  eq(ev.map(e => [e.node, e.from, e.to]), [['BCM', 'busoff', 'active']]);
  eq([b.nodes.BCM.tec, b.nodes.BCM.rec, b.nodes.BCM.state, b.time - t], [0, 0, 'active', 128 * 11 * 2]);
  eq(b.recover('DDM'), []);
});
test('bus: unplugged ECU climbs to TEC 128 and stays error-passive (ACK rule)', () => {
  const b = bodyBus(); b.inject('unplug', 'DDM'); b.send('DDM', frameOf(0x120));
  for (let i = 0; i < 40; i++) ofType(b.step(), 'errorDetected').forEach(e => eq(e.kind, 'ack'));
  eq([b.nodes.DDM.tec, b.nodes.DDM.state, b.nodes.BCM.rec, b.nodes.IPC.rec], [128, 'passive', 0, 0]);
  b.replug('DDM');
  eq(ofType(b.step(), 'frameOk').map(e => e.node), ['DDM']);
  eq([b.nodes.DDM.tec, b.nodes.DDM.state], [127, 'active']);
});
test('bus: injected CRC error -> receivers detect it; TEC 8 / REC 1, retry lowers them', () => {
  const b = bodyBus(); b.inject('crc'); b.send('BCM', frameOf(0x101));
  const e = ofType(b.step(), 'errorDetected')[0];
  eq([e.kind, e.detectedBy, e.field, e.flag], ['crc', 'receivers', 'EOF', 'active']);
  eq([b.nodes.BCM.tec, b.nodes.DDM.rec, b.nodes.IPC.rec], [8, 1, 1]);
  eq(ofType(b.step(), 'frameOk').length, 1);
  eq([b.nodes.BCM.tec, b.nodes.DDM.rec], [7, 0]);
});
test('bus: each injected fault kind is reported at its field', () => {
  const where = { bit: 'DATA', form: 'CRC_DEL', noAck: 'ACK', stuff: null };
  for (const kind of Object.keys(where)) {
    const b = bodyBus(); b.inject(kind, 'BCM'); b.send('BCM', frameOf(0x101, [0]));
    const e = ofType(b.step(), 'errorDetected')[0];
    eq(e.kind, kind === 'noAck' ? 'ack' : kind);
    if (where[kind]) eq(e.field, where[kind], kind); else ok(e.position >= 0, kind);
  }
});
test('bus: REC above 127 drops to 119 after a good reception', () => {
  const b = bodyBus(); b.setCounters('DDM', 0, 130); eq(b.nodes.DDM.state, 'passive');
  b.send('BCM', frameOf(0x101));
  const ev = b.step();
  eq(b.nodes.DDM.rec, 119);
  eq(ofType(ev, 'stateChange').map(e => [e.node, e.to]), [['DDM', 'active']]);
});
test('bus: inputs are validated', () => {
  const b = bodyBus();
  throws(() => b.send('XYZ', frameOf(1)), null, 'unknown node');
  throws(() => b.send('BCM', { id: 0x800, dlc: 0, data: [] }), e => e.name === 'RangeError', 'bad id');
  throws(() => b.inject('laser', 'BCM'), null, 'unknown fault');
});
test('bus: unplugged ECU ignores injected faults; they stay for the real bus', () => {
  const b = bodyBus(); b.inject('unplug', 'DDM'); b.setCounters('DDM', 128, 0); b.inject('crc');
  b.send('DDM', frameOf(0x120));
  const errs = ofType(b.step(), 'errorDetected');
  eq(errs.map(e => e.kind), ['ack']);
  eq(b.nodes.DDM.tec, 128);
  b.send('BCM', frameOf(0x101));
  const e2 = ofType(b.step(), 'errorDetected').filter(e => e.kind !== 'ack');   // DDM still retries off-bus (ack)
  eq(e2.map(e => [e.kind, e.nodes]), [['crc', ['BCM']]]);
});
test('bus: CRC error frame timing starts at the first EOF bit', () => {
  const b = bodyBus(); b.inject('crc'); b.send('BCM', frameOf(0x101));
  const e = ofType(b.step(), 'errorDetected')[0];
  eq(b.time, (e.position + 6 + 8 + 3) * 2);
  eq(e.field, 'EOF');
});
test('bus: receivers flag actively for a passive sender; sender still suspends', () => {
  const b = bodyBus(); b.setCounters('BCM', 130, 0); b.inject('crc'); b.send('BCM', frameOf(0x101));
  const e = ofType(b.step(), 'errorDetected')[0];
  eq(e.flag, 'active');
  eq(b.time, (e.position + 6 + 8 + 3 + 8) * 2);
});

```

- [ ] **Step 2: Run to verify the new tests fail**

Run: `node tests/run_tests.mjs`
Expected: `20 passed, 21 failed`. The bus tests fail with `Cannot read properties of undefined (reading 'create')`.

- [ ] **Step 3: Implement the bus model**

```js id=T4-bus insert=can_simulator.html@CORE
  // ================= Bus model =================
  var ERR_FLAG_BITS = 6, ERR_DELIM_BITS = 8, IFS_BITS = 3, SUSPEND_BITS = 8, RECOVERY_BITS = 128 * 11;
  var US_PER_BIT = 1e6 / BITRATE;
  var FAULT_KINDS = ['bit', 'stuff', 'crc', 'form', 'noAck', 'unplug'];
  var ARB_FIELDS = ['SOF', 'ID', 'RTR'];

  function stateOf(n) {
    if (n.tec > 255) return 'busoff';
    return (n.tec >= 128 || n.rec >= 128) ? 'passive' : 'active';
  }
  function firstIndex(stream, pred) {
    for (var i = 0; i < stream.length; i++) if (pred(stream[i])) return i;
    return -1;
  }
  function fieldIs(name) { return function (b) { return b.field === name; }; }
  // Where on the wire each kind of error is detected (index into the stuffed bit stream).
  function errorPosition(stream, kind) {
    var p;
    switch (kind) {
      case 'bit': p = firstIndex(stream, fieldIs('DATA')); return p >= 0 ? p : firstIndex(stream, fieldIs('DLC'));
      case 'stuff': p = firstIndex(stream, function (b) { return b.isStuff; }); return p >= 0 ? p : firstIndex(stream, fieldIs('CRC'));
      case 'crc': return firstIndex(stream, fieldIs('ACK_DEL')) + 1;   // error flag starts after the ACK delimiter
      case 'form': return firstIndex(stream, fieldIs('CRC_DEL'));
      case 'ack': return firstIndex(stream, fieldIs('ACK'));
    }
    throw new Error('unknown error kind ' + kind);
  }
  function nm(n) { return n.name; }

  function createBus(nodeNames) {
    var order = nodeNames.slice(), nodes = {}, pending = [];
    order.forEach(function (name) {
      nodes[name] = { name: name, tec: 0, rec: 0, state: 'active', connected: true, faulty: false, txQueue: [] };
    });
    var bus = { nodes: nodes, time: 0 };

    function node(name) {
      if (!Object.prototype.hasOwnProperty.call(nodes, name)) throw new Error('unknown node ' + name);
      return nodes[name];
    }
    function live() { return order.map(function (k) { return nodes[k]; }).filter(function (n) { return n.state !== 'busoff'; }); }
    function snapshotStates() { var s = {}; order.forEach(function (k) { s[k] = nodes[k].state; }); return s; }
    function stateEvents(before, events, t) {
      order.forEach(function (k) {
        var n = nodes[k];
        n.state = stateOf(n);
        if (n.state !== before[k]) events.push({ type: 'stateChange', t: t, node: k, from: before[k], to: n.state });
      });
    }

    function arbitrate(contenders) {
      var streams = {}, active = contenders.slice(), lost = [], trace = [];
      contenders.forEach(function (n) { streams[n.name] = buildFrame(n.txQueue[0], { ack: false }).bits; });
      for (var k = 0; ; k++) {
        var lead = streams[active[0].name][k];
        if (!lead || ARB_FIELDS.indexOf(lead.field) < 0) break;
        var busBit = 1, tx = {};
        active.forEach(function (n) { var b = streams[n.name][k].value; tx[n.name] = b; busBit = busBit & b; });
        trace.push({ bit: k, field: lead.field, isStuff: lead.isStuff, bus: busBit, tx: tx });
        active = active.filter(function (n) {
          if (tx[n.name] === 1 && busBit === 0) { lost.push({ node: n.name, bitIndex: k }); return false; }
          return true;
        });
      }
      return { winners: active, lost: lost, trace: trace };
    }

    // Same ID from several ECUs. At the first bit where their frames differ, the sender(s) of a 1 read 0: a bit error.
    // If one of them is error-active, its active flag (6 dominant bits) destroys the frame for all: returns that position.
    // If all of them are error-passive, their passive flag (6 recessive bits) does not disturb the bus: only they get
    // TEC +8 and drop out with their frame still queued, and the others carry on. Repeat until one sender is left or the
    // remaining frames are identical. Returns the senders still transmitting.
    function sameIdClash(winners, events, t0) {
      var still = winners.slice();
      while (still.length > 1) {
        var streams = still.map(function (w) { return buildFrame(w.txQueue[0], { ack: false }).bits; });
        var len = Math.min.apply(null, streams.map(function (s) { return s.length; })), k = 0;
        while (k < len && streams.every(function (s) { return s[k].value === streams[0][k].value; })) k++;
        if (k === len) break;                         // identical frames: the bus cannot tell them apart
        var rec = still.filter(function (w, i) { return streams[i][k].value === 1; });
        if (rec.some(function (w) { return w.state !== 'passive'; })) return { remaining: still, position: k };
        var rest = still.filter(function (w) { return rec.indexOf(w) < 0; });
        rec.forEach(function (w) { w.tec += 8; });
        events.push({
          type: 'errorDetected', t: t0, kind: 'bit', nodes: rec.map(nm), frame: rec[0].txQueue[0], position: k,
          field: streams[0][k].field, detectedBy: 'transmitter', flag: 'passive', receivers: [], clash: true,
          tecUnchanged: false, survivors: rest.map(nm)
        });
        still = rest;
      }
      return { remaining: still, position: -1 };
    }

    // One transmission attempt by the arbitration winner(s). Returns the bit times it used.
    function transmit(winners, receivers, events, t0, offBus) {
      var same = winners.length > 1 ? sameIdClash(winners, events, t0) : { remaining: winners, position: -1 };
      winners = same.remaining;
      var tx = winners[0], frame = tx.txQueue[0];
      var stream = buildFrame(frame, { ack: false }).bits;
      var position = same.position, clash = position >= 0, kind = clash ? 'bit' : null;
      if (offBus) kind = 'ack';                       // unplugged: nobody to ACK; faults and pending stay for the real bus
      if (kind === null && winners.some(function (w) { return w.faulty; })) kind = 'bit';
      if (kind === null) {
        var pi = pending.findIndex(function (p) { return !p.target || winners.some(function (w) { return w.name === p.target; }); });
        if (pi >= 0) { kind = pending[pi].kind; pending.splice(pi, 1); }
      }
      if (kind === null && !receivers.length) kind = 'ack';

      if (kind === null) {
        winners.forEach(function (w) { w.tec = Math.max(0, w.tec - 1); });
        receivers.forEach(function (r) { r.rec = r.rec > 127 ? 119 : Math.max(0, r.rec - 1); });
        winners.forEach(function (w) {
          events.push({ type: 'frameOk', t: t0, node: w.name, frame: w.txQueue.shift(), receivers: receivers.map(nm), bits: stream.length });
        });
        return stream.length;
      }

      if (position < 0) position = errorPosition(stream, kind);
      var byReceivers = kind === 'stuff' || kind === 'crc' || kind === 'form';
      var flag = byReceivers
        ? (receivers.some(function (r) { return r.state !== 'passive'; }) ? 'active' : 'passive')
        : (clash || tx.state !== 'passive' ? 'active' : 'passive');   // a clash only ends here if an active sender flagged
      var tecUnchanged = kind === 'ack' && tx.state === 'passive';
      winners.forEach(function (w) { if (!(kind === 'ack' && w.state === 'passive')) w.tec += 8; });
      // a passive error flag is recessive: after an ACK error the receivers see only recessive bits and notice nothing
      if (!(kind === 'ack' && flag === 'passive')) receivers.forEach(function (r) { r.rec += 1; });
      events.push({
        type: 'errorDetected', t: t0, kind: kind, nodes: winners.map(nm), frame: frame, position: position,
        field: stream[position].field, detectedBy: (kind === 'bit' || kind === 'ack') ? 'transmitter' : 'receivers',
        flag: flag, receivers: receivers.map(nm), clash: clash, tecUnchanged: tecUnchanged
      });
      var flagStart = kind === 'crc' ? position : position + 1;   // CRC error flag starts at the first EOF bit
      return flagStart + ERR_FLAG_BITS + ERR_DELIM_BITS + IFS_BITS + (tx.state === 'passive' ? SUSPEND_BITS : 0);
    }

    bus.send = function (name, f) {
      var n = node(name), data = checkFrame(f);
      n.txQueue.push({ id: f.id, dlc: f.dlc, data: data, name: f.name || null });
    };
    bus.inject = function (kind, target) {
      if (FAULT_KINDS.indexOf(kind) < 0) throw new Error('unknown fault ' + kind);
      if (kind === 'unplug') { node(target).connected = false; return; }
      if (target) node(target);
      pending.push({ kind: kind === 'noAck' ? 'ack' : kind, target: target || null });
    };
    bus.replug = function (name) { node(name).connected = true; };
    bus.faultyNode = function (name, on) { node(name).faulty = !!on; };
    bus.setCounters = function (name, tec, rec) { var n = node(name); n.tec = tec; n.rec = rec; n.state = stateOf(n); };
    bus.advanceTo = function (us) { if (us > bus.time) bus.time = us; };
    bus.step = function () {
      var events = [], t0 = bus.time, before = snapshotStates(), maxBits = 0;
      var connected = live().filter(function (n) { return n.connected && n.txQueue.length; });
      var isolated = live().filter(function (n) { return !n.connected && n.txQueue.length; });
      if (!connected.length && !isolated.length) return events;
      if (connected.length) {
        var arb = arbitrate(connected);
        if (connected.length > 1) {
          events.push({
            type: 'arbitration', t: t0, winners: arb.winners.map(nm), lost: arb.lost, trace: arb.trace,
            contenders: connected.map(function (n) { return { node: n.name, id: n.txQueue[0].id }; })
          });
          arb.lost.forEach(function (l) {
            events.push({ type: 'arbLost', t: t0, node: l.node, id: nodes[l.node].txQueue[0].id, bitIndex: l.bitIndex, winner: arb.winners[0].name });
          });
        }
        var receivers = live().filter(function (n) { return n.connected && arb.winners.indexOf(n) < 0; });
        maxBits = transmit(arb.winners, receivers, events, t0);
      }
      isolated.forEach(function (n) { maxBits = Math.max(maxBits, transmit([n], [], events, t0, true)); });
      bus.time = t0 + maxBits * US_PER_BIT;
      stateEvents(before, events, bus.time);
      return events;
    };
    bus.runUntilIdle = function (maxSteps) {
      var all = [], limit = maxSteps || 1000;
      for (var i = 0; i < limit; i++) {
        var ev = bus.step();
        if (!ev.length) break;
        all = all.concat(ev);
      }
      return all;
    };
    bus.recover = function (name) {
      var n = node(name);
      if (n.state !== 'busoff') return [];
      bus.time += RECOVERY_BITS * US_PER_BIT;
      n.tec = 0; n.rec = 0; n.state = 'active';
      return [{ type: 'stateChange', t: bus.time, node: name, from: 'busoff', to: 'active', recovered: true }];
    };
    return bus;
  }
  api.bus = { create: createBus, stateOf: stateOf, US_PER_BIT: US_PER_BIT, RECOVERY_BITS: RECOVERY_BITS };
```

- [ ] **Step 4: Run the tests to verify they pass**

Run: `node tests/run_tests.mjs`
Expected: `41 passed, 0 failed`.

- [ ] **Step 5: Commit**

```bash
cd /d/Embedded && git add Vector_Tools/can_simulator/can_simulator.html Vector_Tools/can_simulator/tests/run_tests.mjs && git commit -m "feat(can-sim): mo hinh bus (phan xu, ACK, loi, TEC/REC, bus-off)

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 5: UI shell (layout, bus view, trace, explanations, runner, DBC loading, challenges engine, self-test)

**Files:**
- Create: `tests/ui_smoke.mjs`
- Modify: `can_simulator.html` (at `@@CSS@@`, `@@BODY@@`, `@@UI@@`, `@@UI-INIT@@`)

**Interfaces:**
- Consumes: all of `CanCore`.
- Produces, inside the `#can-ui` IIFE, for Tasks 6–10:
  - DOM helpers `$(id)`, `h(tag, props, kids)` (a prop `onclick` becomes a listener, `text` becomes textContent, `class` becomes className), `hex(n, width=2)`, `idStr(id)` (e.g. `0x101`), `bytesStr(bytes)`, `fmt(number)`.
  - State `S = { net, netLabel, bus, values:{msgName:{sigName:phys}}, muxSel:{msgName:page}, paused, cyclic, tickMs, slowdown, simMs, nextDue, history }`.
  - `hooks = { network:[fn()], events:[fn(evs)], tick:[fn()] }`, and `COLORS`, `STATE_TEXT`.
  - `msgById(id)`, `msgByName(name)`, `isBodyNet()`, `nodeFor(name)`, `frameFor(msg, muxPage?) → {id,dlc,data,name}`, `sendFrame(node, frame)`, `sendMsg(msg, node?)`.
  - `loadNetwork(text, label)` (throws), `loadDbcText(text, label) → bool`, `resetBus()`, `renderBusView()`, `processEvents(evs)`, `setExplain(text, isError?)`, `tickBody()`, `setCyclic(on)`, `showTab(name)`.
  - `fillMsgSelect(select, withCustom)` (option values are message names; `__custom` for custom), `fillNodeSelect(select)`.
  - `addChallenges(tab, [{id, q, kind:'number'|'hex'|'id'|'idlist'|'text', answer:fn, bodynetOnly?}])`, `isCorrect(ch, input)`, `formatAnswer(ch)`, `CHALLENGES`.
  - `runSelfTest()` with a `/*@@SELFTEST@@*/` marker inside it. Selftest helpers in scope there: `check(name, cond)`, `drain()`, `click(el)`, `change(el, value)`.
- Markers created: `<!--@@TAB-FRAME@@-->`, `<!--@@TAB-SIGNALS@@-->`, `<!--@@TAB-ARB@@-->`, `<!--@@TAB-ERRORS@@-->`, `/*@@SELFTEST@@*/`.

- [ ] **Step 1: Write the headless UI smoke test**

```js id=T5-smoke create=tests/ui_smoke.mjs
// Opens can_simulator.html?selftest in headless Edge/Chrome and prints the page's own self-test log.
// Usage (from Vector_Tools/can_simulator):  node tests/ui_smoke.mjs     (set BROWSER=... to pick a browser; needs Node 22+)
import { spawn, spawnSync } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const here = path.dirname(fileURLToPath(import.meta.url));
const page = pathToFileURL(path.resolve(here, '..', 'can_simulator.html')).href + '?selftest';
const sleep = ms => new Promise(r => setTimeout(r, ms));
const WIN = process.platform === 'win32';
const DEADLINE_MS = 90000, CALL_TIMEOUT_MS = 15000;

if (typeof globalThis.WebSocket !== 'function') { console.error('This script needs Node 22+ (global WebSocket).'); process.exit(2); }
const browser = [process.env.BROWSER,
  'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe',
  'C:/Program Files/Microsoft/Edge/Application/msedge.exe',
  'C:/Program Files/Google/Chrome/Application/chrome.exe',
  '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',
  '/usr/bin/google-chrome', '/usr/bin/chromium', '/usr/bin/chromium-browser'].filter(Boolean).find(p => fs.existsSync(p));
if (!browser) { console.error('No Edge/Chrome found. Set BROWSER=/path/to/browser.'); process.exit(2); }

const profile = fs.mkdtempSync(path.join(os.tmpdir(), 'cansim-'));
let proc = null, ws = null, browserWs = null, exited = false;

function waitExit(ms) { return new Promise(res => { if (exited) return res(true); const t = setTimeout(() => res(false), ms); proc.once('exit', () => { clearTimeout(t); res(true); }); }); }
// On Windows the launched msedge.exe may hand off to another process and exit, so its pid is not enough:
// find every browser process that was started with our private profile dir.
function profilePids() {
  if (!WIN) return [];
  const ps = `Get-CimInstance Win32_Process | Where-Object { $_.ProcessId -ne $PID -and $_.CommandLine -and $_.CommandLine.Contains('${path.basename(profile)}') } | ForEach-Object { $_.ProcessId }`;
  const r = spawnSync('powershell', ['-NoProfile', '-Command', ps], { encoding: 'utf8' });
  return String(r.stdout || '').split(/\s+/).filter(x => /^\d+$/.test(x));
}
async function cleanup() {
  try { if (ws) ws.close(); } catch { /* ignore */ }
  if (browserWs) {                      // polite shutdown over the browser-level DevTools endpoint
    try { const b = new WebSocket(browserWs); await new Promise((res, rej) => { b.onopen = res; b.onerror = rej; setTimeout(rej, 2000); }); b.send(JSON.stringify({ id: 1, method: 'Browser.close' })); } catch { /* ignore */ }
    for (let i = 0; i < 15 && (WIN ? profilePids().length : !exited); i++) await sleep(200);
  }
  if (WIN) {
    for (const pid of new Set([...(proc && !exited ? [String(proc.pid)] : []), ...profilePids()])) spawnSync('taskkill', ['/PID', pid, '/T', '/F'], { stdio: 'ignore' });
    for (let i = 0; i < 15 && profilePids().length; i++) await sleep(200);
  } else if (proc && !exited) {
    try { process.kill(-proc.pid, 'SIGKILL'); } catch { try { proc.kill('SIGKILL'); } catch { /* ignore */ } }
    await waitExit(3000);
  }
  for (let i = 0; i < 10; i++) {
    try { fs.rmSync(profile, { recursive: true, force: true }); return; } catch { await sleep(300); }
  }
  console.error('warning: could not remove ' + profile);
}
async function die(msg, code = 1) { console.error(msg); await cleanup(); process.exit(code); }
const deadline = setTimeout(() => { die('UI smoke test exceeded ' + DEADLINE_MS / 1000 + ' s; aborted.'); }, DEADLINE_MS);

let log, result;
try {
  // port 0: the browser picks a free port and writes it to <profile>/DevToolsActivePort
  proc = spawn(browser, ['--headless=new', '--disable-gpu', '--no-first-run', '--no-default-browser-check',
    `--user-data-dir=${profile}`, '--remote-debugging-port=0', 'about:blank'], { stdio: 'ignore', detached: !WIN });
  proc.on('error', e => die('could not start the browser: ' + e.message));
  proc.on('exit', () => { exited = true; });

  let port = 0;
  for (let i = 0; i < 100 && !port; i++) {
    await sleep(200);
    try { port = Number(fs.readFileSync(path.join(profile, 'DevToolsActivePort'), 'utf8').split('\n')[0]); } catch { /* not up yet */ }
  }
  if (!port) throw new Error('browser did not report a DevTools port');
  let target = null;
  for (let i = 0; i < 50 && !target; i++) {
    try { target = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).find(t => t.type === 'page'); } catch { /* not up yet */ }
    if (!target) await sleep(200);
  }
  if (!target) throw new Error('browser did not expose a DevTools page');
  try { browserWs = (await (await fetch(`http://127.0.0.1:${port}/json/version`)).json()).webSocketDebuggerUrl; } catch { /* fall back to a hard kill */ }

  ws = new WebSocket(target.webSocketDebuggerUrl);
  let nextId = 0; const waiting = new Map();
  const failAll = why => { for (const w of waiting.values()) w.rej(new Error(why)); waiting.clear(); };
  ws.onmessage = ev => { const m = JSON.parse(ev.data); const w = m.id && waiting.get(m.id); if (w) { waiting.delete(m.id); w.res(m); } };
  ws.onclose = () => failAll('DevTools websocket closed');
  await new Promise((res, rej) => { ws.onopen = res; ws.onerror = () => rej(new Error('DevTools websocket error')); });
  ws.onerror = () => failAll('DevTools websocket error');
  const call = (method, params = {}) => new Promise((res, rej) => {
    const id = ++nextId;
    const t = setTimeout(() => { waiting.delete(id); rej(new Error('CDP call timed out: ' + method)); }, CALL_TIMEOUT_MS);
    waiting.set(id, { res: m => { clearTimeout(t); res(m); }, rej: e => { clearTimeout(t); rej(e); } });
    try { ws.send(JSON.stringify({ id, method, params })); } catch (e) { clearTimeout(t); waiting.delete(id); rej(e); }
  });
  const evalStr = async expression => {
    const r = await call('Runtime.evaluate', { expression, returnByValue: true });
    return (r.result && r.result.result && r.result.result.value) || '';
  };

  await call('Page.navigate', { url: page });
  for (let i = 0; i < 60 && !result; i++) {
    await sleep(250);
    result = await evalStr('document.body && document.body.dataset.selftest || ""');
  }
  log = await evalStr(`document.getElementById('selftest-log')?.textContent`);
} catch (e) {
  console.error('UI smoke test error: ' + e.message);
} finally {
  clearTimeout(deadline);
  await cleanup();
}
console.log(log || '(no self-test log: the page did not finish loading or its script crashed)');
console.log('\nUI self-test: ' + (result || 'no result'));
process.exit(result === 'pass' ? 0 : 1);
```

- [ ] **Step 2: Run it to verify it fails**

Run: `node tests/ui_smoke.mjs`
Expected: FAIL. It prints `(no self-test log: ...)` and `UI self-test: no result`, with exit code 1.

- [ ] **Step 3: Add the CSS**

```css id=T5-css insert=can_simulator.html@CSS
:root { --bg:#f6f7f9; --panel:#fff; --ink:#1d2330; --muted:#5d6676; --line:#d7dbe2; --accent:#2f6fde;
  --ok:#1f9d55; --warn:#d98e04; --bad:#d64545;
  --f-sof:#8e44ad; --f-id:#2f6fde; --f-ctl:#16a085; --f-dlc:#c0392b; --f-data:#e67e22; --f-crc:#6c7a89; --f-ack:#27ae60; --f-eof:#95a5a6; }
@media (prefers-color-scheme: dark) { :root { --bg:#14171c; --panel:#1c2027; --ink:#e6e9ef; --muted:#9aa3b2; --line:#323844; } }
* { box-sizing: border-box; }
body { margin: 0; font: 14px/1.45 system-ui, "Segoe UI", sans-serif; background: var(--bg); color: var(--ink); }
header { display: flex; gap: 10px; align-items: center; padding: 10px 16px; background: var(--panel); border-bottom: 1px solid var(--line); flex-wrap: wrap; }
header h1 { font-size: 17px; margin: 0 6px 0 0; }
.sub, .muted { color: var(--muted); }
.spacer { flex: 1; }
button, select, input { font: inherit; color: inherit; background: var(--panel); border: 1px solid var(--line); border-radius: 6px; padding: 4px 9px; }
button { cursor: pointer; }
button:hover { border-color: var(--accent); }
button:disabled { opacity: .45; cursor: default; }
button.primary { background: var(--accent); color: #fff; border-color: var(--accent); }
button.on { background: var(--warn); color: #fff; border-color: var(--warn); }
nav.tabs { display: flex; gap: 4px; padding: 10px 16px 0; flex-wrap: wrap; }
nav.tabs button { border-radius: 6px 6px 0 0; }
nav.tabs button.active { background: var(--accent); color: #fff; border-color: var(--accent); }
main { padding: 0 16px 16px; display: grid; gap: 12px; }
section.panel { background: var(--panel); border: 1px solid var(--line); border-radius: 8px; padding: 12px; }
h2 { font-size: 15px; margin: 0 0 8px; }
h3 { font-size: 14px; margin: 14px 0 6px; }
.row { display: flex; gap: 8px; align-items: center; flex-wrap: wrap; margin: 6px 0; }
.mono { font-family: Consolas, ui-monospace, monospace; }
#busview { display: flex; gap: 28px; padding: 4px 8px 0; flex-wrap: wrap; }
.ecu { border: 2px solid var(--ok); border-radius: 8px; padding: 6px 10px; min-width: 150px; }
.ecu.passive { border-color: var(--warn); }
.ecu.busoff { border-color: var(--bad); opacity: .75; }
.ecu.unplugged { border-style: dashed; opacity: .6; }
.ecu .name { font-weight: 600; }
.ecu .ctr { font-size: 12px; }
.led { display: inline-block; width: 10px; height: 10px; border-radius: 50%; background: var(--line); margin-left: 8px; }
.led.tx { background: var(--accent); }
.led.err { background: var(--bad); }
.busline { height: 10px; margin: 8px 8px 2px; border-radius: 5px; background: var(--line); transition: background .1s; }
.busline.dominant { background: var(--ink); }
.strip { display: flex; flex-wrap: wrap; gap: 2px; margin: 8px 0; }
.bit { width: 20px; height: 26px; display: flex; align-items: center; justify-content: center; font: 12px Consolas, monospace; color: #fff; border-radius: 3px; }
.bit.stuff { background-image: repeating-linear-gradient(45deg, rgba(255,255,255,.5) 0 3px, transparent 3px 6px); outline: 2px solid var(--ink); }
.bit.cursor { transform: translateY(-4px); box-shadow: 0 4px 0 var(--ink); }
.f-SOF { background: var(--f-sof); } .f-ID { background: var(--f-id); }
.f-RTR, .f-IDE, .f-r0 { background: var(--f-ctl); } .f-DLC { background: var(--f-dlc); } .f-DATA { background: var(--f-data); }
.f-CRC, .f-CRC_DEL { background: var(--f-crc); } .f-ACK, .f-ACK_DEL { background: var(--f-ack); } .f-EOF, .f-IFS { background: var(--f-eof); }
.legend span { display: inline-block; padding: 2px 7px; border-radius: 4px; color: #fff; margin: 2px; cursor: help; font-size: 12px; }
table { border-collapse: collapse; }
td, th { border: 1px solid var(--line); padding: 3px 6px; text-align: center; }
.grid td { width: 34px; height: 28px; font: 12px Consolas, monospace; }
.grid th { font-weight: 500; font-size: 12px; }
input.hex { width: 42px; text-align: center; font-family: Consolas, monospace; }
.sigrow { display: grid; grid-template-columns: 14px minmax(180px, 260px) 190px 1fr; gap: 8px; align-items: center; margin: 4px 0; }
.swatch { width: 12px; height: 12px; border-radius: 3px; }
.arb td, .arb th { font: 12px Consolas, monospace; min-width: 26px; }
.arb th:first-child { text-align: left; white-space: nowrap; }
.arb td.lost { background: var(--bad); color: #fff; }
.arb td.off { color: var(--muted); opacity: .45; }
.arb .stuffcol { outline: 1px dashed var(--muted); }
#trace { max-height: 280px; overflow: auto; }
#trace table { width: 100%; font: 12px Consolas, monospace; }
#trace td, #trace th { text-align: left; }
#trace tr.err td { color: var(--bad); }
#trace tr.state td { color: var(--warn); }
#trace tr.sig td { color: var(--muted); border-top: none; }
#explain { border-left: 4px solid var(--accent); font-size: 15px; }
#explain.msg-err { border-left-color: var(--bad); }
.msg-err { color: var(--bad); }
.bad-input { border-color: var(--bad) !important; outline: 1px solid var(--bad); }
.chal { border-top: 1px solid var(--line); padding-top: 6px; margin-top: 6px; }
.chal.done .q::before { content: "✔ "; color: var(--ok); }
canvas { width: 100%; height: 180px; background: var(--bg); border-radius: 6px; }
.hidden { display: none !important; }
```

- [ ] **Step 4: Add the page body**

```html id=T5-body insert=can_simulator.html@BODY
<header>
  <h1>CAN Simulator</h1>
  <span class="sub" id="netinfo">BodyNet · 500 kbit/s</span>
  <span class="spacer"></span>
  <label class="row">Speed
    <select id="tickSel"><option value="400">slow</option><option value="150" selected>normal</option><option value="40">fast</option></select>
  </label>
  <button id="cyclicBtn" title="Send the DBC's periodic messages at their cycle times (20x slowed down)">Cyclic: off</button>
  <button id="pauseBtn">Pause bus</button>
  <input type="file" id="dbcFile" accept=".dbc" class="hidden">
  <button id="loadBtn" title="Load your own .dbc file (e.g. week01 my_work/BodyNet.dbc)">Load .dbc</button>
  <button id="resetBtn" title="Clear counters, queues and the trace">Reset</button>
</header>
<nav class="tabs" id="tabs">
  <button data-tab="frame" class="active">1 · Frame anatomy</button>
  <button data-tab="signals">2 · Signals</button>
  <button data-tab="arb">3 · Arbitration</button>
  <button data-tab="errors">4 · Errors &amp; bus-off</button>
</nav>
<main>
  <section class="panel">
    <div id="busview"></div>
    <div class="busline" id="busline" title="Bus level: light = recessive (1), dark = dominant (0)"></div>
  </section>
  <section class="panel" id="tab-frame">
<!--@@TAB-FRAME@@-->
  </section>
  <section class="panel hidden" id="tab-signals">
<!--@@TAB-SIGNALS@@-->
  </section>
  <section class="panel hidden" id="tab-arb">
<!--@@TAB-ARB@@-->
  </section>
  <section class="panel hidden" id="tab-errors">
<!--@@TAB-ERRORS@@-->
  </section>
  <section class="panel msg-err hidden" id="dbcNotice"></section>
  <section class="panel" id="explain">Pick a tab and press a button. This box explains what just happened on the bus.</section>
  <section class="panel">
    <div class="row"><h2 style="margin:0">Trace</h2>
      <span class="muted">like CANalyzer's Trace window · click a frame to see its decoded signals</span>
      <span class="spacer"></span><button id="traceClear">Clear</button></div>
    <div id="trace"><table>
      <thead><tr><th>Time (ms)</th><th>ID</th><th>Name</th><th>Tx</th><th>DLC</th><th>Data</th><th>Event</th></tr></thead>
      <tbody id="traceBody"></tbody>
    </table></div>
  </section>
</main>
```

- [ ] **Step 5: Add the UI shell code**

```js id=T5-shell insert=can_simulator.html@UI
  // ================= UI shell =================
  window.__errors = [];
  window.addEventListener('error', function (e) { window.__errors.push(String(e.message)); });
  var C = CanCore;
  function $(id) { return document.getElementById(id); }
  function h(tag, props, kids) {
    var e = document.createElement(tag);
    Object.keys(props || {}).forEach(function (k) {
      var v = props[k];
      if (k === 'class') e.className = v;
      else if (k === 'text') e.textContent = v;
      else if (k.slice(0, 2) === 'on') e.addEventListener(k.slice(2), v);
      else e.setAttribute(k, v);
    });
    (kids || []).forEach(function (c) { if (c != null) e.appendChild(typeof c === 'string' ? document.createTextNode(c) : c); });
    return e;
  }
  function hex(n, w) { return n.toString(16).toUpperCase().padStart(w || 2, '0'); }
  function idStr(id) { return '0x' + hex(id, 3); }
  function bytesStr(b) { return Array.from(b).map(function (x) { return hex(x); }).join(' '); }
  function fmt(v) { return String(+Number(v).toFixed(6)); }

  var S = { net: null, netLabel: 'BodyNet', bus: null, values: {}, muxSel: {}, paused: false, cyclic: false,
    tickMs: 150, slowdown: 20, simMs: 0, nextDue: {}, history: [] };
  var hooks = { network: [], events: [], tick: [] };
  var COLORS = ['#2f6fde', '#e67e22', '#16a085', '#8e44ad', '#c0392b', '#27ae60', '#d35400', '#34495e', '#f39c12', '#7f8c8d'];
  var STATE_TEXT = { active: 'error-active', passive: 'error-passive', busoff: 'bus-off' };
  var STATE_MEANING = {
    active: 'normal operation. On an error it sends an active error flag (6 dominant bits).',
    passive: 'it still communicates, but it may only send passive error flags (6 recessive bits) and must wait 8 extra bit times before retrying.',
    busoff: 'it has switched itself off the bus to protect the others. It stays silent until it is recovered (128 × 11 = ' + C.bus.RECOVERY_BITS + ' recessive bits): press Recover in tab 4.'
  };
  var ERR_NAME = { bit: 'Bit error', stuff: 'Stuff error', crc: 'CRC error', form: 'Form error', ack: 'ACK error' };
  var STEPS_PER_TICK = 3;

  function msgById(id) { return S.net.messages.find(function (m) { return m.id === id; }) || null; }
  function msgByName(n) { return S.net.messages.find(function (m) { return m.name === n; }) || null; }
  function isBodyNet() { return S.netLabel === 'BodyNet'; }
  function nodeFor(name) { return S.net.nodes.indexOf(name) >= 0 ? name : S.net.nodes[0]; }

  function initValues() {
    S.values = {}; S.muxSel = {};
    S.net.messages.forEach(function (m) {
      var v = {};
      m.signals.forEach(function (s) { v[s.name] = C.codec.rawToPhys(s, 0); });
      S.values[m.name] = v;
      var pages = C.codec.muxPages(m);
      if (C.codec.muxSignal(m)) S.muxSel[m.name] = pages.length ? pages[0] : 0;
    });
  }
  function frameFor(m, muxPage) {
    var page = muxPage === undefined ? S.muxSel[m.name] : muxPage;
    return { id: m.id, dlc: m.dlc, data: Array.from(C.codec.encode(m, S.values[m.name], page)), name: m.name };
  }
  function sendFrame(node, frame) { S.bus.send(nodeFor(node), frame); }
  function sendMsg(m, node) { sendFrame(node || m.sender, frameFor(m)); }

  function applyNetwork(net, label) {
    S.net = net; S.netLabel = label;
    initValues(); resetBus();
    $('netinfo').textContent = label + ' · ' + net.nodes.length + ' ECUs · ' + net.messages.length + ' messages · 500 kbit/s · classic CAN, 11-bit IDs';
    hooks.network.forEach(function (f) { f(); });
    renderChallenges();
  }
  // All-or-nothing: parse first (a DbcError changes nothing); if anything fails after that, restore the snapshot.
  function loadNetwork(text, label) {
    var net = C.dbc.parse(text);
    if (!net.nodes.length) throw new Error('the DBC defines no ECUs (BU_).');
    var snap = { net: S.net, netLabel: S.netLabel, bus: S.bus, values: S.values, muxSel: S.muxSel,
      simMs: S.simMs, nextDue: S.nextDue, history: S.history };
    try {
      applyNetwork(net, label);
    } catch (e) {
      Object.keys(snap).forEach(function (k) { S[k] = snap[k]; });
      // restore the views of the old network; every step is guarded so one failing hook cannot block the rest
      [function () { $('netinfo').textContent = S.netLabel + ' · ' + S.net.nodes.length + ' ECUs · ' + S.net.messages.length + ' messages · 500 kbit/s · classic CAN, 11-bit IDs'; },
        renderBusView,
        function () { hooks.network.forEach(function (f) { try { f(); } catch (e3) { console.error(e3); } }); },
        renderChallenges
      ].forEach(function (step) { try { step(); } catch (e2) { console.error('restoring the previous network failed', e2); } });
      throw e;
    }
    return net;
  }
  function loadDbcText(text, label) {
    var notice = $('dbcNotice');
    try {
      var net = loadNetwork(text, label);
      notice.textContent = ''; notice.classList.add('hidden');
      setExplain('Loaded ' + label + ': ' + net.nodes.length + ' ECUs, ' + net.messages.length + ' messages.' +
        (net.warnings.length ? ' Warnings: ' + net.warnings.join('; ') : ''));
      return true;
    } catch (e) {
      var msg = 'Could not load ' + label + ': ' + e.message + '. The previous network is still loaded.';
      notice.textContent = msg; notice.classList.remove('hidden');
      setExplain(msg, true);
      return false;
    }
  }
  function resetBus() {
    S.bus = C.bus.create(S.net.nodes); S.simMs = 0; S.nextDue = {}; S.history = [];
    $('traceBody').innerHTML = '';
    renderBusView();
    hooks.events.forEach(function (f) { f([]); });
  }

  function renderBusView() {
    var box = $('busview'); box.innerHTML = '';
    S.net.nodes.forEach(function (name) {
      var n = S.bus.nodes[name];
      box.appendChild(h('div', { class: 'ecu ' + n.state + (n.connected ? '' : ' unplugged'), id: 'ecu-' + name }, [
        h('div', { class: 'name' }, [name, h('span', { class: 'led', id: 'led-' + name, title: 'blue = sending, red = error' })]),
        h('div', { class: 'ctr mono', text: 'TEC ' + n.tec + ' · REC ' + n.rec }),
        h('div', { class: 'ctr', text: STATE_TEXT[n.state] + (n.connected ? '' : ' · unplugged') + (n.faulty ? ' · faulty' : '') })
      ]));
    });
  }
  function flash(name, cls) {
    var led = $('led-' + name); if (!led) return;
    led.classList.add(cls);
    setTimeout(function () { led.classList.remove(cls); }, 350);
  }
  function busPulse() {
    var b = $('busline'); b.classList.add('dominant');
    setTimeout(function () { b.classList.remove('dominant'); }, 120);
  }

  function ms(t) { return (t / 1000).toFixed(3); }
  function traceRow(cells, cls, onclick) {
    var tr = h('tr', { class: cls || '' }, cells.map(function (c) { return h('td', { text: c }); }));
    if (onclick) { tr.style.cursor = 'pointer'; tr.addEventListener('click', onclick); }
    var body = $('traceBody'); body.appendChild(tr);
    while (body.children.length > 400) body.removeChild(body.firstChild);
    var wrap = $('trace'); wrap.scrollTop = wrap.scrollHeight;
    return tr;
  }
  function toggleDecoded(tr, f, m) {
    var next = tr.nextSibling;
    if (next && next.classList.contains('sig')) {
      while (next && next.classList.contains('sig')) { var after = next.nextSibling; next.remove(); next = after; }
      return;
    }
    var dec = C.codec.decode(m, f.data), at = tr;
    Object.keys(dec).forEach(function (k) {
      var s = m.signals.find(function (x) { return x.name === k; }), d = dec[k];
      var row = h('tr', { class: 'sig' }, [h('td'), h('td'), h('td', { text: '  ' + k, colspan: '3' }),
        h('td', { text: fmt(d.phys) + (s.unit ? ' ' + s.unit : '') + (d.label ? ' "' + d.label + '"' : '') }), h('td', { text: 'raw ' + d.raw })]);
      at.parentNode.insertBefore(row, at.nextSibling); at = row;
    });
  }
  function traceEvent(ev) {
    if (ev.type === 'frameOk') {
      var f = ev.frame, m = msgById(f.id);
      var tr = traceRow([ms(ev.t), idStr(f.id), m ? m.name : (f.name || '-'), ev.node, String(f.dlc), bytesStr(f.data),
        'Rx: ' + ev.receivers.join(', ')], '', m ? function () { toggleDecoded(tr, f, m); } : null);
    } else if (ev.type === 'errorDetected') {
      traceRow([ms(ev.t), idStr(ev.frame.id), 'ERROR FRAME', ev.nodes.join('+'), '', '',
        ERR_NAME[ev.kind] + ' at bit ' + ev.position + ' (' + ev.field + '), ' + ev.flag + ' error flag' +
        (ev.survivors ? ': does not disturb the bus, ' + framesOf(ev.survivors, '+') + (ev.survivors.length > 1 ? ' continue' : ' continues') : '')], 'err');
    } else if (ev.type === 'arbLost') {
      traceRow([ms(ev.t), idStr(ev.id), '', ev.node, '', '', 'lost arbitration at bit ' + ev.bitIndex + ' to ' + ev.winner], 'state');
    } else if (ev.type === 'stateChange') {
      traceRow([ms(ev.t), '', '', ev.node, '', '', STATE_TEXT[ev.from] + ' → ' + STATE_TEXT[ev.to]], 'state');
    }
  }

  function framesOf(names, sep) { return (names.length > 1 ? 'the frames of ' : 'the frame of ') + names.join(sep || ' and '); }
  function frameName(f) { var m = msgById(f.id); return m ? m.name : (f.name || 'frame'); }
  function explainError(ev) {
    var who = ev.nodes.join(' and ');
    switch (ev.kind) {
      case 'bit':
        if (ev.survivors) return who + ' and ' + ev.survivors.join(' and ') + ' sent ID ' + idStr(ev.frame.id) +
          ' with different data, and ' + (ev.nodes.length + ev.survivors.length > 2 ? 'none of them' : 'neither') + ' lost arbitration. At bit ' + ev.position + ' ' + who +
          ' sent 1 but read 0: a bit error. Each ID must have exactly one sender!';
        return ev.clash
        ? who + (ev.nodes.length > 2 ? ' all' : ' both') + ' sent ID ' + idStr(ev.frame.id) + ' with different data. ' +
          (ev.nodes.length > 2 ? 'All' : 'Both') + ' won arbitration, then at bit ' + ev.position +
          ' one sent 1 but read 0: a bit error. Each ID must have exactly one sender!'
        : 'Bit error at bit ' + ev.position + ' (' + ev.field + '): ' + who + ' sent one level but read the other back from the bus.';
      case 'stuff': return 'Stuff error at bit ' + ev.position + ': receivers saw 6 equal bits in a row, which bit stuffing makes impossible in a good frame.';
      case 'crc': return 'CRC error: receivers recomputed the 15-bit CRC of ' + frameName(ev.frame) + ' and it did not match, so they sent an error frame after the ACK delimiter.';
      case 'form': return 'Form error at the ' + ev.field + ': a bit that must always be 1 (recessive) was 0.';
      case 'ack': return ev.receivers.length
        ? 'ACK error (simulated fault): ' + ev.receivers.join(' and ') + ' did not acknowledge, so nobody pulled the ACK slot to 0 and ' +
          who + ' sees an ACK error. ' + (ev.flag === 'passive'
            ? 'Its error flag is passive (recessive), so the receivers see only recessive bits and notice no error.'
            : 'Its error flag also counts as an error for the receivers.')
        : 'ACK error: nobody pulled the ACK slot to 0, so ' + who + ' knows no one received the frame (no other ECU is connected or listening).';
    }
    return '';
  }
  function explainEvent(ev, all) {
    switch (ev.type) {
      case 'frameOk': return ev.node + ' sent ' + frameName(ev.frame) + ' (' + idStr(ev.frame.id) + ') successfully: ' +
        ev.receivers.join(' and ') + ' checked it and pulled the ACK slot to 0. A good frame lowers the sender\'s TEC by 1 and each receiver\'s REC by 1 (never below 0; a receiver above 127 drops straight to 119).';
      case 'arbLost': return ev.node + ' lost arbitration to ' + ev.winner + ' at bit ' + ev.bitIndex +
        ': it sent 1 (recessive) but read 0 (dominant), so it stopped sending and will retry when the bus is free.';
      case 'errorDetected':
        var who = ev.nodes.join(' and '), many = ev.nodes.length > 1;
        if (ev.survivors) {
          var won = framesOf(ev.survivors), plural = ev.survivors.length > 1;
          var later = (all || []).some(function (e) { return e.type === 'errorDetected' && e.clash && !e.survivors; });   // a later active flag
          return explainError(ev) + ' ' + who + (many ? ' are' : ' is') + ' error-passive, so ' + (many ? 'their' : 'its') +
            ' error flag is 6 recessive bits that do not disturb the bus: ' + won +
            (later ? (plural ? ' are' : ' is') + ' not stopped by this flag, but see the next error. ' : (plural ? ' continue. ' : ' continues. ')) +
            'Only ' + who + ' TEC +8 (the receivers saw no error); ' + who + (many ? ' keep their frames' : ' keeps its frame') +
            ' queued and ' + (many ? 'retry' : 'retries') + (later ? ' once the bus is free again.' : ' after ' + won + '.');
        }
        return explainError(ev) + (ev.clash
          ? ' The active error flag (6 dominant bits) destroys the frame for everyone, and ' + who + ' will retry after the error frame. '
          : ' The frame is destroyed for everyone and ' + who + ' will retry. ') +
          (ev.tecUnchanged ? 'Special rule: an error-passive sender with an ACK error keeps its TEC' +
            (ev.receivers.length ? ' (its passive flag is recessive, so the receivers see only recessive bits and notice no error).' : ', so a lonely ECU never goes bus-off.')
            : (ev.nodes.length > 1 ? 'Each sender TEC +8' : 'Sender TEC +8') + (ev.receivers.length ? ', receivers REC +1.' : '.'));
      case 'stateChange': return ev.recovered
        ? ev.node + ' recovered from bus-off after 128 × 11 = ' + C.bus.RECOVERY_BITS + ' recessive bits: TEC and REC are back to 0.'
        : ev.node + ' is now ' + STATE_TEXT[ev.to].toUpperCase() + ': ' + STATE_MEANING[ev.to];
    }
    return null;
  }
  function setExplain(text, isError) {
    var e = $('explain'); e.textContent = text; e.classList.toggle('msg-err', !!isError);
  }
  function processEvents(evs) {
    if (!evs.length) return;
    evs.forEach(traceEvent);
    renderBusView();
    evs.forEach(function (ev) {
      if (ev.type === 'frameOk') flash(ev.node, 'tx');
      if (ev.type === 'errorDetected') ev.nodes.forEach(function (n) { flash(n, 'err'); });
    });
    var parts = evs.map(function (ev) { return explainEvent(ev, evs); }).filter(Boolean);
    if (parts.length) setExplain(parts.slice(-3).join(' '));
    var snap = {};
    S.net.nodes.forEach(function (n) { snap[n] = { tec: S.bus.nodes[n].tec, rec: S.bus.nodes[n].rec }; });
    S.history.push(snap);
    if (S.history.length > 150) S.history.shift();
    busPulse();
    hooks.events.forEach(function (f) { f(evs); });
  }

  // ----- runner: one tick = tickMs of real time = tickMs/slowdown ms of bus time -----
  function tickBody() {
    S.simMs += S.tickMs / S.slowdown;
    hooks.tick.forEach(function (f) { f(); });
    S.bus.advanceTo(S.simMs * 1000);
    var evs = [];
    for (var i = 0; i < STEPS_PER_TICK; i++) {
      var e = S.bus.step();
      if (!e.length) break;
      evs = evs.concat(e);
    }
    if (S.bus.time / 1000 > S.simMs) S.simMs = S.bus.time / 1000;
    processEvents(evs);
  }
  function safeTick() {
    try { tickBody(); }
    catch (e) {
      console.error(e);
      setExplain('Simulator error: ' + (e && e.message || e) + ' (the bus keeps running).', true);
    }
  }
  function loop() {
    setTimeout(loop, S.tickMs);
    if (!S.paused) safeTick();
  }
  function setCyclic(on) {
    S.cyclic = on;
    var b = $('cyclicBtn'); b.textContent = 'Cyclic: ' + (on ? 'on' : 'off'); b.classList.toggle('on', on);
    if (on) S.nextDue = {};
  }
  function showTab(name) {
    document.querySelectorAll('#tabs button').forEach(function (b) { b.classList.toggle('active', b.dataset.tab === name); });
    ['frame', 'signals', 'arb', 'errors'].forEach(function (t) { $('tab-' + t).classList.toggle('hidden', t !== name); });
  }
  function fillMsgSelect(sel, withCustom) {
    var keep = sel.value; sel.innerHTML = '';
    S.net.messages.forEach(function (m) {
      sel.appendChild(h('option', { value: m.name, text: idStr(m.id) + '  ' + m.name + ' (' + m.sender + ')' }));
    });
    if (withCustom) sel.appendChild(h('option', { value: '__custom', text: 'Custom frame…' }));
    if (Array.prototype.some.call(sel.options, function (o) { return o.value === keep; })) sel.value = keep;
  }
  function fillNodeSelect(sel) {
    var keep = sel.value; sel.innerHTML = '';
    S.net.nodes.forEach(function (n) { sel.appendChild(h('option', { value: n, text: n })); });
    if (S.net.nodes.indexOf(keep) >= 0) sel.value = keep;
  }

  // ----- header controls -----
  $('tickSel').addEventListener('change', function () { S.tickMs = Number(this.value); });
  $('cyclicBtn').addEventListener('click', function () {
    setCyclic(!S.cyclic);
    setExplain(S.cyclic ? 'Cyclic mode on: every ECU now sends its periodic messages at their DBC cycle times (' + S.slowdown + 'x slowed down). Watch the Trace fill up like a real car network.'
      : 'Cyclic mode off: only the frames you send appear on the bus.');
  });
  $('pauseBtn').addEventListener('click', function () {
    S.paused = !S.paused; this.textContent = S.paused ? 'Resume bus' : 'Pause bus';
  });
  $('loadBtn').addEventListener('click', function () { $('dbcFile').click(); });
  $('dbcFile').addEventListener('change', function () {
    var f = this.files[0]; this.value = '';
    if (f) f.text().then(function (txt) { loadDbcText(txt, f.name); });
  });
  $('resetBtn').addEventListener('click', function () {
    resetBus(); hooks.network.forEach(function (f) { f(); });
    setExplain('Bus reset: all counters are 0, queues are empty and the trace is cleared.');
  });
  $('traceClear').addEventListener('click', function () { $('traceBody').innerHTML = ''; });
  document.querySelectorAll('#tabs button').forEach(function (b) {
    b.addEventListener('click', function () { showTab(b.dataset.tab); });
  });

  // ----- challenges engine -----
  var CHALLENGES = { frame: [], signals: [], arb: [], errors: [] };
  var STORE_KEY = 'canSim.done.v1', done = {}, storeOk = true;
  try { done = JSON.parse(localStorage.getItem(STORE_KEY) || '{}'); } catch (e) { storeOk = false; }
  if (!done || typeof done !== 'object') done = {};                  // a saved null or number must not break start-up
  function saveDone() {
    if (!storeOk) return;
    try { localStorage.setItem(STORE_KEY, JSON.stringify(done)); } catch (e) { storeOk = false; }
  }
  function addChallenges(tab, list) { CHALLENGES[tab] = CHALLENGES[tab].concat(list); }
  function hexNorm(s) {
    return String(s).toUpperCase().replace(/0X/g, ' ').split(/[^0-9A-F]+/).filter(Boolean)
      .map(function (t) { return t.length % 2 ? '0' + t : t; }).join('');
  }
  function idNorm(s) {
    return String(s).split(/[\s,;>]+/).filter(Boolean).map(function (t) { return parseInt(t.replace(/^0x/i, ''), 16); }).join(',');
  }
  function isCorrect(ch, input) {
    var ans = ch.answer(), s = String(input).trim();
    if (!s) return false;
    switch (ch.kind) {
      case 'number': var v = parseFloat(s.replace(',', '.')); return isFinite(v) && Math.abs(v - ans) <= 0.01;
      case 'hex': return hexNorm(s) === hexNorm(ans);
      case 'id': return parseInt(s.replace(/^0x/i, ''), 16) === ans;
      case 'idlist': return idNorm(s) === ans.join(',');
      default: return [].concat(ans).some(function (a) { return String(a).toLowerCase() === s.toLowerCase(); });
    }
  }
  function formatAnswer(ch) {
    var ans = ch.answer();
    switch (ch.kind) {
      case 'number': return fmt(ans);
      case 'id': return idStr(ans);
      case 'idlist': return ans.map(idStr).join(' ');
      case 'text': return String([].concat(ans)[0]);
      default: return String(ans);
    }
  }
  function renderChallenges() {
    document.querySelectorAll('.chals').forEach(function (box) {
      var list = CHALLENGES[box.dataset.tab].filter(function (c) { return !c.bodynetOnly || isBodyNet(); });
      box.innerHTML = '';
      if (!list.length) return;
      box.appendChild(h('h3', { text: 'Challenges' + (storeOk ? '' : ' (this browser cannot save your progress)') }));
      list.forEach(function (c) {
        var fb = h('span'), inp = h('input', { size: '22', placeholder: 'your answer' });
        var item = h('div', { class: 'chal' + (done[c.id] ? ' done' : '') }, [h('div', { class: 'q', text: c.q })]);
        item.appendChild(h('div', { class: 'row' }, [inp,
          h('button', { text: 'Check', onclick: function () {
            if (isCorrect(c, inp.value)) { fb.textContent = 'Correct!'; fb.className = ''; done[c.id] = true; saveDone(); item.classList.add('done'); }
            else { fb.textContent = 'Not yet: try it in the simulator above.'; fb.className = 'msg-err'; }
          } }),
          h('button', { text: 'Show answer', onclick: function () { fb.textContent = 'Answer: ' + formatAnswer(c); fb.className = 'muted'; } }),
          fb]));
        box.appendChild(item);
      });
    });
  }

  // ----- built-in self-test, run with can_simulator.html?selftest (see tests/ui_smoke.mjs) -----
  function runSelfTest() {
    var log = [], fails = 0;
    function check(name, cond) { log.push((cond ? 'ok   ' : 'FAIL ') + name); if (!cond) fails++; }
    function drain() { processEvents(S.bus.runUntilIdle(300)); }
    function click(el) { el.click(); }
    function change(el, v) {
      el.value = v;
      el.dispatchEvent(new Event('input', { bubbles: true }));
      el.dispatchEvent(new Event('change', { bubbles: true }));
    }
    S.paused = true;
    try {
      check('BodyNet loaded (3 ECUs, 6 messages)', S.net.nodes.length === 3 && S.net.messages.length === 6);
      check('bus view shows 3 ECUs', $('busview').children.length === 3);
      ['signals', 'arb', 'errors', 'frame'].forEach(function (t) {
        showTab(t); check('tab ' + t + ' shows', !$('tab-' + t).classList.contains('hidden'));
      });
      /*@@SELFTEST@@*/
      resetBus();
      Object.keys(CHALLENGES).forEach(function (tab) {
        CHALLENGES[tab].forEach(function (c) { check('challenge ' + c.id + ' accepts its own answer (' + formatAnswer(c) + ')', isCorrect(c, formatAnswer(c))); });
      });
      check('broken DBC is rejected and BodyNet kept', loadDbcText('BO_ 1 X: 99 A', 'broken.dbc') === false && S.netLabel === 'BodyNet');
      check('explanation shows the DBC error', /Could not load/.test($('explain').textContent));
      check('BodyNet reloads', loadDbcText(C.dbc.BODYNET_DBC, 'BodyNet') === true);
      // broken DBC keeps a persistent notice, with the line number
      check('broken DBC returns false', loadDbcText('BO_ 1 X: 99 A', 'broken.dbc') === false);
      check('DBC notice is visible and names the line', !$('dbcNotice').classList.contains('hidden') && /line 1/.test($('dbcNotice').textContent));
      check('old network untouched after a parse error', S.netLabel === 'BodyNet' && S.net.messages.length === 6);
      // a failure after parsing is rolled back
      var oldNet = S.net, boom = function () { throw new Error('boom'); };
      hooks.network.push(boom);
      var okLoad = loadDbcText('BU_: A\nBO_ 100 Ok: 1 A\n SG_ S : 0|8@1+ (1,0) [0|255] "" A\n', 'other.dbc');
      hooks.network.splice(hooks.network.indexOf(boom), 1);
      check('failed load after parse returns false', okLoad === false);
      check('failed load is rolled back', S.net === oldNet && S.netLabel === 'BodyNet' && $('busview').children.length === 3);
      check('successful reload hides the notice', loadDbcText(C.dbc.BODYNET_DBC, 'BodyNet') === true && $('dbcNotice').classList.contains('hidden'));
      // the runner survives an exception
      var thrower = function () { throw new Error('tick boom'); }, escaped = false;
      hooks.tick.push(thrower);
      var origErr = console.error; console.error = function () {};
      try { safeTick(); } catch (e) { escaped = true; }
      console.error = origErr;
      hooks.tick.splice(hooks.tick.indexOf(thrower), 1);
      check('runner survives a throwing tick hook', !escaped && /Simulator error/.test($('explain').textContent));
    } catch (e) {
      fails++; log.push('FAIL exception: ' + (e && e.stack || e));
    }
    window.__errors.forEach(function (m) { fails++; log.push('FAIL window error: ' + m); });
    document.body.appendChild(h('pre', { id: 'selftest-log', text: log.join('\n') }));
    document.body.dataset.selftest = fails ? 'fail' : 'pass';
    S.paused = false;
  }
```

- [ ] **Step 6: Add the start-up code**

```js id=T5-init insert=can_simulator.html@UI-INIT
  // ================= start =================
  loadNetwork(C.dbc.BODYNET_DBC, 'BodyNet');
  showTab('frame');
  if (/[?&]selftest\b/.test(location.search)) runSelfTest();
  loop();
```

- [ ] **Step 7: Run the UI smoke test and the core tests**

Run: `node tests/ui_smoke.mjs && node tests/run_tests.mjs`
Expected: the smoke log has 16 `ok` lines (BodyNet loaded, bus view, 4 tabs, broken DBC, explanation, reload, DBC notice, rollback after a failed load, runner survives a throwing tick) and `UI self-test: pass`. Then `41 passed, 0 failed`.

- [ ] **Step 8: Commit**

```bash
cd /d/Embedded && git add Vector_Tools/can_simulator/can_simulator.html Vector_Tools/can_simulator/tests/ui_smoke.mjs && git commit -m "feat(can-sim): khung giao dien, trace, giai thich, nap DBC, self-test

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 6: Tab 1 · Frame anatomy

**Files:**
- Modify: `can_simulator.html` (at `@@SELFTEST@@`, `@@TAB-FRAME@@`, `@@UI@@`)

**Interfaces:**
- Consumes: shell helpers from Task 5, and `C.frame.build`, `C.frame.FIELD_ORDER`.
- Produces: `F = { built, cursor, timer }`, `FIELD_INFO`, `previewFrame()`. These are used only by this tab and the self-test.

- [ ] **Step 1: Write the failing self-test section**

```js id=T6-selftest insert=can_simulator.html@SELFTEST
      // --- Tab 1: frame anatomy ---
      resetBus(); showTab('frame');
      change($('f-msg'), 'BCM_Status'); click($('f-send'));
      check('frame strip shows every bit of BCM_Status', $('f-strip').children.length === C.frame.build(frameFor(msgByName('BCM_Status'))).bits.length);
      check('stats line shows stuff bits and microseconds', /stuff bits/.test($('f-stats').textContent) && /µs/.test($('f-stats').textContent));
      click($('f-step')); click($('f-step'));
      check('Step moves the cursor to bit 1 (an ID bit)', F.cursor === 1 && /^ID/.test($('f-field').textContent));
      drain();
      check('trace shows BCM_Status', /BCM_Status/.test($('traceBody').textContent));
      change($('f-msg'), '__custom'); change($('f-id'), '800'); click($('f-send'));
      check('custom ID 0x800 is rejected', $('f-id').classList.contains('bad-input'));
      change($('f-id'), '123'); change($('f-dlc'), '2'); change($('f-data'), '01 02'); click($('f-send'));
      check('valid custom frame is accepted', !$('f-id').classList.contains('bad-input') && F.built.id === 0x123);
      drain();
      check('legend lists all 13 fields', $('f-legend').children.length === 13);
```

- [ ] **Step 2: Run to verify it fails**

Run: `node tests/ui_smoke.mjs`
Expected: `FAIL exception: ...`, because `f-msg` does not exist yet (`Cannot set properties of null`). Then `UI self-test: fail`.

- [ ] **Step 3: Add the tab markup**

```html id=T6-body insert=can_simulator.html@TAB-FRAME
    <h2>1 · Frame anatomy</h2>
    <p class="muted">A CAN data frame is a sequence of bits: each block below is one bit (0 = dominant, 1 = recessive).
      Hover a field name to see what it is for. <b>Hatched</b> bits are stuff bits: after 5 equal bits the sender adds one
      opposite bit so the receivers' clocks stay in sync. Receivers remove them again.</p>
    <div class="row">
      <label>Message <select id="f-msg"></select></label>
      <span id="f-custom" class="row hidden">ID 0x<input id="f-id" size="4" value="123">
        DLC <input id="f-dlc" size="2" value="2"> Data (hex) <input id="f-data" size="24" value="01 02"></span>
      <label>Sent by <select id="f-node"></select></label>
      <button id="f-send" class="primary">Send</button>
    </div>
    <div class="legend" id="f-legend"></div>
    <div class="row"><button id="f-start">⏮ Start</button><button id="f-play">▶ Play</button><button id="f-step">Step ›</button>
      <span class="muted" id="f-pos"></span></div>
    <div class="strip" id="f-strip"></div>
    <p id="f-stats" class="mono"></p>
    <p id="f-field"></p>
    <div class="chals" data-tab="frame"></div>
```

- [ ] **Step 4: Add the tab code and challenges**

```js id=T6-code insert=can_simulator.html@UI
  // ================= Tab 1: frame anatomy =================
  var FIELD_INFO = {
    SOF: 'Start of frame: one dominant (0) bit. Every node synchronises on it.',
    ID: 'Identifier, 11 bits, most significant bit first. It names the message AND sets its priority: lower ID = higher priority.',
    RTR: 'Remote transmission request: 0 means a normal data frame.',
    IDE: 'Identifier extension: 0 means a standard 11-bit ID.',
    r0: 'Reserved bit, always sent as 0.',
    DLC: 'Data length code: how many data bytes follow (0..8).',
    DATA: 'The payload, 0..8 bytes, each byte most significant bit first. The DBC signals live here.',
    CRC: '15-bit checksum over SOF..DATA. Every receiver recomputes it to detect corrupted bits.',
    CRC_DEL: 'CRC delimiter: always recessive (1).',
    ACK: 'ACK slot: the sender transmits 1; every receiver that got the frame correctly overwrites it with 0.',
    ACK_DEL: 'ACK delimiter: always 1.',
    EOF: 'End of frame: 7 recessive bits. No stuffing here.',
    IFS: 'Interframe space: 3 recessive bits before the next frame may start.'
  };
  var F = { built: null, cursor: -1, timer: null };

  function frameFromInputs() {
    var sel = $('f-msg').value;
    if (sel !== '__custom') return frameFor(msgByName(sel));
    var ok = true;
    function bad(id, cond) { $(id).classList.toggle('bad-input', cond); if (cond) ok = false; }
    var idTxt = $('f-id').value.trim(), dataTxt = $('f-data').value.trim();
    var id = parseInt(idTxt.replace(/^0x/i, ''), 16), dlc = Number($('f-dlc').value);
    var data = dataTxt === '' ? [] : dataTxt.split(/[\s,]+/).map(function (x) { return /^[0-9a-f]{1,2}$/i.test(x) ? parseInt(x, 16) : NaN; });
    bad('f-id', !/^(0x)?[0-9a-f]{1,3}$/i.test(idTxt) || !(id <= 0x7FF));
    bad('f-dlc', !(Number.isInteger(dlc) && dlc >= 0 && dlc <= 8));
    bad('f-data', data.some(isNaN) || data.length !== dlc);
    if (!ok) { setExplain('Fix the red fields: ID is hex 000–7FF, DLC is 0–8, and Data needs exactly DLC bytes in hex (e.g. 01 02).', true); return null; }
    return { id: id, dlc: dlc, data: data, name: 'custom ' + idStr(id) };
  }
  function renderLegend() {
    var l = $('f-legend'); l.innerHTML = '';
    C.frame.FIELD_ORDER.forEach(function (f) { l.appendChild(h('span', { class: 'f-' + f, title: FIELD_INFO[f], text: f })); });
  }
  function renderStrip() {
    var strip = $('f-strip'); strip.innerHTML = '';
    if (!F.built) return;
    F.built.bits.forEach(function (b, i) {
      strip.appendChild(h('div', {
        class: 'bit f-' + b.field + (b.isStuff ? ' stuff' : '') + (i === F.cursor ? ' cursor' : ''),
        title: 'bit ' + i + ': ' + b.field + (b.isStuff ? ' (stuff bit)' : '') + ' = ' + b.value, text: String(b.value)
      }));
    });
    var s = F.built.stats, m = msgById(F.built.id);
    var load = m && m.cycleMs ? ' · sent every ' + m.cycleMs + ' ms it uses ' + (s.durationUs / (m.cycleMs * 10)).toFixed(2) + ' % of the bus' : '';
    $('f-stats').textContent = 'ID ' + idStr(F.built.id) + ' · DLC ' + F.built.dlc + ' · CRC 0x' + hex(F.built.crc, 4) + ' · ' +
      s.totalBits + ' bits on the wire, of which ' + s.stuffBits + ' stuff bits · ' + s.durationUs + ' µs at 500 kbit/s' + load;
    showCursorInfo();
  }
  function showCursorInfo() {
    var b = F.built && F.built.bits[F.cursor];
    $('f-pos').textContent = F.built ? (F.cursor < 0 ? 'cursor before SOF' : 'bit ' + F.cursor + ' of ' + (F.built.bits.length - 1)) : '';
    $('f-field').textContent = !b ? 'Press Play or Step to walk along the frame bit by bit.'
      : b.isStuff ? 'Stuff bit (' + b.value + '): inserted after 5 equal bits so the receivers stay in sync. Receivers drop it again.'
      : b.field + ' = ' + b.value + ' (' + (b.value ? 'recessive' : 'dominant') + '). ' + FIELD_INFO[b.field];
    $('busline').classList.toggle('dominant', !!b && b.value === 0);
  }
  function moveCursor(i) {
    var strip = $('f-strip'), old = strip.children[F.cursor];
    if (old) old.classList.remove('cursor');
    F.cursor = i;
    var cur = strip.children[i];
    if (cur) cur.classList.add('cursor');
    showCursorInfo();
  }
  function stopPlay() { if (F.timer) { clearInterval(F.timer); F.timer = null; } $('f-play').textContent = '▶ Play'; }
  function previewFrame() {
    var fr = frameFromInputs();
    if (!fr) return null;
    stopPlay(); F.built = C.frame.build(fr); F.cursor = -1; renderStrip();
    return fr;
  }
  function onFrameMsgChange() {
    var custom = $('f-msg').value === '__custom';
    $('f-custom').classList.toggle('hidden', !custom);
    if (!custom) { var m = msgByName($('f-msg').value); if (m) $('f-node').value = nodeFor(m.sender); }
    previewFrame();
  }
  $('f-msg').addEventListener('change', onFrameMsgChange);
  $('f-send').addEventListener('click', function () {
    var fr = previewFrame();
    if (!fr) return;
    sendFrame($('f-node').value, fr);
    setExplain($('f-node').value + ' queued ' + fr.name + ' (' + idStr(fr.id) + '). The strip shows every bit it puts on the wire; press Play to walk through it.');
  });
  $('f-start').addEventListener('click', function () { stopPlay(); moveCursor(-1); });
  $('f-step').addEventListener('click', function () { if (F.built) moveCursor(Math.min(F.built.bits.length - 1, F.cursor + 1)); });
  $('f-play').addEventListener('click', function () {
    if (F.timer) { stopPlay(); return; }
    if (!F.built) return;
    if (F.cursor >= F.built.bits.length - 1) moveCursor(-1);
    this.textContent = '⏸ Pause';
    F.timer = setInterval(function () {
      if (F.cursor >= F.built.bits.length - 1) { stopPlay(); return; }
      moveCursor(F.cursor + 1);
    }, Math.max(40, S.tickMs / 2));
  });
  renderLegend();
  hooks.network.push(function () { fillMsgSelect($('f-msg'), true); fillNodeSelect($('f-node')); onFrameMsgChange(); });

  function zeros(n) { return new Array(n).fill(0); }
  addChallenges('frame', [
    { id: 'f1', bodynetOnly: true, kind: 'number',
      q: 'Send BCM_Status with all signals 0 (data 00 00 00 00 00 00 00 00). How many stuff bits does the frame contain?',
      answer: function () { return C.frame.build({ id: 0x101, dlc: 8, data: zeros(8) }).stats.stuffBits; } },
    { id: 'f2', kind: 'number',
      q: 'Custom frame with ID 000 and DLC 0: how many bits does it take on the wire, including stuff bits and the 3 IFS bits?',
      answer: function () { return C.frame.build({ id: 0, dlc: 0, data: [] }).stats.totalBits; } },
    { id: 'f3', kind: 'number',
      q: 'How many microseconds does a frame with ID 7FF, DLC 8 and data FF FF FF FF FF FF FF FF take at 500 kbit/s, including stuff bits and the 3 IFS bits?',
      answer: function () { return C.frame.build({ id: 0x7FF, dlc: 8, data: [255, 255, 255, 255, 255, 255, 255, 255] }).stats.durationUs; } },
    { id: 'f4', kind: 'text', q: 'Which field tells the receivers how many data bytes follow? (field name)',
      answer: function () { return ['DLC']; } },
    { id: 'f5', kind: 'text', q: 'The sender transmits 1 in the ACK slot. What level does the bus show there if at least one receiver got the frame correctly? (0 or 1)',
      answer: function () { return ['0']; } }
  ]);
```

- [ ] **Step 5: Run to verify it passes**

Run: `node tests/ui_smoke.mjs && node tests/run_tests.mjs`
Expected: all `ok`, including 8 Tab 1 checks and `challenge f1..f5 accepts its own answer`. Then `UI self-test: pass` and `41 passed, 0 failed`.

- [ ] **Step 6: Commit**

```bash
cd /d/Embedded && git add Vector_Tools/can_simulator/can_simulator.html && git commit -m "feat(can-sim): tab 1 cau truc frame theo tung bit

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 7: Tab 2 · Signals

**Files:**
- Modify: `can_simulator.html` (at `@@SELFTEST@@`, `@@TAB-SIGNALS@@`, `@@UI@@`)

**Interfaces:**
- Consumes: shell helpers, `C.codec.*`.
- Produces: `renderSignals()`. Its edits write to `S.values` / `S.muxSel`, which the other tabs read through `frameFor`.

- [ ] **Step 1: Write the failing self-test section**

```js id=T7-selftest insert=can_simulator.html@SELFTEST
      // --- Tab 2: signals ---
      showTab('signals');
      change($('s-msg'), 'DDM_DoorStatus');
      change($('s-sigs').querySelector('input[type=number]'), '50');          // DDM_WindowPosition
      check('WindowPosition = 50 puts 32 in byte 1', $('s-hex').querySelectorAll('input')[1].value === '32');
      check('formula is shown', /raw = \(50 /.test($('s-sigs').textContent));
      change($('s-hex').querySelectorAll('input')[1], '64');
      check('editing hex decodes WindowPosition = 100', Math.abs(S.values.DDM_DoorStatus.DDM_WindowPosition - 100) < 1e-9);
      check('bit grid has a header + 8 byte rows', $('s-grid').rows.length === 9);
      change($('s-msg'), 'DDM_Info');
      check('mux page selector shown for DDM_Info', !$('s-muxwrap').classList.contains('hidden'));
      change($('s-mux'), '1');
      check('page 1 shows DDM_MotorCurrent only', /DDM_MotorCurrent/.test($('s-sigs').textContent) && !/DDM_SwVersionMajor/.test($('s-sigs').textContent));
      change($('s-msg'), 'BCM_VehicleInfo');
      change($('s-sigs').querySelector('input[type=number]'), '123.45');      // BCM_VehicleSpeed
      var vh = $('s-hex').querySelectorAll('input');
      check('Motorola VehicleSpeed 123.45 -> 30 39', vh[0].value === '30' && vh[1].value === '39');
      click($('s-send')); drain();
      check('Send this frame reaches the trace', /BCM_VehicleInfo/.test($('traceBody').textContent));
```

- [ ] **Step 2: Run to verify it fails**

Run: `node tests/ui_smoke.mjs`
Expected: `FAIL exception: ...` because `s-msg` is null. `UI self-test: fail`.

- [ ] **Step 3: Add the tab markup**

```html id=T7-body insert=can_simulator.html@TAB-SIGNALS
    <h2>2 · Signals: from physical values to bytes</h2>
    <p class="muted">The DBC tells every ECU where each signal sits in the data bytes and how to scale it:
      <b>raw = (physical − offset) / factor</b>. Intel signals grow upward from their start bit; Motorola signals start at
      their most significant bit and continue into the next byte. Change a value and watch the bytes, or type bytes and watch the values.</p>
    <div class="row">
      <label>Message <select id="s-msg"></select></label>
      <span id="s-muxwrap" class="row hidden"><label>Multiplexer page <select id="s-mux"></select></label></span>
      <button id="s-send" class="primary">Send this frame</button>
    </div>
    <div id="s-sigs"></div>
    <h3>Data bytes <span class="muted">(edit the hex; bits no signal uses become 0)</span></h3>
    <div class="row" id="s-hex"></div>
    <h3>Bit layout <span class="muted">(one row per byte, bit 7 on the left; each color is one signal; hover a cell)</span></h3>
    <table class="grid" id="s-grid"></table>
    <div class="chals" data-tab="signals"></div>
```

- [ ] **Step 4: Add the tab code and challenges**

```js id=T7-code insert=can_simulator.html@UI
  // ================= Tab 2: signals =================
  function curSigMsg() { return msgByName($('s-msg').value); }
  function sigColor(m, s) { return COLORS[m.signals.indexOf(s) % COLORS.length]; }
  function renderSignals() {
    var m = curSigMsg(); if (!m) return;
    var ms = C.codec.muxSignal(m);
    $('s-muxwrap').classList.toggle('hidden', !ms);
    if (ms) {
      var sel = $('s-mux'); sel.innerHTML = '';
      C.codec.muxPages(m).forEach(function (p) { sel.appendChild(h('option', { value: String(p), text: ms.name + ' = ' + p })); });
      sel.value = String(S.muxSel[m.name]);
    }
    var box = $('s-sigs'); box.innerHTML = '';
    C.codec.activeSignals(m, S.muxSel[m.name]).forEach(function (s) {
      if (s.mux === 'M') return;                                     // set by the page selector
      var val = S.values[m.name][s.name], ctrl;
      if (Object.keys(s.values).length === Math.pow(2, s.length)) {  // complete value table -> dropdown
        ctrl = h('select');
        Object.keys(s.values).forEach(function (r) { ctrl.appendChild(h('option', { value: r, text: r + ' = ' + s.values[r] })); });
        ctrl.value = String(C.codec.physToRaw(s, val));
        ctrl.addEventListener('change', function () { S.values[m.name][s.name] = C.codec.rawToPhys(s, Number(ctrl.value)); updateBytes(); });
      } else {
        ctrl = h('input', { type: 'number', step: String(s.factor), min: String(s.min), max: String(s.max), value: fmt(val) });
        ctrl.addEventListener('input', function () {
          var v = parseFloat(ctrl.value);
          if (isFinite(v)) { S.values[m.name][s.name] = v; updateBytes(); }
        });
      }
      box.appendChild(h('div', { class: 'sigrow' }, [
        h('span', { class: 'swatch', style: 'background:' + sigColor(m, s) }),
        h('span', {}, [h('b', { text: s.name }), h('span', { class: 'muted', text: '  ' + (s.unit ? '[' + s.unit + '] ' : '') +
          s.byteOrder + (s.signed ? ', signed' : '') + ', start bit ' + s.startBit + ', ' + s.length + ' bit' + (s.length > 1 ? 's' : '') })]),
        ctrl,
        h('span', { class: 'mono muted', 'data-fx': s.name })
      ]));
    });
    updateBytes();
  }
  function updateBytes() {
    var m = curSigMsg(), bytes = C.codec.encode(m, S.values[m.name], S.muxSel[m.name]);
    document.querySelectorAll('#s-sigs [data-fx]').forEach(function (sp) {
      var s = m.signals.find(function (x) { return x.name === sp.dataset.fx; });
      var phys = S.values[m.name][s.name], raw = C.codec.physToRaw(s, phys);
      var clamped = Math.abs(C.codec.rawToPhys(s, raw) - phys) > Math.abs(s.factor) / 2 + 1e-9;
      var off = s.offset < 0 ? '(' + fmt(s.offset) + ')' : fmt(s.offset);
      sp.textContent = 'raw = (' + fmt(phys) + ' − ' + off + ') / ' + fmt(s.factor) + ' = ' + raw +
        ' = 0x' + hex(raw < 0 ? raw + Math.pow(2, s.length) : raw) + (s.values[raw] !== undefined ? ' "' + s.values[raw] + '"' : '') +
        (clamped ? '   ⚠ outside the signal range, clamped' : '');
    });
    var hx = $('s-hex'); hx.innerHTML = '';
    Array.from(bytes).forEach(function (b, i) {
      var inp = h('input', { class: 'hex', value: hex(b), title: 'byte ' + i, maxlength: '2' });
      inp.addEventListener('change', onHexEdit);
      hx.appendChild(h('span', { class: 'muted', text: 'B' + i }));
      hx.appendChild(inp);
    });
    renderGrid(m, bytes);
  }
  function onHexEdit() {
    var m = curSigMsg(), bytes = [], ok = true;
    $('s-hex').querySelectorAll('input').forEach(function (inp) {
      var bad = !/^[0-9a-f]{1,2}$/i.test(inp.value.trim());
      inp.classList.toggle('bad-input', bad);
      if (bad) ok = false;
      bytes.push(bad ? 0 : parseInt(inp.value.trim(), 16));
    });
    if (!ok) { setExplain('Each byte must be 1–2 hex digits (00–FF).', true); return; }
    var dec = C.codec.decode(m, bytes), ms = C.codec.muxSignal(m);
    Object.keys(dec).forEach(function (k) { S.values[m.name][k] = dec[k].phys; });
    if (ms) S.muxSel[m.name] = dec[ms.name].raw;
    renderSignals();
    setExplain('Decoded the bytes you typed: ' + Object.keys(dec).map(function (k) {
      return k + ' = ' + fmt(dec[k].phys) + (dec[k].label ? ' "' + dec[k].label + '"' : '');
    }).join(', ') + '.');
  }
  function renderGrid(m, bytes) {
    var owner = {};
    C.codec.activeSignals(m, S.muxSel[m.name]).forEach(function (s) {
      C.codec.bitPositions(s).forEach(function (p, i) { owner[p.byte * 8 + p.bit] = { s: s, i: i }; });
    });
    var t = $('s-grid'); t.innerHTML = '';
    var head = h('tr', {}, [h('th', { text: '' })]);
    for (var b = 7; b >= 0; b--) head.appendChild(h('th', { text: 'bit ' + b }));
    t.appendChild(head);
    for (var by = 0; by < m.dlc; by++) {
      var tr = h('tr', {}, [h('th', { text: 'byte ' + by + ' = 0x' + hex(bytes[by]) })]);
      for (var bit = 7; bit >= 0; bit--) {
        var o = owner[by * 8 + bit];
        var td = h('td', { text: String((bytes[by] >> bit) & 1), title: 'DBC bit ' + (by * 8 + bit) + (o ? ': ' + o.s.name + ' bit ' + o.i +
          (o.i === 0 ? ' (LSB)' : o.i === o.s.length - 1 ? ' (MSB)' : '') : ': unused') });
        if (o) { td.style.background = sigColor(m, o.s); td.style.color = '#fff'; }
        tr.appendChild(td);
      }
      t.appendChild(tr);
    }
  }
  $('s-msg').addEventListener('change', renderSignals);
  $('s-mux').addEventListener('change', function () {
    var m = curSigMsg(), p = Number(this.value);
    S.muxSel[m.name] = p; S.values[m.name][C.codec.muxSignal(m).name] = p;
    renderSignals();
  });
  $('s-send').addEventListener('click', function () {
    var m = curSigMsg(); sendMsg(m);
    setExplain(m.sender + ' queued ' + m.name + ' with data ' + bytesStr(frameFor(m).data) + '. Click its row in the Trace to see the decoded signals.');
  });
  hooks.network.push(function () { fillMsgSelect($('s-msg'), false); renderSignals(); });

  function encodeOnly(msgName, vals, mux) { return Array.from(C.codec.encode(msgByName(msgName), vals, mux)); }
  function decodeOnly(msgName, bytes) { return C.codec.decode(msgByName(msgName), bytes); }
  addChallenges('signals', [
    { id: 's1', bodynetOnly: true, kind: 'hex',
      q: 'Set DDM_WindowPosition = 50 % in DDM_DoorStatus (all other signals 0). What is data byte 1, in hex?',
      answer: function () { return hex(encodeOnly('DDM_DoorStatus', { DDM_WindowPosition: 50 })[1]); } },
    { id: 's2', bodynetOnly: true, kind: 'hex',
      q: 'Set BCM_VehicleSpeed = 123.45 km/h (Motorola, all other signals 0). What are bytes 0 and 1 of BCM_VehicleInfo? (e.g. AB CD)',
      answer: function () { var b = encodeOnly('BCM_VehicleInfo', { BCM_VehicleSpeed: 123.45 }); return hex(b[0]) + ' ' + hex(b[1]); } },
    { id: 's3', bodynetOnly: true, kind: 'number',
      q: 'Which raw value is sent for BCM_OutsideTemp = 20 degC? (factor 0.5, offset −40)',
      answer: function () { var m = msgByName('BCM_VehicleInfo'); return C.codec.physToRaw(m.signals.find(function (s) { return s.name === 'BCM_OutsideTemp'; }), 20); } },
    { id: 's4', bodynetOnly: true, kind: 'number',
      q: 'DDM_Info carries 00 03 07 00 00 00 00 00. What is DDM_SwVersionMinor? (type the bytes into the hex boxes)',
      answer: function () { return decodeOnly('DDM_Info', [0, 3, 7, 0, 0, 0, 0, 0]).DDM_SwVersionMinor.phys; } },
    { id: 's5', bodynetOnly: true, kind: 'number',
      q: 'DDM_Info carries 01 F4 01 E7 00 00 00 00. What is DDM_BoardTemp in degC? (hint: it is a signed signal)',
      answer: function () { return decodeOnly('DDM_Info', [1, 0xF4, 1, 0xE7, 0, 0, 0, 0]).DDM_BoardTemp.phys; } }
  ]);
```

- [ ] **Step 5: Run to verify it passes**

Run: `node tests/ui_smoke.mjs && node tests/run_tests.mjs`
Expected: all `ok`, including 9 Tab 2 checks and challenges s1–s5. Then `UI self-test: pass` and `41 passed, 0 failed`.

- [ ] **Step 6: Commit**

```bash
cd /d/Embedded && git add Vector_Tools/can_simulator/can_simulator.html && git commit -m "feat(can-sim): tab 2 tin hieu, luoi bit, sua hex hai chieu

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 8: Tab 3 · Arbitration

**Files:**
- Modify: `can_simulator.html` (at `@@SELFTEST@@`, `@@TAB-ARB@@`, `@@UI@@`)

**Interfaces:**
- Consumes: shell helpers, and the bus `arbitration` event (`contenders`, `winners`, `lost`, `trace`).
- Produces: `A = { rows:[{node, cb, sel, cid}], ev, reveal, timer, waiting }`, `arbStart()`, `preset(kind)`, `finishArbAnimation()`, `arbLabel(trace) → string[]` (e.g. `S`, `ID10`…`ID0`, `R`, `s` for a stuff bit).

- [ ] **Step 1: Write the failing self-test section**

```js id=T8-selftest insert=can_simulator.html@SELFTEST
      // --- Tab 3: arbitration ---
      resetBus(); showTab('arb');
      click(document.querySelector('[data-preset="two"]')); drain(); finishArbAnimation();
      check('arbitration table: header + 2 ECUs + bus row', $('a-table').rows.length === 4);
      check('BCM 0x101 wins against DDM 0x120', /BCM \(0x101\) won/.test($('a-result').textContent));
      check('DDM loses at ID5, one red cell', /DDM lost at ID5/.test($('a-result').textContent) && $('a-table').querySelectorAll('td.lost').length === 1);
      click(document.querySelector('[data-preset="three"]')); drain(); finishArbAnimation();
      check('three-way: DDM_Switches 0x180 wins', /DDM \(0x180\) won/.test($('a-result').textContent));
      click(document.querySelector('[data-preset="clash"]')); processEvents(S.bus.step()); finishArbAnimation();
      check('same-ID clash is explained', /same ID/.test($('a-result').textContent));
      check('same-ID clash gives an error frame', /ERROR FRAME/.test($('traceBody').textContent));
      A.rows.forEach(function (r) { r.cb.checked = false; });
      A.rows[0].cb.checked = true; click($('a-start'));
      check('one ECU alone is refused', $('explain').classList.contains('msg-err'));
      A.rows[1].cb.checked = true; A.rows[1].cid.value = 'XYZ'; click($('a-start'));
      check('bad custom ID is flagged', A.rows[1].cid.classList.contains('bad-input'));
      A.rows[1].cid.value = '';
      // result text tells the truth about losers, clash and retry
      resetBus();
      click(document.querySelector('[data-preset="two"]')); drain(); finishArbAnimation();
      check('result states the real rule, not "leading 0s"', !/leading 0s/.test($('a-result').textContent) && /first bit where the IDs differ/.test($('a-result').textContent));
      check('result says the loser retries automatically', /keeps its frame queued and retries automatically after the winner's frame/.test($('a-result').textContent));
      A.rows.forEach(function (r, i) { r.cb.checked = i < 3; r.cid.value = ['100', '100', '200'][i] || ''; });
      click($('a-start')); processEvents(S.bus.step()); finishArbAnimation();
      check('0x100 + 0x100 + 0x200: the 0x200 ECU is reported as lost', /same ID/.test($('a-result').textContent) && /IPC lost at/.test($('a-result').textContent) && !/nobody lost/.test($('a-result').textContent));
      check('differing same-ID frames announce a bit error', A.clash === 'active' && /bit error follows/.test($('a-result').textContent) && /active error flag/.test($('a-result').textContent));
      check('in an active clash the loser retries after the error frame', /retries automatically after the error frame/.test($('a-result').textContent));
      A.clash = false; showArbResult();
      check('identical same-ID frames do not promise an error', /identical/.test($('a-result').textContent) && !/bit error follows/.test($('a-result').textContent));
      A.rows.forEach(function (r) { r.cid.value = ''; });
      // once both same-ID senders are error-passive, the loser's passive flag does not stop the other frame
      resetBus(); S.bus.setCounters('BCM', 130, 0); S.bus.setCounters('DDM', 130, 0);
      click(document.querySelector('[data-preset="clash"]')); processEvents(S.bus.step()); finishArbAnimation();
      var passRes = $('a-result').textContent;
      check('passive same-ID clash: one frame gets through', A.clash === 'passive' && /gets through/.test(passRes) && !/destroys/.test(passRes));
      check('passive same-ID clash: the loser retries after the frame that got through', /DDM keeps its frame queued and retries after the frame of BCM/.test(passRes));
      check('passive same-ID clash: trace shows the passive flag and the delivered frame', /passive error flag: does not disturb the bus/.test($('traceBody').textContent) && /Rx: IPC/.test($('traceBody').textContent));
      check('passive same-ID clash is explained', /do not disturb the bus: the frame of BCM continues/.test($('explain').textContent) && /Only DDM TEC \+8/.test($('explain').textContent) && /BCM sent BCM_Status \(0x101\) successfully/.test($('explain').textContent));
      drain();
      check('passive same-ID clash ends without bus-off', S.bus.nodes.BCM.tec === 129 && S.bus.nodes.DDM.tec === 137 && S.bus.nodes.DDM.txQueue.length === 0);
      // a network change mid-animation stops the timer (no TypeError every tick)
      resetBus();
      click(document.querySelector('[data-preset="two"]')); processEvents(S.bus.step());
      check('animation timer is running', A.timer !== null && A.ev !== null);
      var errsBefore = window.__errors.length;
      loadDbcText(C.dbc.BODYNET_DBC, 'BodyNet');
      check('network reload stops the animation timer and clears the result', A.timer === null && A.ev === null && A.waiting === false && $('a-result').textContent === '');
      check('no window error after the mid-animation reload', window.__errors.length === errsBefore);
      // a bus reset clears a pending/shown arbitration
      click(document.querySelector('[data-preset="two"]'));
      check('arbitration is waiting for the bus', A.waiting === true);
      resetBus();
      check('reset clears waiting, timer and result', A.waiting === false && A.timer === null && $('a-result').textContent === '');
```

- [ ] **Step 2: Run to verify it fails**

Run: `node tests/ui_smoke.mjs`
Expected: `FAIL exception: ...` (`Cannot read properties of null (reading 'click')`), then `UI self-test: fail`.

- [ ] **Step 3: Add the tab markup**

```html id=T8-body insert=can_simulator.html@TAB-ARB
    <h2>3 · Arbitration: who gets the bus?</h2>
    <p class="muted">When several ECUs start at the same moment, they all send their ID bit by bit and listen to the bus.
      0 (dominant) beats 1 (recessive): the bus is a wired-AND. An ECU that sends 1 but reads 0 knows it lost: it stops and
      retries after the winning frame. No bits are destroyed, so the lowest ID always wins without any delay.</p>
    <div id="a-nodes"></div>
    <div class="row"><button id="a-start" class="primary">Start together</button>
      <span class="muted">Presets:</span><button data-preset="two">BCM vs DDM</button>
      <button data-preset="three">Three-way</button><button data-preset="clash">Same ID clash</button></div>
    <p id="a-result"></p>
    <div style="overflow-x:auto"><table class="arb" id="a-table"></table></div>
    <div class="chals" data-tab="arb"></div>
```

- [ ] **Step 4: Add the tab code and challenges**

```js id=T8-code insert=can_simulator.html@UI
  // ================= Tab 3: arbitration =================
  var A = { rows: [], ev: null, reveal: 0, timer: null, waiting: false, clash: false, clashEvs: [], clashOk: false };
  function renderArbNodes() {
    var box = $('a-nodes'); box.innerHTML = ''; A.rows = [];
    S.net.nodes.forEach(function (n, i) {
      var cb = h('input', { type: 'checkbox' }); cb.checked = i < 2;
      var sel = h('select'); fillMsgSelect(sel, false);
      var first = S.net.messages.find(function (m) { return m.sender === n; });
      if (first) sel.value = first.name;
      var cid = h('input', { size: '5', placeholder: 'e.g. 1A0', title: 'Optional: a hex ID that replaces the message ID' });
      A.rows.push({ node: n, cb: cb, sel: sel, cid: cid });
      box.appendChild(h('div', { class: 'row' }, [h('label', {}, [cb, ' ' + n]), h('span', { class: 'muted', text: 'sends' }), sel,
        h('span', { class: 'muted', text: 'or custom ID 0x' }), cid]));
    });
  }
  function arbStart() {
    var chosen = A.rows.filter(function (r) { return r.cb.checked; });
    if (chosen.length < 2) { setExplain('Tick at least two ECUs so they can compete for the bus.', true); return; }
    var frames = [], bad = false;
    chosen.forEach(function (r) {
      var f = frameFor(msgByName(r.sel.value)), txt = r.cid.value.trim();
      if (txt) {
        var id = parseInt(txt.replace(/^0x/i, ''), 16), invalid = !/^(0x)?[0-9a-f]{1,3}$/i.test(txt) || id > 0x7FF;
        r.cid.classList.toggle('bad-input', invalid);
        if (invalid) { bad = true; return; }
        f.id = id; f.name = 'custom ' + idStr(id);
      } else r.cid.classList.remove('bad-input');
      // another ECU puts its own data into a same-ID frame
      if (f.dlc > 0 && frames.some(function (x) { return x.frame.id === f.id; })) { f.data = f.data.slice(); f.data[0] ^= 0xFF; }
      frames.push({ node: r.node, frame: f });
    });
    if (bad) { setExplain('Custom IDs must be hex 000–7FF.', true); return; }
    setCyclic(false);
    frames.forEach(function (x) { sendFrame(x.node, x.frame); });
    A.waiting = true;
    setExplain('All ticked ECUs start sending at the same moment. Each column of the table is one bit time.');
  }
  function arbLabel(trace) {
    var idCount = 0;
    return trace.map(function (t) {
      if (t.isStuff) return 's';
      if (t.field === 'ID') { idCount++; return 'ID' + (11 - idCount); }
      return t.field === 'SOF' ? 'S' : 'R';
    });
  }
  function renderArbTable() {
    var ev = A.ev, t = $('a-table'); t.innerHTML = '';
    if (!ev) return;
    var labels = arbLabel(ev.trace), n = Math.min(A.reveal, ev.trace.length), k;
    var head = h('tr', {}, [h('th', { text: 'bit →' })]);
    for (k = 0; k < n; k++) head.appendChild(h('th', { text: labels[k], class: ev.trace[k].isStuff ? 'stuffcol' : '',
      title: ev.trace[k].isStuff ? 'stuff bit' : ev.trace[k].field }));
    t.appendChild(head);
    ev.contenders.forEach(function (c) {
      var lost = ev.lost.find(function (l) { return l.node === c.node; });
      var tr = h('tr', {}, [h('th', { text: c.node + ' ' + idStr(c.id) })]);
      for (k = 0; k < n; k++) {
        var v = ev.trace[k].tx[c.node];
        tr.appendChild(h('td', { class: lost && k === lost.bitIndex ? 'lost' : (v === undefined ? 'off' : ''),
          text: v === undefined ? '·' : String(v) }));
      }
      t.appendChild(tr);
    });
    var busRow = h('tr', {}, [h('th', { text: 'Bus (wired-AND)' })]);
    for (k = 0; k < n; k++) busRow.appendChild(h('td', { text: String(ev.trace[k].bus) }));
    t.appendChild(busRow);
  }
  function showArbResult() {
    var ev = A.ev, labels = arbLabel(ev.trace);
    var lostTxt = ev.lost.map(function (l) {
      return l.node + ' lost at ' + labels[l.bitIndex] + ' (bit ' + l.bitIndex + '): it sent 1 but the bus showed 0.';
    }).join(' ');
    // in a clash the next attempt starts after the error frame (active flag) or after the frame that got through (passive flag)
    var after = A.clash === 'active' ? 'the error frame' : A.clash === 'passive' ? (A.clashOk ? 'the frame that got through' : 'the bus is free again') : 'the winner\'s frame';
    var retry = ev.lost.length ? ' The losing ' + (ev.lost.length > 1 ? 'ECUs keep their frames queued and retry' : 'ECU keeps its frame queued and retries') +
      ' automatically after ' + after + ' and the interframe space (see the Trace).' : '';
    if (ev.winners.length > 1) {
      var same = ev.winners.join(' and ') + ' sent the same ID, so neither lost arbitration to the other. ', tail;
      if (A.clash === 'active') {
        tail = ' Their data differs, so a bit error follows (see the Trace): the sender of a 1 reads 0, and its active error flag' +
          ' (6 dominant bits) destroys the frame for everyone. ' + (ev.winners.length > 2 ? 'All of them retry' : 'Both retry') +
          ' after the error frame. Each ID must have exactly one sender.';
      } else if (A.clash === 'passive') {
        var losers = [], last = A.clashEvs[A.clashEvs.length - 1].survivors, plural = last.length > 1, won = framesOf(last);
        tail = ' Their data differs (see the Trace).' + A.clashEvs.map(function (e) {
          losers = losers.concat(e.nodes);
          return ' At bit ' + e.position + ' ' + e.nodes.join(' and ') + ' sent 1 but read 0: a bit error.';
        }).join('');
        var many = losers.length > 1, who = losers.join(' and ');
        tail += ' ' + who + (many ? ' are' : ' is') + ' error-passive, so ' + (many ? 'their' : 'its') + ' passive error flag' +
          ' (6 recessive bits) does not stop the other frame: ' + won + (A.clashOk ? (plural ? ' get through' : ' gets through') : (plural ? ' continue' : ' continues') + ' (see the Trace for how it ends)') + ', and ' + who +
          (many ? ' keep their frames queued and retry' : ' keeps its frame queued and retries') + (A.clashOk ? ' after ' + won : ' once the bus is free again') +
          '. Each ID must have exactly one sender.';
      } else {
        tail = ' Their frames were identical, so the bus could not tell them apart and sees no error, but this is still a configuration error: each ID must have exactly one sender.';
      }
      $('a-result').textContent = (same + lostTxt + retry + tail).replace(/ {2,}/g, ' ');
      return;
    }
    var w = ev.contenders.find(function (c) { return c.node === ev.winners[0]; });
    $('a-result').textContent = w.node + ' (' + idStr(w.id) + ') won the bus. ' + lostTxt + retry +
      ' At the first bit where the IDs differ, the lower ID sends 0 (dominant), which overwrites the 1, so the lower ID always wins.';
  }
  function finishArbAnimation() {
    if (A.timer) { clearInterval(A.timer); A.timer = null; }
    if (!A.ev) return;
    A.reveal = A.ev.trace.length; renderArbTable(); showArbResult();
  }
  function startArbAnimation() {
    if (A.timer) clearInterval(A.timer);
    A.reveal = 0; $('a-result').textContent = '';
    A.timer = setInterval(function () {
      if (!A.ev) { clearInterval(A.timer); A.timer = null; return; }
      A.reveal++; renderArbTable();
      if (A.reveal >= A.ev.trace.length) finishArbAnimation();
    }, Math.max(60, S.tickMs));
  }
  function preset(kind) {
    var rows = A.rows;
    if (rows.length < 2 || (kind === 'three' && rows.length < 3)) { setExplain('This network has too few ECUs for that preset.', true); return; }
    rows.forEach(function (r) { r.cb.checked = false; r.cid.value = ''; r.cid.classList.remove('bad-input'); });
    var use = rows.slice(0, kind === 'three' ? 3 : 2);
    use.forEach(function (r) {
      r.cb.checked = true;
      r.sel.value = (S.net.messages.find(function (m) { return m.sender === r.node; }) || S.net.messages[0]).name;
    });
    if (isBodyNet() && kind === 'two') { rows[0].sel.value = 'BCM_Status'; rows[1].sel.value = 'DDM_DoorStatus'; }
    if (isBodyNet() && kind === 'three') { rows[0].sel.value = 'BCM_VehicleInfo'; rows[1].sel.value = 'DDM_Switches'; rows[2].sel.value = 'IPC_UserSettings'; }
    if (kind === 'clash') use[1].sel.value = use[0].sel.value;
    arbStart();
  }
  $('a-start').addEventListener('click', arbStart);
  document.querySelectorAll('[data-preset]').forEach(function (b) {
    b.addEventListener('click', function () { preset(b.dataset.preset); });
  });
  function arbReset() {
    if (A.timer) { clearInterval(A.timer); A.timer = null; }
    A.waiting = false; A.ev = null; A.clash = false; A.clashEvs = []; A.clashOk = false; A.reveal = 0;
    renderArbTable(); $('a-result').textContent = '';
  }
  hooks.network.push(function () { arbReset(); renderArbNodes(); });
  hooks.events.push(function (evs) {
    if (!evs.length) { arbReset(); return; }          // resetBus() calls the hook with []; processEvents never does
    if (!A.waiting) return;
    var ev = evs.find(function (e) { return e.type === 'arbitration'; });
    if (ev) {
      // 'active': an active error flag destroyed the frame; 'passive': passive senders dropped out, another frame got through
      var clashes = evs.filter(function (e) { return e.type === 'errorDetected' && e.clash; });
      A.waiting = false; A.ev = ev; A.clashEvs = clashes;
      A.clashOk = evs.some(function (e) { return e.type === 'frameOk' && clashes.some(function (c) { return (c.survivors || []).indexOf(e.node) >= 0; }); });
      A.clash = !clashes.length ? false : clashes.some(function (e) { return !e.survivors; }) ? 'active' : 'passive';
      startArbAnimation();
    }
    else if (evs.some(function (e) { return e.type === 'frameOk' || e.type === 'errorDetected'; })) {
      A.waiting = false;
      $('a-result').textContent = 'Only one ECU could send (the others are bus-off or unplugged), so there was no arbitration.';
    }
  });

  function raceIds(ids) {
    var names = ids.map(function (_, i) { return 'N' + i; }), b = C.bus.create(names);
    ids.forEach(function (id, i) { b.send(names[i], { id: id, dlc: 1, data: [i] }); });
    return b.runUntilIdle(50).filter(function (e) { return e.type === 'frameOk'; }).map(function (e) { return e.frame.id; });
  }
  addChallenges('arb', [
    { id: 'a1', kind: 'id', q: 'One ECU sends ID 0x101 and another sends 0x120 at the same moment. Which ID wins? (hex, e.g. 0x0AB)',
      answer: function () { return raceIds([0x101, 0x120])[0]; } },
    { id: 'a2', kind: 'text', q: 'In that race, at which ID bit does the 0x120 sender lose? ID10 is the first bit sent (MSB). Type e.g. ID3.',
      answer: function () {
        var b = C.bus.create(['A', 'B']);
        b.send('A', { id: 0x101, dlc: 0, data: [] }); b.send('B', { id: 0x120, dlc: 0, data: [] });
        var arb = b.step().find(function (e) { return e.type === 'arbitration'; });
        return [arbLabel(arb.trace)[arb.lost[0].bitIndex]];
      } },
    { id: 'a3', kind: 'idlist', q: 'Three ECUs send 0x300, 0x200 and 0x2FF together and keep retrying. In which order do the frames reach the bus? (e.g. 0x100 0x200 0x300)',
      answer: function () { return raceIds([0x300, 0x200, 0x2FF]); } },
    { id: 'a4', kind: 'number', q: 'Two ECUs both send ID 0x101 with different data. After the first attempt, what is each sender\'s TEC?',
      answer: function () {
        var b = C.bus.create(['A', 'B', 'C']);
        b.send('A', { id: 0x101, dlc: 1, data: [1] }); b.send('B', { id: 0x101, dlc: 1, data: [2] }); b.step();
        return b.nodes.A.tec;
      } }
  ]);
```

- [ ] **Step 5: Run to verify it passes**

Run: `node tests/ui_smoke.mjs && node tests/run_tests.mjs`
Expected: all `ok`, including 24 Tab 3 checks and challenges a1–a4. Then `UI self-test: pass` and `41 passed, 0 failed`.

- [ ] **Step 6: Commit**

```bash
cd /d/Embedded && git add Vector_Tools/can_simulator/can_simulator.html && git commit -m "feat(can-sim): tab 3 phan xu bus tung bit

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 9: Tab 4 · Errors and bus-off

**Files:**
- Modify: `can_simulator.html` (at `@@SELFTEST@@`, `@@TAB-ERRORS@@`, `@@UI@@`)

**Interfaces:**
- Consumes: shell helpers, and `bus.inject / faultyNode / replug / recover`.
- Produces: `renderErrNodes()`, `toggleFaulty(name)`, `toggleUnplug(name)`, `drawChart()`, `firstMsgOf(node)`. Recover buttons carry `data-recover="<node>"`.

- [ ] **Step 1: Write the failing self-test section**

```js id=T9-selftest insert=can_simulator.html@SELFTEST
      // --- Tab 4: errors and bus-off ---
      resetBus(); showTab('errors');
      var first = S.net.nodes[0], second = S.net.nodes[1];
      toggleFaulty(first); drain();
      check(first + ' goes bus-off when faulty (TEC 256)', S.bus.nodes[first].state === 'busoff' && S.bus.nodes[first].tec === 256);
      check('bus view shows bus-off', $('ecu-' + first).classList.contains('busoff'));
      var recBtn = $('e-nodes').querySelector('[data-recover="' + first + '"]');
      check('Recover is enabled for the bus-off ECU', recBtn && !recBtn.disabled);
      toggleFaulty(first); click(recBtn);
      check(first + ' recovers to error-active with TEC 0', S.bus.nodes[first].state === 'active' && S.bus.nodes[first].tec === 0);
      drain();
      var errBefore = $('traceBody').querySelectorAll('tr.err').length;
      ['bit', 'stuff', 'crc', 'form', 'noAck'].forEach(function (k) { click(document.querySelector('[data-fault="' + k + '"]')); drain(); });
      check('5 injected faults give 5 error frames', $('traceBody').querySelectorAll('tr.err').length === errBefore + 5);
      click(document.querySelector('[data-fault="noAck"]')); processEvents(S.bus.step());
      var ackTxt = $('explain').textContent;
      check('injected No-ACK with receivers present is explained without contradiction', /simulated fault/.test(ackTxt) && !/no other ECU is connected/.test(ackTxt) && /receivers REC \+1/.test(ackTxt));
      drain();
      toggleUnplug(second);
      for (var i = 0; i < 40; i++) processEvents(S.bus.step());
      check('unplugged ' + second + ' stops at TEC 128, error-passive', S.bus.nodes[second].tec === 128 && S.bus.nodes[second].state === 'passive');
      check('ACK error with nobody listening is explained as such', /no other ECU is connected or listening/.test($('explain').textContent) && !/simulated fault/.test($('explain').textContent));
      toggleUnplug(second); drain();
      check(second + ' delivers its frame after being plugged back in', S.bus.nodes[second].tec === 127);
      check('TEC/REC history is recorded for the chart', S.history.length > 10);
      // node controls survive bus events (same elements, state updated in place)
      resetBus(); showTab('errors');
      var fBtn = $('e-nodes').querySelector('.row:nth-child(1) button'), rBtn = $('e-nodes').querySelector('[data-recover="' + first + '"]');
      check('Recover is disabled for an active ECU', rBtn.disabled === true);
      toggleFaulty(first);
      check('faulty button shows on', fBtn.classList.contains('on') && /on$/.test(fBtn.textContent));
      drain();
      check('faulty and Recover buttons are the same DOM elements after many bus events', document.contains(fBtn) && document.contains(rBtn) && $('e-nodes').querySelector('[data-recover="' + first + '"]') === rBtn);
      check('Recover became enabled in place when the ECU went bus-off', rBtn.disabled === false);
      var hits = 0; rBtn.addEventListener('click', function () { hits++; });
      click(rBtn);
      check('listener on the surviving Recover button still fires', hits === 1);
      toggleFaulty(first); resetBus();
      check('controls persist across a bus reset with updated state', document.contains(fBtn) && !fBtn.classList.contains('on') && rBtn.disabled === true);
      check('Tab 4 intro states the 119 rule', /119/.test(document.querySelector('#tab-errors p.muted').textContent));
      var intro = document.querySelector('#tab-errors p.muted').textContent.replace(/\s+/g, ' ');
      check('Tab 4 intro: only an active flag destroys the frame; ACK exception for passive senders',
        /a passive flag \(6 recessive bits\) does not/.test(intro) && /except an error-passive sender with an ACK error/.test(intro));
```

- [ ] **Step 2: Run to verify it fails**

Run: `node tests/ui_smoke.mjs`
Expected: `FAIL exception: ReferenceError: toggleFaulty is not defined`, then `UI self-test: fail`.

- [ ] **Step 3: Add the tab markup**

```html id=T9-body insert=can_simulator.html@TAB-ERRORS
    <h2>4 · Errors, error frames and bus-off</h2>
    <p class="muted">Every ECU checks every frame. If one finds an error it sends an <b>error frame</b>: an active error flag
      (6 dominant bits) destroys the frame for everyone; a passive flag (6 recessive bits) does not, although a sender that
      flags always abandons its own frame. The sender retries automatically. Two counters track who causes trouble: <b>TEC</b> (transmit error
      counter) and <b>REC</b> (receive error counter). Error as transmitter: TEC +8 (except an error-passive sender with an
      ACK error). Error as receiver: REC +1.
      Good transmission: TEC −1. Good reception: REC −1, but a receiver above 127 drops straight to 119 (neither goes below 0).
      TEC or REC ≥ 128 → <b>error-passive</b>; TEC &gt; 255 → <b>bus-off</b>: the ECU leaves the bus.</p>
    <div class="row"><label>Sender <select id="e-node"></select></label><label>Message <select id="e-msg"></select></label>
      <button id="e-send">Send once</button></div>
    <div class="row"><span class="muted">Corrupt the next frame of this sender:</span>
      <button data-fault="bit">Bit error</button><button data-fault="stuff">Stuff error</button><button data-fault="crc">CRC error</button>
      <button data-fault="form">Form error</button><button data-fault="noAck">No ACK</button></div>
    <h3>ECUs</h3>
    <div id="e-nodes"></div>
    <h3>TEC (solid) and REC (dashed) over the last bus events</h3>
    <canvas id="e-chart" width="900" height="180"></canvas>
    <div class="chals" data-tab="errors"></div>
```

- [ ] **Step 4: Add the tab code and challenges**

```js id=T9-code insert=can_simulator.html@UI
  // ================= Tab 4: errors and bus-off =================
  function firstMsgOf(node) { return S.net.messages.find(function (m) { return m.sender === node; }) || S.net.messages[0]; }
  var E = { names: [], rows: {} };
  function buildErrNodes() {
    var box = $('e-nodes'); box.innerHTML = '';
    E.names = S.net.nodes.slice(); E.rows = {};
    E.names.forEach(function (name) {
      var r = E.rows[name] = {
        info: h('span', { class: 'mono', style: 'min-width:300px' }),
        faulty: h('button', { title: 'Corrupt every frame this ECU sends (like a broken transceiver)', onclick: function () { toggleFaulty(name); } }),
        unplug: h('button', { onclick: function () { toggleUnplug(name); } }),
        rec: h('button', { text: 'Recover', 'data-recover': name, title: 'Bring a bus-off ECU back (takes 128 × 11 recessive bits)',
          onclick: function () { processEvents(S.bus.recover(name)); } })
      };
      box.appendChild(h('div', { class: 'row' }, [h('b', { text: name, style: 'min-width:48px' }), r.info, r.faulty, r.unplug, r.rec]));
    });
  }
  // Updates the existing controls in place (no rebuild), so presses and keyboard focus survive every bus event.
  function renderErrNodes() {
    if (E.names.join('|') !== S.net.nodes.join('|')) buildErrNodes();
    E.names.forEach(function (name) {
      var n = S.bus.nodes[name], r = E.rows[name];
      var info = 'TEC ' + String(n.tec).padStart(3) + '   REC ' + String(n.rec).padStart(3) + '   ' + STATE_TEXT[n.state];
      if (r.info.textContent !== info) r.info.textContent = info;
      var ft = 'Faulty ECU: ' + (n.faulty ? 'on' : 'off');
      if (r.faulty.textContent !== ft) r.faulty.textContent = ft;
      r.faulty.classList.toggle('on', !!n.faulty);
      var ut = n.connected ? 'Unplug' : 'Plug back in';
      if (r.unplug.textContent !== ut) r.unplug.textContent = ut;
      r.unplug.classList.toggle('on', !n.connected);
      r.rec.disabled = n.state !== 'busoff';
    });
  }
  function toggleFaulty(name) {
    var n = S.bus.nodes[name], on = !n.faulty;
    S.bus.faultyNode(name, on);
    if (on && !n.txQueue.length) sendMsg(firstMsgOf(name), name);
    var off = n.state === 'busoff';
    setExplain(on ? (off ? name + ' is now faulty, but it is bus-off and cannot send until you press Recover.'
        : name + ' is now faulty: every frame it sends is corrupted and it keeps retrying. Watch its TEC climb by 8 per attempt: 128 → error-passive, above 255 → bus-off.')
      : (off ? name + ' is repaired, but it is still bus-off and stays silent until you press Recover.'
        : name + ' is repaired: its frames get through again and every good frame lowers its TEC by 1.'));
    renderBusView(); renderErrNodes();
  }
  function toggleUnplug(name) {
    var n = S.bus.nodes[name];
    if (n.connected) {
      S.bus.inject('unplug', name);
      if (!n.txQueue.length) sendMsg(firstMsgOf(name), name);
      setExplain(n.state === 'busoff' ? name + ' is unplugged and bus-off: it cannot send until you press Recover. After that nobody can acknowledge its frames.'
        : name + ' is unplugged: it keeps sending, but nobody can acknowledge its frames, so it only sees ACK errors. Watch where its TEC stops.');
    } else {
      S.bus.replug(name);
      setExplain(n.state === 'busoff' ? name + ' is plugged back in, but it is still bus-off: press Recover before it can send.'
        : name + ' is plugged back in: its waiting frame is acknowledged now.');
    }
    renderBusView(); renderErrNodes();
  }
  function drawChart() {
    var cv = $('e-chart'), g = cv.getContext && cv.getContext('2d');
    if (!g) return;
    var W = cv.width, H = cv.height, padL = 8, top = 10, bottom = 10, hist = S.history, n = Math.max(hist.length, 2);
    function y(v) { return top + (1 - Math.min(v, 300) / 300) * (H - top - bottom); }
    g.clearRect(0, 0, W, H);
    g.font = '12px sans-serif'; g.lineWidth = 1;
    [[128, 'error-passive (128)'], [256, 'bus-off (>255)']].forEach(function (l) {
      g.strokeStyle = '#999'; g.setLineDash([3, 4]); g.beginPath(); g.moveTo(padL, y(l[0])); g.lineTo(W, y(l[0])); g.stroke();
      g.setLineDash([]); g.fillStyle = '#999'; g.fillText(l[1], padL + 4, y(l[0]) - 4);
    });
    S.net.nodes.forEach(function (name, i) {
      var color = COLORS[i % COLORS.length];
      ['tec', 'rec'].forEach(function (k) {
        g.strokeStyle = color; g.lineWidth = 2; g.setLineDash(k === 'rec' ? [6, 4] : []);
        g.beginPath();
        hist.forEach(function (snap, j) {
          var x = padL + j * (W - padL - 90) / (n - 1), v = snap[name] ? snap[name][k] : 0;
          if (j) g.lineTo(x, y(v)); else g.moveTo(x, y(v));
        });
        g.stroke();
      });
      g.setLineDash([]); g.fillStyle = color; g.fillText(name, W - 80, 16 + i * 15);
    });
  }
  $('e-node').addEventListener('change', function () { $('e-msg').value = firstMsgOf(this.value).name; });
  $('e-send').addEventListener('click', function () {
    var node = $('e-node').value; sendMsg(msgByName($('e-msg').value), node);
    setExplain(node + ' queued ' + $('e-msg').value + '.');
  });
  document.querySelectorAll('[data-fault]').forEach(function (b) {
    b.addEventListener('click', function () {
      var node = $('e-node').value;
      if (S.bus.nodes[node].state === 'busoff') { setExplain(node + ' is bus-off and cannot send: press Recover first.', true); return; }
      S.bus.inject(b.dataset.fault, node);
      sendMsg(msgByName($('e-msg').value), node);
      var kindName = { bit: 'a bit error', stuff: 'a stuff error', crc: 'a CRC error', form: 'a form error', noAck: 'a missing ACK' }[b.dataset.fault];
      setExplain(S.bus.nodes[node].connected
        ? 'The next frame from ' + node + ' will suffer ' + kindName + '. Watch the Trace: an error frame first, then the automatic retry.'
        : node + ' is unplugged, so its frames get an ACK error whatever you inject (nobody can acknowledge them). The injected fault (' + kindName.replace(/^an? /, '') + ') stays queued until ' + node + ' is plugged back in.');
    });
  });
  hooks.network.push(function () {
    fillNodeSelect($('e-node')); fillMsgSelect($('e-msg'), false);
    $('e-msg').value = firstMsgOf($('e-node').value).name;
    renderErrNodes(); drawChart();
  });
  hooks.events.push(function () { renderErrNodes(); drawChart(); });

  function faultyRun() {
    var b = C.bus.create(['A', 'B', 'C']), attempts = 0, passiveAt = null;
    b.faultyNode('A', true); b.send('A', { id: 0x100, dlc: 1, data: [0] });
    while (b.nodes.A.state !== 'busoff' && attempts < 100) {
      b.step(); attempts++;
      if (passiveAt === null && b.nodes.A.state === 'passive') passiveAt = attempts;
    }
    return { passiveAt: passiveAt, busoffAt: attempts };
  }
  addChallenges('errors', [
    { id: 'e1', kind: 'number', q: 'A sender starts with TEC = 0 and every frame it sends fails. After how many attempts is it error-passive? (try "Faulty ECU")',
      answer: function () { return faultyRun().passiveAt; } },
    { id: 'e2', kind: 'number', q: '…and after how many failed attempts is it bus-off?',
      answer: function () { return faultyRun().busoffAt; } },
    { id: 'e3', kind: 'number', q: 'A receiver has REC = 130 and then receives one good frame. What is its REC now? (hint: re-read the good-reception rule in the intro)',
      answer: function () {
        var b = C.bus.create(['A', 'B']); b.setCounters('B', 0, 130);
        b.send('A', { id: 0x100, dlc: 0, data: [] }); b.step();
        return b.nodes.B.rec;
      } },
    { id: 'e4', kind: 'number', q: 'An unplugged ECU keeps retrying and only sees ACK errors. At which TEC does it stop climbing? (try "Unplug")',
      answer: function () {
        var b = C.bus.create(['A', 'B']); b.inject('unplug', 'A'); b.send('A', { id: 0x100, dlc: 0, data: [] });
        for (var i = 0; i < 60; i++) b.step();
        return b.nodes.A.tec;
      } },
    { id: 'e5', kind: 'text', q: 'Which error do receivers detect when the 15-bit checksum near the end of the frame, just before the ACK slot, does not match? (one word)',
      answer: function () { return ['CRC']; } }
  ]);
```

- [ ] **Step 5: Run to verify it passes**

Run: `node tests/ui_smoke.mjs && node tests/run_tests.mjs`
Expected: all `ok`, including 18 Tab 4 checks and challenges e1–e5. Then `UI self-test: pass` and `41 passed, 0 failed`.

- [ ] **Step 6: Commit**

```bash
cd /d/Embedded && git add Vector_Tools/can_simulator/can_simulator.html && git commit -m "feat(can-sim): tab 4 loi, error frame, TEC/REC, bus-off

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 10: Cyclic traffic

**Files:**
- Modify: `can_simulator.html` (at `@@SELFTEST@@`, `@@UI@@`)

**Interfaces:**
- Consumes: `hooks.tick`, `S.nextDue`, `S.simMs`, `frameFor(m, muxPage)`, `sendFrame`.
- Produces: periodic messages (those with `cycleMs`) are queued at their cycle time. `*AliveCounter` signals count up, multiplexed messages alternate their pages, and a frame is skipped while the previous copy is still waiting in the sender's queue.

- [ ] **Step 1: Write the failing self-test section**

```js id=T10-selftest insert=can_simulator.html@SELFTEST
      // --- cyclic traffic ---
      resetBus(); setCyclic(true);
      for (var j = 0; j < 40; j++) tickBody();
      setCyclic(false);
      var traced = $('traceBody').textContent;
      check('cyclic mode sends the periodic messages', /BCM_VehicleInfo/.test(traced) && /DDM_DoorStatus/.test(traced) && /BCM_Status/.test(traced) && /DDM_Info/.test(traced));
      check('event messages are not sent cyclically', !/DDM_Switches/.test(traced) && !/IPC_UserSettings/.test(traced));
      check('BCM_AliveCounter counts up', S.values.BCM_Status.BCM_AliveCounter >= 2);
      drain();
```

- [ ] **Step 2: Run to verify it fails**

Run: `node tests/ui_smoke.mjs`
Expected: `FAIL cyclic mode sends the periodic messages`, `FAIL BCM_AliveCounter counts up`, and `UI self-test: fail`. The "event messages" check passes, since nothing is sent at all.

- [ ] **Step 3: Implement cyclic sending**

```js id=T10-code insert=can_simulator.html@UI
  // ================= Cyclic traffic =================
  var cycPage = {};
  function bumpAlive(m) {
    m.signals.forEach(function (s) {
      if (!/AliveCounter$/i.test(s.name)) return;
      var max = C.codec.rawRange(s)[1], raw = C.codec.physToRaw(s, S.values[m.name][s.name]);
      S.values[m.name][s.name] = C.codec.rawToPhys(s, (raw + 1) % (max + 1));
    });
  }
  hooks.tick.push(function () {
    if (!S.cyclic) return;
    S.net.messages.forEach(function (m) {
      if (!m.cycleMs) return;
      var due = S.nextDue[m.name] === undefined ? S.simMs : S.nextDue[m.name];
      if (S.simMs < due) { S.nextDue[m.name] = due; return; }
      S.nextDue[m.name] = due + m.cycleMs > S.simMs ? due + m.cycleMs : S.simMs + m.cycleMs;
      var sender = S.bus.nodes[nodeFor(m.sender)];
      if (sender.txQueue.some(function (f) { return f.id === m.id; })) return;   // previous copy still waiting
      bumpAlive(m);
      var pages = C.codec.muxPages(m), page;
      if (pages.length) { page = pages[(pages.indexOf(cycPage[m.name]) + 1) % pages.length]; cycPage[m.name] = page; }
      sendFrame(m.sender, frameFor(m, page));
    });
  });
```

- [ ] **Step 4: Run to verify it passes**

Run: `node tests/ui_smoke.mjs && node tests/run_tests.mjs`
Expected: all `ok` and `UI self-test: pass`. Then `41 passed, 0 failed`.

- [ ] **Step 5: Commit**

```bash
cd /d/Embedded && git add Vector_Tools/can_simulator/can_simulator.html && git commit -m "feat(can-sim): che do gui tuan hoan theo chu ky DBC

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 11: README, links, marker cleanup, final verification

**Files:**
- Create: `README.md`
- Modify: `can_simulator.html` and `tests/run_tests.mjs` (remove marker lines)
- Modify (outside git tracking; leave uncommitted): `../README.md`, `../week01_can_and_dbc/README.md`

- [ ] **Step 1: Write the README**

````markdown id=T11-readme create=README.md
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

When you finish the Week 1 lab, press **Load .dbc** and pick `week01_can_and_dbc/my_work/BodyNet.dbc`. If your file has a mistake, the simulator names the line, and BodyNet stays loaded. BodyNet-specific challenges hide while another DBC is loaded. Supported: classic CAN messages with 11-bit IDs, Intel/Motorola, signed, factor/offset, value tables, simple multiplexing and `GenMsgCycleTime`.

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
````

- [ ] **Step 2: Remove the build markers**

Run:
```bash
python -c "import re,pathlib;p=re.compile(r'^\s*(/\*@@[A-Z-]+@@\*/|<!--@@[A-Z-]+@@-->)\s*$');[pathlib.Path(f).write_text(''.join(l for l in pathlib.Path(f).read_text(encoding='utf-8').splitlines(True) if not p.match(l)),encoding='utf-8') for f in ('can_simulator.html','tests/run_tests.mjs')]"
grep -c "@@" can_simulator.html tests/run_tests.mjs
```
Expected: `can_simulator.html:0` and `tests/run_tests.mjs:0`.

- [ ] **Step 3: Link the simulator from the workspace READMEs**

In `../README.md`, replace the folder-map lines
```
├── progress/
│   └── progress.md               checklist + weekly log + mistakes list
└── week01_can_and_dbc/           CAN fundamentals, DBC, byte order
```
with
```
├── progress/
│   └── progress.md               checklist + weekly log + mistakes list
├── can_simulator/                offline CAN practice tool (open can_simulator.html)
└── week01_can_and_dbc/           CAN fundamentals, DBC, byte order
```
and add item 5 under "How to use this":
```
5. No hardware yet? Practice frames, signals, arbitration and errors in the [CAN simulator](can_simulator/README.md).
```

At the end of `../week01_can_and_dbc/README.md`, append:
```

## Practice in the simulator

Open [../can_simulator/can_simulator.html](../can_simulator/can_simulator.html) to *see* what notes 01 and 02 describe: every bit of a BodyNet frame, Intel vs Motorola signals in a bit grid, arbitration and error counters. The [simulator README](../can_simulator/README.md) has a 2-hour guided path that matches notes 01 and 02. After the lab, load your `my_work/BodyNet.dbc` into it.
```

- [ ] **Step 4: Full verification**

Run: `node tests/run_tests.mjs && node tests/ui_smoke.mjs`
Expected: `41 passed, 0 failed`, then all self-test lines `ok` and `UI self-test: pass`.

Then open `can_simulator.html` in a normal browser window and do one manual pass: send a frame and Play it, change a signal, run each arbitration preset, make an ECU faulty until bus-off and recover it, and turn Cyclic on for a few seconds. Check that the console has no errors.

- [ ] **Step 5: Commit**

```bash
cd /d/Embedded && git add Vector_Tools/can_simulator && git commit -m "docs(can-sim): README huong dan luyen tap, don dau danh dau

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

The two workspace READMEs are outside git tracking (`Vector_Tools/` is otherwise untracked), so they stay uncommitted. Mention this to the user.
