export type Landscape = {
  points: Record<string, readonly [number, number]>;
  special: Record<string, "bridge" | "barrier">;
  regions: [string, string[]][];
};
export const landscapes: Record<string, Landscape>;
