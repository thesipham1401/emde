import { test, eq, ok } from './harness.mjs';
import http from 'node:http';
import { createApp } from '../server.mjs';
const get = (port, path) => new Promise((res, rej) => http.get({ host: '127.0.0.1', port, path }, r => { let b = ''; r.on('data', d => b += d).on('end', () => res({ status: r.statusCode, type: r.headers['content-type'], body: b, app: r.headers['x-app'] })); }).on('error', rej));

test('server: serves the app and nothing outside it', async () => {
  const s = createApp(); await new Promise(r => s.listen(0, '127.0.0.1', r)); const p = s.address().port;
  try {
    const i = await get(p, '/'); eq(i.status, 200); ok(/text\/html/.test(i.type)); eq(i.app, 'speaking-trainer');
    ok(/javascript/.test((await get(p, '/score.js')).type));
    for (const bad of ['/../server.mjs', '/%2e%2e/server.mjs', '/..%5cserver.mjs', '/nope.js', '/%', '/%00']) ok((await get(p, bad)).status >= 400, bad);
  } finally { s.close(); s.closeAllConnections(); }
});
