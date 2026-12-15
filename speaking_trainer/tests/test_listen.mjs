import { test, eq, ok } from './harness.mjs';
import { CALLS } from '../app/dental-calls.js';
import { BOOKING, CONSULT, shown, check, recordListen, mergeListen } from '../app/listen.js';
import { VI } from '../app/vi.js';
import { cleanWord } from '../app/score.js';
import { newState } from '../app/schedule.js';
import { parseBackup } from '../app/store.js';
const marks = s => /[àáảãạăằắẳẵặâầấẩẫậđèéẻẽẹêềếểễệìíỉĩịòóỏõọôồốổỗộơờớởỡợùúủũụưừứửữựỳýỷỹỵ]/i.test(s);

test('calls: twelve bookings and eight implant consultations, in order', () => { eq(CALLS.map(c => c.id), Array.from({ length: 20 }, (_, i) => i + 1)); eq(CALLS.map(c => c.kind), [...Array(12).fill('booking'), ...Array(8).fill('consult')]); eq(CALLS.map(c => c.level), [1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 2, 2, 2, 2, 3, 3, 3, 3]); eq(new Set(CALLS.map(c => c.title)).size, 20); });
test('calls: the form has name, day, time and problem (and the phone at level 3); a consultation note 3 to 5 of its fields', () => {
  for (const c of CALLS) {
    const keys = c.form.map(f => f.key);
    if (c.kind === 'booking') eq(keys, BOOKING.map(([k]) => k).filter(k => k !== 'phone' || c.level === 3), c.id);
    else { ok(keys.length >= 3 && keys.length <= 5, c.id); eq(keys, CONSULT.map(([k]) => k).filter(k => keys.includes(k)), c.id); }
    for (const f of c.form) { eq(f.options.length, 4, `${c.id} ${f.key}`); eq(new Set(f.options).size, 4, `${c.id} ${f.key}`); ok(f.options.includes(f.answer), `${c.id} ${f.key}`); }
  }
});
test('calls: a conversation of both voices, every line translated', () => {
  for (const c of CALLS) { ok(c.lines.length >= 6, c.id); eq(new Set(c.lines.map(l => l[0])), new Set(['p', 'c']), c.id); for (const [, en, vi] of c.lines) { ok(en && !/\d/.test(en), en); ok(marks(vi), `${c.id}: ${en} / ${vi}`); eq(/\?/.test(vi), /\?/.test(en), `${c.id}: ${en} / ${vi}`); } }
});
test('calls: every word has a meaning', () => { const words = new Set(CALLS.flatMap(c => c.lines.flatMap(l => l[1].split(/\s+/))).map(cleanWord).filter(Boolean)); eq([...words].filter(w => !VI.dental.words.get(w)), []); });
test('calls: the answer moves around', () => { const at = CALLS.flatMap(c => c.form.map((f, n) => shown(f.options, c.id, n).indexOf(f.answer))); eq(new Set(at).size, 4); });

test('listen: each field right or wrong, empty is wrong', () => {
  const call = { form: [{ key: 'name', answer: 'A', options: [] }, { key: 'day', answer: 'Monday', options: [] }, { key: 'time', answer: '9:00', options: [] }, { key: 'reason', answer: 'X', options: [] }] };
  const r = check(call, { name: 'A', day: 'Sunday', time: '9:00' });
  eq(r.fields.map(f => f.ok), [true, false, true, false]); eq(r.pct, 50); eq(r.fields[1], { key: 'day', answer: 'Monday', chosen: 'Sunday', ok: false }); eq(r.fields[3].chosen, null);
});
test('listen: the best score is kept', () => { const s = newState(); recordListen(s, 3, 60, 10); recordListen(s, 3, 40, 20); eq(s.listen[3], { best: 60, at: 10 }); recordListen(s, 3, 100, 30); eq(s.listen[3], { best: 100, at: 30 }); const old = { ...newState() }; delete old.listen; recordListen(old, 1, 75, 5); eq(old.listen, { 1: { best: 75, at: 5 } }); });
test('listen: merging keeps the higher best of each call', () => { eq(mergeListen({ 1: { best: 50, at: 9 }, 2: { best: 100, at: 1 } }, { 1: { best: 75, at: 2 }, 3: { best: 25, at: 3 } }), { 1: { best: 75, at: 2 }, 2: { best: 100, at: 1 }, 3: { best: 25, at: 3 } }); eq(mergeListen(undefined, { 1: { best: 5, at: 1 } }), { 1: { best: 5, at: 1 } }); });
test('listen: kept in a backup, and a damaged entry is refused', () => {
  const s = { ...newState(), listen: { 2: { best: 80, at: 1 } } }; eq(parseBackup(JSON.stringify(s)).listen, { 2: { best: 80, at: 1 } });
  let refused = false; try { parseBackup(JSON.stringify({ ...newState(), listen: { 2: { best: 'x' } } })); } catch { refused = true; } ok(refused);
});
