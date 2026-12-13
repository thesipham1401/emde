import { test, eq } from './harness.mjs';
import { sortVoices, langTag, isPhone } from '../app/device.js';
const v = (name, lang) => ({ name, lang }), names = l => sortVoices(l).map(x => x.name);

test('voices: Android writes en_US', () => { eq(names([v('Deutsch', 'de_DE'), v('English United States', 'en_US')]), ['English United States']); eq(langTag({ lang: 'en_US' }), 'en-US'); eq(langTag(undefined), 'en-US'); });
test('voices: iPhone joke voices are left out', () => eq(names([v('Albert', 'en-US'), v('Bad News', 'en-US'), v('Grandma (English (US))', 'en-US'), v('Daniel', 'en-GB'), v('Samantha', 'en-US')]), ['Samantha', 'Daniel']));
test('voices: a joke voice is better than none', () => eq(names([v('Albert', 'en-US')]), ['Albert']));
test('voices: natural, then enhanced, then American', () => eq(names([v('Microsoft David - English (United States)', 'en-US'), v('Ava (Enhanced)', 'en-US'), v('Microsoft Sonia Online (Natural)', 'en-GB'), v('Microsoft Ava Online (Natural)', 'en-US')]), ['Microsoft Ava Online (Natural)', 'Microsoft Sonia Online (Natural)', 'Ava (Enhanced)', 'Microsoft David - English (United States)']));
test('device: phones and tablets, not PCs', () => {
  eq([isPhone({ userAgent: 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X)' }), isPhone({ userAgent: 'Mozilla/5.0 (Linux; Android 15; Pixel 8)' }), isPhone({ userAgent: 'Mozilla/5.0 (Macintosh; Intel Mac OS X)', maxTouchPoints: 5 })], [true, true, true]);
  eq([isPhone({ userAgent: 'Mozilla/5.0 (Windows NT 10.0) Edg/159', maxTouchPoints: 10 }), isPhone({ userAgent: 'Mozilla/5.0 (Macintosh; Intel Mac OS X)', maxTouchPoints: 0 })], [false, false]);
});
