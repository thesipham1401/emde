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

/* ---------- one sync at a time, whatever keeps the file ---------- */
export class Problem extends Error { constructor(kind, text) { super(text); Object.assign(this, { kind, text }); } }
export const progressText = s => JSON.stringify(shared(s), null, 1);

// store: open(config) → { config, text } or null when there is no file yet; create(config, text) → config; save(config, text). Each may throw a Problem.
// damaged: what to say when the stored file can't be read. forget(config, problem): the config to keep after a problem, or undefined to keep it as it was.
export function createSyncCore({ getState, apply, onStatus, storage, key, store, damaged, forget = () => undefined }) {
  const read = () => { try { return JSON.parse(storage.getItem(key)) ?? {}; } catch { return {}; } };
  const write = c => storage.setItem(key, JSON.stringify(c));
  let problem = null, running = null, again = false;

  async function once(config) {
    const got = await store.open(config);
    if (!got) return store.create(config, progressText(getState()));
    let theirs; try { theirs = parseBackup(got.text); } catch { throw new Problem('damaged', damaged); }
    const mine = getState(), both = merge(mine, theirs);                              // read now, not before the request: the learner may have gone on
    if (!same(mine, both)) { const { history, weak, mastered, gone, vocab, listen } = both; apply({ history, weak, mastered, gone, vocab, listen }); }
    if (!same(theirs, both)) await store.save(got.config, progressText(both));
    return got.config;
  }
  async function loop(config) {
    do {
      again = false; problem = null; onStatus();
      try { config = { ...await once(config), last: Date.now() }; if (running) write(config); }
      catch (e) {
        problem = e instanceof Problem ? e : new Problem('later', 'Syncing didn’t work. It will be tried again later.');
        const kept = forget(config, problem); if (kept && running && read().last !== undefined) write(kept);
      }
    } while (again && !problem);
    return !problem;
  }
  function start(config) {
    if (running) { again = true; return running; }
    const mine = running = loop(config).finally(() => { if (running === mine) running = null; onStatus(); });
    return mine;
  }
  return {
    read, write, start,
    get running() { return running; },
    setProblem(p) { problem = p; onStatus(); },
    stop() { running = null; again = false; problem = null; storage.removeItem(key); onStatus(); },
    status: () => ({ busy: Boolean(running), last: read().last ?? null, problem }),
  };
}

/* ---------- GitHub ---------- */
const REFUSED = 'GitHub didn’t accept this code. It may be mistyped or expired. Create a new one and enter it here.';
const NO_WRITE = 'This code isn’t allowed to write gists. Create one with the Gists permission set to “Read and write”.';

// getState: the live progress. apply(changes): put merged progress into it and save. onStatus: something to show has changed.
export function createSync({ getState, apply, onStatus = () => {}, storage = localStorage, fetch: send = (...a) => fetch(...a), file = FILE, key = KEY }) {
  const NAME = `Progress of the speaking trainer${file === 'speaking-trainer.json' ? '' : ` (${file})`}`;

  async function call(token, path, method = 'GET', body) {
    let r;
    try { r = await send(API + path, { method, cache: 'no-store', headers: { Authorization: `Bearer ${token}`, Accept: 'application/vnd.github+json', 'X-GitHub-Api-Version': '2022-11-28', ...body && { 'Content-Type': 'application/json' } }, body: body && JSON.stringify(body) }); }
    catch { throw new Problem('offline', 'GitHub can’t be reached. Your progress is saved here and will sync when you’re online.'); }
    if (r.ok) return r.json();
    if (r.status === 404) return null;
    if (r.status === 401) throw new Problem('auth', REFUSED);
    if (r.status === 429 || (r.status === 403 && (r.headers.get('x-ratelimit-remaining') === '0' || r.headers.get('retry-after')))) throw new Problem('later', 'GitHub asks to wait a little. Syncing will be tried again later.');
    if (r.status === 403) throw new Problem('auth', NO_WRITE);
    throw new Problem('later', `GitHub had a problem (${r.status}). Syncing will be tried again later.`);
  }
  async function find(token) {
    const mine = [];
    for (let page = 1; page <= 10; page++) { const list = await call(token, `/gists?per_page=100&page=${page}`) ?? []; mine.push(...list.filter(g => g.files?.[file])); if (list.length < 100) break; }
    return mine.sort((a, b) => compare(a.created_at, b.created_at))[0]?.id;      // the oldest, so that all devices agree
  }
  const files = text => ({ files: { [file]: { content: text } } });

  const core = createSyncCore({ getState, apply, onStatus, storage, key,
    damaged: `The progress stored on GitHub is damaged, so nothing was changed. Delete the gist “${NAME}” on GitHub, then sync again.`,
    store: {
      async open(config) {
        let gist = config.gist && await call(config.token, `/gists/${config.gist}`);
        if (!gist) { const id = await find(config.token); gist = id && await call(config.token, `/gists/${id}`); }
        return gist && { config: { ...config, gist: gist.id }, text: gist.files[file].content };
      },
      async create(config, text) {
        const gist = await call(config.token, '/gists', 'POST', { description: NAME, public: false, ...files(text) });
        if (!gist) throw new Problem('auth', NO_WRITE);
        return { ...config, gist: gist.id };
      },
      async save(config, text) { if (!await call(config.token, `/gists/${config.gist}`, 'PATCH', files(text))) throw new Problem('auth', NO_WRITE); },
    } });

  return {
    run: async () => { const c = core.read(); if (c.token) await core.start(c); },
    async connect(text) {
      const token = text.trim();
      if (!/^[\w-]{20,}$/.test(token)) { core.setProblem(new Problem('auth', 'This doesn’t look like a GitHub code. It starts with github_pat_.')); return; }
      if (core.running) await core.running;
      await core.start({ token });                  // the code is only kept once it has worked
    },
    disconnect: () => core.stop(),
    status: () => ({ ...core.status(), connected: Boolean(core.read().token) }),
  };
}
