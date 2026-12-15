// Small line icons for the buttons, drawn in the text colour. Keyed by the button's id.
const P = {
  mic: '<rect x="9" y="3" width="6" height="11" rx="3"/><path d="M5.5 11a6.5 6.5 0 0 0 13 0M12 17.5V21"/>',
  stop: '<rect x="6.5" y="6.5" width="11" height="11" rx="2" fill="currentColor"/>',
  listen: '<path d="M4 9.5v5h3.5L12 18.5v-13L7.5 9.5z"/><path d="M15.5 9a4 4 0 0 1 0 6M18.5 6a8 8 0 0 1 0 12"/>',
  slow: '<path d="M4.5 17a8 8 0 1 1 15 0"/><path d="M12 15 8 11"/><circle cx="12" cy="15" r="1" fill="currentColor"/>',
  playMe: '<circle cx="9" cy="8" r="3.5"/><path d="M3 20c0-3.6 2.7-6 6-6s6 2.4 6 6"/><path d="m16.5 8 4.5 3-4.5 3z" fill="currentColor"/>',
  compare: '<path d="M4 8h14M14.5 4.5 18 8l-3.5 3.5M20 16H6M9.5 12.5 6 16l3.5 3.5"/>',
  reveal: '<path d="M2.5 12S6 5.5 12 5.5 21.5 12 21.5 12 18 18.5 12 18.5 2.5 12 2.5 12z"/><circle cx="12" cy="12" r="2.8"/>',
  answer: '<path d="M5 7V5h14v2M12 5v14M9 19h6"/>',
  back: '<path d="m14.5 6-6 6 6 6"/>',
  next: '<path d="m9.5 6 6 6-6 6"/>',
  play: '<path d="M7 5v14l11-7z" fill="currentColor"/>',
  hint: '<path d="M9 18h6M10 21h4M12 3a6 6 0 0 0-3.5 10.9c.6.5 1 1.2 1 2.1h5c0-.9.4-1.6 1-2.1A6 6 0 0 0 12 3z"/>',
  knew: '<path d="m5 12.5 4.5 4.5L19 7.5"/>',
  forgot: '<path d="M4 12a8 8 0 1 0 2.4-5.7M4 4v4.5h4.5"/>',
  mirror: '<rect x="3" y="6.5" width="13" height="11" rx="2"/><path d="m16 10.5 5-3v9l-5-3"/>',
};

const svg = (name, extra = '') => `<svg class="ico${extra}" viewBox="0 0 24 24" aria-hidden="true" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">${P[name]}</svg>`;

// The icon(s) for a button, as an element to put before its label; null when there is none. Record carries both mic and stop.
export function iconFor(id) {
  const html = id === 'record' ? svg('mic', ' i-mic') + svg('stop', ' i-stop') : P[id] ? svg(id) : '';
  if (!html) return null;
  const t = document.createElement('template'); t.innerHTML = html;
  return t.content;
}
