// A small stand-in for Azure's pronunciation assessment, for the tests. weak: { word: { index of the sound: [score, what it sounded like] } }, low: { word: its score }, missed: words left out.
export function fakeAzure() {
  const az = { log: [], weak: {}, low: {}, missed: [], offline: false, status: 0, silent: false, flat: false, delay: 0 };
  const SOUNDS = { card: 'k ɑ ɹ d', car: 'k ɑ ɹ', hello: 'h ɛ l oʊ', think: 'θ ɪ ŋ k' };
  az.fetch = async (url, { headers = {}, body } = {}) => {
    await new Promise(r => setTimeout(r, az.delay));
    if (az.offline || !String(url).startsWith('https://southeastasia.stt.speech.microsoft.com/')) throw new TypeError('Failed to fetch');
    const ask = JSON.parse(new TextDecoder().decode(Uint8Array.from(atob(headers['Pronunciation-Assessment']), c => c.charCodeAt(0)))), wav = new Uint8Array(body instanceof Blob ? await body.arrayBuffer() : body);
    az.log.push({ url: String(url), ask, type: headers['Content-Type'], bytes: wav.length, start: String.fromCharCode(...wav.slice(0, 4)) });
    if (headers['Ocp-Apim-Subscription-Key'] !== 'a'.repeat(32)) return new Response(null, { status: 401 });
    if (az.status) return new Response(null, { status: az.status });
    const reply = data => new Response(JSON.stringify(data), { status: 200 });
    if (az.silent || ask.ReferenceText === 'hello') return reply({ RecognitionStatus: 'InitialSilenceTimeout', Offset: 0, Duration: 0 });
    const put = (item, scores) => Object.assign(item, az.flat ? scores : { PronunciationAssessment: scores });
    const Words = ask.ReferenceText.split(' ').map(w => {
      const word = w.toLowerCase().replace(/[^a-z'-]/g, '');
      if (az.missed.includes(word)) return put({ Word: word }, { AccuracyScore: 0, ErrorType: 'Omission' });
      const Phonemes = (SOUNDS[word] ?? 't ə').split(' ').map((p, i) => { const [score, heard] = az.weak[word]?.[i] ?? [95, p]; return put({ Phoneme: p }, { AccuracyScore: score, NBestPhonemes: [{ Phoneme: heard, Score: 90 }, { Phoneme: p, Score: score }] }); });
      return put({ Word: word, Phonemes }, { AccuracyScore: az.low[word] ?? 90, ErrorType: 'None' });
    });
    return reply({ RecognitionStatus: 'Success', NBest: [put({ Lexical: '', Words: [put({ Word: 'um', Phonemes: [] }, { AccuracyScore: 50, ErrorType: 'Insertion' }), ...Words] }, { AccuracyScore: 88, PronScore: 85 })] });
  };
  return az;
}
