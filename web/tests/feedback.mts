import assert from "node:assert/strict";
import { createCue, cueNames, cueLevel, cueRms } from "../site/cues.mts";
import { routeBetween, crossesBox } from "../site/routes.mts";

const box = (x: number, y: number, w: number, h: number) => ({ left: x, right: x + w, top: y, bottom: y + h });
const a = box(10, 10, 50, 50),
  obstacle = box(110, 10, 55, 50),
  b = box(220, 10, 60, 50);
const path = routeBetween(a, b, [obstacle]);
assert(path.length > 2, "Route must bend around a non-endpoint clearing.");
for (let i = 1; i < path.length; i++)
  assert(!crossesBox(path[i - 1], path[i], obstacle));
assert.equal(path[0][0], a.right);
assert.equal(path.at(-1)?.[0], b.left);

let maximum = 0;
for (const name of cueNames) {
  const { rms, peak } = cueLevel(createCue(name));
  maximum = Math.max(peak, maximum);
  assert(Math.abs(20 * Math.log10(rms / cueRms)) <= 1, name);
  console.log(
    `${name}: ${(20 * Math.log10(rms)).toFixed(2)} dBFS active RMS, ${(20 * Math.log10(peak)).toFixed(2)} dBFS sample peak`,
  );
}
assert(
  20 * Math.log10(maximum) <= -3,
  "Maximum one-voice mix must retain 3 dB of headroom.",
);
console.log("Route clearance, cue level match, and one-voice headroom passed.");
