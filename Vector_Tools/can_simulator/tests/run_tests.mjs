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

/*@@TESTS@@*/

let pass = 0, fail = 0;
for (const [name, fn] of tests) {
  try { fn(); pass++; console.log('  ok   ' + name); }
  catch (e) { fail++; console.log('  FAIL ' + name + '\n       ' + String(e.message).replace(/\n/g, '\n       ')); }
}
console.log(`\n${pass} passed, ${fail} failed`);
process.exit(fail ? 1 : 0);
