// wasm-loader.js — loads pitiq.wasm (compiled from the C17 engine) in a browser
// worker or in Node, and wraps its exported C functions. Plain JavaScript so
// the same file serves the web app and the Node test scripts.
//
// The engine needs only four WASI functions. This shim supplies them:
//   clock_time_get -> performance.now() (used only to time benchmarks/searches)
//   fd_write       -> console (unused in normal runs)
//   fd_seek, fd_close -> report "not supported"

const ERRNO_SUCCESS = 0;
const ERRNO_BADF = 8;

function makeWasi(getMemory) {
  const textDecoder = new TextDecoder();
  return {
    clock_time_get(_clockId, _precision, resultPointer) {
      const nanoseconds = BigInt(Math.round(performance.now() * 1e6));
      new DataView(getMemory().buffer).setBigUint64(resultPointer, nanoseconds, true);
      return ERRNO_SUCCESS;
    },
    fd_write(fd, iovs, iovsLength, writtenPointer) {
      const view = new DataView(getMemory().buffer);
      let written = 0;
      let text = '';
      for (let i = 0; i < iovsLength; i++) {
        const pointer = view.getUint32(iovs + i * 8, true);
        const length = view.getUint32(iovs + i * 8 + 4, true);
        text += textDecoder.decode(new Uint8Array(getMemory().buffer, pointer, length));
        written += length;
      }
      if (text) (fd === 2 ? console.error : console.log)(text);
      view.setUint32(writtenPointer, written, true);
      return ERRNO_SUCCESS;
    },
    fd_seek() { return ERRNO_BADF; },
    fd_close() { return ERRNO_BADF; },
  };
}

export async function loadEngine(wasmBytes) {
  let memory = null;
  const { instance } = await WebAssembly.instantiate(wasmBytes, {
    wasi_snapshot_preview1: makeWasi(() => memory),
  });
  const exports = instance.exports;
  memory = exports.memory;
  exports._initialize();
  const decoder = new TextDecoder();
  const encoder = new TextEncoder();

  /** Reads a NUL-terminated JSON string returned by an api_*_json function. */
  function text(pointer) {
    const length = exports.api_result_length();
    return decoder.decode(new Uint8Array(memory.buffer, pointer, length));
  }
  function json(pointer) {
    return JSON.parse(text(pointer));
  }
  /** Copies a JS string into WASM memory (caller frees). */
  function cString(value) {
    const bytes = encoder.encode(value);
    const pointer = exports.api_alloc(bytes.length + 1);
    const view = new Uint8Array(memory.buffer, pointer, bytes.length + 1);
    view.set(bytes);
    view[bytes.length] = 0;
    return pointer;
  }
  /** Copies an array of int32 into WASM memory (caller frees). */
  function int32Array(values) {
    const pointer = exports.api_alloc(Math.max(4, values.length * 4));
    new Int32Array(memory.buffer, pointer, values.length).set(values);
    return pointer;
  }
  return { exports, get memory() { return memory; }, text, json, cString, int32Array };
}
