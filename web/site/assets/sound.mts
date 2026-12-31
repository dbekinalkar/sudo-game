// Short non-musical cues share a nominal active RMS and a peak ceiling.
export const cueRate = 48000;
export const cueRms = 10 ** (-24 / 20);
export const cuePeak = 10 ** (-6 / 20);
export const cues = {
  response: {
    label: "Response due",
    seconds: 0.19,
    brightness: 0.24,
    onsets: [0, 0.085],
  },
  move: { label: "Movement", seconds: 0.16, brightness: 0.1, onsets: [0] },
  battle: {
    label: "Battle",
    seconds: 0.25,
    brightness: 0.46,
    onsets: [0, 0.052, 0.115],
  },
  victory: {
    label: "Match complete",
    seconds: 0.38,
    brightness: 0.16,
    onsets: [0, 0.09, 0.2],
  },
};
