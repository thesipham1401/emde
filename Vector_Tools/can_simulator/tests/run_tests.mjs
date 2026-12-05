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
const REF_DBC = fs.readFileSync(path.resolve(root, '../week01_can_and_dbc/reference/BodyNet_reference.dbc'), 'utf8');

const tests = [];
function test(name, fn) { tests.push([name, fn]); }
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
const bodyNet = () => CanCore.dbc.parse(REF_DBC);
const msgOf = (net, name) => net.messages.find(m => m.name === name);
const sigOf = (m, name) => m.signals.find(s => s.name === name);

// ---------- DBC ----------
test('dbc: built-in BodyNet equals the reference DBC file', () => {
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

/*@@TESTS@@*/

let pass = 0, fail = 0;
for (const [name, fn] of tests) {
  try { fn(); pass++; console.log('  ok   ' + name); }
  catch (e) { fail++; console.log('  FAIL ' + name + '\n       ' + String(e.message).replace(/\n/g, '\n       ')); }
}
console.log(`\n${pass} passed, ${fail} failed`);
process.exit(fail ? 1 : 0);
