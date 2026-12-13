const tests = [];
export const test = (name, fn) => tests.push([name, fn]);
export const ok = (c, msg) => { if (!c) throw new Error(msg || 'assertion failed'); };
export const eq = (a, b, msg) => { const A = JSON.stringify(a), B = JSON.stringify(b); if (A !== B) throw new Error(`${msg || 'not equal'}\n     got:      ${A}\n     expected: ${B}`); };

export async function run(filter) {
  let pass = 0, fail = 0;
  for (const [name, fn] of tests) {
    if (filter && !name.includes(filter)) continue;
    try { await fn(); pass++; console.log('ok   ' + name); }
    catch (e) { fail++; console.log('FAIL ' + name + '\n     ' + String(e.stack || e.message || e).split('\n').slice(0, 7).join('\n     ')); }
  }
  console.log(`\n${pass} passed, ${fail} failed`);
  process.exit(fail ? 1 : 0);
}
