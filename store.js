// Keeps progress in the browser, and checks backups before they replace it.
import { newState } from './schedule.js';
const KEY = 'speaking-trainer';
const isDate = d => typeof d === 'string' && /^\d{4}-\d\d-\d\d$/.test(d);
const isObject = o => typeof o === 'object' && o !== null && !Array.isArray(o);
const isNumberOrNull = n => n === null || Number.isFinite(n);

function check(s) {
  const fine = isObject(s) && s.v === 1 && Array.isArray(s.history) && isObject(s.weak)
    && s.history.every(h => isObject(h) && isDate(h.date) && Number.isInteger(h.lesson) && h.lesson >= 1 && h.lesson <= 30 && isNumberOrNull(h.score) && isNumberOrNull(h.wpm) && Number.isFinite(h.secs))
    && Object.values(s.weak).every(w => isObject(w) && Number.isInteger(w.box) && isDate(w.due) && Number.isFinite(w.misses) && isDate(w.last) && (w.at === undefined || Number.isFinite(w.at)))
    && (s.gone === undefined || (isObject(s.gone) && Object.values(s.gone).every(Number.isFinite)))
    && (s.mastered === undefined || (Array.isArray(s.mastered) && s.mastered.every(w => typeof w === 'string')))
    && (s.settings === undefined || isObject(s.settings));
  if (!fine) throw new Error('This file is not a speaking trainer backup.');
  return { ...newState(), ...s };
}

export function load(storage = localStorage) {
  const text = storage.getItem(KEY);
  if (text === null) return newState();
  try { return check(JSON.parse(text)); } catch { storage.setItem(KEY + '-damaged', text); return newState(); }
}
export function save(state, storage = localStorage) { try { storage.setItem(KEY, JSON.stringify(state)); return true; } catch { return false; } }
export function parseBackup(text) {
  let data; try { data = JSON.parse(text); } catch { throw new Error('This file is not a speaking trainer backup.'); }
  return { ...check(data), current: null };
}
