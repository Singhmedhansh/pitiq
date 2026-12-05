// Places a car on the circuit drawing from engine state: which sector it is
// in, when that sector started, and when the engine scheduled it to end.
import type { CircuitJson, FrameCar } from '@/engine/types';

export interface Point { x: number; y: number }

function along(points: [number, number][], cumulative: number[], distance: number): Point {
  const total = cumulative[cumulative.length - 1];
  let d = ((distance % total) + total) % total;
  for (let i = 1; i < cumulative.length; i++) {
    if (d <= cumulative[i]) {
      const span = cumulative[i] - cumulative[i - 1] || 1;
      const t = (d - cumulative[i - 1]) / span;
      const a = points[i - 1];
      const b = points[i % points.length];
      return { x: a[0] + (b[0] - a[0]) * t, y: a[1] + (b[1] - a[1]) * t };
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
      return along(circuit.pitLane, cumulative, (fraction / pitShare) * cumulative[cumulative.length - 1] * 0.999);
    }
  }
  const sector = circuit.sectors[car.sectorIndex] ?? circuit.sectors[0];
  const distance = sector.startM + fraction * sector.lengthM;
  return along(circuit.outline, circuit.outlineDistanceM, distance);
}

export function outlinePath(points: [number, number][], closed = true): string {
  return points.map((p, i) => `${i === 0 ? 'M' : 'L'}${p[0]} ${p[1]}`).join(' ') + (closed ? ' Z' : '');
}

/** Path of one sector, for colouring the outline by sector. */
export function sectorPath(circuit: CircuitJson, sector: number): string {
  const { startM, lengthM } = circuit.sectors[sector];
  const steps = 60;
  const points: Point[] = [];
  for (let i = 0; i <= steps; i++) {
    points.push(along(circuit.outline, circuit.outlineDistanceM, startM + (lengthM * i) / steps));
  }
  return points.map((p, i) => `${i === 0 ? 'M' : 'L'}${p.x.toFixed(1)} ${p.y.toFixed(1)}`).join(' ');
}
