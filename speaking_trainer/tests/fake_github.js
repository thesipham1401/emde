// A small stand-in for GitHub's gist API, for the tests. gists: { id: { id, created_at, public, files } }.
export function fakeGithub(gists = {}) {
  const gh = { gists, log: [], offline: false, readOnly: false, n: Object.keys(gists).length, changed() {} };
  const reply = (status, body, headers = {}) => new Response(body === undefined ? null : JSON.stringify(body), { status, headers });
  gh.fetch = async (url, { method = 'GET', headers = {}, body } = {}) => {
    if (gh.offline) throw new TypeError('Failed to fetch');
    const u = new URL(url), id = u.pathname.split('/')[2]; gh.log.push(`${method} ${u.pathname}`);
    if (headers.Authorization !== 'Bearer github_pat_good_0123456789') return reply(401, { message: 'Bad credentials' });
    if (gh.limited) return reply(403, { message: 'rate limit' }, { 'x-ratelimit-remaining': '0' });
    if (method !== 'GET' && gh.readOnly) return reply(403, { message: 'Resource not accessible by personal access token' });
    if (method === 'GET' && !id) return reply(200, u.searchParams.get('page') === '1' ? Object.values(gists).map(g => ({ ...g, files: Object.fromEntries(Object.keys(g.files).map(f => [f, { filename: f }])) })) : []);
    if (method === 'POST') { const g = { id: 'g' + ++gh.n, created_at: new Date(1e12 + gh.n * 1000).toISOString(), ...JSON.parse(body) }; gists[g.id] = g; gh.changed(); return reply(201, g); }
    if (!gists[id]) return reply(404, { message: 'Not Found' });
    if (method === 'PATCH') { Object.assign(gists[id].files, JSON.parse(body).files); gh.changed(); }
    return reply(200, gists[id]);
  };
  return gh;
}
