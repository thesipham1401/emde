import { test, eq, ok } from './harness.mjs';
import { IPA } from '../app/ipa-data.js';
import { VISEMES, soundsOf, timeline, poseAt, parts } from '../app/face.js';

test('face: a phonetic spelling splits into its sounds, two-letter ones kept whole', () => {
  eq(soundsOf('weɪt').map(s => s.ipa), ['w', 'eɪ', 't']); eq(soundsOf('ˈtʃuːz').map(s => s.ipa), ['tʃ', 'uː', 'z']);
  eq(soundsOf('θɪŋk').map(s => s.ipa), ['θ', 'ɪ', 'ŋ', 'k']); eq(soundsOf('ˈdʒʌmp').map(s => s.ipa), ['dʒ', 'ʌ', 'm', 'p']);
  eq(soundsOf('wɜːrkt').map(s => s.ipa), ['w', 'ɜː', 'r', 'k', 't']); eq(soundsOf('naʊ ˈoʊ').map(s => s.ipa), ['n', 'aʊ', 'oʊ']);
});
test('face: every word of the dictionary becomes known sounds, with nothing left over', () => {
  for (const [w, ipa] of Object.entries(IPA)) {
    const s = soundsOf(ipa); eq(s.map(x => x.ipa).join(''), ipa.replace(/[ˈˌ\s]/g, ''), w);
    for (const x of s) for (const [v, ms] of x.shapes) ok(VISEMES[v] && ms > 0, `${w}: ${x.ipa}`);
  }
});
test('face: the lips close for p, b, m, the lower lip meets the teeth for f, v, the tongue shows for th', () => {
  const first = ipa => soundsOf(ipa)[0].shapes[0][0];
  eq(first('p'), 'mbp'); eq(first('m'), 'mbp'); eq(first('f'), 'fv'); eq(first('θ'), 'th'); eq(first('ð'), 'th'); eq(first('w'), 'w');
  eq(VISEMES.mbp.seal, 1); eq(VISEMES.fv.bite, 1); eq(VISEMES.th.between, 1); ok(VISEMES.w.round > VISEMES.ee.round); ok(VISEMES.aa.open > VISEMES.ee.open);
});
test('face: a timeline starts and ends at rest, moves forward, and is slower when slow', () => {
  const a = timeline('Please wait here.', 1), b = timeline('Please wait here.', .65);
  eq(a.frames[0].v, 'rest'); eq(a.frames.at(-1).v, 'rest'); eq(a.words.length, 3);
  ok(a.frames.every((f, i) => !i || f.t > a.frames[i - 1].t)); ok(a.words.every((t, i) => !i || t > a.words[i - 1]));
  ok(b.end > a.end * 1.4); eq(a.frames.filter(f => f.ipa === 'eɪ' || f.ipa === 'iː').length >= 2, true);
  ok(timeline('Yes, please.', 1).frames.slice(1, -1).some(f => f.v === 'rest'), 'a pause at the comma');
  ok(timeline('Zorblax', 1).frames.length > 3, 'a word without a spelling still moves');
});
test('face: in between two shapes it is part of each, and the drawing has numbers only', () => {
  const tl = timeline('ma', 1), f = tl.frames, mid = (f[1].t + f[2].t) / 2, { pose } = poseAt(tl, mid);
  ok(pose.open > VISEMES[f[1].v].open && pose.open < VISEMES[f[2].v].open, JSON.stringify(pose));
  eq(poseAt(tl, -5).pose, VISEMES.rest); eq(poseAt(tl, tl.end + 99).pose, VISEMES.rest);
  for (const [k, p] of Object.entries(VISEMES)) ok(!/NaN|undefined|Infinity/.test(JSON.stringify(parts(p))), k);
});
