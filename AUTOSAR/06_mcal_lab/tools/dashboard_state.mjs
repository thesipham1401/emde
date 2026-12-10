// dashboard_state.mjs - what the bridge (dashboard.mjs) remembers of the program, so that a page joining late can be brought up to date.
// A module of its own so that tests/test_dashboard.mjs can feed it synthetic events without starting the bridge or the program.
const RECENT = 500;
let state;
export function resetState() {
  state = { meta: null, chips: null, clock: null, time: null, regs: new Map(), pins: new Map(), switches: new Map(),
            chipState: new Map(), sensors: new Map(), recent: [], power: null, ended: null };
}

export function remember(ev) {
  switch (ev.type) {
    case 'meta': state.meta = ev; break;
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
    default: break;
  }
  if (ev.type === 'reg') state.regs.set(`${ev.periph}.${ev.reg}`, ev);
  if (['reg', 'irq', 'gpt', 'det', 'warn', 'switch', 'chip', 'sensor', 'power', 'boot', 'partner'].includes(ev.type)) {
    state.recent.push(ev);
    if (state.recent.length > RECENT) state.recent.shift();
  }
}

export function snapshot() {
  const out = [];
  if (state.meta) out.push(state.meta);
  if (state.chips) out.push(state.chips);
  if (state.clock) out.push(state.clock);
  // reg/switch/chip/sensor snapshot items only restore the page state; the history item fills the log
  for (const ev of [...state.regs.values(), ...state.switches.values(), ...state.chipState.values(), ...state.sensors.values()]) {
    out.push({ ...ev, snap: true });
  }
  if (state.power) out.push({ ...state.power, snap: true });
  out.push(...state.pins.values());
  out.push({ type: 'history', events: state.recent });
  if (state.time) out.push(state.time);
  if (state.ended) out.push(state.ended);
  return out;
}

