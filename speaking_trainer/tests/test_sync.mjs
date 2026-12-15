import { test, eq, ok } from './harness.mjs';
import { merge, shared, createSync, FILE } from '../app/sync.js';
import { newState, recordWord, addDays } from '../app/schedule.js';
import { parseBackup } from '../app/store.js';
import { fakeGithub } from './fake_github.js';
const D = '2026-12-13', GOOD = 'github_pat_good_0123456789', day = (date, lesson, secs = 600) => ({ date, lesson, score: 80, wpm: 100, secs });
const state = (history = [], words = []) => { const s = newState(); s.history = history; for (const [w, good, d, at] of words) recordWord(s, w, good, d, at); return s; };
const box = () => ({ d: {}, getItem(k) { return this.d[k] ?? null; }, setItem(k, v) { this.d[k] = v; }, removeItem(k) { delete this.d[k]; } });
const device = (gh, s = newState()) => { const d = { state: s, box: box(), saves: 0 }; d.sync = createSync({ getState: () => d.state, apply: x => { Object.assign(d.state, x); d.saves++; }, storage: d.box, fetch: (...a) => gh.fetch(...a) }); return d; };
const remote = gh => JSON.parse(Object.values(gh.gists)[0].files[FILE].content);

test('merge: sessions from both devices, each once', () => { const a = state([day(D, 1), day(addDays(D, 1), 2)]), b = state([day(D, 1), day(D, 3)]); eq(merge(a, b).history.map(h => h.lesson), [1, 3, 2]); });
test('merge: the order of devices and repeats make no difference', () => {
  const a = state([day(D, 1)], [['sensor', false, D, 10], ['board', false, D, 11]]), b = state([day(D, 2)], [['sensor', false, D, 20], ['driver', false, D, 5]]), c = state([day(D, 4)], [['board', false, addDays(D, 1), 99]]);
  eq(shared(merge(a, b)), shared(merge(b, a))); eq(shared(merge(merge(a, b), b)), shared(merge(a, b))); eq(shared(merge(merge(a, b), c)), shared(merge(a, merge(b, c))));
});
test('merge: the latest attempt at a word wins', () => {
  const a = state([], [['sensor', false, D, 10]]), b = structuredClone(a); recordWord(b, 'sensor', true, addDays(D, 1), 20);
  eq(merge(a, b).weak.sensor.box, 1); eq(merge(b, a).weak.sensor.box, 1);
  recordWord(a, 'sensor', false, addDays(D, 2), 30); eq(merge(a, b).weak.sensor.box, 0); eq(merge(a, b).weak.sensor.misses, 2);
});
test('merge: a mastered word doesn’t come back from the other device, unless missed later', () => {
  const a = state([], [['sensor', false, D, 10]]), b = structuredClone(a); let d = D; for (const [n, at] of [[1, 20], [2, 30], [5, 40]]) { d = addDays(d, n); recordWord(b, 'sensor', true, d, at); }
  eq(b.mastered, ['sensor']); eq(merge(a, b).weak, {}); eq(merge(a, b).mastered, ['sensor']);
  recordWord(a, 'sensor', false, addDays(d, 1), 50); const m = merge(a, b); eq(Object.keys(m.weak), ['sensor']); eq(m.mastered, []);
});
test('merge: progress from before syncing existed', () => { const old = { ...newState(), weak: { sensor: { box: 0, due: D, misses: 1, last: D } }, mastered: ['board'] }; delete old.gone; const m = merge(parseBackup(JSON.stringify(old)), newState()); eq(Object.keys(m.weak), ['sensor']); eq(m.mastered, ['board']); });
test('merge: settings and the open session stay on the device', () => { const a = state(), b = state(); a.settings = { rate: 1 }; a.current = { x: 1 }; b.settings = { rate: 2 }; eq([merge(a, b).settings, merge(a, b).current], [{ rate: 1 }, { x: 1 }]); ok(!('settings' in shared(a)) && !('current' in shared(a))); });

test('sync: the first device creates a secret gist, the second finds it', async () => {
  const gh = fakeGithub(), pc = device(gh, state([day(D, 1)], [['sensor', false, D, 1]])), phone = device(gh, state([day(D, 2)]));
  await pc.sync.connect(GOOD); eq(pc.sync.status().problem, null); eq(Object.values(gh.gists).map(g => g.public), [false]); eq(remote(gh).history.length, 1);
  await phone.sync.connect(GOOD); eq(Object.keys(gh.gists).length, 1); eq(phone.state.history.length, 2); eq(Object.keys(phone.state.weak), ['sensor']);
  await pc.sync.run(); eq(pc.state.history.length, 2);
});
test('sync: nothing is written when nothing changed', async () => { const gh = fakeGithub(), pc = device(gh, state([day(D, 1)])); await pc.sync.connect(GOOD); gh.log.length = 0; const n = pc.saves; await pc.sync.run(); eq(gh.log.filter(x => !x.startsWith('GET')), []); eq(pc.saves, n); });
test('sync: the code never gets into the progress or the gist', async () => { const gh = fakeGithub(), pc = device(gh, state([day(D, 1)])); await pc.sync.connect(GOOD); ok(!JSON.stringify(pc.state).includes('github_pat')); ok(!JSON.stringify(gh.gists).includes('github_pat')); });
test('sync: a wrong code is refused and not kept', async () => { const gh = fakeGithub(), pc = device(gh); await pc.sync.connect('github_pat_wrong_0123456789'); eq(pc.sync.status().connected, false); eq(pc.sync.status().problem.kind, 'auth'); ok(!JSON.stringify(pc.box.d).includes('wrong')); await pc.sync.connect('hello wörld'); eq(pc.sync.status().problem.kind, 'auth'); });
test('sync: a code without the Gists permission is explained', async () => { const gh = fakeGithub(); gh.readOnly = true; const pc = device(gh); await pc.sync.connect(GOOD); eq(pc.sync.status().connected, false); ok(/Gists/.test(pc.sync.status().problem.text)); });
test('sync: offline keeps everything and catches up later', async () => {
  const gh = fakeGithub(), pc = device(gh); await pc.sync.connect(GOOD); gh.offline = true; pc.state.history.push(day(D, 5)); await pc.sync.run();
  eq(pc.sync.status().problem.kind, 'offline'); eq(pc.sync.status().connected, true); eq(pc.state.history.length, 1); gh.offline = false; await pc.sync.run(); eq(pc.sync.status().problem, null); eq(remote(gh).history.length, 1);
});
test('sync: too many requests is not a wrong code', async () => { const gh = fakeGithub(), pc = device(gh); await pc.sync.connect(GOOD); gh.limited = true; await pc.sync.run(); eq(pc.sync.status().problem.kind, 'later'); });
test('sync: damaged data on GitHub is never overwritten', async () => { const gh = fakeGithub(), pc = device(gh, state([day(D, 1)])); await pc.sync.connect(GOOD); const g = Object.values(gh.gists)[0]; g.files[FILE].content = '{oops'; pc.state.history.push(day(D, 2)); await pc.sync.run(); eq(pc.sync.status().problem.kind, 'damaged'); eq(g.files[FILE].content, '{oops'); eq(pc.state.history.length, 2); });
test('sync: a deleted gist is made again', async () => { const gh = fakeGithub(), pc = device(gh, state([day(D, 1)])); await pc.sync.connect(GOOD); for (const k of Object.keys(gh.gists)) delete gh.gists[k]; await pc.sync.run(); eq(remote(gh).history.length, 1); });
test('sync: work done while syncing is kept', async () => {
  const gh = fakeGithub(), pc = device(gh, state([day(D, 1)])); await pc.sync.connect(GOOD); const real = gh.fetch; let once = true;
  gh.fetch = async (...a) => { const r = await real(...a); if (once) { once = false; pc.state.history.push(day(D, 7)); } return r; };
  await pc.sync.run(); eq(pc.state.history.length, 2); eq(remote(gh).history.length, 2);
});
test('sync: two requests at once run one after the other', async () => { const gh = fakeGithub(), pc = device(gh, state([day(D, 1)])); await pc.sync.connect(GOOD); const first = pc.sync.run(); pc.state.history.push(day(D, 8)); await Promise.all([first, pc.sync.run()]); eq(remote(gh).history.length, 2); });
test('sync: disconnecting forgets the code, keeps the progress', async () => { const gh = fakeGithub(), pc = device(gh, state([day(D, 1)])); await pc.sync.connect(GOOD); pc.sync.disconnect(); eq(pc.box.d, {}); eq(pc.state.history.length, 1); gh.log.length = 0; await pc.sync.run(); eq(gh.log, []); });
test('backup: sessions of lessons added later are accepted', () => { const s = state([day(D, 45), day(D, 99)]); eq(parseBackup(JSON.stringify(s)).history.length, 2); });
test('sync: another course keeps its own file and settings', async () => {
  const gh = fakeGithub(), d = { state: state([day(D, 1)]), box: box() };
  d.sync = createSync({ getState: () => d.state, apply: x => Object.assign(d.state, x), storage: d.box, fetch: (...a) => gh.fetch(...a), file: 'speaking-trainer-dental.json', key: 'speaking-trainer-sync-dental' });
  await d.sync.connect(GOOD); const g = Object.values(gh.gists)[0];
  eq(Object.keys(g.files), ['speaking-trainer-dental.json']); eq(Object.keys(d.box.d), ['speaking-trainer-sync-dental']);
  const work = device(gh); await work.sync.connect(GOOD); eq(Object.keys(gh.gists).length, 2); eq(work.state.history.length, 0);
});
test('merge: listening scores travel, the higher best of each call wins', () => {
  const a = state(), b = state(); a.listen = { 1: { best: 50, at: 1 } }; b.listen = { 1: { best: 100, at: 2 }, 4: { best: 75, at: 3 } };
  eq(merge(a, b).listen, { 1: { best: 100, at: 2 }, 4: { best: 75, at: 3 } }); eq(shared(merge(a, b)).listen, merge(b, a).listen);
  const old = state(); delete old.listen; eq(merge(old, b).listen, b.listen);
});
