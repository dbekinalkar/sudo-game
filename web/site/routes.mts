export type Point = [number, number];
type Box = Pick<DOMRectReadOnly, "left" | "right" | "top" | "bottom">;

const point = (box: Box): Point => [(box.left + box.right) / 2, (box.top + box.bottom) / 2];
const distance = (a: Point, b: Point) => Math.hypot(b[0] - a[0], b[1] - a[1]);

function port(box: Box, toward: Point): Point {
  const center = point(box);
  const [x, y] = toward.map((value, i) => value - center[i]);
  const length = Math.max(
    Math.abs(x) / (box.right - center[0]),
    Math.abs(y) / (box.bottom - center[1]),
  );
  return length ? [center[0] + x / length, center[1] + y / length] : center;
}

export function crossesBox(a: Point, b: Point, box: Box) {
  // Clip the line to the rectangle. Tangents at a routing corner are legal.
  let start = 0,
    end = 1;
  for (const [axis, low, high] of [
    [0, box.left, box.right],
    [1, box.top, box.bottom],
  ]) {
    const delta = b[axis] - a[axis];
    if (delta === 0) {
      if (a[axis] <= low || a[axis] >= high) return false;
    } else {
      const p = (low - a[axis]) / delta,
        q = (high - a[axis]) / delta;
      start = Math.max(start, Math.min(p, q));
      end = Math.min(end, Math.max(p, q));
    }
    if (end - start <= 0.00001) return false;
  }
  return true;
}

export function routeBetween(from: Box, to: Box, others: Box[], clearance = 7): Point[] {
  const a = point(from),
    b = point(to);
  const obstacles = others.map((box) => ({
    left: box.left - clearance,
    right: box.right + clearance,
    top: box.top - clearance,
    bottom: box.bottom + clearance,
  }));
  if (!obstacles.some((box) => crossesBox(a, b, box)))
    return [port(from, b), port(to, a)];
  const points = [
    a,
    b,
    ...obstacles.flatMap<Point>((box) => [
      [box.left, box.top],
      [box.right, box.top],
      [box.left, box.bottom],
      [box.right, box.bottom],
    ]),
  ];
  const costs = points.map(() => Infinity),
    previous = points.map(() => -1),
    visited = new Set<number>();
  costs[0] = 0;
  while (!visited.has(1)) {
    let current = -1;
    for (let i = 0; i < points.length; i++)
      if (
        !visited.has(i) &&
        costs[i] < (current < 0 ? Infinity : costs[current])
      )
        current = i;
    if (current < 0) break;
    visited.add(current);
    for (let i = 0; i < points.length; i++) {
      if (visited.has(i)) continue;
      const cost = costs[current] + distance(points[current], points[i]) + 0.01;
      if (
        cost < costs[i] &&
        !obstacles.some((box) => crossesBox(points[current], points[i], box))
      ) {
        costs[i] = cost;
        previous[i] = current;
      }
    }
  }
  if (!Number.isFinite(costs[1])) return [];
  const path: Point[] = [];
  for (let i = 1; i >= 0; i = previous[i]) path.unshift(points[i]);
  path[0] = port(from, path[1]);
  path[path.length - 1] = port(to, path[path.length - 2]);
  return path;
}
