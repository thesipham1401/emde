import { test, eq } from './harness.mjs';
import { iosVersion, advice, voiceResult, heardResult } from '../app/check.js';

const ok = (cond, msg) => { if (!cond) throw new Error(msg); };
const has = (list, word) => list.some(([en]) => en.includes(word));

test('check: iOS version from the browser name', () => {
  eq(iosVersion('Mozilla/5.0 (iPhone; CPU iPhone OS 17_5_1 like Mac OS X) AppleWebKit/605.1.15'), '17.5');
  eq(iosVersion('Mozilla/5.0 (Windows NT 10.0; Win64; x64)'), null);
  eq(iosVersion('Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7)'), null);
});
test('check: all well gives only the silent-mode reminder', () => { const a = advice({ english: 5, voice: 'ended', heard: 'words' }); eq(a.length, 1); ok(has(a, 'silent'), a); });
test('check: a voice that never starts', () => { const a = advice({ english: 5, voice: 'no-start', heard: 'words' }); ok(has(a, 'silent') && has(a, 'Close Safari'), a); });
test('check: no English voice', () => ok(has(advice({ english: 0, voice: 'ended', heard: 'words' }), 'English voice'), ''));
test('check: recognition refused by the phone means Dictation is off', () => ok(has(advice({ english: 5, voice: 'ended', heard: 'error:service-not-allowed' }), 'Dictation'), ''));
test('check: microphone refused', () => { const a = advice({ english: 5, voice: 'ended', heard: 'error:not-allowed' }); ok(has(a, 'Allow the microphone') && has(a, 'Dictation'), a); });
test('check: other recognition problems', () => {
  ok(has(advice({ heard: 'none' }), 'update iOS') && has(advice({ heard: 'none' }), 'Home Screen'), 'none'); ok(has(advice({ heard: 'silent' }), 'louder'), 'silent');
  ok(has(advice({ heard: 'error:audio-capture' }), 'Another app'), 'busy'); ok(has(advice({ heard: 'error:network' }), 'internet'), 'net');
});
test('check: every piece of advice has Vietnamese', () => {
  for (const voice of ['ended', 'no-start', 'error:x']) for (const heard of ['none', 'words', 'silent', 'error:service-not-allowed', 'error:not-allowed', 'error:audio-capture', 'error:network', 'error:x'])
    for (const [en, vi] of advice({ english: 0, voice, heard })) ok(en && /[ăâđêôơưạảấầẩẫậắằẳẵặẹẻẽếềểễệỉịọỏốồổỗộớờởỡợụủứừửữựỳỵỷỹ]/.test(vi), en);
});
test('check: results in words', () => {
  eq(voiceResult('ended'), 'The voice played to the end.'); eq(voiceResult('error:synthesis-failed'), 'The voice failed (synthesis-failed).');
  eq(heardResult('words', 'hello'), 'The microphone heard: “hello”.'); eq(heardResult('error:not-allowed'), 'Speech recognition failed (not-allowed).');
});
