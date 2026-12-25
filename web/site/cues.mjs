// Short non-musical cues. The same synthesized buffers are used for the
// browser and the level test. At most one buffer can play at a time.
export const cueRate = 48000;
export const cueRms = 10 ** (-24 / 20);
const cueShapes = {
  response: [0.19, 0.24, [0, 0.085]],
  move: [0.16, 0.1, [0]],
  battle: [0.25, 0.46, [0, 0.052, 0.115]],
  victory: [0.38, 0.16, [0, 0.09, 0.2]],
};

export function cueLevel(samples) {
  const peak = samples.reduce((p, sample) => Math.max(p, Math.abs(sample)), 0);
  const active = samples.filter((sample) => Math.abs(sample) > peak * 0.025);
  const rms = active.length
    ? Math.sqrt(active.reduce((n, v) => n + v * v, 0) / active.length)
    : 0;
  return { peak, rms };
}

export function createCue(name) {
  const [seconds, brightness, onsets] = cueShapes[name];
  const samples = new Float32Array(Math.ceil(seconds * cueRate));
  let seed = 827,
    filtered = 0;
  for (let i = 0; i < samples.length; i++) {
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    filtered += (seed / 2147483648 - 1 - filtered) * brightness;
    const time = i / cueRate;
    const envelope = onsets.reduce((sum, onset) => {
      const elapsed = time - onset;
      return elapsed < 0
        ? sum
        : sum + Math.min(1, elapsed / 0.008) * Math.exp(-48 * elapsed);
    }, 0);
    samples[i] = filtered * envelope * Math.min(1, (seconds - time) / 0.012);
  }
  const { rms, peak } = cueLevel(samples);
  const gain = Math.min(cueRms / rms, 10 ** (-6 / 20) / peak);
  return samples.map((sample) => sample * gain);
}

export const cueNames = Object.keys(cueShapes);

export function soundMixer() {
  let audio,
    nextTime = 0,
    source;
  const buffers = new Map();
  return {
    async enable() {
      if (!window.AudioContext) return false;
      audio ??= new AudioContext({ sampleRate: cueRate });
      await audio.resume();
      return audio.state === "running";
    },
    play(name, volume) {
      if (
        !name ||
        !volume ||
        audio?.state !== "running" ||
        audio.currentTime < nextTime
      )
        return false;
      if (!buffers.has(name)) {
        const samples = createCue(name);
        const buffer = audio.createBuffer(1, samples.length, cueRate);
        buffer.copyToChannel(samples, 0);
        buffers.set(name, buffer);
      }
      source = audio.createBufferSource();
      source.buffer = buffers.get(name);
      const gain = audio.createGain();
      gain.gain.value = volume;
      source.connect(gain).connect(audio.destination);
      nextTime = audio.currentTime + source.buffer.duration;
      source.start();
      const playing = source;
      source.onended = () => {
        if (source === playing) source = null;
      };
      return true;
    },
    stop() {
      if (source) {
        source.stop();
        nextTime = audio.currentTime;
      }
    },
  };
}
