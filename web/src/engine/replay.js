// replay.js — rebuilds the exact state of a race in another engine instance.
// The engine is deterministic, so the same seed and setup, the same events,
// the same clock and the same user interventions give the same race. Used by
// the strategy worker (which searches in its own WebAssembly instance) and by
// the unit tests. Plain JavaScript so Node can run it directly.
//
// An intervention is { at, clockUs, kind, car, pairs }:
//   at       events processed when the user acted
//   clockUs  race clock at that moment (time can pass without events)
//   kind     'force' (code 0 SC, 1 VSC, 2 rain, 3 retirement) or 'plan'
//   pairs    for 'plan': [compound, endLap, compound, endLap, ...]

export const flags = (s) => (s.incidents ? 1 : 0) | (s.weather ? 2 : 0) | (s.retirements ? 4 : 0);

/** Moves `race` (already created from the same setup) forward to the target state. */
export function replay(engine, race, target, interventions, alreadyApplied = 0) {
  const x = engine.exports;
  for (let i = alreadyApplied; i < interventions.length; i++) {
    const step = interventions[i];
    x.api_race_replay_to(race, step.at);
    x.api_race_advance_to(race, step.clockUs);
    if (step.kind === 'force') {
      x.api_race_force(race, step.code, step.car);
    } else {
      const pointer = engine.int32Array(step.pairs);
      try {
        x.api_race_apply_plan(race, step.car, pointer, step.pairs.length / 2);
      } finally {
        x.api_free(pointer);
      }
    }
  }
  x.api_race_replay_to(race, target.eventsProcessed);
  x.api_race_advance_to(race, target.clockUs);
}

/** Current clock of a race, read from its frame. */
export function clockOf(engine, race) {
  const pointer = engine.exports.api_race_frame(race);
  return Number(new DataView(engine.memory.buffer).getBigInt64(pointer, true));
}
