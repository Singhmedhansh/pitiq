// Types for wasm-loader.js (plain JS so Node scripts can share it).
/* eslint-disable @typescript-eslint/no-explicit-any */
export function loadEngine(bytes: ArrayBuffer | Uint8Array): Promise<{
  exports: Record<string, any>;
  readonly memory: WebAssembly.Memory;
  text(pointer: number): string;
  json<T = Record<string, any>>(pointer: number): T;
  cString(value: string): number;
  int32Array(values: number[]): number;
}>;
