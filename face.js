// A face seen from the front that moves its lips, teeth and tongue through the sounds of a text while the voice says it.
// The sounds come from the phonetic spelling (ipa.js); each becomes a mouth shape held for an estimated time, and the face
// eases from one shape to the next. Word boundaries from the voice, when it reports them, keep it in step.
import { transcribe } from './ipa.js';

// A mouth shape: open (jaw), wide (lip width), round (lips pushed forward), seal (lips together), show (upper lip up, top teeth seen),
// tip (tongue tip up behind the top teeth), between (tongue between the teeth), bite (lower lip under the top teeth).
const P = (open, wide, round = 0, o = {}) => ({ open, wide, round, seal: 0, show: 0, tip: 0, between: 0, bite: 0, ...o });
export const VISEMES = {
  rest: P(0, 1, 0, { seal: 1 }),
  mbp: P(0, .95, 0, { seal: 1 }),
  fv: P(.12, 1, 0, { show: .6, bite: 1 }),
  th: P(.25, 1, 0, { show: .5, between: 1 }),
  tdn: P(.2, 1, 0, { show: .4, tip: 1 }),
  sz: P(.06, 1.12, 0, { show: 1 }),
  sh: P(.12, .78, .75, { show: .8 }),
  kg: P(.32, 1, 0, { show: .3 }),
  r: P(.16, .7, .75, { show: .3 }),
  w: P(.08, .55, 1),
  ee: P(.14, 1.25, 0, { show: 1 }),
  ih: P(.28, 1.12, 0, { show: .7 }),
  eh: P(.42, 1.08, 0, { show: .5 }),
  ae: P(.7, 1.15, 0, { show: .5 }),
  aa: P(.8, 1, 0, { show: .2 }),
  uh: P(.45, 1, 0, { show: .2 }),
  oh: P(.55, .78, .65),
  uu: P(.2, .6, .9),
  er: P(.3, .85, .45, { show: .2 }),
};

// Each sound: its shapes, one after the other, and how long each is held at normal speed (ms).
const C = (v, ms) => [[v, ms]];
const SOUNDS = {
  p: C('mbp', 70), b: C('mbp', 70), m: C('mbp', 70), f: C('fv', 80), v: C('fv', 80), θ: C('th', 90), ð: C('th', 80),
  t: C('tdn', 60), d: C('tdn', 60), n: C('tdn', 60), l: C('tdn', 70), s: C('sz', 90), z: C('sz', 80), ʃ: C('sh', 90), ʒ: C('sh', 80),
  tʃ: [['tdn', 40], ['sh', 70]], dʒ: [['tdn', 40], ['sh', 70]], k: C('kg', 60), ɡ: C('kg', 60), g: C('kg', 60), ŋ: C('kg', 60), h: C('kg', 50),
  r: C('r', 70), w: C('w', 70), j: C('ee', 50),
  iː: C('ee', 150), i: C('ee', 90), ɪ: C('ih', 90), e: C('eh', 100), æ: C('ae', 130), ɑː: C('aa', 150), ɑ: C('aa', 110), a: C('aa', 110),
  ʌ: C('uh', 90), ə: C('uh', 60), ɔː: C('oh', 150), ɔ: C('oh', 110), o: C('oh', 100), uː: C('uu', 150), u: C('uu', 90), ʊ: C('uu', 90),
  ɜː: C('er', 150), ɜ: C('er', 100),
  eɪ: [['eh', 90], ['ee', 90]], aɪ: [['aa', 100], ['ee', 90]], ɔɪ: [['oh', 100], ['ee', 80]], aʊ: [['aa', 100], ['uu', 90]], oʊ: [['oh', 90], ['uu', 90]],
};
const LONGEST = Object.keys(SOUNDS).sort((a, b) => b.length - a.length);

// The sounds of a phonetic spelling, in order: [{ ipa, shapes }].
export function soundsOf(ipa) {
  const out = []; let s = ipa.replace(/[ˈˌ\s]/g, '');
  while (s) {
    const k = LONGEST.find(x => s.startsWith(x));
    if (k) { out.push({ ipa: k, shapes: SOUNDS[k] }); s = s.slice(k.length); } else s = s.slice(1);       // a stray length mark
  }
  return out;
}
// A word without a phonetic spelling: a rough guess from its letters.
const guess = word => [...word.toLowerCase().replace(/[^a-z]/g, '').matchAll(/[aeiouy]+|[^aeiouy]/g)].map(([x]) => /[aeiouy]/.test(x) ? { ipa: x, shapes: C('uh', 100) } : { ipa: x, shapes: C(/[pbm]/.test(x) ? 'mbp' : /[fv]/.test(x) ? 'fv' : /[sz]/.test(x) ? 'sz' : 'tdn', 60) });

// When each shape is reached, for a text said at this rate: frames [{ t, v, ipa }], the start of each word, the end.
export function timeline(text, rate = 1) {
  const raw = text.trim().split(/\s+/).filter(Boolean), ipa = transcribe(raw.join(' ')), frames = [{ t: 0, v: 'rest', ipa: '' }], words = [];
  let t = 60;
  raw.forEach((w, i) => {
    words.push(t);
    for (const s of ipa[i] ? soundsOf(ipa[i]) : guess(w)) for (const [v, ms] of s.shapes) { const d = ms / rate; frames.push({ t: t + d / 2, v, ipa: s.ipa }); t += d; }
    if (/[.,;:?!]["”]?$/.test(w) && i < raw.length - 1) { frames.push({ t: t + 100 / rate, v: 'rest', ipa: '' }); t += 220 / rate; }
  });
  frames.push({ t: t + 90, v: 'rest', ipa: '' });
  return { frames, words, end: t + 90 };
}

const ease = f => f * f * (3 - 2 * f);
const mix = (a, b, f) => Object.fromEntries(Object.keys(a).map(k => [k, a[k] + (b[k] - a[k]) * f]));
// The face at time t (ms) of a timeline, and the sound being said.
export function poseAt({ frames }, t) {
  if (t <= frames[0].t) return { pose: VISEMES[frames[0].v], ipa: '' };
  const i = frames.findIndex(f => f.t > t);
  if (i < 0) return { pose: VISEMES[frames.at(-1).v], ipa: '' };
  const a = frames[i - 1], b = frames[i], f = (t - a.t) / (b.t - a.t);
  return { pose: mix(VISEMES[a.v], VISEMES[b.v], ease(f)), ipa: (f < .5 ? a : b).ipa };
}

// The drawing, in a 120 x 112 square of which the middle is shown; the mouth is centred at (60, 50).
const n = v => v.toFixed(1);
export function parts(p) {
  const cx = 60, cy = 50, open = p.open, round = p.round, unseal = 1 - p.seal;
  const W = 21 * p.wide * (1 - .3 * round), w = W - 2;
  const hu = (1 + open * 6 + p.show * 3) * unseal, hd = Math.max(0, (1 + open * 16) * unseal - p.bite * (2 + open * 10));
  const tu = 5 + round * 2.5, td = 6.5 + round * 2.5 - p.bite * 2.5, a = .15 + round * .8, ao = .35 + round * .55;
  const opening = `M${n(cx - w)} ${cy}C${n(cx - w)} ${n(cy - hu * a)} ${n(cx - w * .55)} ${n(cy - hu)} ${cx} ${n(cy - hu)}C${n(cx + w * .55)} ${n(cy - hu)} ${n(cx + w)} ${n(cy - hu * a)} ${n(cx + w)} ${cy}`
    + `C${n(cx + w)} ${n(cy + hd * a)} ${n(cx + w * .55)} ${n(cy + hd)} ${cx} ${n(cy + hd)}C${n(cx - w * .55)} ${n(cy + hd)} ${n(cx - w)} ${n(cy + hd * a)} ${n(cx - w)} ${cy}Z`;
  const T = cy - hu - tu, B = cy + hd + td, L = cx - W - 2, R = cx + W + 2;
  const lips = `M${n(L)} ${cy}C${n(L)} ${n(cy - (hu + tu) * ao)} ${n(cx - W * .6)} ${n(T)} ${cx - 6} ${n(T)}Q${cx - 3} ${n(T)} ${cx} ${n(T + 2)}Q${cx + 3} ${n(T)} ${cx + 6} ${n(T)}`
    + `C${n(cx + W * .6)} ${n(T)} ${n(R)} ${n(cy - (hu + tu) * ao)} ${n(R)} ${cy}C${n(R)} ${n(cy + (hd + td) * ao)} ${n(cx + W * .6)} ${n(B)} ${cx} ${n(B)}C${n(cx - W * .6)} ${n(B)} ${n(L)} ${n(cy + (hd + td) * ao)} ${n(L)} ${cy}Z`;
  const yU = cy + 1 - p.show * 1.5, yL = cy + 2 + open * 10, chin = 90 + open * 7;
  return {
    face: `M6 0H114V48C114 ${n(chin - 22)} 88 ${n(chin)} 60 ${n(chin)}C32 ${n(chin)} 6 ${n(chin - 22)} 6 48Z`,
    lips, opening,
    upper: `M${cx - 17} ${n(yU - 16)}H${cx + 17}V${n(yU - 1)}Q${cx + 17} ${n(yU)} ${cx + 15} ${n(yU)}H${cx - 15}Q${cx - 17} ${n(yU)} ${cx - 17} ${n(yU - 1)}Z`,
    lower: `M${cx - 15} ${n(yL + 16)}H${cx + 15}V${n(yL + 1)}Q${cx + 15} ${n(yL)} ${cx + 13} ${n(yL)}H${cx - 13}Q${cx - 15} ${n(yL)} ${cx - 15} ${n(yL + 1)}Z`,
    tongue: [cx, n(yL + 3 - p.tip * (yL + 3 - yU - 3.5)), n(13 - p.tip * 5), n(7 - p.tip * 2.5)],
    between: [cx, n((yU + yL) / 2 + 1), n(13 * p.between), n(5.5 * p.between)],
    bite: [n(cx - 14), n(cy - hu - .5), 28, n(3.5 * p.bite)],
  };
}

let ids = 0;
// A face, ready to be put in the page; it moves while the voice speaks.
export function faceSvg(pose = VISEMES.rest) {
  const q = parts(pose), id = `face-${++ids}`, [tx, ty, trx, try_] = q.tongue, [bx, by, brx, bry] = q.between, [kx, ky, kw, kh] = q.bite;
  return `<svg class="face" viewBox="14 16 92 84" aria-hidden="true"><defs><clipPath id="${id}"><path class="o" d="${q.opening}"/></clipPath></defs>`
    + `<path class="flesh f" d="${q.face}"/><path class="nose" d="M46 6Q53 13 60 11Q67 13 74 6"/><path class="lips l" d="${q.lips}"/><path class="dark o" d="${q.opening}"/>`
    + `<g clip-path="url(#${id})"><ellipse class="tongue t" cx="${tx}" cy="${ty}" rx="${trx}" ry="${try_}"/><path class="teeth u" d="${q.upper}"/><path class="teeth d" d="${q.lower}"/>`
    + `<ellipse class="tongue b" cx="${bx}" cy="${by}" rx="${brx}" ry="${bry}"/></g><path class="seam o" d="${q.opening}"/><rect class="teeth k" x="${kx}" y="${ky}" width="${kw}" height="${kh}" rx="1"/></svg>`;
}

function draw(pose, ipa, scope) {
  const q = parts(pose), set = (el, a) => { for (const [k, v] of Object.entries(a)) el.setAttribute(k, v); };
  for (const svg of document.querySelectorAll(`${scope} svg.face`)) {
    svg.querySelector('.f').setAttribute('d', q.face); svg.querySelector('.l').setAttribute('d', q.lips);
    for (const o of svg.querySelectorAll('.o')) o.setAttribute('d', q.opening);
    svg.querySelector('.u').setAttribute('d', q.upper); svg.querySelector('.d').setAttribute('d', q.lower);
    set(svg.querySelector('.t'), { cx: q.tongue[0], cy: q.tongue[1], rx: q.tongue[2], ry: q.tongue[3] });
    set(svg.querySelector('.b'), { cx: q.between[0], cy: q.between[1], rx: q.between[2], ry: q.between[3] });
    set(svg.querySelector('.k'), { x: q.bite[0], y: q.bite[1], width: q.bite[2], height: q.bite[3] });
  }
  for (const el of document.querySelectorAll(`${scope} .face-now`)) el.textContent = ipa ? `/${ipa}/` : '';
}

let run = null;
// Moves the faces inside scope (a CSS selector) through the text. Call start when the voice starts, word(charIndex) at each word it reports, end when it stops.
export function animate(text, rate = 1, scope = 'body') {
  const tl = timeline(text, rate), words = [], me = { t0: null, done: false };
  let at = 0; for (const w of text.split(/(\s+)/)) { if (w.trim()) words.push(at); at += w.length; }
  if (run) draw(VISEMES.rest, '', run.scope);       // the face that was speaking stops
  me.scope = scope; run = me;
  const loop = now => {
    if (run !== me) return;
    if (me.t0 === null && now - begun > 1200) me.t0 = now;       // a voice that never says it has started
    const t = me.t0 === null ? 0 : now - me.t0, { pose, ipa } = me.done ? { pose: VISEMES.rest, ipa: '' } : poseAt(tl, t);
    draw(pose, ipa, scope);
    if (!me.done && t < tl.end + 4000) requestAnimationFrame(loop); else { draw(VISEMES.rest, '', scope); if (run === me) run = null; }
  };
  const begun = performance.now();
  requestAnimationFrame(loop);
  return {
    start: () => { if (me.t0 === null) me.t0 = performance.now(); },
    word: char => { const i = words.findLastIndex(x => x <= char); if (i >= 0 && tl.words[i] !== undefined) me.t0 = performance.now() - tl.words[i]; },
    end: () => { me.done = true; },
  };
}
