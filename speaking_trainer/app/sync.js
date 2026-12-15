// Shares progress between devices through a secret gist in the learner's own GitHub account.
import { cleanWord } from './score.js';
import { parseBackup } from './store.js';
import { storageKey } from './course.js';
import { mergeListen } from './listen.js';

export const FILE = storageKey('speaking-trainer') + '.json';
const KEY = storageKey('speaking-trainer-sync'), API = 'https://api.github.com';      // the code is kept apart from the progress, so it is never in a backup or in the gist

/* ---------- merging: pure, and the same whichever device starts ---------- */
const sessionKey = h => JSON.stringify([h.date, h.lesson, h.score, h.wpm, h.secs]);
const sorted = o => Object.fromEntries(Object.keys(o).sort().map(k => [k, o[k]]));
const compare = (a, b) => a < b ? -1 : a > b ? 1 : 0;

export function merge(a, b) {
  const history = [...new Map([...a.history, ...b.history].map(h => [sessionKey(h), h])).entries()].sort(([k, x], [l, y]) => compare(x.date, y.date) || compare(k, l)).map(([, h]) => h);
  const weak = {}, mastered = [], gone = {};
  const words = new Set([a, b].flatMap(s => [...Object.keys(s.weak), ...s.mastered]).filter(w => w && cleanWord(w) === w));
  for (const w of [...words].sort()) {
    // Each device's last word on it. The latest counts; at the same moment, the more careful one (still weak, lower box).
    const views = [a, b].flatMap(s => [...Object.hasOwn(s.weak, w) ? [{ at: s.weak[w].at ?? Date.parse(s.weak[w].last), x: s.weak[w] }] : [], ...s.mastered.includes(w) ? [{ at: s.gone?.[w] ?? 0, x: null }] : []]);
    const { at, x } = views.sort((p, q) => q.at - p.at || (p.x ? 0 : 1) - (q.x ? 0 : 1) || (p.x?.box ?? 0) - (q.x?.box ?? 0) || compare(p.x?.due, q.x?.due))[0];
    if (x) weak[w] = { box: x.box, due: x.due, misses: Math.max(...views.map(v => v.x?.misses ?? 0)), last: x.last, at };
    else { mastered.push(w); gone[w] = at; }
  }
  const vocab = {}, [av, bv] = [a.vocab ?? {}, b.vocab ?? {}];            // a device with an older version has none
  for (const w of [...new Set([...Object.keys(av), ...Object.keys(bv)])].filter(w => w && cleanWord(w) === w).sort()) {
    const views = [av, bv].flatMap(v => Object.hasOwn(v, w) ? [v[w]] : []).sort((p, q) => (q.at ?? 0) - (p.at ?? 0) || p.box - q.box || compare(p.due, q.due));
    vocab[w] = { ...views[0], misses: Math.max(...views.map(v => v.misses)) };
  }
  return { ...a, history, weak, mastered, gone, vocab, listen: mergeListen(a.listen, b.listen) };
}
// What goes to the other devices: not the settings, and not a session that is still open.
export const shared = s => { const { history, weak, mastered, gone, vocab, listen } = merge(s, s); return { v: 1, history, weak: sorted(weak), mastered, gone: sorted(gone), vocab: sorted(vocab), listen }; };
const same = (a, b) => JSON.stringify(shared(a)) === JSON.stringify(shared(b));

/* ---------- GitHub ---------- */
class Problem extends Error { constructor(kind, text) { super(text); Object.assign(this, { kind, text }); } }
const REFUSED = 'GitHub didn’t accept this code. It may be mistyped or expired. Create a new one and enter it here.';

// getState: the live progress. apply(changes): put merged progress into it and save. onStatus: something to show has changed.
export function createSync({ getState, apply, onStatus = () => {}, storage = localStorage, fetch: send = (...a) => fetch(...a), file = FILE, key = KEY }) {
  const NAME = `Progress of the speaking trainer${file === 'speaking-trainer.json' ? '' : ` (${file})`}`;
  const read = () => { try { return JSON.parse(storage.getItem(key)) ?? {}; } catch { return {}; } };
  const write = c => storage.setItem(key, JSON.stringify(c));
  let problem = null, running = null, again = false;

  async function call(token, path, method = 'GET', body) {
    let r;
    try { r = await send(API + path, { method, cache: 'no-store', headers: { Authorization: `Bearer ${token}`, Accept: 'application/vnd.github+json', 'X-GitHub-Api-Version': '2022-11-28', ...body && { 'Content-Type': 'application/json' } }, body: body && JSON.stringify(body) }); }
    catch { throw new Problem('offline', 'GitHub can’t be reached. Your progress is saved here and will sync when you’re online.'); }
    if (r.ok) return r.json();
    if (r.status === 404) return null;
    if (r.status === 401) throw new Problem('auth', REFUSED);
    if (r.status === 429 || (r.status === 403 && (r.headers.get('x-ratelimit-remaining') === '0' || r.headers.get('retry-after')))) throw new Problem('later', 'GitHub asks to wait a little. Syncing will be tried again later.');
    if (r.status === 403) throw new Problem('auth', 'This code isn’t allowed to write gists. Create one with the Gists permission set to “Read and write”.');
    throw new Problem('later', `GitHub had a problem (${r.status}). Syncing will be tried again later.`);
  }
  async function find(token) {
    const mine = [];
    for (let page = 1; page <= 10; page++) { const list = await call(token, `/gists?per_page=100&page=${page}`) ?? []; mine.push(...list.filter(g => g.files?.[file])); if (list.length < 100) break; }
    return mine.sort((a, b) => compare(a.created_at, b.created_at))[0]?.id;      // the oldest, so that all devices agree
  }
  const files = s => ({ files: { [file]: { content: JSON.stringify(shared(s), null, 1) } } });

  async function once(config) {
    const { token } = config;
    let gist = config.gist && await call(token, `/gists/${config.gist}`);
    if (!gist) { const id = await find(token); gist = id && await call(token, `/gists/${id}`); }
    if (!gist) {
      gist = await call(token, '/gists', 'POST', { description: NAME, public: false, ...files(getState()) });
      if (!gist) throw new Problem('auth', 'This code isn’t allowed to write gists. Create one with the Gists permission set to “Read and write”.');
      return gist.id;
    }
    let theirs; try { theirs = parseBackup(gist.files[file].content); } catch { throw new Problem('damaged', `The progress stored on GitHub is damaged, so nothing was changed. Delete the gist “${NAME}” on GitHub, then sync again.`); }
    const mine = getState(), both = merge(mine, theirs);                              // read now, not before the request: the learner may have gone on
    if (!same(mine, both)) { const { history, weak, mastered, gone, vocab, listen } = both; apply({ history, weak, mastered, gone, vocab, listen }); }
    if (!same(theirs, both) && !await call(token, `/gists/${gist.id}`, 'PATCH', files(both))) throw new Problem('auth', 'This code isn’t allowed to write gists. Create one with the Gists permission set to “Read and write”.');
    return gist.id;
  }

  async function loop(config) {
    do {
      again = false; problem = null; onStatus();
      try { const gist = await once(config); config = { ...config, gist, last: Date.now() }; if (running) write(config); }
      catch (e) { problem = e instanceof Problem ? e : new Problem('later', 'Syncing didn’t work. It will be tried again later.'); }
    } while (again && !problem);
    return !problem;
  }
  function start(config) {
    if (running) { again = true; return running; }
    const mine = running = loop(config).finally(() => { if (running === mine) running = null; onStatus(); });
    return mine;
  }

  return {
    run: async () => { const c = read(); if (c.token) await start(c); },
    async connect(text) {
      const token = text.trim();
      if (!/^[\w-]{20,}$/.test(token)) { problem = new Problem('auth', 'This doesn’t look like a GitHub code. It starts with github_pat_.'); onStatus(); return; }
      if (running) await running;
      await start({ token });                  // the code is only kept once it has worked
    },
    disconnect() { running = null; again = false; problem = null; storage.removeItem(key); onStatus(); },
    status: () => { const c = read(); return { connected: Boolean(c.token), busy: Boolean(running), last: c.last ?? null, problem }; },
  };
}
