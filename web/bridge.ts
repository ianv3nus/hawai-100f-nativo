// Runs the web version's pedalboard and RV-4 code against a native audio graph.
// Every "AudioNode" here is a handle; `native` (provided by C++) does the work.
import { TeiscoPedalboardDsp } from './src/teiscoPedalboardDsp';
import { KawaiRv4Dsp } from './src/kawaiRv4Dsp';
import { TEISCO_PEDALS, createPedalSlot, PEDAL_SLOT_COUNT } from './src/teiscoPedals';
import { RV4_ALGORITHMS, RV4_FACTORY_PROGRAMS, RV4_ROUTING_OPTIONS, DEFAULT_RV4_STATE, cloneRv4State, applyRv4Program } from './src/kawaiRv4';

declare const native: any;
const g: any = globalThis;

let timers: { id: number; at: number; fn: () => void }[] = [];
let timerId = 0;
let nowMs = 0;
g.setTimeout = (fn: () => void, ms = 0) => { timers.push({ id: ++timerId, at: nowMs + ms, fn }); return timerId; };
g.clearTimeout = (id: number) => { timers = timers.filter((t) => t.id !== id); };
g.performance = { now: () => nowMs };

class Param {
  private v: number;
  constructor(readonly node: number, readonly name: string, initial: number) { this.v = initial; }
  get value() { return this.v; }
  set value(x: number) { this.v = x; native.param(this.node, this.name, 0, x, 0); }
  setValueAtTime(x: number) { this.value = x; return this; }
  setTargetAtTime(x: number, _t: number, tc: number) { this.v = x; native.param(this.node, this.name, 1, x, tc); return this; }
  cancelScheduledValues() { native.param(this.node, this.name, 2, 0, 0); return this; }
}

class Node {
  [key: string]: any;
  readonly id: number;
  context: any;
  constructor(ctx: any, type: string, arg = 0, fixedId = 0) {
    this.context = ctx;
    this.id = fixedId || native.create(type, arg);
  }
  param(name: string, initial: number) { this[name] = new Param(this.id, name, initial); return this; }
  dead = false;
  destroy() { if (!this.dead) { this.dead = true; native.destroy(this.id); } }
  connect(dest: any, output = 0, input = 0) {
    if (this.dead || dest.dead) return dest;
    if (dest instanceof Param) native.connectParam(this.id, output, dest.node, dest.name);
    else native.connect(this.id, output, dest.id, input);
    return dest;
  }
  disconnect(dest?: any) {
    if (dest === undefined) native.disconnect(this.id, 0, '');
    else if (dest instanceof Param) native.disconnect(this.id, dest.node, dest.name);
    else native.disconnect(this.id, dest.id, '');
  }
  private type_ = '';
  set type(t: string) { this.type_ = t; native.prop(this.id, 'type', t); }
  get type() { return this.type_; }
  private curve_: any = null;
  set curve(c: any) { this.curve_ = c; native.curve(this.id, c ? Array.from(c) : []); }
  get curve() { return this.curve_; }
  set oversample(o: string) { native.prop(this.id, 'oversample', o); }
  private buffer_: any = null;
  set buffer(b: any) {
    this.buffer_ = b;
    const d = b?.desc;
    if (d) native.impulse(this.id, d.kind, d.rev, d.damp, d.lightMode, d.mono);
    else native.impulse(this.id, '', 0, 0, false, false);
  }
  get buffer() { return this.buffer_; }
  channelCount = 2;
  set channelCountMode(m: string) { if (m === 'explicit') native.prop(this.id, 'channels', this.channelCount); }
  start() { native.prop(this.id, 'start', 1); }
  stop() { native.prop(this.id, 'start', 0); }
}

function makeContext(sampleRate: number) {
  const ctx: any = {
    sampleRate,
    currentTime: 0,
    state: 'running',
    createGain: () => new Node(ctx, 'gain').param('gain', 1),
    createBiquadFilter: () => new Node(ctx, 'biquad').param('frequency', 350).param('Q', 1).param('gain', 0),
    createDelay: (max = 1) => new Node(ctx, 'delay', max).param('delayTime', 0),
    createWaveShaper: () => new Node(ctx, 'shaper'),
    createOscillator: () => new Node(ctx, 'osc').param('frequency', 440),
    createChannelSplitter: () => new Node(ctx, 'splitter'),
    createChannelMerger: () => new Node(ctx, 'merger'),
    createConvolver: () => new Node(ctx, 'convolver'),
    createDynamicsCompressor: () =>
      new Node(ctx, 'compressor').param('threshold', -24).param('knee', 30).param('ratio', 12).param('attack', 0.003).param('release', 0.25),
    createBuffer: (channels: number, length: number) => {
      const buf: any = { numberOfChannels: channels, length, desc: null, getChannelData: () => ({ set: (d: any) => { buf.desc = d; } }) };
      return buf;
    },
  };
  return ctx;
}

const worklets: Record<string, string> = {
  'boss-ps3-processor': 'ps3',
  'kawai-phaser-processor': 'phaser',
  'kawai-flanger-processor': 'flanger',
};
const or = (v: any) => (v === undefined ? -1 : Number(v));

g.AudioWorkletNode = class extends Node {
  port: { postMessage: (m: any) => void };
  constructor(ctx: any, name: string) {
    const type = worklets[name];
    if (!type) throw new Error(`Unknown worklet ${name}`);
    super(ctx, type);
    this.port = {
      postMessage: (m: any) => {
        if (m.type !== 'params' || this.dead) return;
        if (type === 'ps3') native.ps3(this.id, m.mode, m.balance, m.feedback, m.delayTime, m.pitchA, m.pitchB, m.exp);
        else if (type === 'phaser')
          native.mod(this.id, m.stages, +m.biPhase, +m.invertR, m.rateHz, or(m.rate2Hz), m.depthHz, or(m.depth2Hz), m.feedback, m.q, m.baseStartL, m.baseStartR, m.baseStep, m.dry, m.wet);
        else native.mod(this.id, m.rateHz, m.baseSec, m.depthSec, m.fbL, m.fbR, m.dry, m.wet, +m.invertR, or(m.dampHz));
      },
    };
  }
};

let ctx: any;
let pedalboard: TeiscoPedalboardDsp;
let rv4: KawaiRv4Dsp;
let slots = Array.from({ length: PEDAL_SLOT_COUNT }, () => createPedalSlot('none', true));
let rvState = cloneRv4State(DEFAULT_RV4_STATE);
let light = false;

const applyPedals = () => pedalboard.applySlots(slots, true);
const applyRack = () => rv4.applyState(rvState, true);

g.hawai = {
  // Node 1 (input) and node 2 (destination) already exist on the native side.
  init(sampleRate: number) {
    timers = [];
    ctx = makeContext(sampleRate);
    const input = new Node(ctx, 'gain', 0, 1);
    ctx.destination = new Node(ctx, 'gain', 0, 2);
    pedalboard = new TeiscoPedalboardDsp(ctx, PEDAL_SLOT_COUNT);
    rv4 = new KawaiRv4Dsp(ctx);
    input.connect(pedalboard.input);
    pedalboard.output.connect(rv4.input);
    rv4.output.connect(ctx.destination);
    rv4.setLightMode(light);
    applyPedals();
    applyRack();
  },
  tick(ms: number) {
    nowMs = ms;
    const due = timers.filter((t) => t.at <= nowMs);
    if (due.length === 0) return false;
    timers = timers.filter((t) => t.at > nowMs);
    for (const t of due) t.fn();
    return true;
  },
  defs: () =>
    JSON.stringify({ pedals: TEISCO_PEDALS, algorithms: RV4_ALGORITHMS, programs: RV4_FACTORY_PROGRAMS, routing: RV4_ROUTING_OPTIONS }),
  getState: () => JSON.stringify({ pedals: slots, rv4: rvState, light }),
  setState(json: string) {
    const s = JSON.parse(json);
    if (Array.isArray(s.pedals))
      slots = slots.map((_, i) => {
        const saved = s.pedals[i];
        const base = createPedalSlot(saved?.id ?? 'none', !!saved?.bypassed);
        return base.id === 'none' ? base : { ...base, knobs: { ...base.knobs, ...saved.knobs }, toggle: saved.toggle ?? base.toggle };
      });
    if (s.rv4?.sections?.length === 4) rvState = cloneRv4State({ ...DEFAULT_RV4_STATE, ...s.rv4 });
    light = !!s.light;
    rv4.setLightMode(light);
    applyPedals();
    applyRack();
  },
  pedal(slot: number, id: any) { slots[slot] = createPedalSlot(id); applyPedals(); },
  bypass(slot: number, on: boolean) { slots[slot] = { ...slots[slot], bypassed: on }; applyPedals(); },
  knob(slot: number, key: string, v: number) { slots[slot] = { ...slots[slot], knobs: { ...slots[slot].knobs, [key]: v } }; applyPedals(); },
  toggle(slot: number, v: string) { slots[slot] = { ...slots[slot], toggle: v }; applyPedals(); },
  rvProgram(id: string) {
    const prog = RV4_FACTORY_PROGRAMS.find((p) => p.id === id);
    if (!prog) return;
    rvState = applyRv4Program(rvState, prog);
    applyRack();
  },
  rvSet(key: string, v: any) { rvState = { ...rvState, [key]: v }; applyRack(); },
  rvSection(i: number, key: string, v: any) {
    const sections = rvState.sections.map((s, n) => (n === i ? { ...s, [key]: v } : s)) as typeof rvState.sections;
    rvState = { ...rvState, sections };
    applyRack();
  },
  setLight(on: boolean) { light = on; rv4.setLightMode(on); },
};
