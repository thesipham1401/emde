import { test, eq, ok } from './harness.mjs';
import { SHAPES, shapesFor, sideView, frontView } from '../app/mouth.js';
import { SOUNDS } from '../app/lessons.js';

test('mouth: every paired word has a known shape; only stress has none', () => {
  for (const [id, s] of Object.entries(SOUNDS)) {
    if (s.stress) { eq(shapesFor(s, 'device'), null); continue; }
    for (const [a, b] of s.pairs) for (const w of [a, b]) { const r = shapesFor(s, w); ok(r, `${id}: ${w}`); ok(r.say.length + r.not.length > 0, `${id}: ${w}`); for (const k of [...r.say, ...r.not]) ok(SHAPES[k], `${id}: ${w}: unknown shape ${k}`); }
  }
});
test('mouth: the partner word shows the same shapes the other way round', () => {
  eq(shapesFor(SOUNDS.thin, 'think'), { say: ['th'], not: ['s'] }); eq(shapesFor(SOUNDS.thin, 'sink'), { say: ['s'], not: ['th'] });
  eq(shapesFor(SOUNDS.z, 'price'), { say: ['s'], not: ['z'] });
  eq(shapesFor(SOUNDS.finalT, 'car'), { say: [], not: ['d'] }); eq(shapesFor(SOUNDS.clusters, 'street').say, ['s', 't', 'r']);
});
test('mouth: shapes are described in both languages with an example', () => { for (const [k, s] of Object.entries(SHAPES)) ok(s.ipa && s.word && s.en && s.vi && typeof s.voice === 'boolean', k); });
test('mouth: voiced and voiceless partners share one position', () => { for (const [a, b] of [['t', 'd'], ['s', 'z'], ['p', 'b'], ['th', 'dh']]) { eq(SHAPES[a].tongue, SHAPES[b].tongue); ok(!SHAPES[a].voice && SHAPES[b].voice); } });
test('mouth: drawings are valid numbers', () => { for (const k of Object.keys(SHAPES)) for (const svg of [sideView(k), frontView(k)]) { ok(svg.startsWith('<svg') && svg.endsWith('</svg>'), k); ok(!/NaN|undefined/.test(svg), k); } });
