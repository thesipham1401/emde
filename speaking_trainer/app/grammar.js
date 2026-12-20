// A grammar pattern of a lesson: a frame with one gap ___, filled by the model and by each drill's cue.
// name, vi: the pattern and what it means, in Vietnamese. Each cue comes with the Vietnamese of the whole sentence.
export const g = (name, vi, frame, model, ...drills) => ({ name, vi, frame, model: fill(frame, model), drills: drills.map(d => fill(frame, d)) });
// show: what the learner sees instead of the cue, where the cue would give away the pattern (an X-ray: X-ray).
const fill = (frame, [cue, vi, show]) => ({ cue, text: frame.replace('___', cue), vi, ...show && { show } });
