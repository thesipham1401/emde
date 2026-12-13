// Serves app/ to this PC only, and opens it in Edge.  node server.mjs [--no-open]
import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { spawn } from 'node:child_process';
import { fileURLToPath, pathToFileURL } from 'node:url';

const ROOT = path.join(path.dirname(fileURLToPath(import.meta.url)), 'app');
const PORT = 5178;                    // progress belongs to this address: changing the port would hide it
const URL_ = `http://127.0.0.1:${PORT}/`;
const TYPES = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript; charset=utf-8', '.css': 'text/css; charset=utf-8', '.svg': 'image/svg+xml', '.png': 'image/png' };

export const createApp = () => http.createServer((req, res) => {
  const reply = (status, body, type = 'text/plain') => res.writeHead(status, { 'Content-Type': type, 'Cache-Control': 'no-store', 'X-App': 'speaking-trainer' }).end(body);
  let name; try { name = decodeURIComponent(req.url.split('?')[0]).slice(1) || 'index.html'; } catch { return reply(400, 'Bad address'); }
  if (!/^[\w-]+\.\w+$/.test(name) || !TYPES[path.extname(name)]) return reply(404, 'Not found');      // app/ is flat: plain file names only
  fs.readFile(path.join(ROOT, name), (err, data) => err ? reply(404, 'Not found') : reply(200, data, TYPES[path.extname(name)]));
});

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const open = () => { if (!process.argv.includes('--no-open')) spawn('cmd', ['/c', 'start', '', 'msedge', URL_], { stdio: 'ignore' }).on('error', () => {}); };
  createApp().on('error', async e => {
    const ours = e.code === 'EADDRINUSE' && await fetch(URL_).then(r => r.headers.get('x-app') === 'speaking-trainer', () => false);
    if (ours) { console.log('Already running. Opening it in Edge.'); open(); return; }
    console.error(e.code === 'EADDRINUSE' ? `Another program is using port ${PORT}. Close it and start again.` : e.message); process.exitCode = 1;
  }).listen(PORT, '127.0.0.1', () => { console.log(`Speaking trainer: ${URL_}\nKeep this window open while you practise. Close it to stop.`); open(); });
}
