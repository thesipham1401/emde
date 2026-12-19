// Shares progress between devices through the learner's own Google Drive, after signing in with Google.
// The file sits in the app's hidden folder (appDataFolder): the app sees only its own files there, nothing else in Drive.
// Sign-in uses Google Identity Services: an access token that lasts about an hour, asked for again with one tap.
import { storageKey } from './course.js';
import { FILE, Problem, createSyncCore } from './sync.js';

// The OAuth client ID of this app (Google Cloud console → Credentials → OAuth client ID, type Web application).
// It names the app, not a person, so it can be public. Empty: signing in with Google isn't offered.
export const CLIENT_ID = '';
export const SCOPE = 'https://www.googleapis.com/auth/drive.appdata';
export const GIS = 'https://accounts.google.com/gsi/client';
const API = 'https://www.googleapis.com/drive/v3', UPLOAD = 'https://www.googleapis.com/upload/drive/v3';
const KEY = storageKey('speaking-trainer-google');                   // the token is kept apart from the progress, so it is never in a backup or in Drive
const AGAIN = 'Select “Sign in with Google” to sync. Your progress is saved on this device until then.';

// Loads Google's sign-in script once. It must be loaded before the learner taps, or the sign-in window would be blocked.
export function loadGoogle(doc = document) {
  if (globalThis.google?.accounts?.oauth2 || doc.querySelector(`script[src="${GIS}"]`)) return;
  const s = doc.createElement('script'); s.src = GIS; s.async = true; doc.head.append(s);
}

export function createDriveSync({ getState, apply, onStatus = () => {}, storage = localStorage, fetch: send = (...a) => fetch(...a), file = FILE, key = KEY,
  clientId = globalThis.__googleClientId ?? CLIENT_ID, google = () => globalThis.google, now = () => Date.now() }) {

  async function call(token, url, { method = 'GET', body, type, raw } = {}) {
    let r;
    try { r = await send(url, { method, cache: 'no-store', headers: { Authorization: `Bearer ${token}`, ...type && { 'Content-Type': type } }, body }); }
    catch { throw new Problem('offline', 'Google can’t be reached. Your progress is saved here and will sync when you’re online.'); }
    if (r.ok) return raw ? r.text() : r.json();
    if (r.status === 404) return null;
    if (r.status === 401) throw new Problem('signin', AGAIN);
    const why = await r.json().then(j => j.error?.errors?.[0]?.reason ?? j.error?.status, () => '');
    if (r.status === 429 || /rateLimit/i.test(why)) throw new Problem('later', 'Google asks to wait a little. Syncing will be tried again later.');
    if (r.status === 403) throw new Problem('allow', 'Google didn’t let the app save in your Drive. Sign in again and allow it to “see, create and delete its own configuration data”.');
    throw new Problem('later', `Google had a problem (${r.status}). Syncing will be tried again later.`);
  }
  async function find(token) {
    const q = encodeURIComponent(`name = '${file}' and trashed = false`);
    const list = await call(token, `${API}/files?spaces=appDataFolder&q=${q}&orderBy=createdTime&fields=files(id)&pageSize=10`);
    return list?.files?.[0]?.id;                                                      // the oldest, so that all devices agree
  }
  const save = async (config, text) => { if (await call(config.token, `${UPLOAD}/files/${config.fileId}?uploadType=media`, { method: 'PATCH', body: text, type: 'application/json' }) === null) throw new Problem('later', 'The progress file in Drive has gone. Syncing will make it again.'); };

  const core = createSyncCore({ getState, apply, onStatus, storage, key,
    damaged: 'The progress stored in your Google Drive is damaged, so nothing was changed. Select “Sign out on this device”, then ask for help.',
    forget: (config, p) => p.kind === 'signin' ? { ...config, token: null, expires: 0 } : undefined,
    store: {
      async open(config) {
        let text = config.fileId && await call(config.token, `${API}/files/${config.fileId}?alt=media`, { raw: true }), fileId = config.fileId;
        if (text === null || !fileId) { fileId = await find(config.token); text = fileId && await call(config.token, `${API}/files/${fileId}?alt=media`, { raw: true }); }
        return fileId && text !== null ? { config: { ...config, fileId }, text } : null;
      },
      async create(config, text) {
        const made = await call(config.token, `${API}/files?fields=id`, { method: 'POST', body: JSON.stringify({ name: file, parents: ['appDataFolder'], mimeType: 'application/json' }), type: 'application/json' });
        const next = { ...config, fileId: made.id }; await save(next, text); return next;
      },
      save,
    } });

  const read = core.read, fresh = c => Boolean(c.token) && c.expires - now() > 60000;

  return {
    offered: () => Boolean(clientId),
    // Only from a tap: Google opens its window only then.
    signIn() {
      const g = google(), c = read();
      if (!clientId || !g?.accounts?.oauth2) { core.setProblem(new Problem('later', 'Google sign-in hasn’t loaded yet. Check the connection and try again in a moment.')); return Promise.resolve(); }
      return new Promise(done => {
        const fail = p => { core.setProblem(p); done(); };
        const client = g.accounts.oauth2.initTokenClient({ client_id: clientId, scope: SCOPE, ...c.email && { login_hint: c.email },
          callback: async r => {
            if (r.error) return fail(new Problem('signin', r.error === 'access_denied' ? 'Sign-in was cancelled. Your progress is saved on this device.' : `Google sign-in didn’t work (${r.error}). Try again.`));
            if (!g.accounts.oauth2.hasGrantedAllScopes(r, SCOPE)) return fail(new Problem('allow', 'To sync, tick the box that lets the app “see, create and delete its own configuration data” in your Google Drive, then sign in again.'));
            const token = r.access_token, expires = now() + Number(r.expires_in) * 1000;
            let email; try { email = (await call(token, `${API}/about?fields=user(emailAddress)`)).user.emailAddress; } catch (e) { return fail(e); }
            if (core.running) await core.running;
            await core.start(c.email === email ? { ...c, token, expires } : { email, token, expires });      // another account: its own file
            done();
          },
          error_callback: e => fail(new Problem('signin', e?.type === 'popup_closed' ? 'The Google window was closed before signing in finished.' : 'The Google window couldn’t open. Allow pop-ups for this page and try again.')),
        });
        client.requestAccessToken({ prompt: c.email ? '' : 'select_account' });
      });
    },
    // Syncs if the sign-in still holds; otherwise only says that a tap is needed.
    run: async () => { const c = read(); if (!c.email) return; if (fresh(c)) await core.start(c); else if (!core.running) core.setProblem(new Problem('signin', AGAIN)); },
    needsSignIn: () => !fresh(read()),
    signOut: () => core.stop(),           // not revoked: that would sign out the other devices too
    status: () => ({ ...core.status(), connected: Boolean(read().email), email: read().email ?? null }),
  };
}
