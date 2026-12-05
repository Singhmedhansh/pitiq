// Tiny request/response layer over postMessage, used by every worker.
export interface RpcRequest { id: number; method: string; args: unknown[] }
export interface RpcResponse { id: number; result?: unknown; error?: string; progress?: unknown }

export type Handlers = Record<string, (...args: never[]) => unknown>;

/** Inside a worker: answers requests by calling the named handler. */
export function serve(handlers: Handlers, onProgress?: (send: (id: number, progress: unknown) => void) => void) {
  const scope = self as unknown as DedicatedWorkerGlobalScope;
  const send = (id: number, progress: unknown) => scope.postMessage({ id, progress } satisfies RpcResponse);
  onProgress?.(send);
  scope.onmessage = async (event: MessageEvent<RpcRequest>) => {
    const { id, method, args } = event.data;
    const handler = handlers[method] as ((...a: unknown[]) => unknown) | undefined;
    try {
      if (!handler) throw new Error(`Unknown engine method ${method}`);
      const result = await handler(...args, id);
      const transfer = result instanceof Object && 'frameBuffer' in result ? [(result as { frameBuffer: ArrayBuffer }).frameBuffer] : [];
      scope.postMessage({ id, result } satisfies RpcResponse, transfer);
    } catch (error) {
      scope.postMessage({ id, error: error instanceof Error ? error.message : String(error) } satisfies RpcResponse);
    }
  };
}

/** On the page: calls worker methods and returns promises. */
export class RpcClient {
  private nextId = 1;
  private pending = new Map<number, { resolve: (v: unknown) => void; reject: (e: Error) => void; onProgress?: (p: unknown) => void }>();
  constructor(private worker: Worker) {
    worker.onmessage = (event: MessageEvent<RpcResponse>) => {
      const { id, result, error, progress } = event.data;
      const entry = this.pending.get(id);
      if (!entry) return;
      if (progress !== undefined) { entry.onProgress?.(progress); return; }
      this.pending.delete(id);
      if (error !== undefined) entry.reject(new Error(error));
      else entry.resolve(result);
    };
    worker.onerror = (event) => {
      for (const entry of this.pending.values()) entry.reject(new Error(event.message || 'The engine worker stopped.'));
      this.pending.clear();
    };
  }
  call<T>(method: string, args: unknown[] = [], onProgress?: (p: unknown) => void): Promise<T> & { requestId: number } {
    const id = this.nextId++;
    const promise = new Promise<T>((resolve, reject) => {
      this.pending.set(id, { resolve: resolve as (v: unknown) => void, reject, onProgress });
      this.worker.postMessage({ id, method, args } satisfies RpcRequest);
    }) as Promise<T> & { requestId: number };
    promise.requestId = id;
    return promise;
  }
  terminate() { this.worker.terminate(); }
}
