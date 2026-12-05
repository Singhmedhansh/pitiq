// Review finding: the strategy worker rebuilt the race from the seed and the
// event count only, so after a forced safety car (or rain, a retirement, an
// applied plan) it searched a different race from the one on screen. The
// replay now re-applies every intervention at its event count and clock.
import { describe, expect, it } from 'vitest';
import { clockOf, flags, replay } from '@/engine/replay';
import { engine } from './engine';

const SETUP = { seed: 2026, circuitId: 0, laps: 53, cars: 20, incidents: true, weather: true, retirements: true };

describe('rebuilding a race in another engine instance', () => {
  it('matches the live race after a safety car, rain, a retirement and an applied plan', async () => {
    const live = await engine();
    const copy = await engine();
    const x = live.exports;
    const race = x.api_race_create(SETUP.seed, SETUP.circuitId, SETUP.laps, SETUP.cars, flags(SETUP), 2);
    const interventions: Parameters<typeof replay>[3] = [];
    const act = (kind: 'force' | 'plan', code: number, car: number, pairs?: number[]) => {
      const at = x.api_race_events_processed(race);
      const clockUs = clockOf(live, race);
      let ok: boolean;
      if (kind === 'force') ok = x.api_race_force(race, code, car) === 1;
      else {
        const p = live.int32Array(pairs!);
        ok = x.api_race_apply_plan(race, car, p, pairs!.length / 2) === 1;
        x.api_free(p);
      }
      if (ok) interventions.push({ at, clockUs, kind, code, car, pairs });
      return ok;
    };
    // Move time forward the way the page does: by clock, not by whole events.
    const run = (us: number) => x.api_race_advance_to(race, clockOf(live, race) + us);
    run(400e6);
    expect(act('force', 0, 0)).toBe(true);          // safety car
    run(250e6);
    expect(act('force', 2, 0)).toBe(true);          // rain
    run(120e6);
    expect(act('force', 3, 7)).toBe(true);          // retire car 7
    run(90e6);
    // Apply a legal plan for car 3: take the best plan a search finds now.
    const search = x.api_strategy_begin(race, 3, 2, 1, 1, 300000, 0, 1);
    while (x.api_strategy_step(search, 100000) === 0) { /* run to the end */ }
    const best = live.json(x.api_strategy_json(search, 0)).strategies[0];
    x.api_strategy_end(search);
    const pairs = best.stints.flatMap((s: { compound: string; toLap: number }) => [['soft', 'medium', 'hard'].indexOf(s.compound), s.toLap]);
    expect(act('plan', 0, 3, pairs)).toBe(true);
    run(333e6);
    const target = { eventsProcessed: x.api_race_events_processed(race), clockUs: clockOf(live, race) };
    const liveState = live.text(x.api_race_state_json(race));

    const rebuilt = copy.exports.api_race_create(SETUP.seed, SETUP.circuitId, SETUP.laps, SETUP.cars, flags(SETUP), 2);
    replay(copy, rebuilt, target, interventions);
    expect(copy.text(copy.exports.api_race_state_json(rebuilt))).toBe(liveState);

    // Without the interventions (the old behaviour) the copy is a different race.
    const naive = copy.exports.api_race_create(SETUP.seed, SETUP.circuitId, SETUP.laps, SETUP.cars, flags(SETUP), 2);
    replay(copy, naive, target, []);
    expect(copy.text(copy.exports.api_race_state_json(naive))).not.toBe(liveState);
  });
});
