// Places a car on the circuit drawing from engine state: which sector it is
// in, when that sector started, and when the engine scheduled it to end.
import type { CircuitJson, FrameCar } from '@/engine/types';

export interface Point { x: number; y: number }

// Interpolate through the original engine coordinates; no changes to graph vertices
// or simulated distances. Limited tangents keep tight chicanes from overshooting.
function curvePoint(points: [number, number][], i: number, t: number, closed: boolean): Point {
  const n = points.length;
  const at = (j: number) => points[closed ? (j + n) % n : Math.max(0, Math.min(n - 1, j))];
  const a = at(i), b = at(i + 1), prev = at(i - 1), next = at(i + 2);
  const length = Math.hypot(b[0] - a[0], b[1] - a[1]);
  const tangent = (u: [number, number], v: [number, number], limit: number) => {
    const dx = v[0] - u[0], dy = v[1] - u[1];
    const k = Math.min(0.35, limit / (Math.hypot(dx, dy) || 1));
    return [dx * k, dy * k];
  };
  const m = tangent(prev, b, length * 0.5), k = tangent(a, next, length * 0.5);
  const t2 = t*t, t3 = t2*t;
  const coord = (j: number) => (2*t3-3*t2+1)*a[j] + (t3-2*t2+t)*m[j] + (-2*t3+3*t2)*b[j] + (t3-t2)*k[j];
  return { x: coord(0), y: coord(1) };
}

function along(points: [number, number][], cumulative: number[], distance: number, closed = true): Point {
  const total = cumulative[cumulative.length - 1];
  let d = ((distance % total) + total) % total;
  for (let i = 1; i < cumulative.length; i++) {
    if (d <= cumulative[i]) {
      const span = cumulative[i] - cumulative[i - 1] || 1;
      const t = (d - cumulative[i - 1]) / span;
      return curvePoint(points, i - 1, t, closed);
    }
    d = Math.max(d, 0);
  }
  return { x: points[0][0], y: points[0][1] };
}

function cumulativeOf(points: [number, number][]): number[] {
  const result = [0];
  for (let i = 1; i < points.length; i++) {
    result.push(result[i - 1] + Math.hypot(points[i][0] - points[i - 1][0], points[i][1] - points[i - 1][1]));
  }
  return result;
}

const pitCache = new WeakMap<CircuitJson, number[]>();

export function carPoint(circuit: CircuitJson, car: FrameCar, clockUs: number): Point {
  const span = Math.max(1, car.sectorEndUs - car.sectorStartUs);
  const fraction = Math.min(1, Math.max(0, (clockUs - car.sectorStartUs) / span));
  if (car.inPitLane && car.status === 0) {
    let cumulative = pitCache.get(circuit);
    if (!cumulative) {
      cumulative = cumulativeOf(circuit.pitLane);
      pitCache.set(circuit, cumulative);
    }
    // The pit stop happens during the first sector after the line: drive the pit lane first.
    const pitShare = 0.7;
    if (fraction < pitShare) {
      return along(circuit.pitLane, cumulative, (fraction / pitShare) * cumulative[cumulative.length - 1] * 0.999, false);
    }
  }
  const sector = circuit.sectors[car.sectorIndex] ?? circuit.sectors[0];
  const distance = sector.startM + fraction * sector.lengthM;
  return along(circuit.outline, circuit.outlineDistanceM, distance);
}

export function outlinePath(points: [number, number][], closed = true): string {
  if (points.length < 2) return '';
  const sampled: Point[] = [];
  for (let i = 0; i < (closed ? points.length : points.length - 1); i++) {
    for (let k = 0; k < 12; k++) sampled.push(curvePoint(points, i, k / 12, closed));
  }
  if (!closed) sampled.push({ x: points.at(-1)![0], y: points.at(-1)![1] });
  return pathOf(sampled) + (closed ? ' Z' : '');
}

function pathOf(points: Point[]) {
  return points.map((p, i) => `${i === 0 ? 'M' : 'L'}${p.x.toFixed(2)} ${p.y.toFixed(2)}`).join(' ');
}

/** Sector paths use the same interpolator as the car markers. */
export function sectorPath(circuit: CircuitJson, sector: number): string {
  const { startM, lengthM } = circuit.sectors[sector];
  const end = startM + lengthM;
  const stops = [startM, ...circuit.outlineDistanceM.filter(d => d > startM && d < end), end];
  const points: Point[] = [];
  for (let i = 1; i < stops.length; i++) {
    for (let j = 0; j < 12; j++) points.push(along(circuit.outline, circuit.outlineDistanceM, stops[i-1] + (stops[i]-stops[i-1])*j/12));
  }
  points.push(along(circuit.outline, circuit.outlineDistanceM, end));
  return pathOf(points);
}

/** Fit each outline instead of wasting the same square canvas on every circuit. */
export function circuitViewBox(circuit: CircuitJson, padding = 75): string {
  const points = [...circuit.outline, ...circuit.pitLane];
  const xs = points.map(p => p[0]), ys = points.map(p => p[1]);
  const minX = Math.min(...xs), minY = Math.min(...ys);
  return `${minX-padding} ${minY-padding} ${Math.max(...xs)-minX+2*padding} ${Math.max(...ys)-minY+2*padding}`;
}
