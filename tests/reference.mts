// Renders the reference audio with the web engine. Usage: tsx tests/reference.mts <web-repo> <out.f32>
import { readFileSync, writeFileSync, appendFileSync } from 'node:fs';
import { resolve } from 'node:path';
const { KawaiVoice } = await import(resolve(process.argv[2]) + '/src/audio/kawaiVoice.ts');
const presets = JSON.parse(readFileSync(new URL('./presets.json', import.meta.url), 'utf8'));
writeFileSync(process.argv[3], '');
for (let i = 0; i < presets.length + 2; i++) {
  const params = { ...presets[i < presets.length ? i : 0].params };
  if (i >= presets.length) params.source = 'AUDIO_IN';
  if (i === presets.length + 1) Object.assign(params, { footage: 'LOW', envTrigger: 'LFO' });
  const v = new KawaiVoice(48000, params);
  const out = new Float32Array(128 * 1500);
  const ext = new Float32Array(128);
  for (let b = 0; b < 1500; b++) {
    if (b === 0) v.noteOn(48, '1');
    if (b === 300) v.noteOff('1');
    if (b === 700) v.noteOn(55, '2');
    if (b === 800) v.noteOn(60, '3');
    if (b === 900) v.setPitchBend(0.5);
    if (b === 1000) v.noteOff('3');
    if (b === 1100) v.noteOff('2');
    for (let n = 0; n < 128; n++) ext[n] = 0.5 * Math.sin((b * 128 + n) * 0.03);
    v.process(out.subarray(b * 128, b * 128 + 128), i >= presets.length ? ext : undefined);
  }
  appendFileSync(process.argv[3], Buffer.from(out.buffer));
}
