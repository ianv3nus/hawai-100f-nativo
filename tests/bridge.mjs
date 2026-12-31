// Runs web/dsp.js with a fake native graph: every effect on/off must leave no extra nodes.
import { readFileSync } from 'node:fs';
import vm from 'node:vm';
let next = 3; const live = new Map(), sent = {};
const native = new Proxy({
  create: (type) => { live.set(next, type); return next++; },
  destroy: (id) => live.delete(id),
}, { get: (t, k) => t[k] ?? ((id, ...a) => { if (k === 'mod' || k === 'ps3') { sent[live.get(id)] = true; if (a.some((v) => !Number.isFinite(v))) throw new Error(`bad ${k} ${a}`); } }) });
const box = { native, console };
box.globalThis = box; vm.createContext(box);
vm.runInContext(readFileSync(new URL('../web/dsp.js', import.meta.url), 'utf8'), box);
const h = box.hawai; h.init(48000);
const defs = JSON.parse(h.defs()), ids = (l) => (Array.isArray(l) ? l.map((x) => x.id) : Object.keys(l)).filter((i) => i !== 'none' && i !== 'OFF');
let now = 0; const settle = () => { for (let i = 0; i < 4; i++) h.tick((now += 500)); };
settle();
function cycle() {
  for (const id of ids(defs.pedals)) { h.pedal(0, id); settle(); h.bypass(0, false); settle(); h.bypass(0, true); settle(); }
  h.rvSet('poweredOn', true);
  for (const id of ids(defs.algorithms)) { h.rvSection(0, 'algorithm', id); h.rvSection(0, 'bypassed', false); settle(); h.rvSection(0, 'bypassed', true); settle(); }
  h.rvSet('poweredOn', false); settle();
}
cycle(); const base = live.size;
for (let i = 0; i < 20; i++) cycle();
console.log(ids(defs.pedals).length, 'pedals', ids(defs.algorithms).length, 'algorithms; nodes', base, '->', live.size, Object.keys(sent).join());
process.exit(live.size === base ? 0 : 1);
