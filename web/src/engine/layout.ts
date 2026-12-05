// Mirror of the ApiFrame struct in engine/api/pitiq_api.c. The C side pins
// these offsets with _Static_assert; tests/unit/layout.test.ts checks that
// this file agrees with api_layout_json() from the compiled module.
import type { Frame, FrameCar } from './types';

export const FRAME_HEADER_SIZE = 56;
export const FRAME_CAR_SIZE = 88;
export const FRAME_CARS_OFFSET = 56;
export const FRAME_MAX_CARS = 22;
export const FRAME_BYTES = FRAME_CARS_OFFSET + FRAME_CAR_SIZE * FRAME_MAX_CARS;
export const LAYOUT = { headerSize: 56, carSize: 88, carsOffset: 56, maxCars: FRAME_MAX_CARS, frameSize: FRAME_BYTES, clockUs: 0, leaderLaps: 24, logCount: 52, sectorStartUs: 40, bestLapUs: 80 };

const i64 = (view: DataView, offset: number) => Number(view.getBigInt64(offset, true));

export function readFrame(buffer: ArrayBuffer): Frame {
  const view = new DataView(buffer);
  const carCount = view.getInt32(40, true);
  const cars: FrameCar[] = [];
  for (let i = 0; i < carCount; i++) {
    const base = FRAME_CARS_OFFSET + i * FRAME_CAR_SIZE;
    cars.push({
      id: view.getInt32(base, true),
      position: view.getInt32(base + 4, true),
      status: view.getInt32(base + 8, true),
      lapsCompleted: view.getInt32(base + 12, true),
      sectorIndex: view.getInt32(base + 16, true),
      compound: view.getInt32(base + 20, true),
      tyreAge: view.getInt32(base + 24, true),
      inPitLane: view.getInt32(base + 28, true) !== 0,
      pitStops: view.getInt32(base + 32, true),
      lapsDown: view.getInt32(base + 36, true),
      sectorStartUs: i64(view, base + 40),
      sectorEndUs: i64(view, base + 48),
      gapUs: i64(view, base + 56),
      intervalUs: i64(view, base + 64),
      lastLapUs: i64(view, base + 72),
      bestLapUs: i64(view, base + 80),
    });
  }
  return {
    clockUs: i64(view, 0),
    nextEventUs: i64(view, 8),
    eventsProcessed: i64(view, 16),
    leaderLaps: view.getInt32(24, true),
    totalLaps: view.getInt32(28, true),
    weather: view.getInt32(32, true),
    neutral: view.getInt32(36, true),
    carCount,
    finished: view.getInt32(44, true) !== 0,
    chequered: view.getInt32(48, true) !== 0,
    logCount: view.getInt32(52, true),
    cars,
  };
}
