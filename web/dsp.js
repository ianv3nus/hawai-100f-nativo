(() => {
  var __defProp = Object.defineProperty;
  var __defNormalProp = (obj, key, value) => key in obj ? __defProp(obj, key, { enumerable: true, configurable: true, writable: true, value }) : obj[key] = value;
  var __publicField = (obj, key, value) => __defNormalProp(obj, typeof key !== "symbol" ? key + "" : key, value);

  // web/src/teiscoPedalboardDsp.ts
  var CURVE_CACHE = /* @__PURE__ */ new Map();
  var MAX_CURVE_CACHE = 96;
  var curveCacheHits = 0;
  var curveCacheMisses = 0;
  function cacheSet(key, curve) {
    if (CURVE_CACHE.size >= MAX_CURVE_CACHE) {
      const oldest = CURVE_CACHE.keys().next().value;
      if (oldest !== void 0) CURVE_CACHE.delete(oldest);
    }
    CURVE_CACHE.set(key, curve);
    return curve;
  }
  function makeSoftClipCurve(amount, bias = 0, samples = 512) {
    const key = `soft:${samples}:${Math.round(amount * 20)}:${Math.round(bias * 40)}`;
    const hit = CURVE_CACHE.get(key);
    if (hit) {
      curveCacheHits++;
      return hit;
    }
    curveCacheMisses++;
    const buf = new ArrayBuffer(samples * 4);
    const curve = new Float32Array(buf);
    const k = Math.max(0.5, amount);
    for (let i = 0; i < samples; i++) {
      const x = i * 2 / (samples - 1) - 1;
      const shifted = x + bias * 0.38;
      const y = Math.tanh(shifted * k) / Math.tanh(k);
      const y0 = Math.tanh(bias * 0.38 * k) / Math.tanh(k);
      curve[i] = Math.max(-1, Math.min(1, y - y0 * 0.65));
    }
    return cacheSet(key, curve);
  }
  function softClipSmallSignalGain(amount) {
    const k = Math.max(0.5, amount);
    return k / Math.tanh(k);
  }
  function makeVelcroFuzzCurve(drive, samples = 512) {
    const key = `fuzz:${samples}:${Math.round(drive * 30)}`;
    const hit = CURVE_CACHE.get(key);
    if (hit) {
      curveCacheHits++;
      return hit;
    }
    curveCacheMisses++;
    const buf = new ArrayBuffer(samples * 4);
    const curve = new Float32Array(buf);
    const gate = 0.025 + (1 - drive) * 0.065;
    const k = 4 + drive * 26;
    for (let i = 0; i < samples; i++) {
      const x = i * 2 / (samples - 1) - 1;
      const ax = Math.abs(x);
      let gateGain = 1;
      if (ax < gate) {
        gateGain = 0.14;
      } else if (ax < gate * 1.8) {
        const t = (ax - gate) / (gate * 0.8);
        gateGain = 0.14 + 0.86 * (t * t * (3 - 2 * t));
      }
      const sign = x >= 0 ? 1 : -1;
      const eff = x + sign * 0.04;
      const asym = x > 0 ? Math.tanh(eff * k) : Math.tanh(eff * k * 0.78) * 0.92;
      curve[i] = asym * gateGain;
    }
    return cacheSet(key, curve);
  }
  function makeMetalClipCurve(drive, samples = 512) {
    const key = `metal:${samples}:${Math.round(drive * 30)}`;
    const hit = CURVE_CACHE.get(key);
    if (hit) {
      curveCacheHits++;
      return hit;
    }
    curveCacheMisses++;
    const buf = new ArrayBuffer(samples * 4);
    const curve = new Float32Array(buf);
    const k = 6 + drive * 36;
    for (let i = 0; i < samples; i++) {
      const x = i * 2 / (samples - 1) - 1;
      const hard = Math.tanh(x * k);
      const diode = x > 0 ? Math.min(0.86, hard * 1.15) : Math.max(-0.96, hard * 1.05);
      curve[i] = diode;
    }
    return cacheSet(key, curve);
  }
  function makeOctaveRectifierCurve(samples = 512) {
    const key = `rect:${samples}`;
    const hit = CURVE_CACHE.get(key);
    if (hit) {
      curveCacheHits++;
      return hit;
    }
    curveCacheMisses++;
    const buf = new ArrayBuffer(samples * 4);
    const curve = new Float32Array(buf);
    let sum = 0;
    for (let i = 0; i < samples; i++) {
      const x = i * 2 / (samples - 1) - 1;
      const y = Math.tanh(Math.abs(x) * 4.2);
      curve[i] = y;
      sum += y;
    }
    const mean = sum / samples;
    for (let i = 0; i < samples; i++) {
      curve[i] = (curve[i] - mean) * 1.45;
    }
    return cacheSet(key, curve);
  }
  function makePlexiCurve(drive, muscle, samples = 512) {
    const key = `plexi:${samples}:${Math.round(drive * 28)}:${muscle ? 1 : 0}`;
    const hit = CURVE_CACHE.get(key);
    if (hit) {
      curveCacheHits++;
      return hit;
    }
    curveCacheMisses++;
    const buf = new ArrayBuffer(samples * 4);
    const curve = new Float32Array(buf);
    const k = (muscle ? 7.5 : 4.2) + drive * (muscle ? 22 : 14);
    for (let i = 0; i < samples; i++) {
      const x = i * 2 / (samples - 1) - 1;
      const asym = x >= 0 ? Math.tanh(x * k * 1.08) * 0.94 : Math.tanh(x * k * 0.86) * 0.88;
      curve[i] = asym;
    }
    return cacheSet(key, curve);
  }
  var PedalSlotDsp = class {
    constructor(ctx2) {
      __publicField(this, "input");
      __publicField(this, "output");
      __publicField(this, "fxIn");
      __publicField(this, "fxOut");
      __publicField(this, "dryGain");
      __publicField(this, "wetGain");
      // Asymmetric clipping curves leave a DC offset (audible as thumps and lost headroom).
      __publicField(this, "dcBlock");
      __publicField(this, "ctx");
      __publicField(this, "effect", null);
      __publicField(this, "currentId", "none");
      __publicField(this, "isConnected", false);
      __publicField(this, "disconnectTimer", null);
      this.ctx = ctx2;
      this.input = ctx2.createGain();
      this.output = ctx2.createGain();
      this.fxIn = ctx2.createGain();
      this.fxOut = ctx2.createGain();
      this.dryGain = ctx2.createGain();
      this.wetGain = ctx2.createGain();
      this.dcBlock = ctx2.createBiquadFilter();
      this.dcBlock.type = "highpass";
      this.dcBlock.frequency.value = 10;
      this.dcBlock.Q.value = -3;
      this.dcBlock.connect(this.wetGain);
      this.dryGain.gain.value = 1;
      this.wetGain.gain.value = 0;
      this.input.connect(this.dryGain);
      this.dryGain.connect(this.output);
      this.wetGain.connect(this.output);
    }
    isActive() {
      return this.isConnected && this.effect !== null;
    }
    getActiveId() {
      return this.isActive() ? this.currentId : null;
    }
    setGraphConnected(connect) {
      if (this.disconnectTimer !== null) {
        clearTimeout(this.disconnectTimer);
        this.disconnectTimer = null;
      }
      if (connect) {
        if (!this.isConnected) {
          this.input.connect(this.fxIn);
          this.fxOut.connect(this.dcBlock);
          this.isConnected = true;
        }
        return;
      }
      if (this.isConnected || this.effect !== null) {
        this.disconnectTimer = setTimeout(() => {
          this.disconnectTimer = null;
          if (this.isConnected) {
            try {
              this.input.disconnect(this.fxIn);
              this.fxOut.disconnect(this.dcBlock);
            } catch {
            }
            this.isConnected = false;
          }
          if (this.effect) {
            try {
              this.effect.dispose();
            } catch {
            }
            this.effect = null;
          }
        }, 48);
      }
    }
    apply(slot, commit = true) {
      const now = this.ctx.currentTime;
      const moreIndependent = slot.id === "xeisco-distortion" && (slot.knobs.moreOn ?? 0) >= 0.5;
      const shouldBeActive = slot.id !== "none" && (!slot.bypassed || moreIndependent);
      if (slot.id !== this.currentId) {
        this.teardown();
        this.currentId = slot.id;
      }
      if (shouldBeActive) {
        let rebuilt = false;
        if (!this.effect && slot.id !== "none") {
          this.effect = this.build(slot.id);
          rebuilt = true;
        }
        this.setGraphConnected(true);
        this.dryGain.gain.setTargetAtTime(0, now, 6e-3);
        this.wetGain.gain.setTargetAtTime(1, now, 6e-3);
        this.effect?.update(slot, now, commit || rebuilt);
      } else {
        this.dryGain.gain.setTargetAtTime(1, now, 6e-3);
        this.wetGain.gain.setTargetAtTime(0, now, 6e-3);
        this.setGraphConnected(false);
      }
    }
    teardown() {
      if (this.disconnectTimer !== null) {
        clearTimeout(this.disconnectTimer);
        this.disconnectTimer = null;
      }
      if (this.isConnected) {
        try {
          this.input.disconnect(this.fxIn);
          this.fxOut.disconnect(this.dcBlock);
        } catch {
        }
        this.isConnected = false;
      }
      if (this.effect) {
        try {
          this.effect.dispose();
        } catch {
        }
        this.effect = null;
      }
    }
    dispose() {
      this.teardown();
      this.input.disconnect();
      this.output.disconnect();
      this.fxIn.disconnect();
      this.fxOut.disconnect();
      this.dryGain.disconnect();
      this.dcBlock.disconnect();
      this.wetGain.disconnect();
    }
    build(id) {
      const ctx2 = this.ctx;
      const inNode = this.fxIn;
      const wetOut = this.fxOut;
      const cleanup = (nodes, stops = []) => {
        for (const s of stops) {
          try {
            s.stop();
          } catch {
          }
        }
        for (const n of nodes) {
          try {
            n.disconnect();
            n.destroy?.();
          } catch {
          }
        }
      };
      switch (id) {
        case "flanger": {
          const flanger = new AudioWorkletNode(ctx2, "kawai-flanger-processor", {
            numberOfInputs: 1,
            numberOfOutputs: 1,
            outputChannelCount: [2],
            channelCount: 2,
            channelCountMode: "explicit"
          });
          inNode.connect(flanger);
          flanger.connect(wetOut);
          return {
            id,
            update: (slot) => {
              const rate = slot.knobs.rate ?? 0.35;
              const color = slot.knobs.color ?? 0.55;
              const range = slot.knobs.range ?? 0.65;
              const hard = slot.toggle === "hard";
              const baseSec = 2e-3 + range * 38e-4;
              const depthSec = Math.min(baseSec * 0.82, 7e-4 + range * 36e-4);
              const fbVal = (hard ? 0.72 : 0.44) * (0.12 + color * 0.86);
              const signedFb = hard ? fbVal : -fbVal;
              flanger.port.postMessage({
                type: "params",
                rateHz: 0.08 + rate * 4.2,
                baseSec,
                depthSec,
                fbL: signedFb,
                fbR: signedFb,
                dry: 0.72,
                wet: 0.62,
                invertR: false,
                dampHz: 7200
              });
            },
            dispose: () => {
              try {
                flanger.port.postMessage({ type: "dispose" });
              } catch {
              }
              try {
                inNode.disconnect(flanger);
              } catch {
              }
              cleanup([flanger]);
            }
          };
        }
        case "analog-chorus": {
          const dry = ctx2.createGain();
          const wet = ctx2.createGain();
          const delay = ctx2.createDelay(0.08);
          const lfo = ctx2.createOscillator();
          const lfoDepth = ctx2.createGain();
          const tone = ctx2.createBiquadFilter();
          const out = ctx2.createGain();
          dry.gain.value = 0.82;
          delay.delayTime.value = 0.018;
          tone.type = "lowpass";
          tone.frequency.value = 4800;
          lfo.type = "sine";
          lfo.start();
          inNode.connect(dry);
          dry.connect(out);
          inNode.connect(delay);
          delay.connect(tone);
          tone.connect(wet);
          wet.connect(out);
          out.connect(wetOut);
          lfo.connect(lfoDepth);
          lfoDepth.connect(delay.delayTime);
          return {
            id,
            update: (slot, now) => {
              const rate = slot.knobs.rate ?? 0.35;
              const depth = slot.knobs.depth ?? 0.62;
              const level = slot.knobs.level ?? 0.55;
              lfo.frequency.setTargetAtTime(0.18 + rate * 5.2, now, 0.02);
              lfoDepth.gain.setTargetAtTime(8e-4 + depth * 75e-4, now, 0.02);
              wet.gain.setTargetAtTime(level * 0.92, now, 0.02);
            },
            dispose: () => {
              inNode.disconnect(dry);
              inNode.disconnect(delay);
              cleanup([dry, wet, delay, lfo, lfoDepth, tone, out], [lfo]);
            }
          };
        }
        case "analog-delay": {
          const dry = ctx2.createGain();
          const wet = ctx2.createGain();
          const delay = ctx2.createDelay(1);
          const fb = ctx2.createGain();
          const dcBlock = ctx2.createBiquadFilter();
          const darkFilter = ctx2.createBiquadFilter();
          const sat = ctx2.createWaveShaper();
          const out = ctx2.createGain();
          dry.gain.value = 1;
          delay.delayTime.value = 0.32;
          dcBlock.type = "highpass";
          dcBlock.frequency.value = 60;
          dcBlock.Q.value = -3;
          darkFilter.type = "lowpass";
          darkFilter.frequency.value = 2100;
          darkFilter.Q.value = -3;
          const satAmt = 2.2;
          sat.curve = makeSoftClipCurve(satAmt);
          sat.oversample = "2x";
          const maxFb = 0.86 / softClipSmallSignalGain(satAmt);
          inNode.connect(dry);
          dry.connect(out);
          inNode.connect(delay);
          delay.connect(dcBlock);
          dcBlock.connect(darkFilter);
          darkFilter.connect(sat);
          sat.connect(fb);
          fb.connect(delay);
          darkFilter.connect(wet);
          wet.connect(out);
          out.connect(wetOut);
          return {
            id,
            update: (slot, now) => {
              const time = slot.knobs.time ?? 0.45;
              const echo = slot.knobs.echo ?? 0.42;
              const fback = slot.knobs.fback ?? 0.45;
              delay.delayTime.setTargetAtTime(0.045 + time * 0.62, now, 0.035);
              wet.gain.setTargetAtTime(echo * 0.85, now, 0.02);
              fb.gain.setTargetAtTime(Math.max(0, Math.min(1, fback)) * maxFb, now, 0.02);
            },
            dispose: () => {
              inNode.disconnect(dry);
              inNode.disconnect(delay);
              cleanup([dry, wet, delay, fb, dcBlock, darkFilter, sat, out]);
            }
          };
        }
        case "phaser": {
          const phaser = new AudioWorkletNode(ctx2, "kawai-phaser-processor", {
            numberOfInputs: 1,
            numberOfOutputs: 1,
            outputChannelCount: [2],
            channelCount: 2,
            channelCountMode: "explicit"
          });
          inNode.connect(phaser);
          phaser.connect(wetOut);
          return {
            id,
            update: (slot) => {
              const speed = slot.knobs.speed ?? 0.42;
              const modern = slot.toggle === "modern";
              const baseStart = modern ? 920 : 780;
              phaser.port.postMessage({
                type: "params",
                stages: 6,
                biPhase: false,
                invertR: false,
                rateHz: 0.12 + speed * 6.5,
                depthHz: modern ? 620 : 480,
                feedback: modern ? 0.56 : 0.36,
                q: modern ? 1.9 : 1,
                baseStartL: baseStart,
                baseStartR: baseStart,
                baseStep: modern ? 280 : 220,
                dry: 0.65,
                wet: 0.65
              });
            },
            dispose: () => {
              try {
                phaser.port.postMessage({ type: "dispose" });
              } catch {
              }
              try {
                inNode.disconnect(phaser);
              } catch {
              }
              cleanup([phaser]);
            }
          };
        }
        case "boost": {
          const pre = ctx2.createGain();
          const shaper = ctx2.createWaveShaper();
          const treble = ctx2.createBiquadFilter();
          const vol = ctx2.createGain();
          let lastBiasKey = "";
          shaper.oversample = "2x";
          treble.type = "highshelf";
          treble.frequency.value = 2400;
          inNode.connect(pre);
          pre.connect(shaper);
          shaper.connect(treble);
          treble.connect(vol);
          vol.connect(wetOut);
          return {
            id,
            update: (slot, now, commit) => {
              const gain = slot.knobs.gain ?? 0.55;
              const bias = slot.knobs.bias ?? 0.5;
              const tr = slot.knobs.treble ?? 0.58;
              const v = slot.knobs.volume ?? 0.55;
              pre.gain.setTargetAtTime(0.85 + gain * 3.8, now, 0.015);
              const biasKey = `${Math.round(bias * 40)}:${Math.round(gain * 20)}`;
              if (biasKey !== lastBiasKey && (commit || !shaper.curve)) {
                lastBiasKey = biasKey;
                shaper.curve = makeSoftClipCurve(1.4 + gain * 2.8, (bias - 0.5) * 1.4);
              }
              treble.gain.setTargetAtTime((tr - 0.5) * 14, now, 0.015);
              vol.gain.setTargetAtTime(0.25 + v * 1.35, now, 0.015);
            },
            dispose: () => {
              inNode.disconnect(pre);
              cleanup([pre, shaper, treble, vol]);
            }
          };
        }
        case "compressor": {
          const comp = ctx2.createDynamicsCompressor();
          const tone = ctx2.createBiquadFilter();
          const level = ctx2.createGain();
          comp.knee.value = 18;
          comp.attack.value = 6e-3;
          comp.release.value = 0.14;
          tone.type = "highshelf";
          tone.frequency.value = 2200;
          inNode.connect(comp);
          comp.connect(tone);
          tone.connect(level);
          level.connect(wetOut);
          return {
            id,
            update: (slot, now) => {
              const sens = slot.knobs.sensitivity ?? 0.6;
              const t = slot.knobs.tone ?? 0.55;
              const lvl = slot.knobs.level ?? 0.6;
              const boost = slot.toggle === "on";
              comp.threshold.setTargetAtTime(-8 - sens * 34, now, 0.02);
              comp.ratio.setTargetAtTime(2.5 + sens * 9.5, now, 0.02);
              tone.gain.setTargetAtTime((t - 0.5) * 12, now, 0.02);
              const boostMul = boost ? 1.65 : 1;
              level.gain.setTargetAtTime((0.45 + lvl * 1.45) * boostMul, now, 0.02);
            },
            dispose: () => {
              inNode.disconnect(comp);
              cleanup([comp, tone, level]);
            }
          };
        }
        case "metal-dist": {
          const pre = ctx2.createGain();
          const hp = ctx2.createBiquadFilter();
          const shaper = ctx2.createWaveShaper();
          const boostFilter = ctx2.createBiquadFilter();
          const tone = ctx2.createBiquadFilter();
          const vol = ctx2.createGain();
          let lastDistKey = "";
          hp.type = "highpass";
          hp.frequency.value = 110;
          shaper.oversample = "2x";
          tone.type = "lowpass";
          tone.Q.value = 0.9;
          inNode.connect(hp);
          hp.connect(pre);
          pre.connect(shaper);
          shaper.connect(boostFilter);
          boostFilter.connect(tone);
          tone.connect(vol);
          vol.connect(wetOut);
          return {
            id,
            update: (slot, now, commit) => {
              const dist = slot.knobs.dist ?? 0.72;
              const t = slot.knobs.tone ?? 0.58;
              const v = slot.knobs.volume ?? 0.52;
              const boost = slot.toggle;
              pre.gain.setTargetAtTime(1.6 + dist * 6.5, now, 0.015);
              const distKey = `${Math.round(dist * 30)}`;
              if (distKey !== lastDistKey && (commit || !shaper.curve)) {
                lastDistKey = distKey;
                shaper.curve = makeMetalClipCurve(dist);
              }
              if (boost === "high") {
                boostFilter.type = "highshelf";
                boostFilter.frequency.setTargetAtTime(2600, now, 0.015);
                boostFilter.gain.setTargetAtTime(8, now, 0.015);
              } else if (boost === "low") {
                boostFilter.type = "lowshelf";
                boostFilter.frequency.setTargetAtTime(220, now, 0.015);
                boostFilter.gain.setTargetAtTime(8, now, 0.015);
              } else {
                boostFilter.gain.setTargetAtTime(0, now, 0.015);
              }
              tone.frequency.setTargetAtTime(1100 + Math.pow(t, 1.4) * 7800, now, 0.015);
              vol.gain.setTargetAtTime(v * 0.82, now, 0.015);
            },
            dispose: () => {
              inNode.disconnect(hp);
              cleanup([hp, pre, shaper, boostFilter, tone, vol]);
            }
          };
        }
        case "vintage-dist": {
          const pre = ctx2.createGain();
          const shaper = ctx2.createWaveShaper();
          const mid = ctx2.createBiquadFilter();
          const tone = ctx2.createBiquadFilter();
          const vol = ctx2.createGain();
          let lastGainKey = "";
          shaper.oversample = "2x";
          mid.type = "peaking";
          mid.frequency.value = 920;
          mid.Q.value = 0.85;
          mid.gain.value = 4.5;
          tone.type = "lowpass";
          inNode.connect(pre);
          pre.connect(shaper);
          shaper.connect(mid);
          mid.connect(tone);
          tone.connect(vol);
          vol.connect(wetOut);
          return {
            id,
            update: (slot, now, commit) => {
              const gain = slot.knobs.gain ?? 0.62;
              const t = slot.knobs.tone ?? 0.55;
              const lvl = slot.knobs.level ?? 0.55;
              pre.gain.setTargetAtTime(1.2 + gain * 5.2, now, 0.015);
              const gKey = `${Math.round(gain * 30)}`;
              if (gKey !== lastGainKey && (commit || !shaper.curve)) {
                lastGainKey = gKey;
                shaper.curve = makeSoftClipCurve(3.5 + gain * 16, 0.25);
              }
              tone.frequency.setTargetAtTime(850 + Math.pow(t, 1.5) * 7200, now, 0.015);
              vol.gain.setTargetAtTime(lvl * 0.85, now, 0.015);
            },
            dispose: () => {
              inNode.disconnect(pre);
              cleanup([pre, shaper, mid, tone, vol]);
            }
          };
        }
        case "dee-od": {
          const pre = ctx2.createGain();
          const shaper = ctx2.createWaveShaper();
          const voice = ctx2.createBiquadFilter();
          const tone = ctx2.createBiquadFilter();
          const vol = ctx2.createGain();
          let lastGainKey = "";
          shaper.oversample = "2x";
          voice.type = "peaking";
          voice.Q.value = 1.25;
          voice.gain.value = 5.5;
          tone.type = "lowpass";
          inNode.connect(pre);
          pre.connect(shaper);
          shaper.connect(voice);
          voice.connect(tone);
          tone.connect(vol);
          vol.connect(wetOut);
          return {
            id,
            update: (slot, now, commit) => {
              const gain = slot.knobs.gain ?? 0.5;
              const t = slot.knobs.tone ?? 0.55;
              const vc = slot.knobs.voice ?? 0.52;
              const v = slot.knobs.volume ?? 0.55;
              pre.gain.setTargetAtTime(1.1 + gain * 3.6, now, 0.015);
              const gKey = `${Math.round(gain * 24)}`;
              if (gKey !== lastGainKey && (commit || !shaper.curve)) {
                lastGainKey = gKey;
                shaper.curve = makeSoftClipCurve(2.2 + gain * 9, 0.14);
              }
              voice.frequency.setTargetAtTime(480 + vc * 1650, now, 0.015);
              tone.frequency.setTargetAtTime(1400 + Math.pow(t, 1.3) * 8400, now, 0.015);
              vol.gain.setTargetAtTime(v * 0.95, now, 0.015);
            },
            dispose: () => {
              inNode.disconnect(pre);
              cleanup([pre, shaper, voice, tone, vol]);
            }
          };
        }
        case "blues-od": {
          const pre = ctx2.createGain();
          const shaper = ctx2.createWaveShaper();
          const glass = ctx2.createBiquadFilter();
          const tone = ctx2.createBiquadFilter();
          const vol = ctx2.createGain();
          let lastGainKey = "";
          shaper.oversample = "2x";
          glass.type = "highshelf";
          glass.frequency.value = 3200;
          glass.gain.value = 3.2;
          tone.type = "lowpass";
          inNode.connect(pre);
          pre.connect(shaper);
          shaper.connect(glass);
          glass.connect(tone);
          tone.connect(vol);
          vol.connect(wetOut);
          return {
            id,
            update: (slot, now, commit) => {
              const gain = slot.knobs.gain ?? 0.48;
              const t = slot.knobs.tone ?? 0.55;
              const lvl = slot.knobs.level ?? 0.56;
              pre.gain.setTargetAtTime(1 + gain * 3.2, now, 0.015);
              const gKey = `${Math.round(gain * 24)}`;
              if (gKey !== lastGainKey && (commit || !shaper.curve)) {
                lastGainKey = gKey;
                shaper.curve = makeSoftClipCurve(1.8 + gain * 7.2, 0.18);
              }
              tone.frequency.setTargetAtTime(1600 + Math.pow(t, 1.3) * 9e3, now, 0.015);
              vol.gain.setTargetAtTime(lvl * 0.98, now, 0.015);
            },
            dispose: () => {
              inNode.disconnect(pre);
              cleanup([pre, shaper, glass, tone, vol]);
            }
          };
        }
        case "fuzz": {
          const pre = ctx2.createGain();
          const shaper = ctx2.createWaveShaper();
          const tone = ctx2.createBiquadFilter();
          const vol = ctx2.createGain();
          let lastSusKey = "";
          shaper.oversample = "2x";
          tone.type = "lowpass";
          tone.Q.value = 0.85;
          inNode.connect(pre);
          pre.connect(shaper);
          shaper.connect(tone);
          tone.connect(vol);
          vol.connect(wetOut);
          return {
            id,
            update: (slot, now, commit) => {
              const sus = slot.knobs.sustain ?? 0.7;
              const t = slot.knobs.tone ?? 0.52;
              const v = slot.knobs.volume ?? 0.5;
              pre.gain.setTargetAtTime(1.4 + sus * 5.8, now, 0.015);
              const sKey = `${Math.round(sus * 30)}`;
              if (sKey !== lastSusKey && (commit || !shaper.curve)) {
                lastSusKey = sKey;
                shaper.curve = makeVelcroFuzzCurve(sus);
              }
              tone.frequency.setTargetAtTime(750 + Math.pow(t, 1.45) * 6800, now, 0.015);
              vol.gain.setTargetAtTime(v * 0.76, now, 0.015);
            },
            dispose: () => {
              inNode.disconnect(pre);
              cleanup([pre, shaper, tone, vol]);
            }
          };
        }
        case "el-jefe-ps3": {
          const ps3 = new AudioWorkletNode(ctx2, "boss-ps3-processor", {
            numberOfInputs: 1,
            numberOfOutputs: 1,
            outputChannelCount: [2],
            channelCount: 2,
            channelCountMode: "explicit"
          });
          inNode.connect(ps3);
          ps3.connect(wetOut);
          const pushParams = (slot) => {
            const modeNum = Number.parseInt(slot.toggle || "7", 10);
            ps3.port.postMessage({
              type: "params",
              mode: Number.isFinite(modeNum) ? modeNum : 7,
              balance: slot.knobs.balance ?? 0.5,
              feedback: slot.knobs.feedback ?? 0.48,
              delayTime: slot.knobs.delayTime ?? 0.45,
              pitchA: slot.knobs.pitchA ?? 25 / 26,
              pitchB: slot.knobs.pitchB ?? 20 / 26,
              exp: slot.knobs.exp ?? 0
            });
          };
          return {
            id,
            update: (slot) => {
              pushParams(slot);
            },
            dispose: () => {
              try {
                ps3.port.postMessage({ type: "dispose" });
              } catch {
              }
              try {
                inNode.disconnect(ps3);
              } catch {
              }
              cleanup([ps3]);
            }
          };
        }
        // ---- 5 Full-Size Xeisco Reissue Pedals ----
        case "xeisco-boost": {
          const preEq = ctx2.createBiquadFilter();
          const topBoost = ctx2.createBiquadFilter();
          const pre = ctx2.createGain();
          const shaper = ctx2.createWaveShaper();
          const vol = ctx2.createGain();
          let lastKey = "";
          preEq.type = "highpass";
          preEq.frequency.value = 30;
          preEq.Q.value = 0.7;
          topBoost.type = "highshelf";
          topBoost.frequency.value = 2300;
          topBoost.gain.value = 0;
          shaper.oversample = "2x";
          inNode.connect(preEq);
          preEq.connect(topBoost);
          topBoost.connect(pre);
          pre.connect(shaper);
          shaper.connect(vol);
          vol.connect(wetOut);
          return {
            id,
            update: (slot, now, commit) => {
              const gain = slot.knobs.gain ?? 0.45;
              const level = slot.knobs.level ?? 0.55;
              const is24v = (slot.knobs.voltage ?? 1) >= 0.5;
              const eq = slot.toggle || "flat";
              if (eq === "normal") {
                preEq.frequency.setTargetAtTime(110, now, 0.015);
                topBoost.gain.setTargetAtTime(0, now, 0.015);
              } else if (eq === "treble") {
                preEq.frequency.setTargetAtTime(220, now, 0.015);
                topBoost.gain.setTargetAtTime(8, now, 0.015);
              } else {
                preEq.frequency.setTargetAtTime(24, now, 0.015);
                topBoost.gain.setTargetAtTime(0, now, 0.015);
              }
              const driveAmt = is24v ? 0.9 + gain * 1.65 : 1.7 + gain * 3.4;
              const key = `${is24v ? 24 : 9}:${Math.round(gain * 24)}`;
              if (key !== lastKey && (commit || !shaper.curve)) {
                lastKey = key;
                shaper.curve = makeSoftClipCurve(driveAmt, is24v ? 0.06 : 0.22);
              }
              pre.gain.setTargetAtTime(is24v ? 0.95 + gain * 2.2 : 1.05 + gain * 3.2, now, 0.015);
              vol.gain.setTargetAtTime(0.35 + level * (is24v ? 1.55 : 1.25), now, 0.015);
            },
            dispose: () => {
              inNode.disconnect(preEq);
              cleanup([preEq, topBoost, pre, shaper, vol]);
            }
          };
        }
        case "xeisco-delay": {
          const dry = ctx2.createGain();
          const wet = ctx2.createGain();
          const delay = ctx2.createDelay(0.9);
          const dcBlock = ctx2.createBiquadFilter();
          const bbdLp = ctx2.createBiquadFilter();
          const bbdLp2 = ctx2.createBiquadFilter();
          const bbdBody = ctx2.createBiquadFilter();
          const sat = ctx2.createWaveShaper();
          const fb = ctx2.createGain();
          const lfo = ctx2.createOscillator();
          const lfoDepth = ctx2.createGain();
          const out = ctx2.createGain();
          dry.gain.value = 1;
          delay.delayTime.value = 0.32;
          dcBlock.type = "highpass";
          dcBlock.frequency.value = 60;
          dcBlock.Q.value = -3;
          bbdLp.type = "lowpass";
          bbdLp.frequency.value = 2100;
          bbdLp.Q.value = -3;
          bbdLp2.type = "lowpass";
          bbdLp2.frequency.value = 2850;
          bbdLp2.Q.value = -3;
          bbdBody.type = "peaking";
          bbdBody.frequency.value = 420;
          bbdBody.Q.value = 0.9;
          bbdBody.gain.value = 2;
          const satAmt = 2.1;
          sat.curve = makeSoftClipCurve(satAmt);
          sat.oversample = "2x";
          const loopPreampGain = softClipSmallSignalGain(satAmt) * Math.pow(10, bbdBody.gain.value / 20);
          const maxFb = 0.9 / loopPreampGain;
          lfo.type = "sine";
          lfo.start();
          inNode.connect(dry);
          dry.connect(out);
          inNode.connect(delay);
          delay.connect(dcBlock);
          dcBlock.connect(bbdLp);
          bbdLp.connect(bbdLp2);
          bbdLp2.connect(bbdBody);
          bbdBody.connect(sat);
          sat.connect(fb);
          fb.connect(delay);
          bbdBody.connect(wet);
          wet.connect(out);
          out.connect(wetOut);
          lfo.connect(lfoDepth);
          lfoDepth.connect(delay.delayTime);
          return {
            id,
            update: (slot, now) => {
              const level = slot.knobs.level ?? 0.5;
              const feedback = slot.knobs.feedback ?? 0.48;
              const time = slot.knobs.time ?? 0.5;
              const depth = slot.knobs.depth ?? 0.35;
              const rate = slot.knobs.rate ?? 0.4;
              const fast = slot.toggle === "fast";
              const delaySec = 0.04 + time * 0.56;
              delay.delayTime.setTargetAtTime(delaySec, now, 0.038);
              wet.gain.setTargetAtTime(level * 0.88, now, 0.02);
              fb.gain.setTargetAtTime(Math.max(0, Math.min(1, feedback)) * maxFb, now, 0.02);
              const lfoHz = fast ? 1.2 + rate * 7.2 : 0.18 + rate * 2.1;
              const maxDepth = Math.min(delaySec * 0.45, 0.012);
              lfo.frequency.setTargetAtTime(lfoHz, now, 0.02);
              lfoDepth.gain.setTargetAtTime(depth * maxDepth, now, 0.02);
            },
            dispose: () => {
              inNode.disconnect(dry);
              inNode.disconnect(delay);
              cleanup([dry, wet, delay, dcBlock, bbdLp, bbdLp2, bbdBody, sat, fb, lfo, lfoDepth, out], [lfo]);
            }
          };
        }
        case "xeisco-fuzz": {
          const pre = ctx2.createGain();
          const fuzzShaper = ctx2.createWaveShaper();
          const octBranch = ctx2.createWaveShaper();
          const octFilter = ctx2.createBiquadFilter();
          const octGain = ctx2.createGain();
          const mainGain = ctx2.createGain();
          const tone = ctx2.createBiquadFilter();
          const vol = ctx2.createGain();
          let lastGainKey = "";
          fuzzShaper.oversample = "2x";
          octBranch.curve = makeOctaveRectifierCurve();
          octBranch.oversample = "2x";
          octFilter.type = "bandpass";
          octFilter.frequency.value = 1150;
          octFilter.Q.value = 0.72;
          mainGain.gain.value = 0.88;
          octGain.gain.value = 0;
          tone.type = "lowpass";
          tone.Q.value = 0.8;
          inNode.connect(pre);
          pre.connect(fuzzShaper);
          fuzzShaper.connect(mainGain);
          mainGain.connect(tone);
          pre.connect(octBranch);
          octBranch.connect(octFilter);
          octFilter.connect(octGain);
          octGain.connect(tone);
          tone.connect(vol);
          vol.connect(wetOut);
          return {
            id,
            update: (slot, now, commit) => {
              const gain = slot.knobs.gain ?? 0.65;
              const t = slot.knobs.tone ?? 0.55;
              const level = slot.knobs.level ?? 0.48;
              const octOn = slot.toggle === "on";
              pre.gain.setTargetAtTime(1.5 + gain * 5.6, now, 0.015);
              const gKey = `${Math.round(gain * 30)}`;
              if (gKey !== lastGainKey && (commit || !fuzzShaper.curve)) {
                lastGainKey = gKey;
                fuzzShaper.curve = makeVelcroFuzzCurve(0.25 + gain * 0.72);
              }
              mainGain.gain.setTargetAtTime(octOn ? 0.64 : 0.9, now, 0.015);
              octGain.gain.setTargetAtTime(octOn ? 0.72 : 0, now, 0.015);
              tone.frequency.setTargetAtTime(780 + Math.pow(t, 1.4) * 7600, now, 0.015);
              vol.gain.setTargetAtTime(level * 0.78, now, 0.015);
            },
            dispose: () => {
              inNode.disconnect(pre);
              cleanup([pre, fuzzShaper, octBranch, octFilter, octGain, mainGain, tone, vol]);
            }
          };
        }
        case "xeisco-overdrive": {
          const kickMid = ctx2.createBiquadFilter();
          const pre = ctx2.createGain();
          const shaper = ctx2.createWaveShaper();
          const bass = ctx2.createBiquadFilter();
          const treble = ctx2.createBiquadFilter();
          const vol = ctx2.createGain();
          let lastKey = "";
          kickMid.type = "peaking";
          kickMid.frequency.value = 780;
          kickMid.Q.value = 1.1;
          kickMid.gain.value = 0;
          shaper.oversample = "2x";
          bass.type = "lowshelf";
          bass.frequency.value = 240;
          treble.type = "highshelf";
          treble.frequency.value = 2800;
          inNode.connect(kickMid);
          kickMid.connect(pre);
          pre.connect(shaper);
          shaper.connect(bass);
          bass.connect(treble);
          treble.connect(vol);
          vol.connect(wetOut);
          return {
            id,
            update: (slot, now, commit) => {
              const gain = slot.knobs.gain ?? 0.48;
              const b = slot.knobs.bass ?? 0.5;
              const tr = slot.knobs.treble ?? 0.55;
              const level = slot.knobs.level ?? 0.55;
              const kickOn = slot.toggle === "on";
              kickMid.gain.setTargetAtTime(kickOn ? 5.5 : 0, now, 0.015);
              pre.gain.setTargetAtTime((kickOn ? 1.55 : 0.95) + gain * (kickOn ? 4.2 : 2.9), now, 0.015);
              const kKey = `${kickOn ? 1 : 0}:${Math.round(gain * 24)}`;
              if (kKey !== lastKey && (commit || !shaper.curve)) {
                lastKey = kKey;
                shaper.curve = makeSoftClipCurve((kickOn ? 2.8 : 1.5) + gain * 7.5, kickOn ? 0.2 : 0.08);
              }
              bass.gain.setTargetAtTime((b - 0.5) * 18, now, 0.015);
              treble.gain.setTargetAtTime((tr - 0.5) * 18, now, 0.015);
              vol.gain.setTargetAtTime((0.2 + level * 1.1) * (kickOn ? 0.86 : 1), now, 0.015);
            },
            dispose: () => {
              inNode.disconnect(kickMid);
              cleanup([kickMid, pre, shaper, bass, treble, vol]);
            }
          };
        }
        case "xeisco-distortion": {
          const distDry = ctx2.createGain();
          const distWet = ctx2.createGain();
          const preMore = ctx2.createGain();
          const tightHp = ctx2.createBiquadFilter();
          const pre = ctx2.createGain();
          const shaper = ctx2.createWaveShaper();
          const tone = ctx2.createBiquadFilter();
          const presence = ctx2.createBiquadFilter();
          const levelGain = ctx2.createGain();
          const moreGain = ctx2.createGain();
          const moreClip = ctx2.createWaveShaper();
          let lastKey = "";
          distDry.gain.value = 0;
          distWet.gain.value = 1;
          tightHp.type = "highpass";
          tightHp.frequency.value = 35;
          tightHp.Q.value = 0.75;
          shaper.oversample = "2x";
          tone.type = "lowpass";
          tone.Q.value = 0.85;
          presence.type = "highshelf";
          presence.frequency.value = 4500;
          moreClip.curve = makeSoftClipCurve(1.4, 0.04);
          moreClip.oversample = "2x";
          inNode.connect(tightHp);
          tightHp.connect(pre);
          pre.connect(shaper);
          shaper.connect(tone);
          tone.connect(presence);
          presence.connect(levelGain);
          levelGain.connect(distWet);
          distWet.connect(preMore);
          inNode.connect(distDry);
          distDry.connect(preMore);
          preMore.connect(moreGain);
          moreGain.connect(moreClip);
          moreClip.connect(wetOut);
          return {
            id,
            update: (slot, now, commit) => {
              const distOn = !slot.bypassed;
              const gain = slot.knobs.gain ?? 0.68;
              const t = slot.knobs.tone ?? 0.55;
              const pres = slot.knobs.presence ?? 0.52;
              const lvl = slot.knobs.level ?? 0.5;
              const more = slot.knobs.more ?? 0.55;
              const muscleOn = slot.toggle === "on";
              const tightOn = (slot.knobs.tight ?? 0) >= 0.5;
              const moreOn = (slot.knobs.moreOn ?? 0) >= 0.5;
              distWet.gain.setTargetAtTime(distOn ? 1 : 0, now, 8e-3);
              distDry.gain.setTargetAtTime(distOn ? 0 : 1, now, 8e-3);
              tightHp.frequency.setTargetAtTime(tightOn ? 145 : 35, now, 0.015);
              pre.gain.setTargetAtTime((muscleOn ? 2.1 : 1.35) + gain * (muscleOn ? 5.6 : 4.2), now, 0.015);
              const key = `${muscleOn ? 1 : 0}:${Math.round(gain * 28)}`;
              if (key !== lastKey && (commit || !shaper.curve)) {
                lastKey = key;
                shaper.curve = makePlexiCurve(gain, muscleOn);
              }
              tone.frequency.setTargetAtTime(950 + Math.pow(t, 1.35) * 6900, now, 0.015);
              presence.gain.setTargetAtTime((pres - 0.5) * 14, now, 0.015);
              levelGain.gain.setTargetAtTime(lvl * 0.85, now, 0.015);
              moreGain.gain.setTargetAtTime(moreOn ? 1 + more * 1.45 : 1, now, 0.015);
            },
            dispose: () => {
              inNode.disconnect(tightHp);
              inNode.disconnect(distDry);
              cleanup([distDry, distWet, preMore, tightHp, pre, shaper, tone, presence, levelGain, moreGain, moreClip]);
            }
          };
        }
      }
    }
  };
  var TeiscoPedalboardDsp = class {
    constructor(ctx2, slotCount = 5) {
      __publicField(this, "input");
      __publicField(this, "output");
      __publicField(this, "slots");
      this.input = ctx2.createGain();
      this.output = ctx2.createGain();
      this.slots = Array.from({ length: slotCount }, () => new PedalSlotDsp(ctx2));
      let prev = this.input;
      for (const s of this.slots) {
        prev.connect(s.input);
        prev = s.output;
      }
      prev.connect(this.output);
    }
    applySlots(states, commit = true) {
      for (let i = 0; i < this.slots.length; i++) {
        const st = states[i] ?? { id: "none", bypassed: true, knobs: {}, toggle: "" };
        this.slots[i].apply(st, commit);
      }
    }
    getStats() {
      let activeCount = 0;
      const activeNames = [];
      for (let i = 0; i < this.slots.length; i++) {
        const id = this.slots[i].getActiveId();
        if (id) {
          activeCount++;
          activeNames.push(`S${i + 1}:${id}`);
        }
      }
      return { activeCount, activeNames, curveCacheHits, curveCacheMisses };
    }
    dispose() {
      for (const s of this.slots) s.dispose();
      this.input.disconnect();
      this.output.disconnect();
    }
  };

  // web/impulseShim.ts
  function impulseCacheKey(sr, kind, revTimeNorm, hiDampNorm, lightMode, mono) {
    return `${sr}:${lightMode ? "L" : "F"}:${mono ? 1 : 2}ch:${kind}:${Math.round(revTimeNorm * 10)}:${Math.round(hiDampNorm * 10)}`;
  }
  function generateImpulseSamples(sr, kind, rev, damp, lightMode = false, mono = false) {
    const q = (x) => Math.round(Math.min(1, Math.max(0, x)) * 10) / 10;
    const desc = { kind, rev: q(rev), damp: q(damp), lightMode, mono };
    const channels = mono ? 1 : 2;
    return { key: impulseCacheKey(sr, kind, rev, damp, lightMode, mono), sr, length: 1, channels, data: [desc, desc], genMs: 0 };
  }

  // web/src/kawaiRv4Dsp.ts
  var import_meta = {};
  var IMPULSE_CACHE = /* @__PURE__ */ new Map();
  var MAX_IMPULSE_CACHE = 18;
  var PENDING_IMPULSES = /* @__PURE__ */ new Map();
  var REVERB_ALGORITHMS = /* @__PURE__ */ new Set(["HALL", "ROOM", "VOCAL", "PLATE", "LIVE", "SE_REV", "GATE"]);
  var impCacheHits = 0;
  var impCacheMisses = 0;
  var lastImpGenMs = 0;
  var impWorker = null;
  var impWorkerFailed = false;
  var impWorkerCtx = null;
  function storeImpulse(key, buf) {
    if (IMPULSE_CACHE.size >= MAX_IMPULSE_CACHE) {
      const oldest = IMPULSE_CACHE.keys().next().value;
      if (oldest !== void 0) IMPULSE_CACHE.delete(oldest);
    }
    IMPULSE_CACHE.set(key, buf);
    return buf;
  }
  function getOrCreateWorker(ctx2) {
    if (impWorkerFailed || typeof Worker === "undefined") return null;
    if (impWorker && impWorkerCtx === ctx2) return impWorker;
    if (impWorker) {
      try {
        impWorker.terminate();
      } catch {
      }
      impWorker = null;
      PENDING_IMPULSES.clear();
    }
    try {
      impWorker = new Worker(new URL("./rv4Impulse.worker.ts", import_meta.url), { type: "module" });
      impWorkerCtx = ctx2;
      impWorker.onmessage = (event) => {
        const msg = event.data;
        lastImpGenMs = msg.genMs;
        const targetCtx = impWorkerCtx;
        if (!targetCtx || targetCtx.state === "closed") {
          PENDING_IMPULSES.delete(msg.key);
          return;
        }
        const buf = targetCtx.createBuffer(msg.channels, msg.length, msg.sr);
        for (let ch = 0; ch < msg.channels; ch++) {
          buf.getChannelData(ch).set(msg.data[ch]);
        }
        storeImpulse(msg.key, buf);
        const waiters = PENDING_IMPULSES.get(msg.key);
        PENDING_IMPULSES.delete(msg.key);
        if (waiters) {
          for (const cb of waiters) cb(buf);
        }
      };
      impWorker.onerror = () => {
        impWorkerFailed = true;
        PENDING_IMPULSES.clear();
        try {
          impWorker?.terminate();
        } catch {
        }
        impWorker = null;
      };
      return impWorker;
    } catch {
      impWorkerFailed = true;
      return null;
    }
  }
  function requestImpulse(ctx2, kind, revTimeNorm, hiDampNorm, lightMode, mono, onReady) {
    const sr = ctx2.sampleRate;
    const key = impulseCacheKey(sr, kind, revTimeNorm, hiDampNorm, lightMode, mono);
    const cached = IMPULSE_CACHE.get(key);
    if (cached) {
      impCacheHits++;
      IMPULSE_CACHE.delete(key);
      IMPULSE_CACHE.set(key, cached);
      onReady(cached, key);
      return key;
    }
    impCacheMisses++;
    const worker = getOrCreateWorker(ctx2);
    if (worker) {
      const existing = PENDING_IMPULSES.get(key);
      if (existing) {
        existing.push((buf2) => onReady(buf2, key));
      } else {
        PENDING_IMPULSES.set(key, [(buf2) => onReady(buf2, key)]);
        const req = { sr, kind, revTimeNorm, hiDampNorm, lightMode, mono };
        worker.postMessage(req);
      }
      return key;
    }
    const gen = generateImpulseSamples(sr, kind, revTimeNorm, hiDampNorm, lightMode, mono);
    lastImpGenMs = gen.genMs;
    const buf = ctx2.createBuffer(gen.channels, gen.length, gen.sr);
    for (let ch = 0; ch < gen.channels; ch++) {
      buf.getChannelData(ch).set(gen.data[ch]);
    }
    storeImpulse(key, buf);
    onReady(buf, key);
    return key;
  }
  function lpfHz(norm) {
    return norm >= 0.96 ? 2e4 : 1e3 * Math.pow(14, norm);
  }
  function hpfHz(norm) {
    return norm <= 0.03 ? 18 : 20 * Math.pow(50, norm);
  }
  function setStereoWidth(lToL, lToR, rToL, rToR, widthNorm, now) {
    const cross = (1 - widthNorm) * 0.5;
    const direct = 1 - cross;
    lToL.gain.setTargetAtTime(direct, now, 0.02);
    rToR.gain.setTargetAtTime(direct, now, 0.02);
    lToR.gain.setTargetAtTime(cross, now, 0.02);
    rToL.gain.setTargetAtTime(cross, now, 0.02);
  }
  var Rv4SectionDsp = class {
    constructor(ctx2) {
      __publicField(this, "input");
      __publicField(this, "output");
      __publicField(this, "dryGain");
      __publicField(this, "wetGain");
      __publicField(this, "outLevel");
      __publicField(this, "hpfL");
      __publicField(this, "hpfR");
      __publicField(this, "lpfL");
      __publicField(this, "lpfR");
      __publicField(this, "widthIn");
      __publicField(this, "widthOut");
      __publicField(this, "wLL");
      __publicField(this, "wLR");
      __publicField(this, "wRL");
      __publicField(this, "wRR");
      __publicField(this, "ctx");
      __publicField(this, "currentId", "OFF");
      __publicField(this, "effect", null);
      __publicField(this, "fxIn");
      __publicField(this, "fxOut");
      __publicField(this, "eqSplit");
      __publicField(this, "eqMerge");
      __publicField(this, "isConnected", false);
      __publicField(this, "disconnectTimer", null);
      this.ctx = ctx2;
      this.input = ctx2.createGain();
      this.output = ctx2.createGain();
      this.dryGain = ctx2.createGain();
      this.wetGain = ctx2.createGain();
      this.outLevel = ctx2.createGain();
      this.fxIn = ctx2.createGain();
      this.fxOut = ctx2.createGain();
      this.input.channelCount = 2;
      this.input.channelCountMode = "explicit";
      this.output.channelCount = 2;
      this.output.channelCountMode = "explicit";
      this.fxIn.channelCount = 2;
      this.fxIn.channelCountMode = "explicit";
      this.fxOut.channelCount = 2;
      this.fxOut.channelCountMode = "explicit";
      this.eqSplit = ctx2.createChannelSplitter(2);
      this.eqMerge = ctx2.createChannelMerger(2);
      this.hpfL = ctx2.createBiquadFilter();
      this.hpfR = ctx2.createBiquadFilter();
      this.lpfL = ctx2.createBiquadFilter();
      this.lpfR = ctx2.createBiquadFilter();
      this.hpfL.type = "highpass";
      this.hpfR.type = "highpass";
      this.lpfL.type = "lowpass";
      this.lpfR.type = "lowpass";
      this.widthIn = ctx2.createChannelSplitter(2);
      this.widthOut = ctx2.createChannelMerger(2);
      this.wLL = ctx2.createGain();
      this.wLR = ctx2.createGain();
      this.wRL = ctx2.createGain();
      this.wRR = ctx2.createGain();
      this.dryGain.gain.value = 1;
      this.wetGain.gain.value = 0;
      this.outLevel.gain.value = 1;
      this.input.connect(this.dryGain);
      this.dryGain.connect(this.output);
      this.eqSplit.connect(this.hpfL, 0);
      this.eqSplit.connect(this.hpfR, 1);
      this.hpfL.connect(this.lpfL);
      this.hpfR.connect(this.lpfR);
      this.lpfL.connect(this.eqMerge, 0, 0);
      this.lpfR.connect(this.eqMerge, 0, 1);
      this.eqMerge.connect(this.widthIn);
      this.widthIn.connect(this.wLL, 0);
      this.widthIn.connect(this.wLR, 0);
      this.widthIn.connect(this.wRL, 1);
      this.widthIn.connect(this.wRR, 1);
      this.wLL.connect(this.widthOut, 0, 0);
      this.wRL.connect(this.widthOut, 0, 0);
      this.wLR.connect(this.widthOut, 0, 1);
      this.wRR.connect(this.widthOut, 0, 1);
      this.widthOut.connect(this.wetGain);
      this.wetGain.connect(this.outLevel);
      this.outLevel.connect(this.output);
    }
    isActive() {
      return this.isConnected && this.effect !== null;
    }
    getActiveAlgorithm() {
      return this.isActive() ? this.currentId : null;
    }
    hasActiveConvolver() {
      return Boolean(this.isActive() && this.effect?.hasConvolver);
    }
    getActiveIrSamples() {
      return this.isActive() && this.effect?.getIrSamples ? this.effect.getIrSamples() : 0;
    }
    destroyEffectImmediate() {
      this.teardown();
    }
    setGraphConnected(connect) {
      if (this.disconnectTimer !== null) {
        clearTimeout(this.disconnectTimer);
        this.disconnectTimer = null;
      }
      if (connect) {
        if (!this.isConnected) {
          this.input.connect(this.fxIn);
          this.fxOut.connect(this.eqSplit);
          this.isConnected = true;
        }
        return;
      }
      if (this.isConnected || this.effect !== null) {
        this.disconnectTimer = setTimeout(() => {
          this.disconnectTimer = null;
          if (this.isConnected) {
            try {
              this.input.disconnect(this.fxIn);
              this.fxOut.disconnect(this.eqSplit);
            } catch {
            }
            this.isConnected = false;
          }
          if (this.effect) {
            try {
              this.effect.dispose();
            } catch {
            }
            this.effect = null;
          }
        }, 96);
      }
    }
    apply(sec, commit = true, lightMode = false) {
      const now = this.ctx.currentTime;
      const shouldBeActive = sec.algorithm !== "OFF" && !sec.bypassed;
      if (sec.algorithm !== this.currentId) {
        this.teardown();
        this.currentId = sec.algorithm;
      }
      if (!shouldBeActive) {
        this.dryGain.gain.setTargetAtTime(1, now, 0.012);
        this.wetGain.gain.setTargetAtTime(0, now, 0.012);
        this.outLevel.gain.setTargetAtTime(1, now, 0.012);
        this.setGraphConnected(false);
        return;
      }
      let rebuilt = false;
      if (!this.effect && sec.algorithm !== "OFF") {
        this.effect = this.build(sec.algorithm);
        rebuilt = true;
      }
      this.setGraphConnected(true);
      const wet = Math.max(0, Math.min(1, sec.mix));
      const dry = Math.cos(wet * Math.PI * 0.5);
      const wetAmt = Math.sin(wet * Math.PI * 0.5) * 0.96;
      this.dryGain.gain.setTargetAtTime(dry, now, 0.012);
      this.wetGain.gain.setTargetAtTime(wetAmt, now, 0.012);
      this.outLevel.gain.setTargetAtTime(0.25 + sec.level * 0.78, now, 0.015);
      const lp = lpfHz(sec.lpf);
      const hp = hpfHz(sec.hpf);
      this.lpfL.frequency.setTargetAtTime(lp, now, 0.02);
      this.lpfR.frequency.setTargetAtTime(lp, now, 0.02);
      this.hpfL.frequency.setTargetAtTime(hp, now, 0.02);
      this.hpfR.frequency.setTargetAtTime(hp, now, 0.02);
      setStereoWidth(this.wLL, this.wLR, this.wRL, this.wRR, sec.width, now);
      this.effect?.update(sec, now, commit || rebuilt, lightMode);
    }
    teardown() {
      if (this.disconnectTimer !== null) {
        clearTimeout(this.disconnectTimer);
        this.disconnectTimer = null;
      }
      if (this.isConnected) {
        try {
          this.input.disconnect(this.fxIn);
          this.fxOut.disconnect(this.eqSplit);
        } catch {
        }
        this.isConnected = false;
      }
      if (this.effect) {
        try {
          this.effect.dispose();
        } catch {
        }
        this.effect = null;
      }
    }
    dispose() {
      this.teardown();
      const nodes = [
        this.input,
        this.output,
        this.dryGain,
        this.wetGain,
        this.outLevel,
        this.fxIn,
        this.fxOut,
        this.eqSplit,
        this.eqMerge,
        this.hpfL,
        this.hpfR,
        this.lpfL,
        this.lpfR,
        this.widthIn,
        this.widthOut,
        this.wLL,
        this.wLR,
        this.wRL,
        this.wRR
      ];
      for (const n of nodes) {
        try {
          n.disconnect();
          n.destroy?.();
        } catch {
        }
      }
    }
    build(id) {
      const ctx2 = this.ctx;
      const inNode = this.fxIn;
      const outNode = this.fxOut;
      const cleanup = (nodes, stops = []) => {
        for (const s of stops) {
          try {
            s.stop();
          } catch {
          }
        }
        for (const n of nodes) {
          try {
            n.disconnect();
            n.destroy?.();
          } catch {
          }
        }
      };
      const buildReverbCore = (kind, targetIn, targetOut) => {
        const preDelay = ctx2.createDelay(0.25);
        const convA = ctx2.createConvolver();
        const convB = ctx2.createConvolver();
        const gainA = ctx2.createGain();
        const gainB = ctx2.createGain();
        const masterGain = ctx2.createGain();
        const baseLevel = kind === "se" ? 0.86 : 0.74;
        gainA.gain.value = 1;
        gainB.gain.value = 0;
        masterGain.gain.value = baseLevel;
        let activeSlot = "A";
        let wantedKey = "";
        let activeKey = "";
        let swapGen = 0;
        let clearTimer = null;
        let disposed = false;
        targetIn.connect(preDelay);
        preDelay.connect(convA);
        preDelay.connect(convB);
        convA.connect(gainA);
        convB.connect(gainB);
        gainA.connect(masterGain);
        gainB.connect(masterGain);
        masterGain.connect(targetOut);
        return {
          getIrSamples: () => {
            const activeConv = activeSlot === "A" ? convA : convB;
            return activeConv.buffer ? activeConv.buffer.length * activeConv.buffer.numberOfChannels : 0;
          },
          update: (revTime, preNorm, damp, now, commit, lightMode) => {
            preDelay.delayTime.setTargetAtTime(2e-3 + preNorm * 0.2, now, 0.025);
            const nextKey = impulseCacheKey(ctx2.sampleRate, kind, revTime, damp, lightMode, false);
            if (nextKey !== wantedKey && (commit || !wantedKey)) {
              wantedKey = nextKey;
              requestImpulse(ctx2, kind, revTime, damp, lightMode, false, (buf, readyKey) => {
                if (disposed || readyKey !== wantedKey || readyKey === activeKey) return;
                activeKey = readyKey;
                const gen = ++swapGen;
                if (clearTimer !== null) {
                  clearTimeout(clearTimer);
                  clearTimer = null;
                }
                const t = ctx2.currentTime;
                if (!convA.buffer && !convB.buffer) {
                  convA.buffer = buf;
                  activeSlot = "A";
                  gainA.gain.setValueAtTime(1, t);
                  gainB.gain.setValueAtTime(0, t);
                } else if (activeSlot === "A") {
                  convB.buffer = buf;
                  activeSlot = "B";
                  gainA.gain.setTargetAtTime(0, t, 0.022);
                  gainB.gain.setTargetAtTime(1, t, 0.022);
                  clearTimer = setTimeout(() => {
                    clearTimer = null;
                    if (!disposed && gen === swapGen && activeSlot === "B") {
                      convA.buffer = null;
                    }
                  }, 180);
                } else {
                  convA.buffer = buf;
                  activeSlot = "A";
                  gainB.gain.setTargetAtTime(0, t, 0.022);
                  gainA.gain.setTargetAtTime(1, t, 0.022);
                  clearTimer = setTimeout(() => {
                    clearTimer = null;
                    if (!disposed && gen === swapGen && activeSlot === "A") {
                      convB.buffer = null;
                    }
                  }, 180);
                }
              });
            }
          },
          dispose: () => {
            disposed = true;
            if (clearTimer !== null) {
              clearTimeout(clearTimer);
              clearTimer = null;
            }
            convA.buffer = null;
            convB.buffer = null;
            try {
              targetIn.disconnect(preDelay);
            } catch {
            }
            cleanup([preDelay, convA, convB, gainA, gainB, masterGain]);
          }
        };
      };
      const buildStereoEcho = (modulated, targetIn, targetOut) => {
        const split = ctx2.createChannelSplitter(2);
        const merge = ctx2.createChannelMerger(2);
        const dL = ctx2.createDelay(1.05);
        const dR = ctx2.createDelay(1.05);
        const fbL = ctx2.createGain();
        const fbR = ctx2.createGain();
        const crossLR = ctx2.createGain();
        const crossRL = ctx2.createGain();
        const dampL = ctx2.createBiquadFilter();
        const dampR = ctx2.createBiquadFilter();
        const dcL = ctx2.createBiquadFilter();
        const dcR = ctx2.createBiquadFilter();
        dampL.type = "lowpass";
        dampR.type = "lowpass";
        dampL.frequency.value = 3400;
        dampR.frequency.value = 3400;
        dampL.Q.value = dampR.Q.value = -3;
        dcL.type = "highpass";
        dcR.type = "highpass";
        dcL.frequency.value = 45;
        dcR.frequency.value = 45;
        dcL.Q.value = dcR.Q.value = -3;
        const stops = [];
        const extra = [];
        let lfoDepthL = null;
        let lfoDepthR = null;
        targetIn.connect(split);
        split.connect(dL, 0);
        split.connect(dR, 1);
        dL.connect(dcL);
        dR.connect(dcR);
        dcL.connect(dampL);
        dcR.connect(dampR);
        dampL.connect(fbL);
        dampR.connect(fbR);
        dampL.connect(crossLR);
        dampR.connect(crossRL);
        fbL.connect(dL);
        crossRL.connect(dL);
        fbR.connect(dR);
        crossLR.connect(dR);
        dampL.connect(merge, 0, 0);
        dampR.connect(merge, 0, 1);
        merge.connect(targetOut);
        if (modulated) {
          const lfoL = ctx2.createOscillator();
          const lfoR = ctx2.createOscillator();
          lfoDepthL = ctx2.createGain();
          lfoDepthR = ctx2.createGain();
          lfoL.type = "sine";
          lfoR.type = "sine";
          lfoL.frequency.value = 0.65;
          lfoR.frequency.value = 0.78;
          lfoL.connect(lfoDepthL);
          lfoR.connect(lfoDepthR);
          lfoDepthL.connect(dL.delayTime);
          lfoDepthR.connect(dR.delayTime);
          lfoL.start();
          lfoR.start();
          stops.push(lfoL, lfoR);
          extra.push(lfoL, lfoR, lfoDepthL, lfoDepthR);
        }
        return {
          update: (timeLNorm, param2Norm, fbNorm, now) => {
            const tL = 0.025 + timeLNorm * 0.975;
            const tR = modulated ? tL * 1.18 : 0.025 + param2Norm * 0.975;
            dL.delayTime.setTargetAtTime(tL, now, 0.035);
            dR.delayTime.setTargetAtTime(Math.min(1.02, tR), now, 0.035);
            const fb = Math.min(0.82, fbNorm * 0.82);
            fbL.gain.setTargetAtTime(fb * 0.56, now, 0.02);
            fbR.gain.setTargetAtTime(fb * 0.56, now, 0.02);
            crossLR.gain.setTargetAtTime(fb * 0.26, now, 0.02);
            crossRL.gain.setTargetAtTime(fb * 0.26, now, 0.02);
            if (modulated && lfoDepthL && lfoDepthR) {
              const d = 4e-4 + param2Norm * 65e-4;
              lfoDepthL.gain.setTargetAtTime(d, now, 0.025);
              lfoDepthR.gain.setTargetAtTime(d, now, 0.025);
            }
          },
          dispose: () => {
            try {
              targetIn.disconnect(split);
            } catch {
            }
            cleanup([split, merge, dL, dR, fbL, fbR, crossLR, crossRL, dcL, dcR, dampL, dampR, ...extra], stops);
          }
        };
      };
      switch (id) {
        // ---- Reverbs (7) ----
        case "HALL":
        case "ROOM":
        case "VOCAL":
        case "PLATE":
        case "LIVE":
        case "SE_REV":
        case "GATE": {
          const kind = id === "HALL" ? "hall" : id === "ROOM" ? "room" : id === "VOCAL" ? "vocal" : id === "PLATE" ? "plate" : id === "LIVE" ? "live" : id === "SE_REV" ? "se" : "gate";
          const rev = buildReverbCore(kind, inNode, outNode);
          return {
            id,
            hasConvolver: true,
            getIrSamples: rev.getIrSamples,
            update: (s, now, commit, lightMode) => rev.update(s.time, s.param2, s.hiDamp, now, commit, lightMode),
            dispose: rev.dispose
          };
        }
        // ---- Delays (4) ----
        case "MONO_DELAY": {
          const sumL = ctx2.createGain();
          const sumR = ctx2.createGain();
          const sumBus = ctx2.createGain();
          const split = ctx2.createChannelSplitter(2);
          const delay = ctx2.createDelay(2.8);
          const dcBlock = ctx2.createBiquadFilter();
          const damp = ctx2.createBiquadFilter();
          const fb = ctx2.createGain();
          const merge = ctx2.createChannelMerger(2);
          sumL.gain.value = 0.5;
          sumR.gain.value = 0.5;
          dcBlock.type = "highpass";
          dcBlock.frequency.value = 45;
          dcBlock.Q.value = -3;
          damp.type = "lowpass";
          damp.frequency.value = 6e3;
          damp.Q.value = -3;
          inNode.connect(split);
          split.connect(sumL, 0);
          split.connect(sumR, 1);
          sumL.connect(sumBus);
          sumR.connect(sumBus);
          sumBus.connect(delay);
          delay.connect(dcBlock);
          dcBlock.connect(damp);
          damp.connect(fb);
          fb.connect(delay);
          damp.connect(merge, 0, 0);
          damp.connect(merge, 0, 1);
          merge.connect(outNode);
          return {
            id,
            update: (s, now) => {
              delay.delayTime.setTargetAtTime(0.025 + s.time * 2.675, now, 0.04);
              damp.frequency.setTargetAtTime(800 + s.param2 * 11200, now, 0.025);
              fb.gain.setTargetAtTime(Math.min(0.84, s.hiDamp * 0.84), now, 0.02);
            },
            dispose: () => {
              try {
                inNode.disconnect(split);
              } catch {
              }
              cleanup([split, sumL, sumR, sumBus, delay, dcBlock, damp, fb, merge]);
            }
          };
        }
        case "TWIN_DELAY": {
          const echo = buildStereoEcho(false, inNode, outNode);
          return {
            id,
            update: (s, now) => echo.update(s.time, s.param2, s.hiDamp, now),
            dispose: echo.dispose
          };
        }
        case "TRI_PARA": {
          const split = ctx2.createChannelSplitter(2);
          const merge = ctx2.createChannelMerger(2);
          const dA = ctx2.createDelay(1.2);
          const dB = ctx2.createDelay(1.2);
          const dC = ctx2.createDelay(1.2);
          const fbA = ctx2.createGain();
          const fbB = ctx2.createGain();
          const fbC = ctx2.createGain();
          const gA = ctx2.createGain();
          const gBL = ctx2.createGain();
          const gBR = ctx2.createGain();
          const gC = ctx2.createGain();
          const dampA = ctx2.createBiquadFilter();
          const dampB = ctx2.createBiquadFilter();
          const dampC = ctx2.createBiquadFilter();
          const dcA = ctx2.createBiquadFilter();
          const dcB = ctx2.createBiquadFilter();
          const dcC = ctx2.createBiquadFilter();
          dcA.type = dcB.type = dcC.type = "highpass";
          dcA.frequency.value = dcB.frequency.value = dcC.frequency.value = 45;
          dcA.Q.value = dcB.Q.value = dcC.Q.value = -3;
          dampA.type = dampB.type = dampC.type = "lowpass";
          dampA.frequency.value = dampB.frequency.value = dampC.frequency.value = 4600;
          dampA.Q.value = dampB.Q.value = dampC.Q.value = -3;
          gA.gain.value = 0.68;
          gBL.gain.value = 0.48;
          gBR.gain.value = 0.48;
          gC.gain.value = 0.68;
          const sumMono = ctx2.createGain();
          const inL = ctx2.createGain();
          const inR = ctx2.createGain();
          inL.gain.value = 0.5;
          inR.gain.value = 0.5;
          inNode.connect(split);
          split.connect(dA, 0);
          split.connect(inL, 0);
          split.connect(inR, 1);
          inL.connect(sumMono);
          inR.connect(sumMono);
          sumMono.connect(dB);
          split.connect(dC, 1);
          dA.connect(dcA);
          dB.connect(dcB);
          dC.connect(dcC);
          dcA.connect(dampA);
          dcB.connect(dampB);
          dcC.connect(dampC);
          dampA.connect(fbA);
          fbA.connect(dA);
          dampB.connect(fbB);
          fbB.connect(dB);
          dampC.connect(fbC);
          fbC.connect(dC);
          dampA.connect(gA);
          gA.connect(merge, 0, 0);
          dampB.connect(gBL);
          dampB.connect(gBR);
          gBL.connect(merge, 0, 0);
          gBR.connect(merge, 0, 1);
          dampC.connect(gC);
          gC.connect(merge, 0, 1);
          merge.connect(outNode);
          return {
            id,
            update: (s, now) => {
              const tA = 0.025 + s.time * 0.675;
              const spread = 0.5 + s.param2 * 1.25;
              const tB = Math.min(1.15, tA * (0.75 * spread));
              const tC = Math.min(1.15, tA * (1.25 * spread));
              dA.delayTime.setTargetAtTime(tA, now, 0.03);
              dB.delayTime.setTargetAtTime(tB, now, 0.03);
              dC.delayTime.setTargetAtTime(tC, now, 0.03);
              const fb = Math.min(0.76, s.hiDamp * 0.74);
              fbA.gain.setTargetAtTime(fb, now, 0.02);
              fbB.gain.setTargetAtTime(fb * 0.9, now, 0.02);
              fbC.gain.setTargetAtTime(fb, now, 0.02);
            },
            dispose: () => {
              try {
                inNode.disconnect(split);
              } catch {
              }
              cleanup(
                [split, merge, inL, inR, sumMono, dA, dB, dC, fbA, fbB, fbC, gA, gBL, gBR, gC, dcA, dcB, dcC, dampA, dampB, dampC]
              );
            }
          };
        }
        case "TRI_SERIES": {
          const dA = ctx2.createDelay(1.1);
          const dB = ctx2.createDelay(1.1);
          const dC = ctx2.createDelay(1.1);
          const tapA = ctx2.createGain();
          const tapB = ctx2.createGain();
          const tapC = ctx2.createGain();
          const dampA = ctx2.createBiquadFilter();
          const dampB = ctx2.createBiquadFilter();
          const dampC = ctx2.createBiquadFilter();
          const dcBlock = ctx2.createBiquadFilter();
          const fb = ctx2.createGain();
          const merge = ctx2.createChannelMerger(2);
          dcBlock.type = "highpass";
          dcBlock.frequency.value = 45;
          dcBlock.Q.value = -3;
          dampA.type = dampB.type = dampC.type = "lowpass";
          dampA.frequency.value = 5200;
          dampB.frequency.value = 3900;
          dampC.frequency.value = 2800;
          dampA.Q.value = dampB.Q.value = dampC.Q.value = -3;
          tapA.gain.value = 0.55;
          tapB.gain.value = 0.5;
          tapC.gain.value = 0.45;
          inNode.connect(dA);
          dA.connect(dampA);
          dampA.connect(dB);
          dB.connect(dampB);
          dampB.connect(dC);
          dC.connect(dampC);
          dampC.connect(dcBlock);
          dcBlock.connect(fb);
          fb.connect(dA);
          dampA.connect(tapA);
          dampB.connect(tapB);
          dampC.connect(tapC);
          tapA.connect(merge, 0, 0);
          tapB.connect(merge, 0, 0);
          tapB.connect(merge, 0, 1);
          tapC.connect(merge, 0, 1);
          merge.connect(outNode);
          return {
            id,
            update: (s, now) => {
              const tA = 0.025 + s.time * 0.675;
              const ratio = 0.65 + s.param2 * 0.7;
              dA.delayTime.setTargetAtTime(tA, now, 0.035);
              dB.delayTime.setTargetAtTime(Math.min(1.05, tA * ratio), now, 0.035);
              dC.delayTime.setTargetAtTime(Math.min(1.05, tA * ratio * 0.85), now, 0.035);
              fb.gain.setTargetAtTime(Math.min(0.72, s.hiDamp * 0.7), now, 0.02);
            },
            dispose: () => {
              try {
                inNode.disconnect(dA);
              } catch {
              }
              cleanup([dA, dB, dC, dampA, dampB, dampC, dcBlock, tapA, tapB, tapC, fb, merge]);
            }
          };
        }
        // ---- Modulation & EQ (8) ----
        case "ENSEMBLE": {
          const split = ctx2.createChannelSplitter(2);
          const merge = ctx2.createChannelMerger(2);
          const sumL = ctx2.createGain();
          const sumR = ctx2.createGain();
          sumL.gain.value = 0.33;
          sumR.gain.value = 0.33;
          const delays = [];
          const lfos = [];
          const depths = [];
          const pansL = [];
          const pansR = [];
          const spreadGains = [
            [0.95, 0.25],
            [0.6, 0.6],
            [0.25, 0.95]
          ];
          const baseRates = [0.55, 0.78, 1.12];
          const baseDelays = [0.011, 0.017, 0.023];
          inNode.connect(split);
          for (let i = 0; i < 3; i++) {
            const d = ctx2.createDelay(0.06);
            d.delayTime.value = baseDelays[i];
            const lfo = ctx2.createOscillator();
            lfo.type = "sine";
            lfo.frequency.value = baseRates[i];
            const dep = ctx2.createGain();
            dep.gain.value = 25e-4;
            const pL = ctx2.createGain();
            const pR = ctx2.createGain();
            pL.gain.value = spreadGains[i][0];
            pR.gain.value = spreadGains[i][1];
            split.connect(d, i === 2 ? 1 : 0);
            lfo.connect(dep);
            dep.connect(d.delayTime);
            d.connect(pL);
            d.connect(pR);
            pL.connect(sumL);
            pR.connect(sumR);
            lfo.start();
            delays.push(d);
            lfos.push(lfo);
            depths.push(dep);
            pansL.push(pL);
            pansR.push(pR);
          }
          sumL.connect(merge, 0, 0);
          sumR.connect(merge, 0, 1);
          merge.connect(outNode);
          return {
            id,
            update: (s, now) => {
              const rateScale = 0.3 + s.time * 2.4;
              const depth = 8e-4 + s.param2 * 42e-4;
              for (let i = 0; i < 3; i++) {
                lfos[i].frequency.setTargetAtTime(baseRates[i] * rateScale, now, 0.02);
                depths[i].gain.setTargetAtTime(depth * (i === 1 ? 0.85 : 1), now, 0.02);
                const w = 0.3 + s.hiDamp * 0.7;
                pansL[i].gain.setTargetAtTime(spreadGains[i][0] * w + 0.5 * (1 - w), now, 0.02);
                pansR[i].gain.setTargetAtTime(spreadGains[i][1] * w + 0.5 * (1 - w), now, 0.02);
              }
            },
            dispose: () => {
              try {
                inNode.disconnect(split);
              } catch {
              }
              cleanup([split, merge, sumL, sumR, ...delays, ...lfos, ...depths, ...pansL, ...pansR], lfos);
            }
          };
        }
        case "FLANGER": {
          const flanger = new AudioWorkletNode(ctx2, "kawai-flanger-processor", {
            numberOfInputs: 1,
            numberOfOutputs: 1,
            outputChannelCount: [2],
            channelCount: 2,
            channelCountMode: "explicit"
          });
          inNode.connect(flanger);
          flanger.connect(outNode);
          return {
            id,
            update: (s) => {
              const baseSec = 2e-3 + s.param2 * 4e-3;
              const depthSec = Math.min(baseSec * 0.82, 7e-4 + s.param2 * 36e-4);
              const fb = 0.72 * s.hiDamp;
              flanger.port.postMessage({
                type: "params",
                rateHz: 0.08 + s.time * 4.8,
                baseSec,
                depthSec,
                fbL: fb,
                fbR: -fb,
                dry: 0,
                wet: 1,
                invertR: true,
                dampHz: 7200
              });
            },
            dispose: () => {
              try {
                flanger.port.postMessage({ type: "dispose" });
              } catch {
              }
              try {
                inNode.disconnect(flanger);
              } catch {
              }
              cleanup([flanger]);
            }
          };
        }
        case "CHORUS": {
          const split = ctx2.createChannelSplitter(2);
          const merge = ctx2.createChannelMerger(2);
          const dL = ctx2.createDelay(0.08);
          const dR = ctx2.createDelay(0.08);
          const dampL = ctx2.createBiquadFilter();
          const dampR = ctx2.createBiquadFilter();
          dampL.type = dampR.type = "lowpass";
          dampL.frequency.value = dampR.frequency.value = 7200;
          const fbL = ctx2.createGain();
          const fbR = ctx2.createGain();
          const lfoL = ctx2.createOscillator();
          const depL = ctx2.createGain();
          const depR = ctx2.createGain();
          const inv = ctx2.createGain();
          inv.gain.value = -1;
          lfoL.type = "sine";
          lfoL.connect(depL);
          lfoL.connect(inv);
          inv.connect(depR);
          depL.connect(dL.delayTime);
          depR.connect(dR.delayTime);
          lfoL.start();
          inNode.connect(split);
          split.connect(dL, 0);
          split.connect(dR, 1);
          dL.connect(dampL);
          dR.connect(dampR);
          dampL.connect(fbL);
          fbL.connect(dL);
          dampR.connect(fbR);
          fbR.connect(dR);
          dampL.connect(merge, 0, 0);
          dampR.connect(merge, 0, 1);
          merge.connect(outNode);
          return {
            id,
            update: (s, now) => {
              const rate = 0.08 + s.time * 6.2;
              lfoL.frequency.setTargetAtTime(rate, now, 0.02);
              const base = 0.015 + s.param2 * 0.012;
              const depth = Math.min(base * 0.82, 1e-3 + s.param2 * 85e-4);
              dL.delayTime.setTargetAtTime(base, now, 0.02);
              dR.delayTime.setTargetAtTime(base, now, 0.02);
              depL.gain.setTargetAtTime(depth, now, 0.02);
              depR.gain.setTargetAtTime(depth, now, 0.02);
              const fb = 0.36 * s.hiDamp;
              fbL.gain.setTargetAtTime(fb, now, 0.02);
              fbR.gain.setTargetAtTime(fb, now, 0.02);
            },
            dispose: () => {
              try {
                inNode.disconnect(split);
              } catch {
              }
              cleanup([split, merge, dL, dR, dampL, dampR, fbL, fbR, lfoL, depL, depR, inv], [lfoL]);
            }
          };
        }
        case "VIBRATO": {
          const split = ctx2.createChannelSplitter(2);
          const merge = ctx2.createChannelMerger(2);
          const dL = ctx2.createDelay(0.05);
          const dR = ctx2.createDelay(0.05);
          const toneL = ctx2.createBiquadFilter();
          const toneR = ctx2.createBiquadFilter();
          toneL.type = toneR.type = "lowpass";
          const lfo = ctx2.createOscillator();
          const depL = ctx2.createGain();
          const depR = ctx2.createGain();
          const inv = ctx2.createGain();
          inv.gain.value = -1;
          lfo.type = "sine";
          lfo.connect(depL);
          lfo.connect(inv);
          inv.connect(depR);
          depL.connect(dL.delayTime);
          depR.connect(dR.delayTime);
          lfo.start();
          inNode.connect(split);
          split.connect(dL, 0);
          split.connect(dR, 1);
          dL.connect(toneL);
          dR.connect(toneR);
          toneL.connect(merge, 0, 0);
          toneR.connect(merge, 0, 1);
          merge.connect(outNode);
          return {
            id,
            update: (s, now) => {
              const rate = 0.8 + s.time * 7.8;
              const depth = 4e-4 + s.param2 * 42e-4;
              const base = Math.max(5e-3, depth + 2e-3);
              lfo.frequency.setTargetAtTime(rate, now, 0.02);
              dL.delayTime.setTargetAtTime(base, now, 0.02);
              dR.delayTime.setTargetAtTime(base, now, 0.02);
              depL.gain.setTargetAtTime(depth, now, 0.02);
              depR.gain.setTargetAtTime(depth, now, 0.02);
              const hz = 1600 + s.hiDamp * 14e3;
              toneL.frequency.setTargetAtTime(hz, now, 0.02);
              toneR.frequency.setTargetAtTime(hz, now, 0.02);
            },
            dispose: () => {
              try {
                inNode.disconnect(split);
              } catch {
              }
              cleanup([split, merge, dL, dR, toneL, toneR, lfo, depL, depR, inv], [lfo]);
            }
          };
        }
        case "PHASER":
        case "BI_PHASE": {
          const isBi = id === "BI_PHASE";
          const stages = isBi ? 8 : 4;
          const phaser = new AudioWorkletNode(ctx2, "kawai-phaser-processor", {
            numberOfInputs: 1,
            numberOfOutputs: 1,
            outputChannelCount: [2],
            channelCount: 2,
            channelCountMode: "explicit"
          });
          inNode.connect(phaser);
          phaser.connect(outNode);
          return {
            id,
            update: (s) => {
              const rateHz = 0.1 + s.time * 6.5;
              const depthHz = 180 + s.param2 * 480;
              phaser.port.postMessage({
                type: "params",
                stages,
                biPhase: isBi,
                invertR: true,
                rateHz,
                rate2Hz: rateHz * 0.62 + 0.08,
                depthHz,
                depth2Hz: depthHz * 0.85,
                feedback: s.hiDamp * (isBi ? 0.62 : 0.64),
                q: 1,
                baseStartL: 880,
                baseStartR: 960,
                baseStep: 240,
                dry: 0,
                wet: 1
              });
            },
            dispose: () => {
              try {
                phaser.port.postMessage({ type: "dispose" });
              } catch {
              }
              try {
                inNode.disconnect(phaser);
              } catch {
              }
              cleanup([phaser]);
            }
          };
        }
        case "TREMOLO": {
          const split = ctx2.createChannelSplitter(2);
          const merge = ctx2.createChannelMerger(2);
          const gL = ctx2.createGain();
          const gR = ctx2.createGain();
          const lfo = ctx2.createOscillator();
          const depL = ctx2.createGain();
          const depR = ctx2.createGain();
          const inv = ctx2.createGain();
          inv.gain.value = -1;
          lfo.type = "sine";
          lfo.start();
          lfo.connect(depL);
          lfo.connect(inv);
          inv.connect(depR);
          depL.connect(gL.gain);
          depR.connect(gR.gain);
          inNode.connect(split);
          split.connect(gL, 0);
          split.connect(gR, 1);
          gL.connect(merge, 0, 0);
          gR.connect(merge, 0, 1);
          merge.connect(outNode);
          let lastType = "sine";
          return {
            id,
            update: (s, now) => {
              const nextType = s.hiDamp > 0.65 ? "triangle" : "sine";
              if (nextType !== lastType) {
                lastType = nextType;
                lfo.type = nextType;
              }
              lfo.frequency.setTargetAtTime(0.2 + s.time * 9.5, now, 0.02);
              const depth = s.param2 * 0.48;
              gL.gain.setTargetAtTime(1 - depth, now, 0.02);
              gR.gain.setTargetAtTime(1 - depth, now, 0.02);
              depL.gain.setTargetAtTime(depth, now, 0.02);
              depR.gain.setTargetAtTime(depth, now, 0.02);
            },
            dispose: () => {
              try {
                inNode.disconnect(split);
              } catch {
              }
              cleanup([split, merge, gL, gR, lfo, depL, depR, inv], [lfo]);
            }
          };
        }
        case "EQ": {
          const split = ctx2.createChannelSplitter(2);
          const merge = ctx2.createChannelMerger(2);
          const mkBand = (type, freq, q = 1) => {
            const f = ctx2.createBiquadFilter();
            f.type = type;
            f.frequency.value = freq;
            f.Q.value = q;
            f.gain.value = 0;
            return f;
          };
          const lowL = mkBand("lowshelf", 180);
          const midL = mkBand("peaking", 1200, 1.1);
          const highL = mkBand("highshelf", 4500);
          const lowR = mkBand("lowshelf", 180);
          const midR = mkBand("peaking", 1200, 1.1);
          const highR = mkBand("highshelf", 4500);
          inNode.connect(split);
          split.connect(lowL, 0);
          lowL.connect(midL);
          midL.connect(highL);
          highL.connect(merge, 0, 0);
          split.connect(lowR, 1);
          lowR.connect(midR);
          midR.connect(highR);
          highR.connect(merge, 0, 1);
          merge.connect(outNode);
          return {
            id,
            update: (s, now) => {
              const gLow = (s.time - 0.5) * 24;
              const gMid = (s.param2 - 0.5) * 24;
              const gHigh = (s.hiDamp - 0.5) * 24;
              lowL.gain.setTargetAtTime(gLow, now, 0.02);
              lowR.gain.setTargetAtTime(gLow, now, 0.02);
              midL.gain.setTargetAtTime(gMid, now, 0.02);
              midR.gain.setTargetAtTime(gMid, now, 0.02);
              highL.gain.setTargetAtTime(gHigh, now, 0.02);
              highR.gain.setTargetAtTime(gHigh, now, 0.02);
            },
            dispose: () => {
              try {
                inNode.disconnect(split);
              } catch {
              }
              cleanup([split, merge, lowL, midL, highL, lowR, midR, highR]);
            }
          };
        }
      }
    }
  };
  var KawaiRv4Dsp = class {
    constructor(ctx2) {
      __publicField(this, "input");
      __publicField(this, "output");
      __publicField(this, "dryMaster");
      __publicField(this, "wetMaster");
      __publicField(this, "fxBusIn");
      __publicField(this, "fxBusOut");
      __publicField(this, "padGain");
      __publicField(this, "outGain");
      __publicField(this, "sections");
      __publicField(this, "routing", null);
      __publicField(this, "isMasterConnected", false);
      __publicField(this, "masterDisconnectTimer", null);
      __publicField(this, "routingTimer", null);
      __publicField(this, "lightMode", false);
      __publicField(this, "lastState", null);
      this.input = ctx2.createGain();
      this.output = ctx2.createGain();
      this.dryMaster = ctx2.createGain();
      this.wetMaster = ctx2.createGain();
      this.fxBusIn = ctx2.createGain();
      this.fxBusOut = ctx2.createGain();
      this.padGain = ctx2.createGain();
      this.outGain = ctx2.createGain();
      this.output.channelCount = 2;
      this.output.channelCountMode = "explicit";
      this.fxBusIn.channelCount = 2;
      this.fxBusIn.channelCountMode = "explicit";
      this.fxBusOut.channelCount = 2;
      this.fxBusOut.channelCountMode = "explicit";
      this.sections = [
        new Rv4SectionDsp(ctx2),
        new Rv4SectionDsp(ctx2),
        new Rv4SectionDsp(ctx2),
        new Rv4SectionDsp(ctx2)
      ];
      this.input.connect(this.dryMaster);
      this.dryMaster.connect(this.outGain);
      this.padGain.connect(this.fxBusIn);
      this.wetMaster.connect(this.outGain);
      this.outGain.connect(this.output);
      this.dryMaster.gain.value = 1;
      this.wetMaster.gain.value = 0;
      this.wireRouting("series");
    }
    setMasterConnected(connect) {
      if (this.masterDisconnectTimer !== null) {
        clearTimeout(this.masterDisconnectTimer);
        this.masterDisconnectTimer = null;
      }
      if (connect) {
        if (!this.isMasterConnected) {
          this.input.connect(this.padGain);
          this.fxBusOut.connect(this.wetMaster);
          this.isMasterConnected = true;
        }
        return;
      }
      if (this.isMasterConnected) {
        this.masterDisconnectTimer = setTimeout(() => {
          this.masterDisconnectTimer = null;
          try {
            this.input.disconnect(this.padGain);
            this.fxBusOut.disconnect(this.wetMaster);
          } catch {
          }
          this.isMasterConnected = false;
          for (const s of this.sections) s.destroyEffectImmediate();
        }, 96);
      }
    }
    wireRouting(mode) {
      if (this.routing === mode) return;
      this.routing = mode;
      try {
        this.fxBusIn.disconnect();
      } catch {
      }
      for (const s of this.sections) {
        try {
          s.output.disconnect();
        } catch {
        }
      }
      const [s1, s2, s3, s4] = this.sections;
      if (mode === "series") {
        this.fxBusIn.connect(s1.input);
        s1.output.connect(s2.input);
        s2.output.connect(s3.input);
        s3.output.connect(s4.input);
        s4.output.connect(this.fxBusOut);
      } else if (mode === "parallel") {
        for (const s of this.sections) {
          this.fxBusIn.connect(s.input);
          s.output.connect(this.fxBusOut);
        }
      } else if (mode === "pair_par") {
        this.fxBusIn.connect(s1.input);
        s1.output.connect(s2.input);
        s2.output.connect(this.fxBusOut);
        this.fxBusIn.connect(s3.input);
        s3.output.connect(s4.input);
        s4.output.connect(this.fxBusOut);
      } else {
        this.fxBusIn.connect(s1.input);
        s1.output.connect(s2.input);
        s1.output.connect(s3.input);
        s2.output.connect(s4.input);
        s3.output.connect(s4.input);
        s4.output.connect(this.fxBusOut);
      }
    }
    setLightMode(enabled) {
      if (this.lightMode === enabled) return;
      this.lightMode = enabled;
      if (this.lastState) {
        this.applyState(this.lastState, true);
      }
    }
    isLightMode() {
      return this.lightMode;
    }
    applyState(state, commit = true) {
      this.lastState = state;
      const now = this.input.context.currentTime;
      const routingChanged = this.routing !== null && this.routing !== state.routing;
      if (routingChanged && this.isMasterConnected) {
        if (this.routingTimer !== null) {
          clearTimeout(this.routingTimer);
          this.routingTimer = null;
        }
        const nextRouting = state.routing;
        const targetOutGain = 0.45 + state.outputLevel * 0.65;
        this.outGain.gain.cancelScheduledValues(now);
        this.outGain.gain.setTargetAtTime(1e-3, now, 3e-3);
        this.routingTimer = setTimeout(() => {
          this.routingTimer = null;
          if (this.input.context.state === "closed") return;
          this.wireRouting(nextRouting);
          const t = this.input.context.currentTime;
          this.outGain.gain.setTargetAtTime(targetOutGain, t, 0.014);
        }, 14);
      } else {
        this.wireRouting(state.routing);
      }
      this.padGain.gain.setTargetAtTime(state.inputPad === "line" ? 0.72 : 1, now, 0.015);
      if (!state.poweredOn) {
        this.dryMaster.gain.setTargetAtTime(1, now, 0.012);
        this.wetMaster.gain.setTargetAtTime(0, now, 0.012);
        this.outGain.gain.setTargetAtTime(1, now, 0.012);
        this.setMasterConnected(false);
        return;
      }
      this.setMasterConnected(true);
      const mix = Math.max(0, Math.min(1, state.masterMix));
      const dry = 1 - mix;
      this.dryMaster.gain.setTargetAtTime(dry, now, 0.012);
      this.wetMaster.gain.setTargetAtTime(mix, now, 0.012);
      if (!routingChanged) {
        this.outGain.gain.setTargetAtTime(0.45 + state.outputLevel * 0.65, now, 0.015);
      }
      let activeCount = 0;
      let activeReverbCount = 0;
      for (let i = 0; i < 4; i++) {
        const s = state.sections[i];
        if (!s.bypassed && s.algorithm !== "OFF") {
          activeCount++;
          if (REVERB_ALGORITHMS.has(s.algorithm)) activeReverbCount++;
        }
      }
      const busTrim = state.routing === "parallel" && activeCount > 1 ? 1 / Math.sqrt(activeCount) : state.routing === "pair_par" && activeCount >= 2 ? 0.74 : 1;
      this.fxBusOut.gain.setTargetAtTime(busTrim, now, 0.018);
      const effectiveLightMode = this.lightMode || activeReverbCount >= 2;
      for (let i = 0; i < 4; i++) {
        this.sections[i].apply(state.sections[i], commit, effectiveLightMode);
      }
    }
    getStats() {
      let activeCount = 0;
      let convolverCount = 0;
      let totalIrSamples = 0;
      const activeNames = [];
      if (this.isMasterConnected) {
        for (let i = 0; i < this.sections.length; i++) {
          const s = this.sections[i];
          const alg = s.getActiveAlgorithm();
          if (alg) {
            activeCount++;
            activeNames.push(`FX${i + 1}:${alg}`);
          }
          if (s.hasActiveConvolver()) {
            convolverCount++;
            totalIrSamples += s.getActiveIrSamples();
          }
        }
      }
      return {
        poweredOn: this.isMasterConnected,
        routing: this.routing ?? "series",
        lightMode: this.lightMode,
        activeCount,
        activeNames,
        convolverCount,
        totalIrSamples,
        impCacheSize: IMPULSE_CACHE.size,
        impCacheHits,
        impCacheMisses,
        lastImpGenMs
      };
    }
    dispose() {
      if (this.masterDisconnectTimer !== null) {
        clearTimeout(this.masterDisconnectTimer);
        this.masterDisconnectTimer = null;
      }
      if (this.routingTimer !== null) {
        clearTimeout(this.routingTimer);
        this.routingTimer = null;
      }
      for (const s of this.sections) s.dispose();
      try {
        this.input.disconnect();
        this.output.disconnect();
        this.dryMaster.disconnect();
        this.wetMaster.disconnect();
        this.fxBusIn.disconnect();
        this.fxBusOut.disconnect();
        this.padGain.disconnect();
        this.outGain.disconnect();
      } catch {
      }
      if (impWorker && impWorkerCtx === this.input.context) {
        IMPULSE_CACHE.clear();
        PENDING_IMPULSES.clear();
        try {
          impWorker.terminate();
        } catch {
        }
        impWorker = null;
        impWorkerCtx = null;
      }
    }
  };

  // web/src/teiscoPedals.ts
  var TEISCO_PEDALS = [
    {
      id: "flanger",
      name: "Mini Flanger",
      shortName: "FLANGER",
      bgFrom: "#7E3AF2",
      bgTo: "#4C1D95",
      border: "#A78BFA",
      accent: "#F472B6",
      textColor: "#FFFFFF",
      ledColor: "#F472B6",
      pattern: "waves",
      knobs: [
        { key: "rate", label: "RATE", min: 0, max: 1, defaultValue: 0.35 },
        { key: "color", label: "COLOR", min: 0, max: 1, defaultValue: 0.55 },
        { key: "range", label: "RANGE", min: 0, max: 1, defaultValue: 0.65 }
      ],
      toggle: {
        key: "mode",
        label: "MODE",
        options: [
          { id: "hard", label: "HARD" },
          { id: "soft", label: "SOFT" }
        ],
        defaultValue: "hard"
      }
    },
    {
      id: "boost",
      name: "Mini Boost",
      shortName: "BOOST",
      bgFrom: "#EC4899",
      bgTo: "#BE185D",
      border: "#F9A8D4",
      accent: "#FDE047",
      textColor: "#FFFFFF",
      ledColor: "#FDE047",
      pattern: "rays",
      knobs: [
        { key: "volume", label: "VOL", min: 0, max: 1, defaultValue: 0.55 },
        { key: "bias", label: "BIAS", min: 0, max: 1, defaultValue: 0.5 },
        { key: "gain", label: "GAIN", min: 0, max: 1, defaultValue: 0.55 },
        { key: "treble", label: "TREBLE", min: 0, max: 1, defaultValue: 0.58 }
      ]
    },
    {
      id: "compressor",
      name: "Mini Compressor",
      shortName: "COMPRESSOR",
      bgFrom: "#6D28D9",
      bgTo: "#312E81",
      border: "#C4B5FD",
      accent: "#34D399",
      textColor: "#FFFFFF",
      ledColor: "#34D399",
      pattern: "grid",
      knobs: [
        { key: "level", label: "LEVEL", min: 0, max: 1, defaultValue: 0.6 },
        { key: "tone", label: "TONE", min: 0, max: 1, defaultValue: 0.55 },
        { key: "sensitivity", label: "SENS", min: 0, max: 1, defaultValue: 0.6 }
      ],
      toggle: {
        key: "boost",
        label: "BOOST",
        options: [
          { id: "on", label: "ON" },
          { id: "off", label: "OFF" }
        ],
        defaultValue: "off"
      }
    },
    {
      id: "metal-dist",
      name: "Mini Metal Distortion",
      shortName: "METAL DIST",
      bgFrom: "#22262C",
      bgTo: "#0B0D10",
      border: "#525964",
      accent: "#EF4444",
      textColor: "#F3F4F6",
      ledColor: "#EF4444",
      pattern: "stripes",
      knobs: [
        { key: "volume", label: "VOL", min: 0, max: 1, defaultValue: 0.52 },
        { key: "dist", label: "DIST", min: 0, max: 1, defaultValue: 0.72 },
        { key: "tone", label: "TONE", min: 0, max: 1, defaultValue: 0.58 }
      ],
      toggle: {
        key: "boost",
        label: "BOOST",
        options: [
          { id: "high", label: "HI" },
          { id: "off", label: "OFF" },
          { id: "low", label: "LO" }
        ],
        defaultValue: "off"
      }
    },
    {
      id: "analog-delay",
      name: "Mini Analog Delay",
      shortName: "ANALOG DELAY",
      bgFrom: "#2563EB",
      bgTo: "#1E3A8A",
      border: "#93C5FD",
      accent: "#7DD3FC",
      textColor: "#FFFFFF",
      ledColor: "#38BDF8",
      pattern: "dots",
      knobs: [
        { key: "time", label: "TIME", min: 0, max: 1, defaultValue: 0.45 },
        { key: "echo", label: "ECHO", min: 0, max: 1, defaultValue: 0.42 },
        { key: "fback", label: "F.BACK", min: 0, max: 1, defaultValue: 0.45 }
      ]
    },
    {
      id: "vintage-dist",
      name: "Mini Vintage Distortion",
      shortName: "VINTAGE DIST",
      bgFrom: "#DC2626",
      bgTo: "#7F1D1D",
      border: "#FCA5A5",
      accent: "#FCD34D",
      textColor: "#FFFFFF",
      ledColor: "#FDE047",
      pattern: "rays",
      knobs: [
        { key: "gain", label: "GAIN", min: 0, max: 1, defaultValue: 0.62 },
        { key: "tone", label: "TONE", min: 0, max: 1, defaultValue: 0.55 },
        { key: "level", label: "LEVEL", min: 0, max: 1, defaultValue: 0.55 }
      ]
    },
    {
      id: "dee-od",
      name: "Mini Dee Overdrive",
      shortName: "DEE OD",
      bgFrom: "#D99B0E",
      bgTo: "#854D0E",
      border: "#FDE047",
      accent: "#FEF9C3",
      textColor: "#FFFFFF",
      ledColor: "#FEF08A",
      pattern: "stripes",
      knobs: [
        { key: "volume", label: "VOL", min: 0, max: 1, defaultValue: 0.55 },
        { key: "gain", label: "GAIN", min: 0, max: 1, defaultValue: 0.5 },
        { key: "tone", label: "TONE", min: 0, max: 1, defaultValue: 0.55 },
        { key: "voice", label: "VOICE", min: 0, max: 1, defaultValue: 0.52 }
      ]
    },
    {
      id: "blues-od",
      name: "Mini Blues Overdrive",
      shortName: "BLUES OD",
      bgFrom: "#0D9488",
      bgTo: "#115E59",
      border: "#5EEAD4",
      accent: "#CCFBF1",
      textColor: "#FFFFFF",
      ledColor: "#5EEAD4",
      pattern: "waves",
      knobs: [
        { key: "gain", label: "GAIN", min: 0, max: 1, defaultValue: 0.48 },
        { key: "tone", label: "TONE", min: 0, max: 1, defaultValue: 0.55 },
        { key: "level", label: "LEVEL", min: 0, max: 1, defaultValue: 0.56 }
      ]
    },
    {
      id: "analog-chorus",
      name: "Mini Analog Chorus",
      shortName: "CHORUS",
      bgFrom: "#0284C7",
      bgTo: "#0C4A6E",
      border: "#7DD3FC",
      accent: "#BAE6FD",
      textColor: "#FFFFFF",
      ledColor: "#38BDF8",
      pattern: "waves",
      knobs: [
        { key: "rate", label: "RATE", min: 0, max: 1, defaultValue: 0.35 },
        { key: "depth", label: "DEPTH", min: 0, max: 1, defaultValue: 0.62 },
        { key: "level", label: "LEVEL", min: 0, max: 1, defaultValue: 0.55 }
      ]
    },
    {
      id: "phaser",
      name: "Mini Phaser",
      shortName: "PHASER",
      bgFrom: "#EA580C",
      bgTo: "#9A3412",
      border: "#FDBA74",
      accent: "#FFEDD5",
      textColor: "#FFFFFF",
      ledColor: "#FB923C",
      pattern: "dots",
      knobs: [
        { key: "speed", label: "SPEED", min: 0, max: 1, defaultValue: 0.42 }
      ],
      toggle: {
        key: "voice",
        label: "MODE",
        options: [
          { id: "vintage", label: "VINT" },
          { id: "modern", label: "MOD" }
        ],
        defaultValue: "vintage"
      }
    },
    {
      id: "fuzz",
      name: "Mini Fuzz",
      shortName: "FUZZ",
      bgFrom: "#9D174D",
      bgTo: "#4C1D95",
      border: "#FBBF24",
      accent: "#FDE68A",
      textColor: "#FFFFFF",
      ledColor: "#FBBF24",
      pattern: "velcro",
      knobs: [
        { key: "volume", label: "VOL", min: 0, max: 1, defaultValue: 0.5 },
        { key: "tone", label: "TONE", min: 0, max: 1, defaultValue: 0.52 },
        { key: "sustain", label: "SUSTAIN", min: 0, max: 1, defaultValue: 0.7 }
      ]
    },
    {
      id: "el-jefe-ps3",
      name: "El Jefe PS3",
      shortName: "EL JEFE PS3",
      bgFrom: "#2265A2",
      bgTo: "#0D3154",
      border: "#66AEE2",
      accent: "#F8FAFC",
      textColor: "#FFFFFF",
      ledColor: "#EF4444",
      pattern: "grid",
      knobs: [
        { key: "balance", label: "BALANCE", min: 0, max: 1, defaultValue: 0.5 },
        { key: "feedback", label: "F.BACK", min: 0, max: 1, defaultValue: 0.48 },
        { key: "delayTime", label: "D.TIME", min: 0, max: 1, defaultValue: 0.45 },
        { key: "pitchA", label: "PITCH A", min: 0, max: 1, defaultValue: 25 / 26 },
        { key: "pitchB", label: "PITCH B", min: 0, max: 1, defaultValue: 20 / 26 },
        { key: "exp", label: "EXP", min: 0, max: 1, defaultValue: 0 }
      ],
      toggle: {
        key: "mode",
        label: "MODE",
        options: [
          { id: "1", label: "1 \xB7 Delay 32\u2013125ms" },
          { id: "2", label: "2 \xB7 Delay 125\u2013500ms" },
          { id: "3", label: "3 \xB7 Delay 500\u20132000ms" },
          { id: "4", label: "4 \xB7 Detune" },
          { id: "5", label: "5 \xB7 Fast Pitch" },
          { id: "6", label: "6 \xB7 Slow Pitch" },
          { id: "7", label: "7 \xB7 Inverse Shimmer" },
          { id: "8", label: "8 \xB7 Detune + Detune" },
          { id: "9", label: "9 \xB7 Detune + Pitch" },
          { id: "10", label: "10 \xB7 Pitch A + B" },
          { id: "11", label: "11 \xB7 Expression" }
        ],
        defaultValue: "7"
      }
    },
    // 5 Full-Size Xeisco Reissue Pedals (authentic zinc-alloy reissue colors)
    {
      id: "xeisco-boost",
      name: "Xeisco Boost",
      shortName: "X-BOOST",
      size: "large",
      bgFrom: "#D63329",
      bgTo: "#8F1D18",
      border: "#F87171",
      accent: "#FEF08A",
      textColor: "#FFFFFF",
      ledColor: "#FDE047",
      pattern: "grid",
      knobs: [
        { key: "level", label: "LEVEL", min: 0, max: 1, defaultValue: 0.55 },
        { key: "gain", label: "GAIN", min: 0, max: 1, defaultValue: 0.45 },
        { key: "voltage", label: "VOLT", min: 0, max: 1, defaultValue: 1 }
        // 0 = 9V, 1 = 24V headroom
      ],
      toggle: {
        key: "eq",
        label: "EQ",
        options: [
          { id: "normal", label: "NORM" },
          { id: "treble", label: "TREBLE" },
          { id: "flat", label: "FLAT" }
        ],
        defaultValue: "flat"
      }
    },
    {
      id: "xeisco-delay",
      name: "Xeisco Delay",
      shortName: "X-DELAY",
      size: "large",
      bgFrom: "#7ED6BC",
      bgTo: "#4FA891",
      border: "#B8F2E1",
      accent: "#99F6E4",
      textColor: "#0E2D26",
      ledColor: "#0EA5E9",
      pattern: "waves",
      knobs: [
        { key: "level", label: "LEVEL", min: 0, max: 1, defaultValue: 0.5 },
        { key: "feedback", label: "F.BACK", min: 0, max: 1, defaultValue: 0.48 },
        { key: "time", label: "TIME", min: 0, max: 1, defaultValue: 0.5 },
        { key: "depth", label: "DEPTH", min: 0, max: 1, defaultValue: 0.35 },
        { key: "rate", label: "RATE", min: 0, max: 1, defaultValue: 0.4 }
      ],
      toggle: {
        key: "modSpeed",
        label: "MOD",
        options: [
          { id: "slow", label: "SLOW" },
          { id: "fast", label: "FAST" }
        ],
        defaultValue: "slow"
      }
    },
    {
      id: "xeisco-fuzz",
      name: "Xeisco Fuzz",
      shortName: "X-FUZZ",
      size: "large",
      bgFrom: "#F5F3EE",
      bgTo: "#D9D3C7",
      border: "#FFFFFF",
      accent: "#F87171",
      textColor: "#1A1D21",
      ledColor: "#EF4444",
      pattern: "rays",
      knobs: [
        { key: "level", label: "LEVEL", min: 0, max: 1, defaultValue: 0.48 },
        { key: "gain", label: "GAIN", min: 0, max: 1, defaultValue: 0.65 },
        { key: "tone", label: "TONE", min: 0, max: 1, defaultValue: 0.55 }
      ],
      toggle: {
        key: "octave",
        label: "OCTAVE",
        options: [
          { id: "off", label: "OFF" },
          { id: "on", label: "ON" }
        ],
        defaultValue: "off"
      }
    },
    {
      id: "xeisco-overdrive",
      name: "Xeisco Overdrive",
      shortName: "X-OVERDRIVE",
      size: "large",
      bgFrom: "#FACC15",
      bgTo: "#D49E0A",
      border: "#FEF08A",
      accent: "#FEF08A",
      textColor: "#1F1803",
      ledColor: "#EF4444",
      pattern: "stripes",
      knobs: [
        { key: "level", label: "LEVEL", min: 0, max: 1, defaultValue: 0.55 },
        { key: "gain", label: "GAIN", min: 0, max: 1, defaultValue: 0.48 },
        { key: "bass", label: "BASS", min: 0, max: 1, defaultValue: 0.5 },
        { key: "treble", label: "TREBLE", min: 0, max: 1, defaultValue: 0.55 }
      ],
      toggle: {
        key: "kick",
        label: "KICK",
        options: [
          { id: "off", label: "OFF" },
          { id: "on", label: "ON" }
        ],
        defaultValue: "off"
      }
    },
    {
      id: "xeisco-distortion",
      name: "Xeisco Distortion",
      shortName: "X-DIST",
      size: "large",
      bgFrom: "#7B3FA0",
      bgTo: "#4A2067",
      border: "#C084FC",
      accent: "#F3E8FF",
      textColor: "#FFFFFF",
      ledColor: "#E879F9",
      pattern: "velcro",
      knobs: [
        { key: "level", label: "LEVEL", min: 0, max: 1, defaultValue: 0.5 },
        { key: "gain", label: "GAIN", min: 0, max: 1, defaultValue: 0.68 },
        { key: "tone", label: "TONE", min: 0, max: 1, defaultValue: 0.55 },
        { key: "presence", label: "PRES", min: 0, max: 1, defaultValue: 0.52 },
        { key: "more", label: "MORE", min: 0, max: 1, defaultValue: 0.55 },
        { key: "tight", label: "TIGHT", min: 0, max: 1, defaultValue: 0 },
        // 0 = OFF, 1 = TIGHT
        { key: "moreOn", label: "MORE_SW", min: 0, max: 1, defaultValue: 0 }
        // 0 = OFF, 1 = ON (2nd footswitch)
      ],
      toggle: {
        key: "muscle",
        label: "MUSCLE",
        options: [
          { id: "off", label: "OFF" },
          { id: "on", label: "ON" }
        ],
        defaultValue: "off"
      }
    }
  ];
  var XEISCO_LARGE_PEDALS = TEISCO_PEDALS.filter((p) => p.size === "large");
  var XEISCO_MINI_PEDALS = TEISCO_PEDALS.filter((p) => p.size !== "large");
  var TEISCO_PEDAL_MAP = new Map(
    TEISCO_PEDALS.map((p) => [p.id, p])
  );
  function createPedalSlot(id, bypassed = false) {
    if (id === "none") {
      return { id: "none", bypassed: true, knobs: {}, toggle: "" };
    }
    const def = TEISCO_PEDAL_MAP.get(id);
    if (!def) {
      return { id: "none", bypassed: true, knobs: {}, toggle: "" };
    }
    const knobs = {};
    for (const k of def.knobs) knobs[k.key] = k.defaultValue;
    return {
      id,
      bypassed,
      knobs,
      toggle: def.toggle?.defaultValue ?? ""
    };
  }
  var PEDAL_SLOT_COUNT = 3;
  var DEFAULT_PEDAL_SLOTS = Array.from(
    { length: PEDAL_SLOT_COUNT },
    () => createPedalSlot("none", true)
  );

  // web/src/kawaiRv4.ts
  var RV4_ALGORITHMS = [
    { id: "OFF", name: "Thru / Bypass", shortName: "OFF", category: "bypass", timeLabel: "TIME", param2Label: "PRE", dampLabel: "DAMP" },
    // Reverbs (7) — all include integrated section HPF & LPF
    { id: "HALL", name: "01 \xB7 Hall Reverb", shortName: "HALL", category: "reverb", timeLabel: "REV T", param2Label: "PRE D", dampLabel: "HI DMP" },
    { id: "ROOM", name: "02 \xB7 Room Reverb", shortName: "ROOM", category: "reverb", timeLabel: "REV T", param2Label: "PRE D", dampLabel: "HI DMP" },
    { id: "VOCAL", name: "03 \xB7 Vocal Reverb", shortName: "VOCAL", category: "reverb", timeLabel: "REV T", param2Label: "PRE D", dampLabel: "HI DMP" },
    { id: "PLATE", name: "04 \xB7 Plate Reverb", shortName: "PLATE", category: "reverb", timeLabel: "REV T", param2Label: "PRE D", dampLabel: "HI DMP" },
    { id: "LIVE", name: "05 \xB7 Live Reverb", shortName: "LIVE", category: "reverb", timeLabel: "REV T", param2Label: "PRE D", dampLabel: "HI DMP" },
    { id: "SE_REV", name: "06 \xB7 SE Reverb", shortName: "SE REV", category: "reverb", timeLabel: "TIME", param2Label: "PRE D", dampLabel: "HI DMP" },
    { id: "GATE", name: "07 \xB7 Gate Reverb", shortName: "GATE RV", category: "reverb", timeLabel: "GATE", param2Label: "PRE D", dampLabel: "HI DMP" },
    // Delays (4)
    { id: "MONO_DELAY", name: "08 \xB7 Mono Delay", shortName: "MONO DL", category: "delay", timeLabel: "TIME", param2Label: "TONE", dampLabel: "F.BACK" },
    { id: "TWIN_DELAY", name: "09 \xB7 Twin Delay", shortName: "TWIN DL", category: "delay", timeLabel: "TIME L", param2Label: "TIME R", dampLabel: "F.BACK" },
    { id: "TRI_PARA", name: "10 \xB7 Tri Para Delay", shortName: "TRI PAR", category: "delay", timeLabel: "DL3a", param2Label: "DL3b/c", dampLabel: "F.BACK" },
    { id: "TRI_SERIES", name: "11 \xB7 Tri Series Delay", shortName: "TRI SER", category: "delay", timeLabel: "DL4a", param2Label: "DL4b/c", dampLabel: "F.BACK" },
    // Modulation & EQ (8)
    { id: "ENSEMBLE", name: "12 \xB7 Ensemble", shortName: "ENSEMBL", category: "mod", timeLabel: "RATE", param2Label: "DEPTH", dampLabel: "SPREAD" },
    { id: "CHORUS", name: "13 \xB7 Chorus", shortName: "CHORUS", category: "mod", timeLabel: "RATE", param2Label: "DEPTH", dampLabel: "F.BACK" },
    { id: "VIBRATO", name: "14 \xB7 Vibrato", shortName: "VIBRATO", category: "mod", timeLabel: "RATE", param2Label: "DEPTH", dampLabel: "TONE" },
    { id: "FLANGER", name: "15 \xB7 Flanger", shortName: "FLANGE", category: "mod", timeLabel: "RATE", param2Label: "RANGE", dampLabel: "COLOR" },
    { id: "PHASER", name: "16 \xB7 Phaser", shortName: "PHASER", category: "mod", timeLabel: "SPEED", param2Label: "DEPTH", dampLabel: "RES" },
    { id: "BI_PHASE", name: "17 \xB7 Bi Phase", shortName: "BIPHASE", category: "mod", timeLabel: "SPEED", param2Label: "DEPTH", dampLabel: "RES" },
    { id: "TREMOLO", name: "18 \xB7 Tremolo", shortName: "TREMOLO", category: "mod", timeLabel: "RATE", param2Label: "DEPTH", dampLabel: "SHAPE" },
    { id: "EQ", name: "19 \xB7 EQ (3-Band)", shortName: "EQ 3B", category: "eq", timeLabel: "LOW", param2Label: "MID", dampLabel: "HIGH" }
  ];
  var RV4_ALGORITHM_MAP = new Map(
    RV4_ALGORITHMS.map((a) => [a.id, a])
  );
  var RV4_ALGORITHM_GROUPS = [
    { label: "Reverbs (7)", items: RV4_ALGORITHMS.filter((a) => a.category === "reverb") },
    { label: "Delays (4)", items: RV4_ALGORITHMS.filter((a) => a.category === "delay") },
    { label: "Modulaci\xF3n y EQ (8)", items: RV4_ALGORITHMS.filter((a) => a.category === "mod" || a.category === "eq") }
  ];
  var RV4_ROUTING_OPTIONS = [
    { id: "series", label: "SERIE", diagram: "1\u21922\u21923\u21924" },
    { id: "parallel", label: "PARALELO", diagram: "1+2+3+4" },
    { id: "pair_par", label: "2\xD72 PAR", diagram: "(1\u21922)+(3\u21924)" },
    { id: "mix_12_34", label: "MIX", diagram: "1\u2192(2+3)\u21924" }
  ];
  function createOffSection() {
    return {
      algorithm: "OFF",
      bypassed: true,
      time: 0.45,
      param2: 0.2,
      hiDamp: 0.45,
      lpf: 0.78,
      hpf: 0.08,
      width: 0.75,
      mix: 0.35,
      level: 0.8
    };
  }
  function makeSec(algorithm, overrides = {}) {
    return {
      ...createOffSection(),
      algorithm,
      bypassed: algorithm === "OFF",
      ...overrides
    };
  }
  function makeSingleBankPreset(num, id, name, code, alg, masterMix, params) {
    const s2Params = { ...params, bypassed: true, time: Math.min(1, (params.time ?? 0.45) + 0.08) };
    const s3Params = { ...params, bypassed: true, time: Math.max(0.05, (params.time ?? 0.45) - 0.1) };
    const s4Params = { ...params, bypassed: true, mix: Math.min(1, (params.mix ?? 0.4) + 0.12) };
    return {
      id,
      num,
      name,
      structure: `${code}/${code}/${code}/${code}`,
      remarks: "Section 1: for direct connection, Section 2-4: for mixing device",
      routing: "parallel",
      masterMix,
      sections: [
        makeSec(alg, { ...params, bypassed: false }),
        makeSec(alg, s2Params),
        makeSec(alg, s3Params),
        makeSec(alg, s4Params)
      ]
    };
  }
  var RV4_FACTORY_PROGRAMS = [
    {
      id: "init",
      num: "INIT",
      name: "INIT BYPASS",
      structure: "OFF/OFF/OFF/OFF",
      remarks: "Bypass inicial (4 secciones apagadas)",
      routing: "series",
      masterMix: 1,
      sections: [createOffSection(), createOffSection(), createOffSection(), createOffSection()]
    },
    // --- P00–P18: Single-algorithm presets (Sec 1 active for direct connection, Sec 2–4 loaded & bypassed) ---
    makeSingleBankPreset("P00", "p00-hall-reverb", "Hall Reverb", "RV1", "HALL", 0.88, {
      time: 0.72,
      param2: 0.24,
      hiDamp: 0.42,
      lpf: 0.74,
      hpf: 0.16,
      width: 0.96,
      mix: 0.44,
      level: 0.86
    }),
    makeSingleBankPreset("P01", "p01-vocal-reverb", "Vocal Reverb", "RV2", "VOCAL", 0.88, {
      time: 0.58,
      param2: 0.22,
      hiDamp: 0.44,
      lpf: 0.7,
      hpf: 0.18,
      width: 0.92,
      mix: 0.42,
      level: 0.86
    }),
    makeSingleBankPreset("P02", "p02-room-reverb", "Room Reverb", "RV3", "ROOM", 0.88, {
      time: 0.32,
      param2: 0.08,
      hiDamp: 0.54,
      lpf: 0.76,
      hpf: 0.12,
      width: 0.74,
      mix: 0.35,
      level: 0.9
    }),
    makeSingleBankPreset("P03", "p03-plate-reverb", "Plate Reverb", "RV4", "PLATE", 0.88, {
      time: 0.52,
      param2: 0.16,
      hiDamp: 0.46,
      lpf: 0.74,
      hpf: 0.15,
      width: 0.9,
      mix: 0.4,
      level: 0.88
    }),
    makeSingleBankPreset("P04", "p04-live-reverb", "Live Reverb", "RV5", "LIVE", 0.88, {
      time: 0.64,
      param2: 0.18,
      hiDamp: 0.38,
      lpf: 0.72,
      hpf: 0.14,
      width: 0.95,
      mix: 0.42,
      level: 0.86
    }),
    makeSingleBankPreset("P05", "p05-se-reverb", "SE Reverb", "RV6", "SE_REV", 0.88, {
      time: 0.7,
      param2: 0.28,
      hiDamp: 0.3,
      lpf: 0.78,
      hpf: 0.18,
      width: 0.98,
      mix: 0.48,
      level: 0.85
    }),
    makeSingleBankPreset("P06", "p06-gate-reverb", "Gate Reverb", "RV7", "GATE", 0.88, {
      time: 0.34,
      param2: 0.08,
      hiDamp: 0.26,
      lpf: 0.8,
      hpf: 0.18,
      width: 0.94,
      mix: 0.48,
      level: 0.9
    }),
    makeSingleBankPreset("P07", "p07-twin-delay", "Twin Delay", "DL1", "TWIN_DELAY", 0.9, {
      time: 0.36,
      param2: 0.52,
      hiDamp: 0.44,
      lpf: 0.68,
      hpf: 0.14,
      width: 0.96,
      mix: 0.42,
      level: 0.88
    }),
    makeSingleBankPreset("P08", "p08-mono-delay", "Mono Delay", "DL2", "MONO_DELAY", 0.9, {
      time: 0.38,
      param2: 0.58,
      hiDamp: 0.5,
      lpf: 0.66,
      hpf: 0.14,
      width: 0.5,
      mix: 0.42,
      level: 0.88
    }),
    makeSingleBankPreset("P09", "p09-3-para-delay", "3 Para Delay", "DL3", "TRI_PARA", 0.9, {
      time: 0.28,
      param2: 0.56,
      hiDamp: 0.45,
      lpf: 0.68,
      hpf: 0.14,
      width: 1,
      mix: 0.44,
      level: 0.88
    }),
    makeSingleBankPreset("P10", "p10-3-seri-delay", "3 Seri Delay", "DL4", "TRI_SERIES", 0.9, {
      time: 0.26,
      param2: 0.52,
      hiDamp: 0.42,
      lpf: 0.64,
      hpf: 0.15,
      width: 0.94,
      mix: 0.45,
      level: 0.88
    }),
    makeSingleBankPreset("P11", "p11-ensemble", "Ensemble", "ENS", "ENSEMBLE", 0.92, {
      time: 0.32,
      param2: 0.64,
      hiDamp: 0.62,
      lpf: 0.86,
      hpf: 0.08,
      width: 1,
      mix: 0.54,
      level: 0.88
    }),
    makeSingleBankPreset("P12", "p12-chorus", "Chorus", "CHO", "CHORUS", 0.92, {
      time: 0.28,
      param2: 0.58,
      hiDamp: 0.32,
      lpf: 0.84,
      hpf: 0.08,
      width: 0.95,
      mix: 0.5,
      level: 0.88
    }),
    makeSingleBankPreset("P13", "p13-vibrato", "Vibrato", "VIB", "VIBRATO", 0.92, {
      time: 0.58,
      param2: 0.52,
      hiDamp: 0.58,
      lpf: 0.82,
      hpf: 0.08,
      width: 0.72,
      mix: 0.82,
      level: 0.88
    }),
    makeSingleBankPreset("P14", "p14-flanger", "Flanger", "FLN", "FLANGER", 0.92, {
      time: 0.22,
      param2: 0.68,
      hiDamp: 0.58,
      lpf: 0.86,
      hpf: 0.08,
      width: 0.92,
      mix: 0.58,
      level: 0.88
    }),
    makeSingleBankPreset("P15", "p15-phaser-1", "Phaser 1", "PH1", "PHASER", 0.92, {
      time: 0.26,
      param2: 0.72,
      hiDamp: 0.54,
      lpf: 0.86,
      hpf: 0.08,
      width: 0.94,
      mix: 0.58,
      level: 0.88
    }),
    makeSingleBankPreset("P16", "p16-phaser-2", "Phaser 2", "PH2", "BI_PHASE", 0.92, {
      time: 0.28,
      param2: 0.76,
      hiDamp: 0.62,
      lpf: 0.86,
      hpf: 0.08,
      width: 1,
      mix: 0.62,
      level: 0.88
    }),
    makeSingleBankPreset("P17", "p17-tremolo", "Tremolo", "TRM", "TREMOLO", 0.92, {
      time: 0.48,
      param2: 0.68,
      hiDamp: 0.4,
      lpf: 0.88,
      hpf: 0.06,
      width: 0.85,
      mix: 0.85,
      level: 0.9
    }),
    makeSingleBankPreset("P18", "p18-equalizer", "Equalizer", "EQ", "EQ", 1, {
      time: 0.54,
      param2: 0.52,
      hiDamp: 0.58,
      lpf: 0.96,
      hpf: 0.03,
      width: 0.8,
      mix: 1,
      level: 0.88
    }),
    // --- P19–P25: Multi-effect 4-series presets ---
    {
      id: "p19-key-multi-1",
      num: "P19",
      name: "Key Multi 1",
      structure: "EQ\u2192DL3\u2192CHO\u2192RV1",
      remarks: "4-series connection for keyboard sounds",
      routing: "series",
      masterMix: 0.9,
      sections: [
        makeSec("EQ", { time: 0.55, param2: 0.48, hiDamp: 0.6, lpf: 0.92, hpf: 0.06, width: 0.85, mix: 1, level: 0.88 }),
        makeSec("TRI_PARA", { time: 0.26, param2: 0.42, hiDamp: 0.34, lpf: 0.72, hpf: 0.14, width: 0.94, mix: 0.28, level: 0.86 }),
        makeSec("CHORUS", { time: 0.28, param2: 0.52, hiDamp: 0.28, lpf: 0.84, hpf: 0.08, width: 0.96, mix: 0.42, level: 0.86 }),
        makeSec("HALL", { time: 0.62, param2: 0.22, hiDamp: 0.44, lpf: 0.72, hpf: 0.16, width: 0.95, mix: 0.36, level: 0.86 })
      ]
    },
    {
      id: "p20-key-multi-2",
      num: "P20",
      name: "Key Multi 2",
      structure: "PH1\u2192EQ\u2192CHO\u2192RV1",
      remarks: "4-series connection for keyboard sounds",
      routing: "series",
      masterMix: 0.9,
      sections: [
        makeSec("PHASER", { time: 0.24, param2: 0.66, hiDamp: 0.5, lpf: 0.86, hpf: 0.08, width: 0.9, mix: 0.44, level: 0.86 }),
        makeSec("EQ", { time: 0.54, param2: 0.56, hiDamp: 0.62, lpf: 0.92, hpf: 0.06, width: 0.85, mix: 1, level: 0.88 }),
        makeSec("CHORUS", { time: 0.26, param2: 0.5, hiDamp: 0.24, lpf: 0.84, hpf: 0.08, width: 0.96, mix: 0.38, level: 0.86 }),
        makeSec("HALL", { time: 0.64, param2: 0.24, hiDamp: 0.42, lpf: 0.72, hpf: 0.16, width: 0.96, mix: 0.36, level: 0.86 })
      ]
    },
    {
      id: "p21-suitcase-1",
      num: "P21",
      name: "Suitcase 1",
      structure: "EQ\u2192CHO\u2192TRM\u2192RV1",
      remarks: "4-series connection for electric piano sounds",
      routing: "series",
      masterMix: 0.9,
      sections: [
        makeSec("EQ", { time: 0.58, param2: 0.44, hiDamp: 0.62, lpf: 0.9, hpf: 0.06, width: 0.85, mix: 1, level: 0.88 }),
        makeSec("CHORUS", { time: 0.24, param2: 0.54, hiDamp: 0.25, lpf: 0.82, hpf: 0.08, width: 0.94, mix: 0.4, level: 0.86 }),
        makeSec("TREMOLO", { time: 0.46, param2: 0.66, hiDamp: 0.32, lpf: 0.86, hpf: 0.06, width: 0.98, mix: 0.72, level: 0.9 }),
        makeSec("HALL", { time: 0.48, param2: 0.18, hiDamp: 0.48, lpf: 0.7, hpf: 0.16, width: 0.92, mix: 0.28, level: 0.86 })
      ]
    },
    {
      id: "p22-suitcase-2",
      num: "P22",
      name: "Suitcase 2",
      structure: "EQ\u2192PH2\u2192TRM\u2192RV1",
      remarks: "4-series connection for electric piano sounds",
      routing: "series",
      masterMix: 0.9,
      sections: [
        makeSec("EQ", { time: 0.58, param2: 0.46, hiDamp: 0.6, lpf: 0.9, hpf: 0.06, width: 0.85, mix: 1, level: 0.88 }),
        makeSec("BI_PHASE", { time: 0.22, param2: 0.72, hiDamp: 0.58, lpf: 0.84, hpf: 0.08, width: 0.98, mix: 0.48, level: 0.86 }),
        makeSec("TREMOLO", { time: 0.44, param2: 0.62, hiDamp: 0.3, lpf: 0.86, hpf: 0.06, width: 0.98, mix: 0.68, level: 0.9 }),
        makeSec("HALL", { time: 0.5, param2: 0.18, hiDamp: 0.46, lpf: 0.72, hpf: 0.16, width: 0.94, mix: 0.3, level: 0.86 })
      ]
    },
    {
      id: "p23-vocal-multi",
      num: "P23",
      name: "Vocal Multi",
      structure: "EQ\u2192DL3\u2192CHO\u2192RV3",
      remarks: "4-series connection for vocals",
      routing: "series",
      masterMix: 0.88,
      sections: [
        makeSec("EQ", { time: 0.46, param2: 0.56, hiDamp: 0.64, lpf: 0.92, hpf: 0.16, width: 0.75, mix: 1, level: 0.88 }),
        makeSec("TRI_PARA", { time: 0.24, param2: 0.38, hiDamp: 0.28, lpf: 0.7, hpf: 0.18, width: 0.88, mix: 0.24, level: 0.85 }),
        makeSec("CHORUS", { time: 0.22, param2: 0.36, hiDamp: 0.22, lpf: 0.82, hpf: 0.14, width: 0.86, mix: 0.26, level: 0.86 }),
        makeSec("ROOM", { time: 0.42, param2: 0.16, hiDamp: 0.48, lpf: 0.74, hpf: 0.18, width: 0.9, mix: 0.36, level: 0.86 })
      ]
    },
    {
      id: "p24-gate-and-reverb",
      num: "P24",
      name: "Gate & Reverb",
      structure: "CHO\u2192RV7\u2192CHO\u2192RV2",
      remarks: "Gate reverb with chorus and room reverb",
      routing: "series",
      masterMix: 0.88,
      sections: [
        makeSec("CHORUS", { time: 0.26, param2: 0.46, hiDamp: 0.28, lpf: 0.82, hpf: 0.1, width: 0.9, mix: 0.36, level: 0.85 }),
        makeSec("GATE", { time: 0.32, param2: 0.06, hiDamp: 0.28, lpf: 0.78, hpf: 0.16, width: 0.92, mix: 0.42, level: 0.86 }),
        makeSec("CHORUS", { time: 0.34, param2: 0.42, hiDamp: 0.22, lpf: 0.82, hpf: 0.1, width: 0.94, mix: 0.32, level: 0.84 }),
        makeSec("VOCAL", { time: 0.46, param2: 0.18, hiDamp: 0.46, lpf: 0.72, hpf: 0.18, width: 0.92, mix: 0.34, level: 0.84 })
      ]
    },
    {
      id: "p25-ambience",
      num: "P25",
      name: "Ambience",
      structure: "DL3\u2192DL3\u2192DL3\u2192DL3",
      remarks: "4 series short delay effects",
      routing: "series",
      masterMix: 0.86,
      sections: [
        makeSec("TRI_PARA", { time: 0.04, param2: 0.14, hiDamp: 0.18, lpf: 0.76, hpf: 0.14, width: 0.92, mix: 0.3, level: 0.86 }),
        makeSec("TRI_PARA", { time: 0.06, param2: 0.18, hiDamp: 0.2, lpf: 0.72, hpf: 0.16, width: 0.95, mix: 0.28, level: 0.85 }),
        makeSec("TRI_PARA", { time: 0.08, param2: 0.2, hiDamp: 0.22, lpf: 0.68, hpf: 0.18, width: 0.98, mix: 0.26, level: 0.84 }),
        makeSec("TRI_PARA", { time: 0.1, param2: 0.24, hiDamp: 0.24, lpf: 0.64, hpf: 0.2, width: 1, mix: 0.24, level: 0.84 })
      ]
    },
    // --- P26–P31: SEND/RETURN mixer bus chains ---
    {
      id: "p26-1-bus-reverb-1",
      num: "P26",
      name: "1 Bus Reverb 1",
      structure: "CHO\u2192DL3\u2192RV3\u2192DL3",
      remarks: "for use with SEND/RETURN terminal of mixer",
      routing: "series",
      masterMix: 0.9,
      sections: [
        makeSec("CHORUS", { time: 0.26, param2: 0.48, hiDamp: 0.26, lpf: 0.82, hpf: 0.1, width: 0.94, mix: 0.38, level: 0.85 }),
        makeSec("TRI_PARA", { time: 0.2, param2: 0.36, hiDamp: 0.3, lpf: 0.7, hpf: 0.14, width: 0.96, mix: 0.3, level: 0.84 }),
        makeSec("ROOM", { time: 0.48, param2: 0.14, hiDamp: 0.5, lpf: 0.72, hpf: 0.16, width: 0.92, mix: 0.44, level: 0.85 }),
        makeSec("TRI_PARA", { time: 0.32, param2: 0.44, hiDamp: 0.32, lpf: 0.64, hpf: 0.18, width: 0.98, mix: 0.26, level: 0.84 })
      ]
    },
    {
      id: "p27-1-bus-reverb-2",
      num: "P27",
      name: "1 Bus Reverb 2",
      structure: "CHO\u2192RV3\u2192DL1\u2192EQ",
      remarks: "for use with SEND/RETURN terminal of mixer",
      routing: "series",
      masterMix: 0.9,
      sections: [
        makeSec("CHORUS", { time: 0.28, param2: 0.5, hiDamp: 0.28, lpf: 0.82, hpf: 0.1, width: 0.94, mix: 0.38, level: 0.85 }),
        makeSec("ROOM", { time: 0.44, param2: 0.12, hiDamp: 0.48, lpf: 0.74, hpf: 0.16, width: 0.9, mix: 0.42, level: 0.85 }),
        makeSec("TWIN_DELAY", { time: 0.28, param2: 0.42, hiDamp: 0.36, lpf: 0.66, hpf: 0.16, width: 0.96, mix: 0.3, level: 0.84 }),
        makeSec("EQ", { time: 0.44, param2: 0.54, hiDamp: 0.6, lpf: 0.9, hpf: 0.12, width: 0.9, mix: 1, level: 0.86 })
      ]
    },
    {
      id: "p28-1-bus-reverb-3",
      num: "P28",
      name: "1 Bus Reverb 3",
      structure: "CHO\u2192EQ\u2192RV4\u2192DL3",
      remarks: "for use with SEND/RETURN terminal of mixer",
      routing: "series",
      masterMix: 0.9,
      sections: [
        makeSec("CHORUS", { time: 0.24, param2: 0.44, hiDamp: 0.24, lpf: 0.84, hpf: 0.1, width: 0.92, mix: 0.36, level: 0.85 }),
        makeSec("EQ", { time: 0.46, param2: 0.58, hiDamp: 0.62, lpf: 0.92, hpf: 0.12, width: 0.86, mix: 1, level: 0.86 }),
        makeSec("PLATE", { time: 0.56, param2: 0.18, hiDamp: 0.42, lpf: 0.74, hpf: 0.16, width: 0.94, mix: 0.42, level: 0.85 }),
        makeSec("TRI_PARA", { time: 0.3, param2: 0.42, hiDamp: 0.3, lpf: 0.64, hpf: 0.18, width: 0.98, mix: 0.26, level: 0.84 })
      ]
    },
    {
      id: "p29-1-bus-reverb-4",
      num: "P29",
      name: "1 Bus Reverb 4",
      structure: "CHO\u2192EQ\u2192RV3\u2192DL3",
      remarks: "for use with SEND/RETURN terminal of mixer",
      routing: "series",
      masterMix: 0.9,
      sections: [
        makeSec("CHORUS", { time: 0.26, param2: 0.46, hiDamp: 0.26, lpf: 0.82, hpf: 0.1, width: 0.92, mix: 0.36, level: 0.85 }),
        makeSec("EQ", { time: 0.5, param2: 0.52, hiDamp: 0.56, lpf: 0.9, hpf: 0.12, width: 0.86, mix: 1, level: 0.86 }),
        makeSec("ROOM", { time: 0.42, param2: 0.12, hiDamp: 0.5, lpf: 0.72, hpf: 0.16, width: 0.92, mix: 0.42, level: 0.85 }),
        makeSec("TRI_PARA", { time: 0.26, param2: 0.38, hiDamp: 0.28, lpf: 0.66, hpf: 0.18, width: 0.96, mix: 0.26, level: 0.84 })
      ]
    },
    {
      id: "p30-1-bus-reverb-5",
      num: "P30",
      name: "1 Bus Reverb 5",
      structure: "EQ\u2192CHO\u2192RV1\u2192TRM",
      remarks: "for use with SEND/RETURN terminal of mixer",
      routing: "series",
      masterMix: 0.9,
      sections: [
        makeSec("EQ", { time: 0.48, param2: 0.56, hiDamp: 0.58, lpf: 0.9, hpf: 0.1, width: 0.85, mix: 1, level: 0.86 }),
        makeSec("CHORUS", { time: 0.26, param2: 0.5, hiDamp: 0.26, lpf: 0.82, hpf: 0.1, width: 0.94, mix: 0.38, level: 0.85 }),
        makeSec("HALL", { time: 0.62, param2: 0.22, hiDamp: 0.42, lpf: 0.72, hpf: 0.16, width: 0.96, mix: 0.42, level: 0.84 }),
        makeSec("TREMOLO", { time: 0.38, param2: 0.52, hiDamp: 0.28, lpf: 0.86, hpf: 0.08, width: 0.96, mix: 0.52, level: 0.86 })
      ]
    },
    {
      id: "p31-spacy-room",
      num: "P31",
      name: "Spacy Room",
      structure: "CHO\u2192TRM\u2192DL3\u2192RV1",
      remarks: "for use with SEND/RETURN terminal of mixer",
      routing: "series",
      masterMix: 0.9,
      sections: [
        makeSec("CHORUS", { time: 0.24, param2: 0.56, hiDamp: 0.32, lpf: 0.82, hpf: 0.1, width: 0.96, mix: 0.44, level: 0.85 }),
        makeSec("TREMOLO", { time: 0.34, param2: 0.58, hiDamp: 0.25, lpf: 0.84, hpf: 0.08, width: 0.98, mix: 0.58, level: 0.86 }),
        makeSec("TRI_PARA", { time: 0.34, param2: 0.48, hiDamp: 0.36, lpf: 0.66, hpf: 0.16, width: 1, mix: 0.36, level: 0.84 }),
        makeSec("HALL", { time: 0.76, param2: 0.28, hiDamp: 0.38, lpf: 0.7, hpf: 0.18, width: 1, mix: 0.46, level: 0.84 })
      ]
    },
    // --- P32–P35: Early reflections, 6-band EQ, heavy-flanged drum ---
    {
      id: "p32-early-ref-1",
      num: "P32",
      name: "Early Ref. 1",
      structure: "DL3\u2192DL3\u2192DL3\u2192DL3",
      remarks: "4 series Tri-Para delay effects",
      routing: "series",
      masterMix: 0.88,
      sections: [
        makeSec("TRI_PARA", { time: 0.03, param2: 0.12, hiDamp: 0.2, lpf: 0.78, hpf: 0.12, width: 0.92, mix: 0.34, level: 0.86 }),
        makeSec("TRI_PARA", { time: 0.05, param2: 0.18, hiDamp: 0.22, lpf: 0.74, hpf: 0.14, width: 0.96, mix: 0.32, level: 0.85 }),
        makeSec("TRI_PARA", { time: 0.07, param2: 0.22, hiDamp: 0.25, lpf: 0.68, hpf: 0.16, width: 0.98, mix: 0.3, level: 0.84 }),
        makeSec("TRI_PARA", { time: 0.11, param2: 0.26, hiDamp: 0.28, lpf: 0.62, hpf: 0.18, width: 1, mix: 0.28, level: 0.84 })
      ]
    },
    {
      id: "p33-early-ref-2",
      num: "P33",
      name: "Early Ref. 2",
      structure: "DL3\u2192DL3\u2192DL3\u2192DL3",
      remarks: "4 series Tri-Para delay effects",
      routing: "series",
      masterMix: 0.88,
      sections: [
        makeSec("TRI_PARA", { time: 0.06, param2: 0.2, hiDamp: 0.26, lpf: 0.76, hpf: 0.14, width: 0.94, mix: 0.34, level: 0.86 }),
        makeSec("TRI_PARA", { time: 0.12, param2: 0.28, hiDamp: 0.3, lpf: 0.7, hpf: 0.16, width: 0.98, mix: 0.32, level: 0.85 }),
        makeSec("TRI_PARA", { time: 0.18, param2: 0.32, hiDamp: 0.32, lpf: 0.64, hpf: 0.18, width: 1, mix: 0.3, level: 0.84 }),
        makeSec("TRI_PARA", { time: 0.24, param2: 0.36, hiDamp: 0.34, lpf: 0.58, hpf: 0.2, width: 1, mix: 0.28, level: 0.84 })
      ]
    },
    {
      id: "p34-6-band-eq",
      num: "P34",
      name: "6 Band EQ",
      structure: "EQ\u2192EQ\u2192EQ\u2192EQ",
      remarks: "3band EQ + 3 types of EQ (each has different MID point setting)",
      routing: "series",
      masterMix: 1,
      sections: [
        makeSec("EQ", { time: 0.56, param2: 0.44, hiDamp: 0.58, lpf: 0.96, hpf: 0.03, width: 0.82, mix: 1, level: 0.88 }),
        makeSec("EQ", { time: 0.5, param2: 0.56, hiDamp: 0.5, lpf: 0.96, hpf: 0.03, width: 0.82, mix: 1, level: 0.88 }),
        makeSec("EQ", { time: 0.5, param2: 0.46, hiDamp: 0.52, lpf: 0.96, hpf: 0.03, width: 0.82, mix: 1, level: 0.88 }),
        makeSec("EQ", { time: 0.52, param2: 0.54, hiDamp: 0.56, lpf: 0.96, hpf: 0.03, width: 0.82, mix: 1, level: 0.88 })
      ]
    },
    {
      id: "p35-resonant-drum",
      num: "P35",
      name: "Resonant Drum",
      structure: "DL3\u2192FLN\u2192RV1\u2192EQ",
      remarks: "Heavy-flanged effects",
      routing: "series",
      masterMix: 0.9,
      sections: [
        makeSec("TRI_PARA", { time: 0.14, param2: 0.34, hiDamp: 0.36, lpf: 0.72, hpf: 0.16, width: 0.94, mix: 0.34, level: 0.86 }),
        makeSec("FLANGER", { time: 0.2, param2: 0.86, hiDamp: 0.78, lpf: 0.86, hpf: 0.1, width: 0.96, mix: 0.68, level: 0.86 }),
        makeSec("HALL", { time: 0.48, param2: 0.14, hiDamp: 0.34, lpf: 0.74, hpf: 0.18, width: 0.94, mix: 0.34, level: 0.85 }),
        makeSec("EQ", { time: 0.56, param2: 0.42, hiDamp: 0.62, lpf: 0.9, hpf: 0.12, width: 0.9, mix: 1, level: 0.88 })
      ]
    },
    // --- P36–P39: Guitar presets ---
    {
      id: "p36-dist-guitar-1",
      num: "P36",
      name: "for Dist. Guitar 1",
      structure: "EQ\u2192DL3\u2192DL2\u2192RV3",
      remarks: "for distorted electric guitar sound (good for riff play)",
      routing: "series",
      masterMix: 0.9,
      sections: [
        makeSec("EQ", { time: 0.56, param2: 0.42, hiDamp: 0.58, lpf: 0.82, hpf: 0.14, width: 0.76, mix: 1, level: 0.88 }),
        makeSec("TRI_PARA", { time: 0.12, param2: 0.28, hiDamp: 0.26, lpf: 0.68, hpf: 0.16, width: 0.9, mix: 0.24, level: 0.86 }),
        makeSec("MONO_DELAY", { time: 0.18, param2: 0.48, hiDamp: 0.28, lpf: 0.62, hpf: 0.18, width: 0.65, mix: 0.26, level: 0.86 }),
        makeSec("ROOM", { time: 0.3, param2: 0.08, hiDamp: 0.56, lpf: 0.7, hpf: 0.18, width: 0.86, mix: 0.28, level: 0.86 })
      ]
    },
    {
      id: "p37-dist-guitar-2",
      num: "P37",
      name: "for Dist. Guitar 2",
      structure: "EQ\u2192FLN\u2192DL1\u2192RV4",
      remarks: "for distorted electric guitar sound (good for solo play)",
      routing: "series",
      masterMix: 0.9,
      sections: [
        makeSec("EQ", { time: 0.52, param2: 0.6, hiDamp: 0.62, lpf: 0.84, hpf: 0.14, width: 0.82, mix: 1, level: 0.88 }),
        makeSec("FLANGER", { time: 0.22, param2: 0.56, hiDamp: 0.44, lpf: 0.8, hpf: 0.1, width: 0.92, mix: 0.38, level: 0.86 }),
        makeSec("TWIN_DELAY", { time: 0.34, param2: 0.48, hiDamp: 0.46, lpf: 0.62, hpf: 0.16, width: 0.96, mix: 0.36, level: 0.86 }),
        makeSec("PLATE", { time: 0.56, param2: 0.2, hiDamp: 0.44, lpf: 0.7, hpf: 0.16, width: 0.92, mix: 0.34, level: 0.86 })
      ]
    },
    {
      id: "p38-guitar-multi",
      num: "P38",
      name: "Guitar Multi",
      structure: "EQ\u2192ENS\u2192DL1\u2192RV4",
      remarks: "for clear electric guitar sound",
      routing: "series",
      masterMix: 0.9,
      sections: [
        makeSec("EQ", { time: 0.52, param2: 0.46, hiDamp: 0.64, lpf: 0.9, hpf: 0.12, width: 0.86, mix: 1, level: 0.88 }),
        makeSec("ENSEMBLE", { time: 0.3, param2: 0.56, hiDamp: 0.58, lpf: 0.84, hpf: 0.1, width: 0.98, mix: 0.46, level: 0.86 }),
        makeSec("TWIN_DELAY", { time: 0.3, param2: 0.44, hiDamp: 0.4, lpf: 0.68, hpf: 0.16, width: 0.96, mix: 0.34, level: 0.86 }),
        makeSec("PLATE", { time: 0.52, param2: 0.18, hiDamp: 0.46, lpf: 0.74, hpf: 0.16, width: 0.92, mix: 0.32, level: 0.86 })
      ]
    },
    {
      id: "p39-cutting-guitar",
      num: "P39",
      name: "Cutting Guitar",
      structure: "EQ\u2192PH1\u2192DL2\u2192RV2",
      remarks: "for clear electric guitar sound (chord-cutting)",
      routing: "series",
      masterMix: 0.9,
      sections: [
        makeSec("EQ", { time: 0.48, param2: 0.56, hiDamp: 0.66, lpf: 0.92, hpf: 0.16, width: 0.82, mix: 1, level: 0.88 }),
        makeSec("PHASER", { time: 0.36, param2: 0.68, hiDamp: 0.52, lpf: 0.86, hpf: 0.1, width: 0.92, mix: 0.48, level: 0.86 }),
        makeSec("MONO_DELAY", { time: 0.16, param2: 0.58, hiDamp: 0.34, lpf: 0.7, hpf: 0.18, width: 0.65, mix: 0.28, level: 0.86 }),
        makeSec("VOCAL", { time: 0.34, param2: 0.1, hiDamp: 0.5, lpf: 0.74, hpf: 0.18, width: 0.88, mix: 0.26, level: 0.86 })
      ]
    },
    // --- P40–P42: Clock, Sequence Delay, Simulated Gate ---
    {
      id: "p40-clock-delay",
      num: "P40",
      name: "Clock Delay",
      structure: "DL2/DL2/DL2/RV1",
      remarks: "The delay time will be automatically set according to MIDI CLOCK time",
      routing: "parallel",
      masterMix: 0.9,
      sections: [
        makeSec("MONO_DELAY", { time: 0.22, param2: 0.56, hiDamp: 0.46, lpf: 0.68, hpf: 0.14, width: 0.6, mix: 0.42, level: 0.86 }),
        makeSec("MONO_DELAY", { bypassed: true, time: 0.34, param2: 0.54, hiDamp: 0.44, lpf: 0.66, hpf: 0.14, width: 0.6, mix: 0.4, level: 0.84 }),
        makeSec("MONO_DELAY", { bypassed: true, time: 0.46, param2: 0.52, hiDamp: 0.42, lpf: 0.64, hpf: 0.14, width: 0.6, mix: 0.38, level: 0.84 }),
        makeSec("HALL", { time: 0.54, param2: 0.2, hiDamp: 0.44, lpf: 0.72, hpf: 0.16, width: 0.94, mix: 0.32, level: 0.84 })
      ]
    },
    {
      id: "p41-seq-delay",
      num: "P41",
      name: "Seq. Delay",
      structure: "DL3\u2192DL2\u2192DL2\u2192RV2",
      remarks: "Combination of delay effects (Sounds like sequence riff)",
      routing: "series",
      masterMix: 0.9,
      sections: [
        makeSec("TRI_PARA", { time: 0.24, param2: 0.44, hiDamp: 0.42, lpf: 0.7, hpf: 0.16, width: 0.96, mix: 0.38, level: 0.84 }),
        makeSec("MONO_DELAY", { time: 0.18, param2: 0.56, hiDamp: 0.44, lpf: 0.66, hpf: 0.16, width: 0.5, mix: 0.36, level: 0.84 }),
        makeSec("MONO_DELAY", { time: 0.28, param2: 0.52, hiDamp: 0.38, lpf: 0.62, hpf: 0.18, width: 0.75, mix: 0.32, level: 0.84 }),
        makeSec("VOCAL", { time: 0.4, param2: 0.14, hiDamp: 0.46, lpf: 0.72, hpf: 0.18, width: 0.92, mix: 0.28, level: 0.84 })
      ]
    },
    {
      id: "p42-the-gate",
      num: "P42",
      name: "The Gate",
      structure: "DL2\u2192RV7\u2192DL1\u2192EQ",
      remarks: "Gate reverb effect simulated with 4-series effect combination",
      routing: "series",
      masterMix: 0.9,
      sections: [
        makeSec("MONO_DELAY", { time: 0.08, param2: 0.64, hiDamp: 0.22, lpf: 0.76, hpf: 0.14, width: 0.7, mix: 0.3, level: 0.86 }),
        makeSec("GATE", { time: 0.38, param2: 0.06, hiDamp: 0.24, lpf: 0.8, hpf: 0.16, width: 0.96, mix: 0.56, level: 0.86 }),
        makeSec("TWIN_DELAY", { time: 0.14, param2: 0.22, hiDamp: 0.3, lpf: 0.7, hpf: 0.16, width: 0.98, mix: 0.3, level: 0.84 }),
        makeSec("EQ", { time: 0.56, param2: 0.48, hiDamp: 0.62, lpf: 0.9, hpf: 0.12, width: 0.9, mix: 1, level: 0.88 })
      ]
    },
    // --- P43–P49: Dual stereo pair presets (pair_par: (1→2)+(3→4)) ---
    {
      id: "p43-gate-gate",
      num: "P43",
      name: "Gate / Gate",
      structure: "RV7\u2192DL1/RV7\u2192DL1",
      remarks: "2 sorts of Gate reverb (Good for stereo mixing)",
      routing: "pair_par",
      masterMix: 0.9,
      sections: [
        makeSec("GATE", { time: 0.28, param2: 0.06, hiDamp: 0.28, lpf: 0.8, hpf: 0.16, width: 0.9, mix: 0.48, level: 0.86 }),
        makeSec("TWIN_DELAY", { time: 0.16, param2: 0.24, hiDamp: 0.32, lpf: 0.7, hpf: 0.16, width: 0.96, mix: 0.3, level: 0.84 }),
        makeSec("GATE", { time: 0.48, param2: 0.12, hiDamp: 0.22, lpf: 0.76, hpf: 0.18, width: 0.96, mix: 0.5, level: 0.84 }),
        makeSec("TWIN_DELAY", { time: 0.24, param2: 0.34, hiDamp: 0.34, lpf: 0.66, hpf: 0.18, width: 0.98, mix: 0.32, level: 0.84 })
      ]
    },
    {
      id: "p44-combination-1",
      num: "P44",
      name: "Combination 1",
      structure: "DL2\u2192RV4/DL2\u2192RV4",
      remarks: "2 sorts of reverb (Good for stereo mixing)",
      routing: "pair_par",
      masterMix: 0.9,
      sections: [
        makeSec("MONO_DELAY", { time: 0.16, param2: 0.6, hiDamp: 0.3, lpf: 0.72, hpf: 0.14, width: 0.6, mix: 0.3, level: 0.86 }),
        makeSec("PLATE", { time: 0.42, param2: 0.12, hiDamp: 0.48, lpf: 0.76, hpf: 0.14, width: 0.9, mix: 0.42, level: 0.86 }),
        makeSec("MONO_DELAY", { time: 0.28, param2: 0.54, hiDamp: 0.36, lpf: 0.66, hpf: 0.16, width: 0.6, mix: 0.34, level: 0.84 }),
        makeSec("PLATE", { time: 0.66, param2: 0.24, hiDamp: 0.4, lpf: 0.7, hpf: 0.18, width: 0.96, mix: 0.46, level: 0.84 })
      ]
    },
    {
      id: "p45-combination-2",
      num: "P45",
      name: "Combination 2",
      structure: "DL1\u2192RV1/DL3\u2192RV4",
      remarks: "2 sorts of delay/reverb",
      routing: "pair_par",
      masterMix: 0.9,
      sections: [
        makeSec("TWIN_DELAY", { time: 0.32, param2: 0.46, hiDamp: 0.42, lpf: 0.68, hpf: 0.14, width: 0.96, mix: 0.38, level: 0.85 }),
        makeSec("HALL", { time: 0.66, param2: 0.24, hiDamp: 0.4, lpf: 0.72, hpf: 0.16, width: 0.96, mix: 0.42, level: 0.84 }),
        makeSec("TRI_PARA", { time: 0.24, param2: 0.44, hiDamp: 0.38, lpf: 0.7, hpf: 0.16, width: 0.98, mix: 0.38, level: 0.84 }),
        makeSec("PLATE", { time: 0.5, param2: 0.16, hiDamp: 0.46, lpf: 0.74, hpf: 0.16, width: 0.92, mix: 0.4, level: 0.84 })
      ]
    },
    {
      id: "p46-combination-3",
      num: "P46",
      name: "Combination 3",
      structure: "CHO\u2192RV5/ENS\u2192RV6",
      remarks: "2 sorts of chorus/reverb",
      routing: "pair_par",
      masterMix: 0.9,
      sections: [
        makeSec("CHORUS", { time: 0.28, param2: 0.54, hiDamp: 0.28, lpf: 0.84, hpf: 0.08, width: 0.95, mix: 0.46, level: 0.85 }),
        makeSec("LIVE", { time: 0.58, param2: 0.18, hiDamp: 0.4, lpf: 0.74, hpf: 0.14, width: 0.94, mix: 0.4, level: 0.84 }),
        makeSec("ENSEMBLE", { time: 0.3, param2: 0.62, hiDamp: 0.6, lpf: 0.86, hpf: 0.08, width: 1, mix: 0.5, level: 0.84 }),
        makeSec("SE_REV", { time: 0.68, param2: 0.26, hiDamp: 0.3, lpf: 0.76, hpf: 0.18, width: 0.98, mix: 0.44, level: 0.84 })
      ]
    },
    {
      id: "p47-combination-4",
      num: "P47",
      name: "Combination 4",
      structure: "FLN\u2192RV1/CHO\u2192DL3",
      remarks: "2 sorts of different effects",
      routing: "pair_par",
      masterMix: 0.9,
      sections: [
        makeSec("FLANGER", { time: 0.22, param2: 0.64, hiDamp: 0.54, lpf: 0.84, hpf: 0.08, width: 0.92, mix: 0.5, level: 0.85 }),
        makeSec("HALL", { time: 0.62, param2: 0.22, hiDamp: 0.42, lpf: 0.72, hpf: 0.16, width: 0.96, mix: 0.4, level: 0.84 }),
        makeSec("CHORUS", { time: 0.3, param2: 0.52, hiDamp: 0.28, lpf: 0.84, hpf: 0.08, width: 0.95, mix: 0.46, level: 0.84 }),
        makeSec("TRI_PARA", { time: 0.28, param2: 0.48, hiDamp: 0.4, lpf: 0.68, hpf: 0.16, width: 0.98, mix: 0.38, level: 0.84 })
      ]
    },
    {
      id: "p48-combination-5",
      num: "P48",
      name: "Combination 5",
      structure: "DL2\u2192RV1/EQ\u2192RV2",
      remarks: "2 sorts of different effects",
      routing: "pair_par",
      masterMix: 0.9,
      sections: [
        makeSec("MONO_DELAY", { time: 0.26, param2: 0.56, hiDamp: 0.42, lpf: 0.68, hpf: 0.14, width: 0.65, mix: 0.38, level: 0.85 }),
        makeSec("HALL", { time: 0.66, param2: 0.24, hiDamp: 0.4, lpf: 0.72, hpf: 0.16, width: 0.96, mix: 0.42, level: 0.84 }),
        makeSec("EQ", { time: 0.48, param2: 0.56, hiDamp: 0.62, lpf: 0.92, hpf: 0.12, width: 0.86, mix: 1, level: 0.86 }),
        makeSec("VOCAL", { time: 0.52, param2: 0.18, hiDamp: 0.44, lpf: 0.72, hpf: 0.18, width: 0.92, mix: 0.4, level: 0.84 })
      ]
    },
    {
      id: "p49-combination-6",
      num: "P49",
      name: "Combination 6",
      structure: "EQ\u2192DL1/EQ\u2192CHO",
      remarks: "2 sorts of different effects",
      routing: "pair_par",
      masterMix: 0.92,
      sections: [
        makeSec("EQ", { time: 0.54, param2: 0.48, hiDamp: 0.58, lpf: 0.92, hpf: 0.08, width: 0.86, mix: 1, level: 0.86 }),
        makeSec("TWIN_DELAY", { time: 0.32, param2: 0.48, hiDamp: 0.42, lpf: 0.68, hpf: 0.14, width: 0.96, mix: 0.4, level: 0.85 }),
        makeSec("EQ", { time: 0.5, param2: 0.56, hiDamp: 0.62, lpf: 0.92, hpf: 0.08, width: 0.86, mix: 1, level: 0.86 }),
        makeSec("CHORUS", { time: 0.28, param2: 0.58, hiDamp: 0.3, lpf: 0.84, hpf: 0.08, width: 0.96, mix: 0.48, level: 0.85 })
      ]
    }
  ];
  var DEFAULT_RV4_STATE = {
    poweredOn: false,
    programId: "init",
    routing: "series",
    inputPad: "inst",
    masterMix: 1,
    outputLevel: 0.88,
    sections: [createOffSection(), createOffSection(), createOffSection(), createOffSection()]
  };
  function cloneRv4State(st) {
    return {
      ...st,
      sections: [
        { ...st.sections[0] },
        { ...st.sections[1] },
        { ...st.sections[2] },
        { ...st.sections[3] }
      ]
    };
  }
  function applyRv4Program(prev, prog) {
    return {
      ...prev,
      programId: prog.id,
      routing: prog.routing,
      masterMix: prog.masterMix,
      sections: [
        { ...prog.sections[0] },
        { ...prog.sections[1] },
        { ...prog.sections[2] },
        { ...prog.sections[3] }
      ]
    };
  }

  // web/bridge.ts
  var g = globalThis;
  var timers = [];
  var timerId = 0;
  var nowMs = 0;
  g.setTimeout = (fn, ms = 0) => {
    timers.push({ id: ++timerId, at: nowMs + ms, fn });
    return timerId;
  };
  g.clearTimeout = (id) => {
    timers = timers.filter((t) => t.id !== id);
  };
  g.performance = { now: () => nowMs };
  var Param = class {
    constructor(node, name, initial) {
      __publicField(this, "node", node);
      __publicField(this, "name", name);
      __publicField(this, "v");
      this.v = initial;
    }
    get value() {
      return this.v;
    }
    set value(x) {
      this.v = x;
      native.param(this.node, this.name, 0, x, 0);
    }
    setValueAtTime(x) {
      this.value = x;
      return this;
    }
    setTargetAtTime(x, _t, tc) {
      this.v = x;
      native.param(this.node, this.name, 1, x, tc);
      return this;
    }
    cancelScheduledValues() {
      native.param(this.node, this.name, 2, 0, 0);
      return this;
    }
  };
  var Node = class {
    constructor(ctx2, type, arg = 0, fixedId = 0) {
      __publicField(this, "id");
      __publicField(this, "context");
      __publicField(this, "dead", false);
      __publicField(this, "type_", "");
      __publicField(this, "curve_", null);
      __publicField(this, "buffer_", null);
      __publicField(this, "channelCount", 2);
      this.context = ctx2;
      this.id = fixedId || native.create(type, arg);
    }
    param(name, initial) {
      this[name] = new Param(this.id, name, initial);
      return this;
    }
    destroy() {
      if (!this.dead) {
        this.dead = true;
        native.destroy(this.id);
      }
    }
    connect(dest, output = 0, input = 0) {
      if (this.dead || dest.dead) return dest;
      if (dest instanceof Param) native.connectParam(this.id, output, dest.node, dest.name);
      else native.connect(this.id, output, dest.id, input);
      return dest;
    }
    disconnect(dest) {
      if (dest === void 0) native.disconnect(this.id, 0, "");
      else if (dest instanceof Param) native.disconnect(this.id, dest.node, dest.name);
      else native.disconnect(this.id, dest.id, "");
    }
    set type(t) {
      this.type_ = t;
      native.prop(this.id, "type", t);
    }
    get type() {
      return this.type_;
    }
    set curve(c) {
      this.curve_ = c;
      native.curve(this.id, c ? Array.from(c) : []);
    }
    get curve() {
      return this.curve_;
    }
    set oversample(o) {
      native.prop(this.id, "oversample", o);
    }
    set buffer(b) {
      this.buffer_ = b;
      const d = b?.desc;
      if (d) native.impulse(this.id, d.kind, d.rev, d.damp, d.lightMode, d.mono);
      else native.impulse(this.id, "", 0, 0, false, false);
    }
    get buffer() {
      return this.buffer_;
    }
    set channelCountMode(m) {
      if (m === "explicit") native.prop(this.id, "channels", this.channelCount);
    }
    start() {
      native.prop(this.id, "start", 1);
    }
    stop() {
      native.prop(this.id, "start", 0);
    }
  };
  function makeContext(sampleRate) {
    const ctx2 = {
      sampleRate,
      currentTime: 0,
      state: "running",
      createGain: () => new Node(ctx2, "gain").param("gain", 1),
      createBiquadFilter: () => new Node(ctx2, "biquad").param("frequency", 350).param("Q", 1).param("gain", 0),
      createDelay: (max = 1) => new Node(ctx2, "delay", max).param("delayTime", 0),
      createWaveShaper: () => new Node(ctx2, "shaper"),
      createOscillator: () => new Node(ctx2, "osc").param("frequency", 440),
      createChannelSplitter: () => new Node(ctx2, "splitter"),
      createChannelMerger: () => new Node(ctx2, "merger"),
      createConvolver: () => new Node(ctx2, "convolver"),
      createDynamicsCompressor: () => new Node(ctx2, "compressor").param("threshold", -24).param("knee", 30).param("ratio", 12).param("attack", 3e-3).param("release", 0.25),
      createBuffer: (channels, length) => {
        const buf = { numberOfChannels: channels, length, desc: null, getChannelData: () => ({ set: (d) => {
          buf.desc = d;
        } }) };
        return buf;
      }
    };
    return ctx2;
  }
  var worklets = {
    "boss-ps3-processor": "ps3",
    "kawai-phaser-processor": "phaser",
    "kawai-flanger-processor": "flanger"
  };
  var or = (v) => v === void 0 ? -1 : Number(v);
  g.AudioWorkletNode = class extends Node {
    constructor(ctx2, name) {
      const type = worklets[name];
      if (!type) throw new Error(`Unknown worklet ${name}`);
      super(ctx2, type);
      __publicField(this, "port");
      this.port = {
        postMessage: (m) => {
          if (m.type !== "params" || this.dead) return;
          if (type === "ps3") native.ps3(this.id, m.mode, m.balance, m.feedback, m.delayTime, m.pitchA, m.pitchB, m.exp);
          else if (type === "phaser")
            native.mod(this.id, m.stages, +m.biPhase, +m.invertR, m.rateHz, or(m.rate2Hz), m.depthHz, or(m.depth2Hz), m.feedback, m.q, m.baseStartL, m.baseStartR, m.baseStep, m.dry, m.wet);
          else native.mod(this.id, m.rateHz, m.baseSec, m.depthSec, m.fbL, m.fbR, m.dry, m.wet, +m.invertR, or(m.dampHz));
        }
      };
    }
  };
  var ctx;
  var pedalboard;
  var rv4;
  var slots = Array.from({ length: PEDAL_SLOT_COUNT }, () => createPedalSlot("none", true));
  var rvState = cloneRv4State(DEFAULT_RV4_STATE);
  var light = false;
  var applyPedals = () => pedalboard.applySlots(slots, true);
  var applyRack = () => rv4.applyState(rvState, true);
  g.hawai = {
    // Node 1 (input) and node 2 (destination) already exist on the native side.
    init(sampleRate) {
      timers = [];
      ctx = makeContext(sampleRate);
      const input = new Node(ctx, "gain", 0, 1);
      ctx.destination = new Node(ctx, "gain", 0, 2);
      pedalboard = new TeiscoPedalboardDsp(ctx, PEDAL_SLOT_COUNT);
      rv4 = new KawaiRv4Dsp(ctx);
      input.connect(pedalboard.input);
      pedalboard.output.connect(rv4.input);
      rv4.output.connect(ctx.destination);
      rv4.setLightMode(light);
      applyPedals();
      applyRack();
    },
    tick(ms) {
      nowMs = ms;
      const due = timers.filter((t) => t.at <= nowMs);
      if (due.length === 0) return false;
      timers = timers.filter((t) => t.at > nowMs);
      for (const t of due) t.fn();
      return true;
    },
    defs: () => JSON.stringify({ pedals: TEISCO_PEDALS, algorithms: RV4_ALGORITHMS, programs: RV4_FACTORY_PROGRAMS, routing: RV4_ROUTING_OPTIONS }),
    getState: () => JSON.stringify({ pedals: slots, rv4: rvState, light }),
    setState(json) {
      const s = JSON.parse(json);
      if (Array.isArray(s.pedals))
        slots = slots.map((_, i) => {
          const saved = s.pedals[i];
          const base = createPedalSlot(saved?.id ?? "none", !!saved?.bypassed);
          return base.id === "none" ? base : { ...base, knobs: { ...base.knobs, ...saved.knobs }, toggle: saved.toggle ?? base.toggle };
        });
      if (s.rv4?.sections?.length === 4) rvState = cloneRv4State({ ...DEFAULT_RV4_STATE, ...s.rv4 });
      light = !!s.light;
      rv4.setLightMode(light);
      applyPedals();
      applyRack();
    },
    pedal(slot, id) {
      slots[slot] = createPedalSlot(id);
      applyPedals();
    },
    bypass(slot, on) {
      slots[slot] = { ...slots[slot], bypassed: on };
      applyPedals();
    },
    knob(slot, key, v) {
      slots[slot] = { ...slots[slot], knobs: { ...slots[slot].knobs, [key]: v } };
      applyPedals();
    },
    toggle(slot, v) {
      slots[slot] = { ...slots[slot], toggle: v };
      applyPedals();
    },
    rvProgram(id) {
      const prog = RV4_FACTORY_PROGRAMS.find((p) => p.id === id);
      if (!prog) return;
      rvState = applyRv4Program(rvState, prog);
      applyRack();
    },
    rvSet(key, v) {
      rvState = { ...rvState, [key]: v };
      applyRack();
    },
    rvSection(i, key, v) {
      const sections = rvState.sections.map((s, n) => n === i ? { ...s, [key]: v } : s);
      rvState = { ...rvState, sections };
      applyRack();
    },
    setLight(on) {
      light = on;
      rv4.setLightMode(on);
    }
  };
})();
