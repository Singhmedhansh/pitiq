#!/bin/sh
# Builds engine/ (pure C17) into web/public/pitiq.wasm with clang + the WASI SDK sysroot.
# No Emscripten and no C++ compiler. Set WASI_SYSROOT / WASI_BUILTINS to override paths.
set -eu
cd "$(dirname "$0")/.."
SYSROOT="${WASI_SYSROOT:-$HOME/toolchain/wasi-sysroot-25.0}"
BUILTINS="${WASI_BUILTINS:-$HOME/toolchain/libclang_rt.builtins-wasm32-wasi-25.0/libclang_rt.builtins-wasm32.a}"
[ -d "$SYSROOT" ] || SYSROOT=/home/claude/toolchain/wasi-sysroot-25.0
[ -f "$BUILTINS" ] || BUILTINS=/home/claude/toolchain/libclang_rt.builtins-wasm32-wasi-25.0/libclang_rt.builtins-wasm32.a
python3 -I scripts/gen_source_hashes.py
mkdir -p build-wasm web/public
SOURCES=$(find engine/src -name '*.c' | sort)
clang --target=wasm32-wasip1 --sysroot="$SYSROOT" -std=c17 -O2 \
    -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes -Werror \
    -Wno-missing-prototypes \
    -mexec-model=reactor -Iengine/include -Iengine/generated \
    $SOURCES engine/api/pitiq_api.c \
    -nodefaultlibs -lc "$BUILTINS" \
    -Wl,-z,stack-size=1048576 -Wl,--initial-memory=16777216 \
    -o build-wasm/pitiq.wasm
cp build-wasm/pitiq.wasm web/public/pitiq.wasm
node -e '
const fs=require("fs");const m=new WebAssembly.Module(fs.readFileSync("build-wasm/pitiq.wasm"));
console.log("pitiq.wasm:", fs.statSync("build-wasm/pitiq.wasm").size, "bytes; imports:",
  JSON.stringify(WebAssembly.Module.imports(m).map(i=>i.module+"."+i.name)), "; exports:", WebAssembly.Module.exports(m).length);'
