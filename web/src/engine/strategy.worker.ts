/// <reference lib="webworker" />
// Strategy worker: runs the C strategy search away from the simulation worker
// so the race keeps animating. It reaches the exact race state by replaying
// the same seed to the same event count (the engine is deterministic), then
// searches in batches of BATCH nodes, so a newer request can cancel an old one.
import { serve } from './rpc';
import { getEngine, type Engine } from './wasm';
import type { RaceSetup } from './types';

const BATCH = 5000;
let engine: Engine;
let race = 0;
let raceKey = '';
let latestRequest = 0;
let sendProgress: (id: number, progress: unknown) => void = () => {};

const flags = (s: RaceSetup) => (s.incidents ? 1 : 0) | (s.weather ? 2 : 0) | (s.retirements ? 4 : 0);
const yieldToMessages = () => new Promise((resolve) => setTimeout(resolve, 0));

export interface SearchRequest {
  setup: RaceSetup; eventsProcessed: number; carId: number;
  maxStops: number; lapStep: number; topK: number; budget: number; displayNodes: number; useBound: boolean;
}

async function reach(setup: RaceSetup, events: number) {
  const key = JSON.stringify(setup);
  if (!race || key !== raceKey || engine.exports.api_race_events_processed(race) > events) {
    if (race) engine.exports.api_race_destroy(race);
    race = engine.exports.api_race_create(setup.seed, setup.circuitId, setup.laps, setup.cars, flags(setup), 2);
    raceKey = key;
  }
  engine.exports.api_race_replay_to(race, events);
}

serve({
  async init() {
    engine = await getEngine();
    return true;
  },
  async search(request: SearchRequest, requestId: number) {
    latestRequest = requestId;
    await reach(request.setup, request.eventsProcessed);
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
