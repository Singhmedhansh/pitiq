/// <reference lib="webworker" />
// Strategy worker: runs the C strategy search away from the simulation worker
// so the race keeps animating. It reaches the exact race state by replaying
// the same seed to the same event count (the engine is deterministic), then
// searches in batches of BATCH nodes, so a newer request can cancel an old one.
import { serve } from './rpc';
import { getEngine, type Engine } from './wasm';
import type { RaceSetup } from './types';
import { flags, replay, type Intervention } from './replay';

const BATCH = 5000;
let engine: Engine;
let race = 0;
let raceKey = '';
let latestRequest = 0;
let sendProgress: (id: number, progress: unknown) => void = () => {};

const yieldToMessages = () => new Promise((resolve) => setTimeout(resolve, 0));

export interface SearchRequest {
  setup: RaceSetup; eventsProcessed: number; clockUs: number; interventions: Intervention[]; carId: number;
  maxStops: number; lapStep: number; topK: number; budget: number; displayNodes: number; useBound: boolean;
}

// Rebuilds the simulation worker's race here: same setup, then each user
// intervention at the event count and clock where it happened, then on to the
// requested point. The copy is reused while the setup and interventions only
// grow; otherwise it is rebuilt from the start.
let applied = 0;
async function reach(request: SearchRequest) {
  const key = JSON.stringify(request.setup);
  const interventionsKey = JSON.stringify(request.interventions.slice(0, applied));
  const reusable = race && key === raceKey && interventionsKey === appliedKey
    && engine.exports.api_race_events_processed(race) <= (request.interventions[applied]?.at ?? request.eventsProcessed);
  if (!reusable) {
    if (race) engine.exports.api_race_destroy(race);
    const setup = request.setup;
    race = engine.exports.api_race_create(setup.seed, setup.circuitId, setup.laps, setup.cars, flags(setup), 2);
    if (!race) throw new Error('The engine refused this race configuration.');
    raceKey = key;
    applied = 0;
  }
  replay(engine, race, { eventsProcessed: request.eventsProcessed, clockUs: request.clockUs }, request.interventions, applied);
  applied = request.interventions.length;
  appliedKey = JSON.stringify(request.interventions);
}
let appliedKey = '[]';

serve({
  async init() {
    engine = await getEngine();
    return true;
  },
  async search(request: SearchRequest, requestId: number) {
    latestRequest = requestId;
    await reach(request);
    const search = engine.exports.api_strategy_begin(race, request.carId, request.maxStops, request.lapStep,
      request.topK, request.budget, request.displayNodes, request.useBound ? 1 : 0);
    if (!search) throw new Error('No strategy can be searched from this point (the race may be nearly over).');
    try {
      let status = 0;
      while ((status = engine.exports.api_strategy_step(search, BATCH)) === 0) {
        const progress = engine.json(engine.exports.api_strategy_json(search, 0));
        sendProgress(requestId, { nodesGenerated: progress.nodesGenerated, status: progress.status });
        await yieldToMessages();
        if (latestRequest !== requestId) return { cancelled: true };   // a newer request arrived
      }
      const result = engine.json(engine.exports.api_strategy_json(search, request.displayNodes > 0 ? 1 : 0));
      if (request.displayNodes > 0) {
        result.traversals = {
          preorder: engine.json(engine.exports.api_strategy_tree_traversal_json(search, 0)).ids,
          postorder: engine.json(engine.exports.api_strategy_tree_traversal_json(search, 2)).ids,
          levelorder: engine.json(engine.exports.api_strategy_tree_traversal_json(search, 3)).ids,
        };
      }
      return { cancelled: false, status, result };
    } finally {
      engine.exports.api_strategy_end(search);
    }
  },
}, (send) => { sendProgress = send; });
