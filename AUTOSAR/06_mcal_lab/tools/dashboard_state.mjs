// dashboard_state.mjs - what the bridge (dashboard.mjs) remembers of the program, so that a page joining late can be brought up to date.
// A module of its own so that tests/test_dashboard.mjs can feed it synthetic events without starting the bridge or the program.
import { JobTable, LoadStats } from './spi_view.mjs';
import { addMode } from './timeline_view.mjs';

const RECENT = 500;
// the SPI tab's history for a late page (M3d): the newest events of each kind, replayed in arrival order
const BUS_KEEP = { spi: 4000, job: 400, load: 200, dma: 200 };
// the Timeline tab's history for a late page (integration lab, I1): the newest OS events, about 2 s of the reference app
const OS_KEEP = 6000;
let state;
export function resetState() {
  state = { scenario: null, meta: null, chips: null, clock: null, time: null, regs: new Map(), pins: new Map(), switches: new Map(),
            chipState: new Map(), sensors: new Map(), recent: [], power: null, ended: null,
            comms: null, jobs: new JobTable(), load: new LoadStats(), bus: [], busCount: { spi: 0, job: 0, load: 0, dma: 0 }, busSeq: 0,
            osMeta: null, osStats: null, os: [], ecum: null, modes: [] };
}

export function remember(ev) {
  addMode(state.modes, ev);   // I6: the Modes log (only its events)
  switch (ev.type) {
    case 'meta': state.meta = ev; break;
    case 'scenario': state.scenario = ev; break;
    case 'chips': state.chips = ev; break;
    case 'chip': state.chipState.set(ev.idx, ev); break;
    case 'sensor': state.sensors.set(ev.name, ev); break;
    case 'clock': state.clock = ev; break;
    case 'time': state.time = ev; break;
    case 'power': if (ev.state === 'off') state.power = ev; break;   // a late page needs to know the MCU is off, until its next boot
    case 'boot': state.power = null; break;
    case 'pin': state.pins.set(ev.pin, ev); break;
    case 'switch': state.switches.set(ev.pin, ev); break;
    case 'end': case 'exit': state.ended = ev; break;
    case 'comms': state.comms = ev; state.jobs.reset(ev.items); state.load.reset(); break;   // a new Comms_Init: new statistics
    case 'job': state.jobs.add(ev); break;
    case 'load': state.load.add(ev); break;
    case 'ecumMeta': state.ecum = { meta: ev, items: [], startOs: null }; break;   // I4: a new start-up
    case 'ecum': if (state.ecum) state.ecum.items.push({ ...ev, afterStartOS: state.ecum.startOs !== null }); break;
    case 'osMeta':   // StartOS again: a new timeline
      if (state.ecum && state.ecum.startOs === null) state.ecum.startOs = ev.t;
      state.osMeta = ev; state.osStats = null; state.os = [];
      break;
    case 'osStats': state.osStats = ev; break;
    case 'task': case 'isr': case 'run': case 'oserr': case 'lock': case 'race':
      state.os.push(ev);
      if (state.os.length > 2 * OS_KEEP) state.os.splice(0, state.os.length - OS_KEEP);
      break;
    default: break;
  }
  if (ev.type in BUS_KEEP) {
    state.bus.push(ev);
    state.busCount[ev.type]++;
    // drop the oldest of a kind that is over its share; compacted in one pass once the list is twice the total
    if (state.bus.length > 2 * Object.values(BUS_KEEP).reduce((a, b) => a + b, 0)) {
      const over = {};
      for (const k of Object.keys(BUS_KEEP)) over[k] = Math.max(0, state.busCount[k] - BUS_KEEP[k]);
      state.bus = state.bus.filter((e) => { if (over[e.type] > 0) { over[e.type]--; state.busCount[e.type]--; return false; } return true; });
    }
  }
  if (ev.type === 'reg') state.regs.set(`${ev.periph}.${ev.reg}`, ev);
  if (['reg', 'irq', 'gpt', 'det', 'warn', 'switch', 'chip', 'sensor', 'power', 'boot', 'partner', 'oserr', 'race'].includes(ev.type)) {
    state.recent.push(ev);
    if (state.recent.length > RECENT) state.recent.shift();
  }
}

export function snapshot() {
  const out = [];
  if (state.meta) out.push(state.meta);
  if (state.scenario) out.push(state.scenario);
  if (state.chips) out.push(state.chips);
  if (state.clock) out.push(state.clock);
  // reg/switch/chip/sensor snapshot items only restore the page state; the history item fills the log
  for (const ev of [...state.regs.values(), ...state.switches.values(), ...state.chipState.values(), ...state.sensors.values()]) {
    out.push({ ...ev, snap: true });
  }
  if (state.power) out.push({ ...state.power, snap: true });
  out.push(...state.pins.values());
  out.push({ type: 'history', events: state.recent });
  if (state.comms) out.push(state.comms);
  if (state.comms || state.bus.length) {
    out.push({ type: 'spiStats', jobs: state.jobs.rows(), load: state.load.summary() });
    const left = { ...BUS_KEEP }, keep = [];
    for (let i = state.bus.length - 1; i >= 0; i--) { const e = state.bus[i]; if (left[e.type]-- > 0) keep.push(e); }
    out.push({ type: 'busHistory', events: keep.reverse() });
  }
  if (state.ecum) out.push({ type: 'ecumHistory', ...state.ecum });   // before osMeta, which keeps it
  if (state.modes.length) out.push({ type: 'modesHistory', events: state.modes.slice() });   // I6
  if (state.osMeta) {
    out.push(state.osMeta);
    if (state.osStats) out.push(state.osStats);
    out.push({ type: 'osHistory', events: state.os.slice(-OS_KEEP) });
  }
  if (state.time) out.push(state.time);
  if (state.ended) out.push(state.ended);
  return out;
}

