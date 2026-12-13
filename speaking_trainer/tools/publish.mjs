// Puts app/ on the gh-pages branch, which GitHub Pages serves over HTTPS.  node tools/publish.mjs
// Works from a temporary copy, so the current branch and its files stay as they are.
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), '..'), temp = fs.mkdtempSync(path.join(os.tmpdir(), 'speaking-pages-')), site = path.join(temp, 'site');
const git = (args, env = {}) => execFileSync('git', args, { cwd: root, env: { ...process.env, ...env }, encoding: 'utf8', stdio: ['ignore', 'pipe', 'pipe'] }).trim();
try {
  fs.cpSync(path.join(root, 'app'), site, { recursive: true });
  fs.cpSync(path.join(root, 'licenses'), path.join(site, 'licenses'), { recursive: true });      // CMUdict asks for its notice to come along
  fs.writeFileSync(path.join(site, '.nojekyll'), '');
  const env = { GIT_INDEX_FILE: path.join(temp, 'index'), GIT_WORK_TREE: site, GIT_DIR: git(['rev-parse', '--absolute-git-dir']) };
  execFileSync('git', ['-c', 'core.safecrlf=false', 'add', '-A', '.'], { cwd: site, env: { ...process.env, ...env }, stdio: ['ignore', 'pipe', 'inherit'] });
  const tree = git(['write-tree'], { GIT_INDEX_FILE: env.GIT_INDEX_FILE }), exists = git(['ls-remote', '--heads', 'origin', 'gh-pages']);
  if (exists) git(['fetch', '-q', 'origin', '+refs/heads/gh-pages:refs/remotes/origin/gh-pages']);
  if (exists && git(['rev-parse', 'origin/gh-pages^{tree}']) === tree) console.log('Nothing new to publish.');
  else {
    const commit = git(['commit-tree', tree, ...(exists ? ['-p', 'origin/gh-pages'] : []), '-m', `Publish speaking trainer from ${git(['rev-parse', '--short', 'HEAD'])}`]);
    git(['push', 'origin', `${commit}:refs/heads/gh-pages`]); console.log(`Published ${commit.slice(0, 7)}:\n${git(['ls-tree', '-r', '--full-tree', '--name-only', commit])}`);
  }
} finally { fs.rmSync(temp, { recursive: true, force: true }); }
