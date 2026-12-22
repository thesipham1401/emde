#!/usr/bin/env node
// test_timeline_view.mjs - I1: the logic of the dashboard's Timeline tab (tools/timeline_view.mjs). No build, no browser:
//   node tests/test_timeline_view.mjs
// META, FIRST_8MS and STATS are copied from `build/aurix/os_app.exe --events --max-ms 30` on the reference build (`build.py app --os --ref`).
import { Timeline, statsTables, startupRows, fmtNs, timeTicks, KEEP_NS, modeText, MODES_KEEP } from '../tools/timeline_view.mjs';

let failed = 0, passed = 0;
const check = (name, ok, detail = '') => {
  if (ok) { passed++; console.log(`PASS  timeline_view ${name}`); } else { failed++; console.log(`FAIL  timeline_view ${name} ${detail}`); }
};
const eq = (a, b) => JSON.stringify(a) === JSON.stringify(b);

const META = {"type":"osMeta","t":429360,"tickNs":1000000,"windowNs":10000000,"tasks":[{"name":"Task_5ms","prio":30,"sched":"FULL","act":1},{"name":"Task_10ms","prio":20,"sched":"FULL","act":1},{"name":"Task_100ms","prio":10,"sched":"FULL","act":1}],"isrs":[{"name":"Os_SystemTimer","source":"STM1_SR0","prio":50},{"name":"IsrSpiDmaRx","source":"DMA_CH5","prio":10}],"runnables":[{"name":"RE_Ctrl_5ms","periodUs":5000,"deadlineUs":1000},{"name":"RE_Comms_10ms","periodUs":10000,"deadlineUs":1000},{"name":"RE_DoorLock_10ms","periodUs":10000,"deadlineUs":5000},{"name":"RE_Diag_100ms","periodUs":100000,"deadlineUs":50000}],"loadBudget":6000};
const STATS = {"type":"osStats","t":30000000,"final":1,"tasks":[{"act":6,"lost":0,"pre":0,"jobs":6,"execMax":400000,"respMax":400000,"exec":2400000},{"act":3,"lost":0,"pre":0,"jobs":3,"execMax":50160,"respMax":50650,"exec":150480},{"act":1,"lost":0,"pre":1,"jobs":1,"execMax":4000000,"respMax":4400160,"exec":4000000}],"isrs":[{"n":29,"execMax":40,"exec":1160},{"n":10,"execMax":160,"exec":1150}],"runs":[{"runs":6,"miss":0,"respMax":400000},{"runs":3,"miss":0,"respMax":150},{"runs":3,"miss":0,"respMax":50650},{"runs":1,"miss":0,"respMax":4400160}],"load":{"windows":2,"max":4851,"avg":2850},"errors":0};
// the OS events of the first 8 ms: Task_5ms alone, Task_10ms with the DMA ISR inside, Task_100ms preempted by Task_5ms at 6.43 ms
const FIRST_8MS = [
  {"type":"isr","t":1429410,"id":0,"ev":"enter"},
  {"type":"task","t":1429450,"id":0,"ev":"act"},
  {"type":"isr","t":1429450,"id":0,"ev":"leave","exec":40},
  {"type":"task","t":1429450,"id":0,"ev":"start"},
  {"type":"run","t":1429450,"id":0,"ev":"begin","act":1429450},
  {"type":"run","t":1829450,"id":0,"ev":"end","resp":400000,"miss":0},
  {"type":"task","t":1829450,"id":0,"ev":"end","exec":400000,"resp":400000},
  {"type":"isr","t":2429410,"id":0,"ev":"enter"},
  {"type":"task","t":2429450,"id":1,"ev":"act"},
  {"type":"isr","t":2429450,"id":0,"ev":"leave","exec":40},
  {"type":"task","t":2429450,"id":1,"ev":"start"},
  {"type":"run","t":2429450,"id":1,"ev":"begin","act":2429450},
  {"type":"run","t":2429600,"id":1,"ev":"end","resp":150,"miss":0},
  {"type":"run","t":2429600,"id":2,"ev":"begin","act":2429450},
  {"type":"isr","t":2437800,"id":1,"ev":"enter"},
  {"type":"isr","t":2437960,"id":1,"ev":"leave","exec":160},
  {"type":"isr","t":2441410,"id":1,"ev":"enter"},
  {"type":"isr","t":2441570,"id":1,"ev":"leave","exec":160},
  {"type":"isr","t":2454860,"id":1,"ev":"enter"},
  {"type":"isr","t":2455020,"id":1,"ev":"leave","exec":160},
  {"type":"isr","t":2458710,"id":1,"ev":"enter"},
  {"type":"isr","t":2458720,"id":1,"ev":"leave","exec":10},
  {"type":"run","t":2480100,"id":2,"ev":"end","resp":50650,"miss":0},
  {"type":"task","t":2480100,"id":1,"ev":"end","exec":50160,"resp":50650},
  {"type":"isr","t":3429410,"id":0,"ev":"enter"},
  {"type":"task","t":3429450,"id":2,"ev":"act"},
  {"type":"isr","t":3429450,"id":0,"ev":"leave","exec":40},
  {"type":"task","t":3429450,"id":2,"ev":"start"},
  {"type":"run","t":3429450,"id":3,"ev":"begin","act":3429450},
  {"type":"isr","t":4429410,"id":0,"ev":"enter"},
  {"type":"isr","t":4429450,"id":0,"ev":"leave","exec":40},
  {"type":"isr","t":5429410,"id":0,"ev":"enter"},
  {"type":"isr","t":5429450,"id":0,"ev":"leave","exec":40},
  {"type":"isr","t":6429410,"id":0,"ev":"enter"},
  {"type":"task","t":6429450,"id":0,"ev":"act"},
  {"type":"isr","t":6429450,"id":0,"ev":"leave","exec":40},
  {"type":"task","t":6429450,"id":2,"ev":"pre"},
  {"type":"task","t":6429450,"id":0,"ev":"start"},
  {"type":"run","t":6429450,"id":0,"ev":"begin","act":6429450},
  {"type":"run","t":6829450,"id":0,"ev":"end","resp":400000,"miss":0},
  {"type":"task","t":6829450,"id":0,"ev":"end","exec":400000,"resp":400000},
  {"type":"task","t":6829450,"id":2,"ev":"res"},
  {"type":"isr","t":7429410,"id":0,"ev":"enter"},
  {"type":"isr","t":7429450,"id":0,"ev":"leave","exec":40},
  {"type":"run","t":7829610,"id":3,"ev":"end","resp":4400160,"miss":0},
  {"type":"task","t":7829610,"id":2,"ev":"end","exec":4000000,"resp":4400160},
];

const feed = (evs, meta = META) => { const tl = new Timeline(); tl.add(meta); for (const e of evs) tl.add(e); return tl; };
const bars = (tl, row, kind) => tl.barsIn(0, Infinity).filter((s) => s.row === row && (!kind || s.kind === kind)).map((s) => [s.t0, s.t1]);

// ---------------------------------------------------------------- rows
{
  const tl = feed([]);
  check('rows: ISRs, then tasks most urgent first, then Idle', eq(tl.rows().map((r) => r.label),
    ['Os_SystemTimer', 'IsrSpiDmaRx', 'Task_5ms', 'Task_10ms', 'Task_100ms', 'Idle']));
  check('rows: the ISR row names its source and priority', tl.rows()[1].sub === 'DMA_CH5 · prio 10');
  check('no rows before osMeta', new Timeline().rows().length === 0);
  check('events before osMeta are ignored', new Timeline().add(FIRST_8MS[0]) === false);
}

// ---------------------------------------------------------------- one task, one tick
{
  const tl = feed(FIRST_8MS.slice(0, 7));
  check('idle from StartOS to the first tick', eq(bars(tl, 'idle')[0], [META.t, 1429410]));
  check('the tick ISR runs 40 ns', eq(bars(tl, 'i0'), [[1429410, 1429450]]));
  check('Task_5ms runs 400 µs after the tick', eq(bars(tl, 't0', 'run'), [[1429450, 1829450]]));
  check('an activation that starts at once draws no ready bar', bars(tl, 't0', 'ready').length === 0);
  check('the activation is marked', tl.marksIn(0, Infinity).some((m) => m.row === 't0' && m.kind === 'act' && m.t === 1429450));
  check('the CPU is idle again after the task ends', eq(tl.open.get('idle'), { t0: 1829450, kind: 'idle' }));
  check('Runnable RE_Ctrl_5ms is drawn in its task row', eq(tl.runsIn(0, Infinity).map((r) => [r.row, r.name, r.t0, r.t1]),
    [['t0', 'RE_Ctrl_5ms', 1429450, 1829450]]));
}

// ---------------------------------------------------------------- ISRs cut the task bar
{
  const tl = feed(FIRST_8MS.slice(0, 24));
  const run = bars(tl, 't1', 'run');
  check('Task_10ms run bar has a gap for each DMA ISR (4 ISRs, 5 pieces)', run.length === 5, JSON.stringify(run));
  check('the DMA ISR row has 4 bars', bars(tl, 'i1').length === 4);
  check('the task is ready, not running, while an ISR runs', tl.barAt('t1', 2437900).kind === 'ready');
  check('both runnables of Task_10ms are in its row', eq(tl.runsIn(2429000, 2481000).map((r) => r.name), ['RE_Comms_10ms', 'RE_DoorLock_10ms']));
}

// ---------------------------------------------------------------- preemption
{
  const tl = feed(FIRST_8MS);
  check('Task_100ms waits (ready) while Task_5ms preempts it', eq(tl.barAt('t2', 6600000) && tl.barAt('t2', 6600000).kind, 'ready'));
  check('Task_5ms runs in the middle of Task_100ms', tl.barAt('t0', 6600000).kind === 'run');
  check('Task_100ms runs again after Task_5ms ends', tl.barAt('t2', 7000000).kind === 'run');
  check('Task_100ms has no bar after its end', tl.barAt('t2', 7900000) === null);
  check('nothing is left on the stack after the end', tl.stack.length === 0);
  const runSum = bars(tl, 't2', 'run').reduce((a, [x, y]) => a + y - x, 0);
  check('Task_100ms run bars add up to its execution time (4 ms)', runSum === 4000000, String(runSum));
  check('Idle has no bar while Task_100ms runs', tl.barAt('idle', 5000000) === null);
}

// ---------------------------------------------------------------- marks: miss, lost, OS error
{
  const tl = feed([
    { type: 'task', t: 2000000, id: 2, ev: 'act' }, { type: 'task', t: 2000000, id: 2, ev: 'start' },
    { type: 'run', t: 2000000, id: 3, ev: 'begin', act: 2000000 },
    { type: 'task', t: 2100000, id: 2, ev: 'lost' },
    { type: 'oserr', t: 2200000, service: 'ActivateTask', error: 'E_OS_LIMIT', text: 'Task_100ms' },
    { type: 'run', t: 60000000, id: 3, ev: 'end', resp: 58000000, miss: 1 },
    { type: 'task', t: 60000000, id: 2, ev: 'end', exec: 58000000, resp: 58000000 },
  ]);
  const k = tl.marksIn(0, Infinity).map((m) => m.kind);
  check('a lost activation is marked', k.includes('lost'));
  check('an OS error is marked on the running task', tl.marks.some((m) => m.kind === 'err' && m.row === 't2' && /E_OS_LIMIT/.test(m.text)));
  check('the error is kept in the error list', tl.errors.length === 1);
  const miss = tl.marks.find((m) => m.kind === 'miss');
  check('a deadline miss is marked on the task of the runnable', miss && miss.row === 't2' && /RE_Diag_100ms missed/.test(miss.text), miss && miss.text);
}

// ---------------------------------------------------------------- a new osMeta (the app restarted) starts over
{
  const tl = feed(FIRST_8MS);
  tl.add({ ...META, t: 9000000 });
  check('a new osMeta clears the bars', tl.segs.length === 0 && tl.marks.length === 0 && tl.t0 === 9000000);
}

// ---------------------------------------------------------------- a late page: replay of the newest events only
{
  const tl = new Timeline();
  tl.add(META);
  tl.add(STATS);
  tl.replay(FIRST_8MS.slice(30));   // starts inside Task_100ms (between the 5 ms tick's enter and leave)
  check('replay: nothing is drawn before the first event', tl.barsIn(0, Infinity).every((s) => s.t0 >= FIRST_8MS[30].t));
  check('replay: the statistics are kept', tl.stats === STATS);
  check('replay: Task_100ms is drawn from its resume', tl.barAt('t2', 7000000) && tl.barAt('t2', 7000000).kind === 'run');
  check('replay: an end whose start was cut off leaves the stack alone', tl.stack.length === 0);
}

// ---------------------------------------------------------------- I2: locks and races
{
  const META2 = { ...META, locks: [{ name: 'Res_DiagData', kind: 'res' }, { name: 'RES_SCHEDULER', kind: 'res' }, { name: 'AllInterrupts', kind: 'int' },
    { name: 'OSInterrupts', kind: 'int' }], data: ['DiagData', 'Sample'], lockBudgetUs: { int: 20, res: 200 } };
  const tl = feed([
    { type: 'task', t: 1000000, id: 0, ev: 'act' }, { type: 'task', t: 1000000, id: 0, ev: 'start' },
    { type: 'lock', t: 1000000, id: 3, ev: 'get', hold: 0 }, { type: 'lock', t: 1008000, id: 3, ev: 'rel', hold: 8000 },
    { type: 'lock', t: 1008000, id: 0, ev: 'get', hold: 0 },
    { type: 'race', t: 1009000, data: 1, kind: 'possible', ctx: 'IsrSpiDmaRx', other: 'Task_5ms', text: 'IsrSpiDmaRx writes Sample while ...' },
  ], META2);
  const locks = tl.locksIn(0, Infinity);
  check('lock: a closed span on the row of the task that held it', eq(locks.filter((l) => !l.open).map((l) => [l.row, l.name, l.t0, l.t1]),
    [['t0', 'OSInterrupts', 1000000, 1008000]]));
  check('lock: a lock still held is open up to now', locks.some((l) => l.open && l.name === 'Res_DiagData' && l.t1 === tl.now));
  check('race: marked on the row of the context named in the event', tl.marks.some((m) => m.kind === 'race' && m.row === 'i1'));
  const st = statsTables(META2, { ...STATS, locks: [{ n: 10, holdMax: 80000 }, { n: 0, holdMax: 0 }, { n: 2, holdMax: 80000 }, { n: 99, holdMax: 8000 }],
    data: [{ acc: 10, races: 0, torn: 0 }, { acc: 300, races: 3, torn: 1 }] });
  check('stats: a resource held 80 µs is within its 200 µs budget', st.locks[0].ok === true && st.locks[0].budgetUs === 200);
  check('stats: an interrupt lock held 80 µs is over its 20 µs budget', st.locks[2].ok === false);
  check('stats: shared data with races is not OK', eq(st.data.map((d) => [d.name, d.ok]), [['DiagData', true], ['Sample', false]]));
  check('stats: no lock tables before I2', eq(statsTables(META, STATS).locks, []) && eq(statsTables(META, STATS).data, []));
}

// ---------------------------------------------------------------- pruning
{
  const tl = feed([]);
  for (let i = 0; i < 400; i++) {
    const t = 1e6 + i * 1e7;
    tl.add({ type: 'isr', t, id: 0, ev: 'enter' }); tl.add({ type: 'isr', t: t + 40, id: 0, ev: 'leave', exec: 40 });
  }
  check('segments older than KEEP_NS behind the newest event are dropped', tl.segs.every((s) => s.t1 >= tl.now - KEEP_NS) && tl.segs.length < 800);
}

// ---------------------------------------------------------------- statistics
{
  const st = statsTables(META, STATS);
  check('stats: tasks most urgent first', eq(st.tasks.map((x) => x.name), ['Task_5ms', 'Task_10ms', 'Task_100ms']));
  check('stats: Task_100ms was preempted once', st.tasks[2].pre === 1);
  check('stats: Task_5ms used about 8 % of the CPU', Math.abs(st.tasks[0].cpu - 100 * 2400000 / (30000000 - META.t)) < 1e-9);
  check('stats: every runnable is OK in 30 ms', st.runnables.every((r) => r.ok), JSON.stringify(st.runnables.map((r) => [r.name, r.runs, r.expected])));
  check('stats: RE_Diag_100ms used 8.8 % of its deadline', Math.abs(st.runnables[3].frac - 4400160 / 50000000) < 1e-9);
  check('stats: the load budget comes from osMeta and is met', st.load.budget === 6000 && st.load.ok === true);
  check('stats: a load over the budget is not OK', statsTables({ ...META, loadBudget: 4000 }, STATS).load.ok === false);
  check('stats: no budget declared means OK', statsTables({ ...META, loadBudget: undefined }, STATS).load.budget === null);
  check('stats: a missed deadline is not OK', statsTables(META, { ...STATS, runs: STATS.runs.map((r, i) => i === 0 ? { ...r, miss: 1 } : r) }).runnables[0].ok === false);
  check('stats: final run', st.final === true);
  check('stats: nothing before both events', statsTables(META, null) === null && statsTables(null, STATS) === null);
}

// ---------------------------------------------------------------- I3: stacks
{
  const meta = { ...META, stacks: [{ name: 'Task_5ms', size: 424 }, { name: 'Task_10ms', size: 504 }, { name: 'Task_100ms', size: 680 },
                                   { name: 'Interrupt stack', size: 304 }], stackBudget: { total: 2048, marginPct: 20 } };
  const stats = { ...STATS, isrs: [{ ...STATS.isrs[0], stack: 64 }, { ...STATS.isrs[1], stack: 176 }], stacks: [{ peak: 336 }, { peak: 400 }, { peak: 544 }, { peak: 112 }] };
  const st = statsTables(meta, stats);
  check('stacks: the reference sizes are OK', st.stacks.every((x) => x.ok), JSON.stringify(st.stacks));
  check('stacks: the interrupt stack needs every ISR nested', st.stacks[3].peak === 112 && st.stacks[3].need === 240);
  check('stacks: RAM total against the budget', eq(st.stackRam, { total: 1912, budget: 2048, ok: true }));
  const small = statsTables({ ...meta, stacks: meta.stacks.map((x, i) => (i === 0 ? { ...x, size: 400 } : x)) }, stats);
  check('stacks: a peak above 80 % of the size is not OK', small.stacks[0].ok === false && Math.round(small.stacks[0].pct) === 84);
  const big = statsTables({ ...meta, stacks: meta.stacks.map((x) => ({ ...x, size: 1024 })) }, stats);
  check('stacks: the default sizes break the RAM budget', big.stackRam.ok === false && big.stackRam.total === 4096);
  check('stacks: none before I3', eq(statsTables(META, STATS).stacks, []) && statsTables(META, STATS).stackRam === null);
}

// ---------------------------------------------------------------- formatting
check('fmtNs ns', fmtNs(40) === '40 ns');
check('fmtNs µs', fmtNs(50650) === '50.7 µs');
check('fmtNs ms', fmtNs(4400160) === '4.4 ms');

{
  const k = timeTicks(4.3e6, 20e6, 10);
  check('ticks: 20 ms in at most 10 ticks is a 2 ms step', k.step === 2e6 && k.list[0] === 6e6 && k.list.length === 10, JSON.stringify(k));
  check('ticks: a 2 ms step is labelled in whole ms', k.label(6e6) === '6 ms');
  const f = timeTicks(1429000, 2000, 8);
  check('ticks: 2 µs in at most 8 ticks is a 500 ns step, labelled to 0.1 µs', f.step === 500 && f.label(1429500) === '1.4295 ms', JSON.stringify(f));
}

// I4: the start-up (EcuM's init lists, from the reference build's events): StartOS between ListOne and ListTwo; it outlives osMeta
{
  const tl = new Timeline();
  check('start-up: none before EcuM', startupRows(tl.startup) === null);
  tl.add({ type: 'ecumMeta', t: 0, configured: 1, lists: { Zero: ['Det.Init'], One: ['Mcu.Init', 'Comms.Init'], Two: ['Rte.Start'] } });
  tl.add({ type: 'ecum', t: 0, list: 'Zero', item: 'Det.Init', ns: 0, ok: 1 });
  tl.add({ type: 'ecum', t: 0, list: 'One', item: 'Mcu.Init', ns: 0, ok: 1 });
  tl.add({ type: 'ecum', t: 50830, list: 'One', item: 'Comms.Init', ns: 378580, ok: 0 });
  tl.add(META);
  tl.add({ type: 'ecum', t: 429500, list: 'Two', item: 'Rte.Start', ns: 50, ok: 1 });
  const su = startupRows(tl.startup);
  check('start-up: the rows in the order they ran, StartOS before ListTwo',
        eq(su.rows.map((r) => r.name), ['Det.Init', 'Mcu.Init', 'Comms.Init', 'StartOS', 'Rte.Start']) && su.rows[3].t === META.t && su.configured,
        JSON.stringify(su.rows));
  check('start-up: a failed init function is not ok', su.rows[2].ok === false && su.rows[4].ok === true);
  const late = new Timeline();
  late.add({ type: 'ecumHistory', meta: tl.startup.meta, items: tl.startup.items, startOs: tl.startup.startOs });
  late.add(META);
  check('start-up: a late page gets the same rows from ecumHistory', eq(startupRows(late.startup), su));
  const d = new Timeline();
  d.add({ type: 'ecumMeta', t: 0, configured: 0, lists: { Zero: [], One: ['Mcu.Init'], Two: [] } });
  d.add({ type: 'ecum', t: 0, list: 'One', item: 'Mcu.Init', ns: 0, ok: 1 });
  d.add(META);
  check('start-up: without an EcuM module, StartOS comes last', !startupRows(d.startup).configured &&
        eq(startupRows(d.startup).rows.map((r) => r.name), ['Mcu.Init', 'StartOS']));
}

// I6: the Modes log (from the reference build's step 24 run): BswM's rules and actions, EcuM's shutdown, KL15 and the supply; it outlives osMeta
{
  const tl = new Timeline();
  const evs = [
    { type: 'switch', t: 600e6, pin: 'P00.8', closed: false },
    { type: 'switch', t: 600e6, pin: 'P00.7', closed: false },                  // the door switch: not a mode
    { type: 'bswm', t: 622430000, ev: 'mode', port: 'P_Kl15', mode: 0, text: '0' },   // modes are not logged, rules and actions are
    { type: 'bswm', t: 622430000, ev: 'rule', rule: 'R_Kl15Off', result: 'TRUE' },
    { type: 'bswm', t: 622430000, ev: 'action', action: 'A_StartPostRun', ok: 1 },
    { type: 'ecumDown', t: 1132429500, caller: 0, target: 'OFF' },
    { type: 'osDown', t: 1132429500 },
    { type: 'power', t: 1132487240, state: 'off', text: 'TCAN2451 Sleep by SPI: VCC1 off' },
    { type: 'partner', t: 1400e6, dom1: 5000, rec: 5000, dom2: 5000 },
    { type: 'boot', t: 1402010950, n: 2 },
    { type: 'warn', t: 1402010960, text: 'floating input P00.7' },               // not EcuM's or BswM's: not a mode
  ];
  for (const e of evs) tl.add(e);
  tl.add(META);
  check('modes: the log keeps the life of the ECU, in order, across StartOS',
        eq(tl.modes.map((m) => m.text), ['KL15 off', 'rule R_Kl15Off TRUE', 'action A_StartPostRun', 'EcuM_GoDownHaltPoll (target OFF)',
                                         'ShutdownOS', 'VCC1 off: the ECU sleeps', 'CAN wake-up pattern', 'boot 2']), JSON.stringify(tl.modes));
  check('modes: a failed action and EcuM\'s warning are bad',
        modeText({ type: 'bswm', ev: 'action', action: 'A_X', ok: 0 }).kind === 'bad' &&
        modeText({ type: 'warn', text: 'EcuM: the TCAN2451 did not go to Sleep' }).kind === 'bad');
  for (let i = 0; i < MODES_KEEP + 5; i++) tl.add({ type: 'bswm', t: 2e9 + i, ev: 'action', action: 'A_StartPostRun', ok: 1 });
  check('modes: the log keeps the newest MODES_KEEP rows', tl.modes.length === MODES_KEEP && tl.modes[MODES_KEEP - 1].t === 2e9 + MODES_KEEP + 4);
  const late = new Timeline();
  late.add({ type: 'modesHistory', events: tl.modes });
  check('modes: a late page gets the log from modesHistory', eq(late.modes, tl.modes));
}

console.log(`RESULT timeline_view: ${passed}/${passed + failed} passed`);
process.exit(failed ? 1 : 0);
