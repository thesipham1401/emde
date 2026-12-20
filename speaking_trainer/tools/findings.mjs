// What /improve-trainer has checked and found, in review/findings.json. Usage (from speaking_trainer):
//   node tools/findings.mjs next [dental|work] [1-10]     the lessons to check now, one line per course
//   node tools/findings.mjs known dental 1-10             open and rejected findings of these lessons, as JSON
//   node tools/findings.mjs add found.json                add a list of findings; says which ones were known already
//   node tools/findings.mjs checked dental 1-10           these lessons have been checked today
//   node tools/findings.mjs list [open|fixed|rejected]    most severe first (open if not given)
//   node tools/findings.mjs set 1,3 fixed|rejected|open
import { createHash } from 'node:crypto';
import fs from 'node:fs';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { PACKS } from '../app/lessons.js';
import { dateKey, warmSet } from '../app/schedule.js';
import { VI } from '../app/vi.js';

const KINDS = ['english', 'vietnamese', 'feedback', 'screen', 'error'], SEVERITIES = ['high', 'medium', 'low'], STATUSES = ['open', 'fixed', 'rejected'], MOST = 15;
export const newReview = () => ({ v: 1, checked: { dental: {}, work: {} }, findings: [] });

export function parseLessons(text, course) {
  const last = PACKS[course].lessons.length, out = new Set(), refuse = () => { throw new Error(`Which lessons? Use numbers from 1 to ${last}, such as 1-10 or 3,5. Got “${text}”.`); };
  for (const part of String(text).split(',')) {
    const m = part.trim().match(/^(\d+)(?:-(\d+))?$/); if (!m) refuse();
    const a = Number(m[1]), b = Number(m[2] ?? m[1]); if (a < 1 || b < a || b > last) refuse();
    for (let n = a; n <= b; n++) out.add(n);
  }
  return [...out].sort((a, b) => a - b);
}

// Everything the learner reads in a lesson, in both languages: when it changes, the lesson needs another look.
export function lessonHash(course, id) {
  const lesson = PACKS[course].lessons[id - 1], sound = PACKS[course].sounds[lesson.sound], set = warmSet(lesson), texts = [];
  (function collect(x) { if (typeof x === 'string') texts.push(x); else if (x && typeof x === 'object') Object.values(x).forEach(collect); })([lesson, sound.pairs.slice(set * 4, set * 4 + 4), sound.phrases[set], sound.tip, sound.vi]);
  return createHash('sha256').update(JSON.stringify(texts.map(t => [t, VI[course].meaning(t) ?? null]))).digest('hex').slice(0, 12);
}

// Lessons never checked, or changed since, come first; then those checked longest ago. Without a course, half from each.
export function nextLessons(state, { course, count = 10, hash = lessonHash } = {}) {
  if (!course) { const half = Math.ceil(count / 2); return [...nextLessons(state, { course: 'dental', count: half, hash }), ...nextLessons(state, { course: 'work', count: count - half, hash })]; }
  const when = id => { const c = state.checked[course][id]; return c && c.content === hash(course, id) ? c.date : ''; };
  return PACKS[course].lessons.map(l => [when(l.id), l.id]).sort((a, b) => a[0].localeCompare(b[0]) || a[1] - b[1]).slice(0, count).map(([, id]) => [course, id]);
}

function refuseBad(f, i) {
  const no = why => { throw new Error(`Finding ${i + 1}: ${why}`); };
  if (!Object.hasOwn(PACKS, f.course ?? '')) no('course must be dental or work');
  if (!PACKS[f.course].lessons.some(l => l.id === f.lesson)) no(`no lesson ${f.lesson}`);
  if (!KINDS.includes(f.kind)) no(`kind must be one of ${KINDS.join(', ')}`);
  if (!SEVERITIES.includes(f.severity)) no(`severity must be one of ${SEVERITIES.join(', ')}`);
  for (const k of ['item', 'proof', 'problem', 'fix']) if (typeof f[k] !== 'string' || !f[k].trim()) no(`${k} is missing`);
}
// A problem of the same kind at the same place is the same finding, however it is worded.
export function addFindings(state, list, date) {
  if (!Array.isArray(list) || list.length > MOST) throw new Error(`Expected a list of at most ${MOST} findings.`);
  list.forEach(refuseBad);
  const added = [], skipped = [], place = f => JSON.stringify([f.course, f.lesson, f.kind, f.item.trim()]);
  for (const { course, lesson, item, kind, severity, proof, problem, fix } of list) {
    const f = { id: Math.max(0, ...state.findings.map(x => x.id)) + 1, course, lesson, item: item.trim(), kind, severity, proof, problem, fix, status: 'open', found: date };
    if (state.findings.some(x => x.status !== 'fixed' && place(x) === place(f))) skipped.push(f); else { state.findings.push(f); added.push(f); }
  }
  return { added, skipped };
}

export function setStatus(state, ids, status) {
  if (!STATUSES.includes(status)) throw new Error(`The status must be one of ${STATUSES.join(', ')}.`);
  const found = ids.map(id => state.findings.find(f => f.id === id) ?? (() => { throw new Error(`There is no finding ${id}.`); })());
  for (const f of found) f.status = status;
}
export function markChecked(state, course, ids, date, hash = lessonHash) { for (const id of ids) state.checked[course][id] = { date, content: hash(course, id) }; }

// 1,2,3,5 as 1-3,5
const ranges = ids => ids.reduce((out, n) => { const last = out.at(-1); if (last && last[1] === n - 1) last[1] = n; else out.push([n, n]); return out; }, []).map(([a, b]) => a === b ? a : `${a}-${b}`).join(',');

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const file = fileURLToPath(new URL('../review/findings.json', import.meta.url)), state = JSON.parse(fs.readFileSync(file, 'utf8')), [what, a, b] = process.argv.slice(2), today = dateKey(new Date());
  const keep = () => fs.writeFileSync(file, JSON.stringify(state, null, 2) + '\n');
  const known = c => { if (!Object.hasOwn(PACKS, c ?? '')) throw new Error('Which course? dental or work.'); return c; };
  const show = f => `${f.id}. [${f.severity}] ${f.course} ${f.lesson}, ${f.kind}${f.kind === 'vietnamese' ? ' (please confirm)' : ''}: ${f.item}\n   ${f.problem}\n   Proof: ${f.proof}\n   Fix: ${f.fix}`;
  const ranked = list => [...list].sort((x, y) => SEVERITIES.indexOf(x.severity) - SEVERITIES.indexOf(y.severity) || x.id - y.id).map(show).join('\n') || 'None.';
  try {
    if (what === 'next') {
      const chosen = b ? parseLessons(b, known(a)).map(n => [a, n]) : nextLessons(state, { course: a && known(a) });
      for (const c of ['dental', 'work']) { const ids = chosen.filter(x => x[0] === c).map(x => x[1]).sort((x, y) => x - y); if (ids.length) console.log(c, ranges(ids)); }
    } else if (what === 'known') { const ids = parseLessons(b, known(a)); console.log(JSON.stringify(state.findings.filter(f => f.course === a && ids.includes(f.lesson) && f.status !== 'fixed').map(({ lesson, item, kind, problem, status }) => ({ lesson, item, kind, problem, status })))); }
    else if (what === 'add') { const r = addFindings(state, JSON.parse(fs.readFileSync(a, 'utf8')), today); keep(); console.log(ranked(r.added)); if (r.skipped.length) console.log(`\n${r.skipped.length} already known.`); }
    else if (what === 'checked') { const ids = parseLessons(b, known(a)); markChecked(state, a, ids, today); keep(); console.log(`Checked today: ${a} ${ranges(ids)}`); }
    else if (what === 'list') console.log(ranked(state.findings.filter(f => f.status === (a ?? 'open'))));
    else if (what === 'set') { setStatus(state, String(a).split(',').map(Number), b); keep(); console.log(`${a}: ${b}`); }
    else throw new Error('Use next, known, add, checked, list or set. See the top of tools/findings.mjs.');
  } catch (e) { console.error(e.message); process.exitCode = 1; }
}
