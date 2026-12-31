// Impulses are generated natively; the JS side only carries their description around.
export type Rv4ImpulseKind = 'hall' | 'plate' | 'room' | 'vocal' | 'live' | 'se' | 'gate';

export function impulseCacheKey(sr: number, kind: Rv4ImpulseKind, revTimeNorm: number, hiDampNorm: number, lightMode: boolean, mono: boolean): string {
  return `${sr}:${lightMode ? 'L' : 'F'}:${mono ? 1 : 2}ch:${kind}:${Math.round(revTimeNorm * 10)}:${Math.round(hiDampNorm * 10)}`;
}

export function generateImpulseSamples(sr: number, kind: Rv4ImpulseKind, rev: number, damp: number, lightMode = false, mono = false) {
  const desc = { kind, rev, damp, lightMode, mono };
  const channels = mono ? 1 : 2;
  return { key: impulseCacheKey(sr, kind, rev, damp, lightMode, mono), sr, length: 1, channels, data: [desc, desc] as any[], genMs: 0 };
}
