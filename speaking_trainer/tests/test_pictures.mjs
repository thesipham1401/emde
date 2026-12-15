import { test, eq, ok } from './harness.mjs';
import { DRAWINGS, PICTURES, picture } from '../app/pictures.js';
import { lessonWords } from './test_vi.mjs';
import { dentalWords } from './test_dental.mjs';
test('pictures: only for words of the lessons of either course, each word once', () => { const all = new Set([...lessonWords(), ...dentalWords()]), words = PICTURES.flatMap(p => p.words); eq(words.filter(w => !all.has(w)), []); eq(words.filter((w, i) => words.indexOf(w) !== i), []); });
test('pictures: every drawing is used and well formed', () => { const used = new Set(PICTURES.map(p => p.drawing).filter(Boolean)); eq(Object.keys(DRAWINGS).filter(d => !used.has(d)), []); eq([...used].filter(d => !DRAWINGS[d]), []); for (const [k, v] of Object.entries(DRAWINGS)) { eq((v.match(/</g) ?? []).length, (v.match(/>/g) ?? []).length, k); ok(!/NaN|undefined/.test(v), k); } });
test('pictures: found by the word as written; none where a picture says nothing', () => { ok(picture('Chip,').svg); eq(picture('coffee').emoji, '☕'); eq(picture('although'), null); eq(picture('the'), null); });
test('pictures: the hardware and everyday things have one', () => eq('board chip pin buffer register sensor motor connector fuse signal clock bus cable battery car card phone screen sheep ship mouse mouth key bed peas beach'.split(' ').filter(w => !picture(w)), []));
test('pictures: the clinic things have one', () => eq('tooth teeth toothbrush dentist clinic implant crown braces appointment insurance medicine smile'.split(' ').filter(w => !picture(w)), []));
