import { test, eq, ok } from './harness.mjs';
import { createDriveSync, SCOPE } from '../app/drive.js';
import { newState } from '../app/schedule.js';
import { FILE } from '../app/sync.js';
import { fakeGoogle } from './fake_google.js';
const D = '2026-12-16', day = (date, lesson) => ({ date, lesson, score: 80, wpm: 100, secs: 600 });
const state = (history = []) => { const s = newState(); s.history = history; return s; };
const box = () => ({ d: {}, getItem(k) { return this.d[k] ?? null; }, setItem(k, v) { this.d[k] = v; }, removeItem(k) { delete this.d[k]; } });
const device = (g, s = state(), extra = {}) => { const d = { state: s, box: box(), saves: 0, clock: 1e12 }; d.sync = createDriveSync({ getState: () => d.state, apply: x => { Object.assign(d.state, x); d.saves++; }, storage: d.box, fetch: (...a) => g.fetch(...a), clientId: 'app.apps.googleusercontent.com', google: () => g.google, now: () => d.clock, ...extra }); return d; };
const stored = (g, who = 'lan@gmail.com') => Object.values(g.files).filter(f => f.owner === who).map(f => ({ name: f.name, parents: f.parents, data: JSON.parse(f.content) }));

test('drive: not offered without a client ID', () => { const g = fakeGoogle(); eq(device(g, state(), { clientId: '' }).sync.offered(), false); eq(device(g).sync.offered(), true); });
test('drive: the first device makes a file in the hidden app folder, the second finds it', async () => {
  const g = fakeGoogle(), pc = device(g, state([day(D, 1)])), phone = device(g, state([day(D, 2)]));
  await pc.sync.signIn(); eq(pc.sync.status().problem, null); eq(pc.sync.status().email, 'lan@gmail.com');
  const [f] = stored(g); eq([f.name, f.parents], [FILE, ['appDataFolder']]); eq(f.data.history.length, 1);
  ok(g.asked[0].scope === SCOPE && g.asked[0].prompt === 'select_account', g.asked[0]);
  await phone.sync.signIn(); eq(stored(g).length, 1); eq(phone.state.history.length, 2); await pc.sync.run(); eq(pc.state.history.length, 2);
});
test('drive: the token never gets into the progress, the file or a backup', async () => {
  const g = fakeGoogle(), pc = device(g, state([day(D, 1)])); await pc.sync.signIn();
  ok(!JSON.stringify(pc.state).includes('ya29') && !Object.values(g.files)[0].content.includes('ya29')); ok(Object.keys(pc.box.d).every(k => k.includes('google')));
});
test('drive: after an hour it asks for one tap, and syncs again after it', async () => {
  const g = fakeGoogle(), pc = device(g, state([day(D, 1)])); await pc.sync.signIn(); g.log.length = 0;
  pc.clock += 3600 * 1000; pc.state.history.push(day(D, 3)); await pc.sync.run();
  eq(pc.sync.status().problem.kind, 'signin'); eq(pc.sync.status().connected, true); eq(pc.sync.needsSignIn(), true); eq(g.log, []);
  await pc.sync.signIn(); eq(g.asked.at(-1).prompt, ''); eq(g.asked.at(-1).login_hint, 'lan@gmail.com'); eq(pc.sync.status().problem, null); eq(stored(g)[0].data.history.length, 2);
});
test('drive: a token Google no longer accepts means sign in again', async () => {
  const g = fakeGoogle(), pc = device(g, state([day(D, 1)])); await pc.sync.signIn(); g.expire(); await pc.sync.run();
  eq(pc.sync.status().problem.kind, 'signin'); eq(pc.sync.needsSignIn(), true); eq(pc.sync.status().connected, true);
});
test('drive: nothing is written when nothing changed', async () => {
  const g = fakeGoogle(), pc = device(g, state([day(D, 1)])); await pc.sync.signIn(); g.log.length = 0; const n = pc.saves; await pc.sync.run();
  eq(g.log, [`GET /drive/v3/files/${Object.keys(g.files)[0]}?media`]); eq(pc.saves, n);
});
test('drive: each account and each course has its own file', async () => {
  const g = fakeGoogle(), lan = device(g, state([day(D, 1)])); await lan.sync.signIn();
  g.next = { email: 'minh@gmail.com' }; const minh = device(g); await minh.sync.signIn(); eq(minh.state.history.length, 0); eq(stored(g, 'minh@gmail.com').length, 1);
  g.next = { email: 'lan@gmail.com' }; const dental = device(g, state([day(D, 9)]), { file: 'speaking-trainer-dental.json', key: 'speaking-trainer-google-dental' }); await dental.sync.signIn();
  eq(stored(g).map(f => f.name).sort(), ['speaking-trainer-dental.json', 'speaking-trainer.json']); eq(dental.state.history.map(h => h.lesson), [9]);
});
test('drive: signing in with another account on the same device uses that account’s file', async () => {
  const g = fakeGoogle(), pc = device(g, state([day(D, 1)])); await pc.sync.signIn(); pc.sync.signOut(); pc.clock += 1;
  g.next = { email: 'minh@gmail.com' }; await pc.sync.signIn(); eq(pc.sync.status().email, 'minh@gmail.com'); eq(stored(g, 'minh@gmail.com').length, 1);
});
test('drive: cancelling, closing the window or refusing Drive is explained and nothing is kept', async () => {
  for (const [next, kind] of [[{ error: 'access_denied' }, 'signin'], [{ closed: true }, 'signin'], [{ email: 'lan@gmail.com', noDrive: true }, 'allow']]) {
    const g = fakeGoogle(); g.next = next; const pc = device(g); await pc.sync.signIn();
    eq(pc.sync.status().problem.kind, kind, JSON.stringify(next)); eq(pc.sync.status().connected, false); eq(Object.keys(g.files).length, 0);
  }
});
test('drive: offline keeps everything and catches up later', async () => {
  const g = fakeGoogle(), pc = device(g); await pc.sync.signIn(); g.offline = true; pc.state.history.push(day(D, 5)); await pc.sync.run();
  eq(pc.sync.status().problem.kind, 'offline'); eq(pc.sync.status().connected, true); g.offline = false; await pc.sync.run(); eq(pc.sync.status().problem, null); eq(stored(g)[0].data.history.length, 1);
});
test('drive: damaged data in Drive is never overwritten', async () => {
  const g = fakeGoogle(), pc = device(g, state([day(D, 1)])); await pc.sync.signIn(); const f = Object.values(g.files)[0]; f.content = '{broken';
  pc.state.history.push(day(D, 2)); await pc.sync.run(); eq(pc.sync.status().problem.kind, 'damaged'); eq(f.content, '{broken'); eq(pc.state.history.length, 2);
});
test('drive: a deleted file is made again', async () => {
  const g = fakeGoogle(), pc = device(g, state([day(D, 1)])); await pc.sync.signIn(); for (const k of Object.keys(g.files)) delete g.files[k];
  await pc.sync.run(); eq(pc.sync.status().problem, null); eq(stored(g)[0].data.history.length, 1);
});
test('drive: signing out forgets the account, keeps the progress', async () => {
  const g = fakeGoogle(), pc = device(g, state([day(D, 1)])); await pc.sync.signIn(); pc.sync.signOut();
  eq(pc.box.d, {}); eq(pc.sync.status().connected, false); eq(pc.state.history.length, 1); g.log.length = 0; await pc.sync.run(); eq(g.log, []);
});
test('drive: Google not loaded yet is explained', async () => { const g = fakeGoogle(), pc = device(g, state(), { google: () => undefined }); await pc.sync.signIn(); eq(pc.sync.status().problem.kind, 'later'); eq(pc.sync.status().connected, false); });
