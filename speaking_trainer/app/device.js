// Differences between PCs and phones, and between their voices.

// On phones the recogniser and a recorder can't share the microphone. iPads say they are Macs, but have a touch screen.
export const isPhone = (nav = navigator) => /Android|iPhone|iPad|iPod/.test(nav.userAgent) || (/Macintosh/.test(nav.userAgent) && nav.maxTouchPoints > 1);
export const isAndroid = (nav = navigator) => /Android/.test(nav.userAgent);

export const isBrave = (nav = navigator) => Boolean(nav.brave);            // has the recogniser's button, but no service behind it

export const langTag = voice => voice?.lang.replace('_', '-') ?? 'en-US';      // Android writes en_US

// Apple's novelty and robot voices, which would otherwise come first in the alphabet.
const JOKES = /^(Albert|Bad News|Bahh|Bells|Boing|Bubbles|Cellos|Eddy|Flo|Fred|Good News|Grandma|Grandpa|Jester|Junior|Kathy|Organ|Ralph|Reed|Rocko|Sandy|Shelley|Superstar|Trinoids|Whisper|Wobble|Zarvox)\b/;
const rank = v => (/natural/i.test(v.name) ? 0 : /premium|enhanced/i.test(v.name) ? 2 : /^Samantha/.test(v.name) ? 4 : 6) + (langTag(v) === 'en-US' ? 0 : 1);
export function sortVoices(voices) {
  const english = voices.filter(v => /^en([-_]|$)/i.test(v.lang)), serious = english.filter(v => !JOKES.test(v.name));
  return (serious.length ? serious : english).sort((a, b) => rank(a) - rank(b) || a.name.localeCompare(b.name));
}
