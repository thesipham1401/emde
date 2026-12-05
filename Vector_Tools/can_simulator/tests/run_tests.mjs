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
test('dbc: BodyNet CM_ comments are parsed (BU_, BO_, SG_)', () => {
  const net = bodyNet();
  eq(net.nodeComments.BCM, 'Body Control Module - central body ECU, owns ignition state and lock commands');
  eq(Object.keys(net.nodeComments), ['BCM', 'DDM', 'IPC']);
  eq(msgOf(net, 'DDM_Info').comment, 'Multiplexed info message. InfoMux 0 = software version, 1 = motor diagnostics.');
  eq(sigOf(msgOf(net, 'IPC_UserSettings'), 'IPC_AutoLockSpeed').comment, 'Doors lock automatically above this speed. 0 = feature disabled.');
  eq(sigOf(msgOf(net, 'DDM_DoorStatus'), 'DDM_Checksum').comment, 'XOR of bytes 0..6');
});
test('dbc: a multi-line CM_ with an escaped quote is parsed', () => {
  const net = CanCore.dbc.parse('BU_: A\nBO_ 100 Msg: 8 A\n SG_ S : 0|8@1+ (1,0) [0|255] "" A\n' +
    'CM_ SG_ 100 S "line one says \\"hi\\"\nline two; still going";\nCM_ BU_ A "after";\n');
  eq(net.messages[0].signals[0].comment, 'line one says "hi"\nline two; still going');
  eq(net.nodeComments, { A: 'after' });
});
test('dbc: unknown-object, network, EV_ and malformed CM_ lines are ignored without throwing', () => {
  const net = CanCore.dbc.parse('BU_: A\nBO_ 100 Msg: 8 A\n SG_ S : 0|8@1+ (1,0) [0|255] "" A\n' +
    'CM_ BU_ Nope "x";\nCM_ BO_ 999 "x";\nCM_ SG_ 100 Nope "x";\nCM_ SG_ 999 S "x";\nCM_ "network comment";\nCM_ EV_ Ev "x";\n' +
    'CM_ BO_ abc "x";\nCM_ BO_ 100 x;\nCM_ BO_ 100 "x" junk;\n');
  eq(net.nodeComments, {});
  eq(net.messages[0].comment, null);
  eq(net.messages[0].signals[0].comment, null);
  CanCore.dbc.parse('BU_: A\nBO_ 100 Msg: 8 A\nCM_\nCM_ BO_\nCM_ BO_ 100 "\nCM_ SG_ 100\n');
});
test('dbc: messages and signals without a comment have comment === null', () => {
  const net = CanCore.dbc.parse('BU_: A\nBO_ 100 Msg: 8 A\n SG_ S : 0|8@1+ (1,0) [0|255] "" A\n');
  eq(net.nodeComments, {});
  eq(net.messages[0].comment, null);
  eq(net.messages[0].signals[0].comment, null);
  const bn = bodyNet();
  eq(msgOf(bn, 'BCM_VehicleInfo').comment, null);
  eq(sigOf(msgOf(bn, 'BCM_VehicleInfo'), 'BCM_OutsideTemp').comment, null);
});
test('dbc: an unclosed CM_ quote does not swallow later lines and warns with its line number', () => {
  const net = CanCore.dbc.parse('BU_: A\nBO_ 1 M1: 1 A\n SG_ S1 : 0|8@1+ (1,0) [0|255] "" A\nCM_ BO_ 1 "oops;\n' +
    'BO_ 2 M2: 1 A\n SG_ S2 : 0|8@1+ (1,0) [0|255] "V" A\nVAL_ 2 S2 1 "one" 0 "zero" ;\nBA_ "GenMsgCycleTime" BO_ 2 100;\n' +
    'CM_ SG_ 2 S2 "ok";\nBO_ 3 M3: 1 A\n');
  eq(net.messages.map(m => m.name), ['M1', 'M2', 'M3']);
  const m2 = msgOf(net, 'M2');
  eq(m2.cycleMs, 100);
  eq(sigOf(m2, 'S2').values, { 1: 'one', 0: 'zero' });
  eq(sigOf(m2, 'S2').comment, 'ok');
  eq(msgOf(net, 'M1').comment, null);
  ok(net.warnings.some(w => /Line 4\b.*CM_/.test(w)), 'warning names line 4: ' + JSON.stringify(net.warnings));
});
test('dbc: a stray backslash-quote CM_ does not swallow later lines', () => {
  const net = CanCore.dbc.parse('BU_: A\nBO_ 1 M1: 1 A\nCM_ BO_ 1 "bad \\";\nBO_ 2 M2: 1 A\nCM_ BO_ 2 "fine";\n');
  eq(net.messages.map(m => m.name), ['M1', 'M2']);
  eq(msgOf(net, 'M2').comment, 'fine');
  ok(net.warnings.some(w => /Line 3\b/.test(w)), JSON.stringify(net.warnings));
});
test('dbc: a CM_ without its semicolon is ignored and later messages survive', () => {
  const net = CanCore.dbc.parse('BU_: A\nBO_ 1 M1: 1 A\nCM_ BO_ 1 "no semicolon"\nBO_ 2 M2: 1 A\n SG_ S2 : 0|8@1+ (1,0) [0|255] "V" A\n');
  eq(net.messages.map(m => m.name), ['M1', 'M2']);
  eq(msgOf(net, 'M2').signals.length, 1);
  eq(msgOf(net, 'M1').comment, null);
  ok(net.warnings.some(w => /Line 3\b/.test(w)), JSON.stringify(net.warnings));
});
test('dbc: line numbers stay correct after a valid multi-line comment', () => {
  const text = 'BU_: A\nBO_ 1 M1: 1 A\nCM_ BO_ 1 "line one\nline two\nline three";\nBO_ x M2: 1 A\n';
  throws(() => CanCore.dbc.parse(text), e => e.name === 'DbcError' && e.lineNo === 6, 'malformed BO_ after a comment');
  const ok2 = CanCore.dbc.parse(text.replace('BO_ x', 'BO_ 2'));
  eq(msgOf(ok2, 'M1').comment, 'line one\nline two\nline three');
  eq(ok2.warnings, []);
});
test('dbc: extended IDs are skipped with a warning', () => {
  const net = CanCore.dbc.parse('BU_: A\nBO_ 100 Ok: 1 A\n SG_ S : 0|8@1+ (1,0) [0|255] "" A\nBO_ 2147483905 Ext: 8 A\n SG_ E : 0|8@1+ (1,0) [0|255] "" A\n');
  eq(net.messages.map(m => m.name), ['Ok']);
  eq(net.warnings.length, 1);
});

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


if (!REF_DBC) console.log(`SKIP: reference DBC not found at ${REF_PATH}; skipping the file comparison, the other tests use the built-in BodyNet.\n`);
let pass = 0, fail = 0, skip = 0;
for (const [name, fn, needsRef] of tests) {
  if (needsRef && !REF_DBC) { skip++; console.log('  SKIP ' + name); continue; }
  try { fn(); pass++; console.log('  ok   ' + name); }
  catch (e) { fail++; console.log('  FAIL ' + name + '\n       ' + String(e.message).replace(/\n/g, '\n       ')); }
}
console.log(`\n${pass} passed, ${fail} failed` + (skip ? `, ${skip} skipped (reference DBC not found)` : ''));
process.exit(fail ? 1 : 0);
