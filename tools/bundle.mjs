// Copies the effect code from the web version and bundles it into web/dsp.js.
// Usage: node tools/bundle.mjs <path-to-web-repo>   (needs esbuild from that repo)
import { copyFileSync, readFileSync, writeFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { resolve } from 'node:path';
const web = resolve(process.argv[2]);
const root = new URL('..', import.meta.url).pathname;
for (const f of ['teiscoPedalboardDsp', 'teiscoPedals', 'kawaiRv4', 'kawaiRv4Dsp'])
  copyFileSync(`${web}/src/audio/${f}.ts`, `${root}web/src/${f}.ts`);
// The browser frees dropped nodes by itself; the native graph has to be told.
for (const f of ['teiscoPedalboardDsp', 'kawaiRv4Dsp']) {
  const path = `${root}web/src/${f}.ts`;
  const code = readFileSync(path, 'utf8');
  const next = code.replace(/\bn\.disconnect\(\);/g, 'n.disconnect(); (n as any).destroy?.();');
  if (next === code) throw new Error(`${f}: cleanup not found`);
  writeFileSync(path, next);
}
const { build } = createRequire(web + '/package.json')('esbuild');
await build({
  entryPoints: [root + 'web/bridge.ts'],
  outfile: root + 'web/dsp.js',
  bundle: true,
  format: 'iife',
  target: 'es2020',
  logLevel: 'warning',
  logOverride: { 'empty-import-meta': 'silent' },
  plugins: [{ name: 'native-impulses', setup: (b) => b.onResolve({ filter: /rv4ImpulseGen$/ }, () => ({ path: root + 'web/impulseShim.ts' })) }],
});
