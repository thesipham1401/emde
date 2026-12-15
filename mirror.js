// The webcam as a mirror. The picture goes from the camera to the page and nowhere else: nothing is recorded or sent.
const PROBLEMS = {
  NotAllowedError: 'The browser can’t use your camera. Allow it with the icon in the address bar, or in the site settings.',
  NotFoundError: 'No camera found. Plug one in, or use a hand mirror.',
  NotReadableError: 'Another program is using the camera, maybe a video call. Close it and try again.',
};

// card: the picture. control: the button with its messages. Both are made once and moved from page to page, so the picture doesn't restart.
export function createMirror(h, iconFor = () => null) {
  const video = h('video', { muted: true, autoplay: true, playsInline: true }), label = h('span', 'Turn on mirror'), message = h('span.note', { role: 'status' });
  const card = h('figure.mirror', { hidden: true }, video, h('figcaption', h('b', 'You'), h('p.note', 'Move closer until your mouth fills the picture. Only you can see this; nothing is recorded or sent.')));
  const control = h('div.mirror-control', h('button', { type: 'button', id: 'mirror', 'aria-keyshortcuts': 'M', onclick: () => wanted ? stop() : start() }, iconFor('mirror'), label, h('kbd', { 'aria-hidden': 'true' }, 'M')), message);
  let wanted = false, stream = null, request = 0;

  function stop(why = '') {
    wanted = false; request++;
    stream?.getTracks().forEach(t => t.stop()); stream = null; video.srcObject = null;
    card.hidden = true; label.textContent = 'Turn on mirror'; message.textContent = why;
  }
  async function start() {
    const mine = ++request; wanted = true; label.textContent = 'Turn off mirror'; message.textContent = 'Starting the camera…';
    let got;
    try { got = await navigator.mediaDevices.getUserMedia({ video: { facingMode: 'user', width: { ideal: 1280 } }, audio: false }); }
    catch (e) { if (mine === request) stop(PROBLEMS[e.name] ?? 'The camera didn’t start. Try again.'); return; }
    if (mine !== request) { got.getTracks().forEach(t => t.stop()); return; }           // turned off, or left the page, in the meantime
    stream = got; stream.getVideoTracks()[0].addEventListener('ended', () => { if (stream === got) stop('The camera stopped.'); });
    video.srcObject = stream; card.hidden = false; message.textContent = '';
    video.play().catch(() => {});
  }
  // After each change of page: carry on where the mirror is shown, otherwise release the camera.
  function settle() { if (!card.isConnected) { if (wanted || message.textContent) stop(); } else if (stream) video.play().catch(() => {}); }
  return { card, control, stop, settle };
}
