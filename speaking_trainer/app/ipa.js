// Phonetic spelling for each word of a text, as it is said in that place. null for a word that isn't in the lessons.
import { IPA } from './ipa-data.js';
import { cleanWord } from './score.js';

// How small words sound inside a sentence. Before a pause, or alone, they get their full form.
const LIGHT = { an: 'ən', and: 'ənd', to: 'tə', of: 'əv', for: 'fər', from: 'frəm', at: 'ət', as: 'əz', can: 'kən', was: 'wəz', are: 'ər', than: 'ðən', them: 'ðəm' };
const look = w => Object.hasOwn(IPA, w) ? IPA[w] : null;

export function transcribe(text) {
  const raw = text.split(/\s+/), words = raw.map(cleanWord);
  return words.map((w, i) => {
    const before = words[i - 1], after = /[.,;:?!][”"]?$/.test(raw[i]) ? undefined : words[i + 1];
    if (w === 'used' && before === 'get' && after === 'to') return 'juːst';
    if (w === 'update' && /^(an|the)$/.test(before)) return 'ˈʌpdeɪt';
    if (w === 'record' && before === 'a') return 'ˈrekərd';
    if (w === 'estimate' && /^(an|the|this)$/.test(before)) return 'ˈestɪmət';
    if (w === 'reset' && before === 'its') return 'ˈriːset';
    const next = after && look(after), vowelNext = next && /^[ˈˌ]?[ɑæɔaeɪioʊuʌəɜ]/.test(next);
    if (w === 'the' && vowelNext) return 'ði';
    if (w === 'to' && vowelNext) return 'tu';
    if (after && Object.hasOwn(LIGHT, w)) return LIGHT[w];
    const parts = w.split('-').map(look);
    return parts.every(Boolean) ? parts.join(' ') : null;
  });
}
