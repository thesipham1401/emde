// timeline_view.mjs - the Timeline tab's logic (integration lab, I1, I2): what ran on the CPU when, from the OS's trace events
// (osMeta, task, isr, run, oserr, osStats; I2: lock, race; I4: ecumMeta, ecum; docs/2026-12-22-integration-lab-design.md §9, §12, §15). No DOM here: tools/dashboard.html draws,
// tests/test_timeline_view.mjs tests. Node 22 or a browser, no packages.
//
// The model mirrors os/Os_Trace.c: a stack of running contexts (tasks and ISRs). Every event closes the open bar of the context on top
// and opens the next one, so a task interrupted by an ISR, or preempted by a more urgent task, shows a gap in its run bar and a
// "ready" bar instead. Rows: the ISRs (the counter's first), the tasks by priority (most urgent first), Idle.

export const KEEP_NS = 2e9;          // segments and marks older than this behind the newest event are dropped
export const MAX_SEGMENTS = 60000;

export class Timeline {
  constructor() { this.startup = null; this.modes = []; this.reset(null); }   // startup (I4) and modes (I6) outlive reset: they span StartOS

  reset(meta) {
    this.meta = meta;
    this.stats = null;
    this.segs = [];        // { row, t0, t1, kind: 'run' | 'ready' | 'idle', label? }, closed bars, oldest first
    this.open = new Map(); // row -> { t0, kind } of the bar being drawn now
    this.marks = [];       // { row, t, kind: 'act' | 'lost' | 'miss' | 'err', text }
    this.stack = [];       // the running contexts, bottom first: { row, kind: 'task' | 'isr', id }
    this.ready = new Set();// task ids activated and not started
    this.runs = [];        // { row, t0, t1, name }: runnable spans, drawn inside their task's bar
    this.openRuns = new Map();
    this.locks = [];       // { row, t0, t1, name, kind: 'res' | 'int' }: a lock held by the context of that row (I2)
    this.openLocks = new Map();
    this.now = meta ? meta.t : 0;
    this.t0 = meta ? meta.t : 0;
    this.errors = [];
    if (meta) this.openBar(this.idleRow(), meta.t, 'idle');
  }

  // a page that joins late gets the newest OS events only (tools/dashboard_state.mjs): what ran before the first of them is not known,
  // so nothing is drawn before it, not even Idle; a context whose start was cut off ends without a bar
  replay(events) {
    if (!this.meta || !events.length) return;
    const stats = this.stats;
    this.reset(this.meta);
    this.stats = stats;
    this.open.clear();
    this.t0 = this.now = events[0].t;
    this.openBar(this.idleRow(), events[0].t, 'idle');
    this.cut = events[0].t;
    for (const ev of events) this.add(ev);
  }

  // ---------------------------------------------------------------- rows
  rows() {
    if (!this.meta) return [];
    const isrs = this.meta.isrs.map((x, i) => ({ key: `i${i}`, kind: 'isr', id: i, label: x.name, sub: `${x.source} · prio ${x.prio}` }));
    const tasks = this.meta.tasks.map((x, i) => ({ key: `t${i}`, kind: 'task', id: i, label: x.name, sub: `prio ${x.prio} · ${x.sched}`, prio: x.prio }))
      .sort((a, b) => b.prio - a.prio || a.id - b.id);
    return [...isrs, ...tasks, { key: 'idle', kind: 'idle', id: 0, label: 'Idle', sub: 'no task, no ISR' }];
  }
  taskRow(id) { return `t${id}`; }
  isrRow(id) { return `i${id}`; }
  idleRow() { return 'idle'; }

  openBar(row, t, kind) { this.open.set(row, { t0: t, kind }); }
  closeBar(row, t) {
    const o = this.open.get(row);
    if (!o) return;
    this.open.delete(row);
    if (t > o.t0) this.segs.push({ row, t0: o.t0, t1: t, kind: o.kind });
  }

  // the context on top stops running at t: its run bar closes; a task waits (ready) until it runs again
  suspendTop(t) {
    const top = this.stack[this.stack.length - 1];
    if (!top) { this.closeBar(this.idleRow(), t); return; }
    this.closeBar(top.row, t);
    if (top.kind === 'task') this.openBar(top.row, t, 'ready');
  }
  resumeTop(t) {
    const top = this.stack[this.stack.length - 1];
    if (!top) { this.openBar(this.idleRow(), t, 'idle'); return; }
    this.closeBar(top.row, t);
    this.openBar(top.row, t, 'run');
  }

  // ---------------------------------------------------------------- events
  add(ev) {
    switch (ev.type) {
      case 'ecumMeta': this.startup = { meta: ev, items: [], startOs: null }; return true;   // a new start-up (I4)
      case 'ecum': if (this.startup) this.startup.items.push({ ...ev, afterStartOS: this.startup.startOs !== null }); return true;
      case 'ecumHistory': this.startup = { meta: ev.meta, items: ev.items, startOs: ev.startOs }; return true;   // a late page
      case 'modesHistory': this.modes = ev.events.slice(); return true;   // a late page (I6)
      case 'bswm': case 'ecumDown': case 'osDown': case 'power': case 'boot': case 'partner': case 'switch': case 'warn':
        return addMode(this.modes, ev);
      case 'osMeta':
        if (this.startup && this.startup.startOs === null) this.startup.startOs = ev.t;
        this.reset(ev);
        return true;
      case 'osStats': this.stats = ev; return true;
      case 'oserr': this.errors.push(ev); if (this.errors.length > 200) this.errors.shift();
        this.marks.push({ row: this.stack.length ? this.stack[this.stack.length - 1].row : this.idleRow(), t: ev.t, kind: 'err', text: `${ev.service} ${ev.error}: ${ev.text}` });
        return true;
      default: break;
    }
    if (!this.meta || !['task', 'isr', 'run', 'lock', 'race'].includes(ev.type)) return false;
    const t = ev.t;
    if (t > this.now) this.now = t;
    if (ev.type === 'task') this.task(ev, t);
    else if (ev.type === 'isr') this.isr(ev, t);
    else if (ev.type === 'lock') this.lock(ev, t);
    else if (ev.type === 'race') this.race(ev, t);
    else this.run(ev, t);
    this.prune();
    return true;
  }

  task(ev, t) {
    const row = this.taskRow(ev.id);
    switch (ev.ev) {
      case 'act':
        this.marks.push({ row, t, kind: 'act', text: 'activated' });
        if (!this.stack.some((c) => c.kind === 'task' && c.id === ev.id) && !this.ready.has(ev.id)) { this.ready.add(ev.id); this.openBar(row, t, 'ready'); }
        break;
      case 'lost': this.marks.push({ row, t, kind: 'lost', text: 'activation lost (E_OS_LIMIT)' }); break;
      case 'pre':   // the start that follows closes the preempted task's bar; on a late page the task may be new to us: it was running
        if (!this.stack.some((c) => c.kind === 'task' && c.id === ev.id)) {
          this.suspendTop(t);
          this.stack.push({ row, kind: 'task', id: ev.id });
          this.openBar(row, t, 'run');
        }
        break;
      case 'start':
        this.suspendTop(t);
        this.ready.delete(ev.id);
        this.closeBar(row, t);
        this.stack.push({ row, kind: 'task', id: ev.id });
        this.openBar(row, t, 'run');
        break;
      case 'end': {
        const i = this.stack.map((c) => c.row).lastIndexOf(row);
        this.closeBar(row, t);
        if (i < 0) break;   // its start was before a late page's history
        this.stack.splice(i, 1);
        this.resumeTop(t);
        break;
      }
      case 'res': break;   // the end before it resumed the task already
      default: break;
    }
    // a task activated again while it runs or waits (multiple activation) stays as it is
  }

  isr(ev, t) {
    const row = this.isrRow(ev.id);
    if (ev.ev === 'enter') {
      this.suspendTop(t);
      this.stack.push({ row, kind: 'isr', id: ev.id });
      this.openBar(row, t, 'run');
    } else {
      const i = this.stack.map((c) => c.row).lastIndexOf(row);
      this.closeBar(row, t);
      if (i < 0) return;
      this.stack.splice(i, 1);
      this.resumeTop(t);
    }
  }

  run(ev, t) {
    const top = [...this.stack].reverse().find((c) => c.kind === 'task');
    const r = this.meta.runnables[ev.id];
    if (!r) return;
    if (ev.ev === 'begin') { this.openRuns.set(ev.id, { row: top ? top.row : this.idleRow(), t0: t, name: r.name }); return; }
    const o = this.openRuns.get(ev.id);
    this.openRuns.delete(ev.id);
    if (o) this.runs.push({ ...o, t1: t });
    if (ev.miss) this.marks.push({ row: o ? o.row : this.idleRow(), t, kind: 'miss', text: `${r.name} missed its deadline: response ${(ev.resp / 1e3).toFixed(1)} µs, deadline ${r.deadlineUs} µs` });
  }

  topRow() { return this.stack.length ? this.stack[this.stack.length - 1].row : this.idleRow(); }

  lock(ev, t) {
    const l = (this.meta.locks || [])[ev.id];
    if (!l) return;
    if (ev.ev === 'get') { this.openLocks.set(ev.id, { row: this.topRow(), t0: t, name: l.name, kind: l.kind }); return; }
    const o = this.openLocks.get(ev.id);
    this.openLocks.delete(ev.id);
    if (o) this.locks.push({ ...o, t1: t });
  }

  // a race event names its context: the row of that task or ISR
  rowOf(name) {
    const i = this.meta.isrs.findIndex((x) => x.name === name);
    if (i >= 0) return this.isrRow(i);
    const k = this.meta.tasks.findIndex((x) => x.name === name);
    return k >= 0 ? this.taskRow(k) : this.topRow();
  }
  race(ev, t) {
    this.marks.push({ row: this.rowOf(ev.ctx), t, kind: ev.kind === 'torn' ? 'torn' : 'race', text: ev.text });
  }

  prune() {
    const cut = this.now - KEEP_NS;
    const drop = (arr, key) => { let k = 0; while (k < arr.length && arr[k][key] < cut) k++; if (k) arr.splice(0, k); };
    drop(this.segs, 't1');
    drop(this.marks, 't');
    drop(this.runs, 't1');
    drop(this.locks, 't1');
    if (this.segs.length > MAX_SEGMENTS) this.segs.splice(0, this.segs.length - MAX_SEGMENTS);
  }

  // ---------------------------------------------------------------- queries for drawing
  // the bars of [a, b], the open ones drawn up to now
  barsIn(a, b) {
    const out = [];
    for (const s of this.segs) if (s.t1 >= a && s.t0 <= b) out.push(s);
    for (const [row, o] of this.open) if (this.now >= a && o.t0 <= b) out.push({ row, t0: o.t0, t1: this.now, kind: o.kind, open: true });
    return out;
  }
  marksIn(a, b) { return this.marks.filter((m) => m.t >= a && m.t <= b); }
  runsIn(a, b) {
    const out = this.runs.filter((r) => r.t1 >= a && r.t0 <= b);
    for (const o of this.openRuns.values()) if (o.t0 <= b) out.push({ ...o, t1: this.now, open: true });
    return out;
  }
  locksIn(a, b) {
    const out = this.locks.filter((l) => l.t1 >= a && l.t0 <= b);
    for (const o of this.openLocks.values()) if (o.t0 <= b) out.push({ ...o, t1: this.now, open: true });
    return out;
  }
  // what the row was doing at t: the bar, or null
  barAt(row, t) {
    for (const s of this.barsIn(t, t)) if (s.row === row && t >= s.t0 && t <= s.t1) return s;
    return null;
  }
}

// ---------------------------------------------------------------- the statistics tables (the last osStats against osMeta)
export function statsTables(meta, stats) {
  if (!meta || !stats) return null;
  const span = Math.max(stats.t - meta.t, 1);
  const tasks = meta.tasks.map((x, i) => ({ ...x, ...stats.tasks[i], cpu: 100 * stats.tasks[i].exec / span })).sort((a, b) => b.prio - a.prio);
  const isrs = meta.isrs.map((x, i) => ({ ...x, ...stats.isrs[i], cpu: 100 * stats.isrs[i].exec / span }));
  const runnables = meta.runnables.map((x, i) => {
    const s = stats.runs[i] || { runs: 0, miss: 0, respMax: 0 };
    const expected = Math.floor(span / 1000 / x.periodUs);
    return { ...x, ...s, expected, frac: s.respMax / (x.deadlineUs * 1000), ok: s.miss === 0 && Math.abs(s.runs - expected) <= 1 };
  });
  const budget = meta.loadBudget ?? null;
  // I2: the locks against their budgets (µs), the shared data
  const lb = meta.lockBudgetUs || null;
  const locks = (meta.locks || []).map((x, i) => {
    const s = (stats.locks || [])[i] || { n: 0, holdMax: 0 };
    const b = lb ? lb[x.kind] : null;
    return { ...x, ...s, budgetUs: b, ok: b === null || s.holdMax <= b * 1000 };
  });
  const data = (meta.data || []).map((name, i) => {
    const s = (stats.data || [])[i] || { acc: 0, races: 0, torn: 0 };
    return { name, ...s, ok: s.races === 0 && s.torn === 0 };
  });
  // I3: the stacks; the interrupt stack needs every ISR nested (the sum of what each used itself); none before I3
  const sb = meta.stackBudget || null;
  const nested = isrs.reduce((a, x) => a + (x.stack || 0), 0);
  const stacks = (meta.stacks || []).map((x, i) => {
    const peak = ((stats.stacks || [])[i] || { peak: 0 }).peak;
    const need = x.name === 'Interrupt stack' ? Math.max(peak, nested) : peak;
    return { ...x, peak, need, pct: 100 * need / (x.size || 1), ok: need * 100 <= x.size * (100 - (sb ? sb.marginPct : 0)) };
  });
  const stackTotal = stacks.reduce((a, x) => a + x.size, 0);
  const stackRam = stacks.length ? { total: stackTotal, budget: sb ? sb.total : null, ok: !sb || stackTotal <= sb.total } : null;
  return { tasks, isrs, runnables, locks, data, stacks, stackRam, load: { ...stats.load, budget, ok: budget === null || stats.load.max <= budget },
           errors: stats.errors, final: !!stats.final };
}

// ---------------------------------------------------------------- formatting
// ---------------------------------------------------------------- the modes (I6): the ECU's life as BswM, EcuM and the board saw it
export const MODES_KL15_PIN = 'P00.8';
export const MODES_KEEP = 60;
// the text of an event for the Modes log, or null when it is not one; tools/modes.py judges them (build.py modes, step 24)
export function modeText(ev) {
  switch (ev.type) {
    case 'bswm':
      if (ev.ev === 'rule') return { text: `rule ${ev.rule} ${ev.result}`, kind: 'rule' };
      if (ev.ev === 'action') return { text: `action ${ev.action}${ev.ok === 0 ? ' E_NOT_OK' : ''}`, kind: ev.ok === 0 ? 'bad' : 'action' };
      if (ev.ev === 'abort') return { text: `list ${ev.list} aborted`, kind: 'bad' };
      return null;
    case 'ecumDown': return { text: `EcuM_GoDownHaltPoll (target ${ev.target})`, kind: 'down' };
    case 'osDown': return { text: 'ShutdownOS', kind: 'down' };
    case 'power': return { text: ev.state === 'off' ? 'VCC1 off: the ECU sleeps' : 'VCC1 on', kind: 'power' };
    case 'boot': return { text: `boot ${ev.n}`, kind: 'power' };
    case 'partner': return { text: 'CAN wake-up pattern', kind: 'power' };
    case 'switch': return ev.pin === MODES_KL15_PIN ? { text: `KL15 ${ev.closed ? 'on' : 'off'}`, kind: 'kl15' } : null;
    case 'warn': return /EcuM|BswM/.test(ev.text || '') ? { text: ev.text, kind: 'bad' } : null;
    default: return null;
  }
}
export function addMode(list, ev) {
  const m = modeText(ev);
  if (!m) return false;
  list.push({ t: ev.t, ...m });
  if (list.length > MODES_KEEP) list.splice(0, list.length - MODES_KEEP);
  return true;
}

// ---------------------------------------------------------------- the start-up (I4): the init functions in the order they ran, StartOS
// between them; tools/timing.py judges the order (build.py timing, step 23), the page only shows it
export function startupRows(startup) {
  if (!startup) return null;
  const rows = [];
  let shown = false;
  for (const x of startup.items) {
    if (x.afterStartOS && !shown) { rows.push({ name: 'StartOS', marker: true, t: startup.startOs }); shown = true; }
    rows.push({ name: x.item, list: x.list, t: x.t, ns: x.ns, ok: !!x.ok });
  }
  if (!shown && startup.startOs !== null) rows.push({ name: 'StartOS', marker: true, t: startup.startOs });
  return { configured: !!startup.meta.configured, lists: startup.meta.lists, rows };
}

export function fmtNs(ns) {
  const a = Math.abs(ns);
  return a >= 1e6 ? Math.round(ns / 1e3) / 1e3 + ' ms' : a >= 1e3 ? Math.round(ns / 1e2) / 10 + ' µs' : Math.round(ns) + ' ns';
}

// ---------------------------------------------------------------- the time axis: ticks at 1, 2 or 5 × 10^n ns, at most maxTicks in [t0, t0 + span]
export function timeTicks(t0, span, maxTicks) {
  const raw = span / Math.max(maxTicks, 1);
  let step = 1e12;
  for (let p = 0; p <= 12; p++) { const c = [1, 2, 5].map((m) => m * 10 ** p).find((v) => v >= raw); if (c !== undefined) { step = c; break; } }
  const list = [];
  for (let t = Math.ceil(t0 / step) * step; t <= t0 + span && list.length < 1000; t += step) list.push(t);
  // a label shows the absolute time in ms with as many decimals as the step needs
  const dec = Math.max(0, Math.min(6, 6 - Math.floor(Math.log10(step) + 1e-9)));
  return { step, list, label: (t) => (t / 1e6).toFixed(dec) + ' ms' };
}
