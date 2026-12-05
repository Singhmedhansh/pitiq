// Creates the engine workers (lazily, one of each per page session).
import { RpcClient } from './rpc';

let sim: RpcClient | null = null;
let strategy: RpcClient | null = null;
let bench: RpcClient | null = null;

export function simClient(): RpcClient {
  if (!sim) sim = new RpcClient(new Worker(new URL('./sim.worker.ts', import.meta.url), { type: 'module' }));
  return sim;
}
// The strategy and benchmark workers hold no state the page depends on, so a
// failed one is simply replaced. The simulation worker holds the race, so its
// failure is shown to the user instead (RaceProvider).
export function strategyClient(): RpcClient {
  if (!strategy || strategy.dead) strategy = new RpcClient(new Worker(new URL('./strategy.worker.ts', import.meta.url), { type: 'module' }));
  return strategy;
}
export function benchClient(): RpcClient {
  if (!bench || bench.dead) bench = new RpcClient(new Worker(new URL('./bench.worker.ts', import.meta.url), { type: 'module' }));
  return bench;
}
