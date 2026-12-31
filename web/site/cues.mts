// Short non-musical cues. The same synthesized buffers are used for the
// browser and the level test. At most one buffer can play at a time.
import { cues, cuePeak, cueRate, cueRms } from "./assets/sound.mts";
export { cueRate, cueRms } from "./assets/sound.mts";

export type CueName = keyof typeof cues;

export function cueLevel(samples: Float32Array) {
  const peak = samples.reduce((p, sample) => Math.max(p, Math.abs(sample)), 0);
  const active = samples.filter((sample) => Math.abs(sample) > peak * 0.025);
  const rms = active.length
    ? Math.sqrt(active.reduce((n, v) => n + v * v, 0) / active.length)
    : 0;
  return { peak, rms };
}

export function createCue(name: CueName) {
  const { seconds, brightness, onsets } = cues[name];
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
  const gain = Math.min(cueRms / rms, cuePeak / peak);
  return samples.map((sample) => sample * gain);
}

export const cueNames = Object.keys(cues) as CueName[];

export function soundMixer() {
  let audio: AudioContext | undefined;
  let source: AudioBufferSourceNode | null = null;
  let nextTime = 0;
  const buffers = new Map<CueName, AudioBuffer>();
  return {
    async enable() {
      if (!window.AudioContext) return false;
      audio ??= new AudioContext({ sampleRate: cueRate });
      await audio.resume();
      return audio.state === "running";
    },
    play(name: CueName | null, volume: number) {
      if (
        !name ||
        !volume ||
        audio?.state !== "running" ||
        audio.currentTime < nextTime
      )
        return false;
      let buffer = buffers.get(name);
      if (!buffer) {
        const samples = createCue(name);
        buffer = audio.createBuffer(1, samples.length, cueRate);
        buffer.copyToChannel(samples, 0);
        buffers.set(name, buffer);
      }
      source = audio.createBufferSource();
      source.buffer = buffer;
      const gain = audio.createGain();
      gain.gain.value = volume;
      source.connect(gain).connect(audio.destination);
      nextTime = audio.currentTime + buffer.duration;
      source.start();
      const playing = source;
      source.onended = () => {
        if (source === playing) source = null;
      };
      return true;
    },
    stop() {
      if (source && audio) {
        source.stop();
        nextTime = audio.currentTime;
      }
    },
  };
}
