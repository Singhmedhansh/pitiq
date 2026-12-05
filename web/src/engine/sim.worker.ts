/// <reference lib="webworker" />
// Simulation worker: owns one race of the C engine (WebAssembly) and answers
// requests from the page. Every number the UI shows comes from these calls.
import { serve } from './rpc';
import { FRAME_BYTES } from './layout';
import { getEngine, type Engine } from './wasm';
import type { RaceSetup } from './types';
import { clockOf, flags, type Intervention } from './replay';

let engine: Engine;
let race = 0;          // Race* inside WebAssembly memory
let editor = 0;        // StrategyEditor*
let setup: RaceSetup | null = null;
// Everything the user did to this race, so another engine instance can rebuild
// it exactly (see replay.js). Reset with every new race.
let interventions: Intervention[] = [];

function requireRace() {
  if (!race) throw new Error('No race is loaded in the engine.');
}

function frameMessage(fromLog: number) {
  const pointer = engine.exports.api_race_frame(race);
  const frameBuffer = engine.memory.buffer.slice(pointer, pointer + FRAME_BYTES);
  const view = new DataView(frameBuffer);
  const logCount = view.getInt32(52, true);
  const log = logCount > fromLog ? engine.json(engine.exports.api_race_log_json(race, fromLog, 400)) : [];
  engine.exports.api_race_drain_outbox(race);   // the UI has now received these updates
  return { frameBuffer, log };
}

function withInts<T>(values: number[], run: (pointer: number) => T): T {
  const pointer = engine.int32Array(values);
  try {
    return run(pointer);
  } finally {
    engine.exports.api_free(pointer);
  }
}

serve({
  async init() {
    engine = await getEngine();
    return {
      sourceHashes: engine.json(engine.exports.api_source_hashes_json()),
      layout: engine.json(engine.exports.api_layout_json()),
      demos: engine.json(engine.exports.api_lab_demo_list_json()),
      crossOriginIsolated: (self as unknown as { crossOriginIsolated?: boolean }).crossOriginIsolated ?? false,
    };
  },
  createRace(next: RaceSetup) {
    // Create the new race first: if the engine refuses it, the old one stays.
    const created = engine.exports.api_race_create(next.seed, next.circuitId, next.laps, next.cars, flags(next), 2);
    if (!created) throw new Error('The engine refused this race configuration.');
    if (race) engine.exports.api_race_destroy(race);
    race = created;
    setup = next;
    interventions = [];
    const config = engine.json(engine.exports.api_race_config_json(race));
    const circuit = engine.json(engine.exports.api_circuit_json(next.circuitId));
    return { config, circuit, ...frameMessage(0) };
  },
  tick(advanceUs: number, fromLog: number) {
    requireRace();
    engine.exports.api_race_advance_to(race, clockOf(engine, race) + advanceUs);
    return frameMessage(fromLog);
  },
  step(kind: 'lap' | 'events' | 'end', count: number, fromLog: number) {
    requireRace();
    if (kind === 'lap') engine.exports.api_race_advance_laps(race, count);
    else if (kind === 'events') engine.exports.api_race_step_events(race, count);
    else engine.exports.api_race_run_to_finish(race);
    return frameMessage(fromLog);
  },
  force(kind: number, carId: number) {
    requireRace();
    const at = engine.exports.api_race_events_processed(race);
    const clockUs = clockOf(engine, race);
    const ok = engine.exports.api_race_force(race, kind, carId) === 1;
    if (ok) interventions.push({ at, clockUs, kind: 'force', code: kind, car: carId });
    return ok;
  },
  driver(carId: number) {
    requireRace();
    return {
      ...(engine.json(engine.exports.api_race_driver_json(race, carId)) as object),
      laps: engine.json(engine.exports.api_race_driver_laps_json(race, carId)),
    };
  },
  state() { requireRace(); return engine.json(engine.exports.api_race_state_json(race)); },
  replayInfo() {
    requireRace();
    return { setup, eventsProcessed: engine.exports.api_race_events_processed(race), clockUs: clockOf(engine, race), interventions };
  },
  structure(which: number, carId: number) { requireRace(); return engine.json(engine.exports.api_race_structure_json(race, which, carId)); },
  armTrace(which: number, carId: number) { requireRace(); return engine.exports.api_race_arm_trace(race, which, carId) === 1; },
  trace() { requireRace(); return engine.json(engine.exports.api_race_trace_json(race)); },
  demo(name: string) {
    const pointer = engine.cString(name);
    try {
      return engine.json(engine.exports.api_lab_demo_json(race, pointer));
    } finally {
      engine.exports.api_free(pointer);
    }
  },
  traversal(tree: number, order: number) { requireRace(); return engine.json(engine.exports.api_race_traversal_json(race, tree, order)); },
  circuit(circuitId: number) { return engine.json(engine.exports.api_circuit_json(circuitId)); },
  graphSearch(circuitId: number, start: number, breadthFirst: boolean, useMatrix: boolean) {
    return engine.json(engine.exports.api_graph_search_json(circuitId, start, breadthFirst ? 1 : 0, useMatrix ? 1 : 0));
  },
  evaluatePlan(carId: number, pairs: number[]) {
    requireRace();
    return withInts(pairs, (p) => engine.json(engine.exports.api_strategy_evaluate_json(race, carId, p, pairs.length / 2)));
  },
  applyPlan(carId: number, pairs: number[]) {
    requireRace();
    const at = engine.exports.api_race_events_processed(race);
    const clockUs = clockOf(engine, race);
    const ok = withInts(pairs, (p) => engine.exports.api_race_apply_plan(race, carId, p, pairs.length / 2) === 1);
    if (ok) interventions.push({ at, clockUs, kind: 'plan', car: carId, pairs: [...pairs] });
    return ok;
  },
  editorApply(startLap: number, startAge: number, pairs: number[]) {
    if (!editor) editor = engine.exports.api_editor_create();
    withInts(pairs, (p) => engine.exports.api_editor_apply(editor, startLap, startAge, p, pairs.length / 2));
    return engine.json(engine.exports.api_editor_json(editor));
  },
  editorReset(startLap: number, startAge: number, pairs: number[]) {
    if (!editor) editor = engine.exports.api_editor_create();
    withInts(pairs, (p) => engine.exports.api_editor_reset(editor, startLap, startAge, p, pairs.length / 2));
    return engine.json(engine.exports.api_editor_json(editor));
  },
  editorUndo() { const ok = engine.exports.api_editor_undo(editor) === 1; return { ok, ...(engine.json(engine.exports.api_editor_json(editor)) as object) }; },
  editorRedo() { const ok = engine.exports.api_editor_redo(editor) === 1; return { ok, ...(engine.json(engine.exports.api_editor_json(editor)) as object) }; },
  memory() { return { liveAllocations: engine.exports.api_live_allocations() }; },
});
