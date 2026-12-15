// Listening: hear a phone call, fill in the booking form, check it. Best score per call, merged across devices by the higher one.
export const FIELDS = [['name', 'Name', 'Tên'], ['phone', 'Phone', 'Số điện thoại'], ['day', 'Day', 'Ngày'], ['time', 'Time', 'Giờ'], ['reason', 'Problem', 'Vấn đề']];

// The options of field n of a call, in a fixed order that moves the answer around from call to call.
export const shown = (options, id, n) => { const k = (id * 3 + n) % options.length; return [...options.slice(k), ...options.slice(0, k)]; };

// answers: { key: chosen option }. A field left empty is wrong.
export function check(call, answers) {
  const fields = call.form.map(f => ({ key: f.key, answer: f.answer, chosen: answers[f.key] ?? null, ok: answers[f.key] === f.answer }));
  return { fields, pct: Math.round(100 * fields.filter(f => f.ok).length / fields.length) };
}

export function recordListen(state, id, pct, at = Date.now()) {
  state.listen ??= {};
  const old = Object.hasOwn(state.listen, id) ? state.listen[id] : null;
  if (!old || pct > old.best) state.listen[id] = { best: pct, at };
}

export function mergeListen(a = {}, b = {}) {
  const out = {};
  for (const id of [...new Set([...Object.keys(a), ...Object.keys(b)])].sort((x, y) => x - y)) {
    const views = [a, b].flatMap(s => Object.hasOwn(s, id) ? [s[id]] : []).sort((p, q) => q.best - p.best || (p.at ?? 0) - (q.at ?? 0));
    out[id] = views[0];
  }
  return out;
}
