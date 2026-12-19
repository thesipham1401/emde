// A small stand-in for Google sign-in (Identity Services) and the Drive API, for the tests.
// files: { id: { id, name, parents, created, content } }. accounts: email → token that Drive accepts. next: what the sign-in window answers.
export function fakeGoogle(files = {}) {
  const g = { files, log: [], offline: false, n: Object.keys(files).length, valid: new Map(), next: { email: 'lan@gmail.com' }, asked: [], changed() {} };
  const reply = (status, body) => new Response(body === undefined ? null : typeof body === 'string' ? body : JSON.stringify(body), { status });
  g.google = { accounts: { oauth2: {
    initTokenClient: config => ({ requestAccessToken: over => {
      g.asked.push({ ...config, ...over });
      setTimeout(() => {
        const n = g.next;
        if (n.closed) return config.error_callback?.({ type: 'popup_closed' });
        if (n.error) return config.callback({ error: n.error });
        const token = 'ya29.' + n.email + '.' + ++g.n; g.valid.set(token, n.email);
        config.callback({ access_token: token, expires_in: 3599, scope: n.noDrive ? 'openid' : config.scope, token_type: 'Bearer' });
      }, 5);
    } }),
    hasGrantedAllScopes: (r, ...scopes) => scopes.every(s => r.scope.split(' ').includes(s)),
  } } };
  g.expire = () => g.valid.clear();
  g.fetch = async (url, { method = 'GET', headers = {}, body } = {}) => {
    if (g.offline) throw new TypeError('Failed to fetch');
    const u = new URL(url), who = g.valid.get((headers.Authorization ?? '').replace('Bearer ', '')), id = u.pathname.split('/files/')[1];
    g.log.push(`${method} ${u.pathname}${u.search.includes('alt=media') ? '?media' : ''}`);
    if (!who) return reply(401, { error: { code: 401, status: 'UNAUTHENTICATED' } });
    if (u.pathname.endsWith('/about')) return reply(200, { user: { emailAddress: who } });
    const mine = Object.values(files).filter(f => f.owner === who && f.parents.includes('appDataFolder'));
    if (method === 'GET' && !id) { const name = /name = '([^']+)'/.exec(u.searchParams.get('q'))[1]; return reply(200, { files: mine.filter(f => f.name === name).sort((a, b) => a.created - b.created).map(f => ({ id: f.id })) }); }
    if (method === 'POST') { const f = { id: 'f' + ++g.n, created: g.n, owner: who, content: '', ...JSON.parse(body) }; files[f.id] = f; g.changed(); return reply(200, { id: f.id }); }
    const f = files[id]; if (!f || f.owner !== who) return reply(404, { error: { code: 404 } });
    if (method === 'PATCH') { f.content = body; g.changed(); return reply(200, { id }); }
    return reply(200, f.content);
  };
  return g;
}
