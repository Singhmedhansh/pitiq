// Loads pitiq.wasm inside a worker (cached per worker).
import { loadEngine } from './wasm-loader.js';

export type Engine = Awaited<ReturnType<typeof loadEngine>>;
let enginePromise: Promise<Engine> | null = null;

export function getEngine(): Promise<Engine> {
  if (!enginePromise) {
    enginePromise = fetch('/pitiq.wasm')
      .then((response) => {
        if (!response.ok) throw new Error(`pitiq.wasm could not be loaded (HTTP ${response.status}).`);
        return response.arrayBuffer();
      })
      .then((bytes) => loadEngine(bytes));
  }
  return enginePromise;
}
