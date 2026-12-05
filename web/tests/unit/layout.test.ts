// The race frame is read by JavaScript straight out of WASM memory with a
// DataView. These tests check that web/src/engine/layout.ts agrees with the C
// struct, and that a frame read that way says the same as the engine's JSON.
import { describe, expect, it } from 'vitest';
import { FRAME_BYTES, FRAME_CAR_SIZE, FRAME_CARS_OFFSET, FRAME_HEADER_SIZE, FRAME_MAX_CARS, LAYOUT, readFrame } from '@/engine/layout';
import { engine } from './engine';

describe('frame layout', () => {
  it('matches the offsets reported by the compiled C (api_layout_json)', async () => {
    const e = await engine();
    const fromC = e.json(e.exports.api_layout_json());
    expect(LAYOUT).toEqual(fromC);
    expect(FRAME_HEADER_SIZE).toBe(fromC.headerSize);
    expect(FRAME_CAR_SIZE).toBe(fromC.carSize);
    expect(FRAME_CARS_OFFSET).toBe(fromC.carsOffset);
    expect(FRAME_MAX_CARS).toBe(fromC.maxCars);
    expect(FRAME_BYTES).toBe(fromC.frameSize);
  });

  it('a frame read with DataView agrees with the race state JSON, mid-race and at the finish', async () => {
    const e = await engine();
    const x = e.exports;
    for (const circuit of [0, 1, 2]) {
      const race = x.api_race_create(2026, circuit, 0, 22, 7, 2);
      for (const laps of [12, 1000]) {
        x.api_race_advance_laps(race, laps);
        const pointer = x.api_race_frame(race);
        const frame = readFrame(e.memory.buffer.slice(pointer, pointer + FRAME_BYTES));
        const state = e.json(x.api_race_state_json(race));
        expect(frame.carCount).toBe(22);
        expect(frame.cars).toHaveLength(22);
        expect(frame.clockUs).toBe(state.clockUs);
        expect(frame.eventsProcessed).toBe(state.eventsProcessed);
        const running = state.order.filter((d: { status: string }) => d.status !== 'retired');
        const frameRunning = frame.cars.filter((c) => c.status !== 2);
        expect(frameRunning.map((c) => c.id).slice(0, running.length)).toEqual(running.map((d: { id: number }) => d.id));
        for (const car of frameRunning) {
          const driver = state.order.find((d: { id: number }) => d.id === car.id);
          expect(car.lapsCompleted).toBe(driver.laps);
          expect(car.bestLapUs).toBe(driver.bestLapUs);
          expect(car.pitStops).toBe(driver.pitStops);
        }
      }
      x.api_race_destroy(race);
    }
  });
});
