// Compares the C++ phaser/flanger against the web code. Usage: tsx tests/mod.mts <web-repo> <cpp-output.f32>
import { readFileSync } from 'node:fs';
import { resolve } from 'node:path';
const web = resolve(process.argv[2]) + '/src/audio/';
const { PhaserCore } = await import(web + 'phaser.worklet.ts');
const { FlangerCore } = await import(web + 'flanger.worklet.ts');
const P = 'stages biPhase invertR rateHz rate2Hz depthHz depth2Hz feedback q baseStartL baseStartR baseStep dry wet'.split(' ');
const F = 'rateHz baseSec depthSec fbL fbR dry wet invertR dampHz'.split(' ');
const obj = (k: string[], v: number[]) => Object.fromEntries(k.map((n, i) => [n, v[i] < 0 && /rate2|depth2|damp/.test(n) ? undefined : v[i]]));
const cpp = new Float32Array(readFileSync(process.argv[3]).buffer);
let at = 0, worst = 0;
for (const [C, k, a, b] of [
  [PhaserCore, P, [6,0,0, 3,-1, 480,-1, .36,1, 780,780,220, .65,.65], [8,1,1, 2,-1, 500,-1, .6,1.5, 880,960,240, 0,1]],
  [FlangerCore, F, [1,.004,.002, .5,.5, .72,.62, 0, -1], [4,.0015,.0013, .7,-.7, .5,.8, 1, 5000]],
] as any[]) {
  const fx = new C(48000); fx.setParams(obj(k, a));
  const l = new Float32Array(128), r = new Float32Array(128), ol = new Float32Array(128), or = new Float32Array(128);
  for (let n = 0; n < 900; n++) {
    if (n === 300) fx.setParams(obj(k, b));
    for (let i = 0; i < 128; i++) { l[i] = n < 400 || n > 800 ? 0.5 * Math.sin((n * 128 + i) * 0.05) : 0; r[i] = l[i] * Math.fround(0.7); }
    fx.processBlock(l, r, ol, or, 128);
    for (const o of [ol, or]) for (let i = 0; i < 128; i++) worst = Math.max(worst, Math.abs(o[i] - cpp[at++]));
  }
}
console.log('worst difference', worst, at === cpp.length);
process.exit(worst < 1e-4 && at === cpp.length ? 0 : 1);
