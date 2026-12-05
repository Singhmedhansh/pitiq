#!/bin/sh
# Runs every check and saves the outputs under results/.
set -u
cd "$(dirname "$0")"
R=results; mkdir -p $R
{
  echo "# PitIQ C17 toolchain validation — $(date -u '+%Y-%m-%dT%H:%M:%SZ')"
  echo "gcc:   $(gcc --version | head -1)"
  echo "clang: $(clang --version | head -1)"
  echo "node:  $(node --version)"
  echo "chrome: $(google-chrome --version)"
} > $R/00-environment.txt

./build.sh > $R/01-build.txt 2>&1; echo "exit=$?" >> $R/01-build.txt
echo "--- C++ compiler invoked by build.sh? (grep for g++/clang++/.cpp)" >> $R/01-build.txt
grep -nE 'g\+\+|clang\+\+|\.cpp' build.sh >> $R/01-build.txt || echo "none" >> $R/01-build.txt

out/test-asan > $R/02-unit-tests-asan-ubsan.txt 2>&1; echo "exit=$?" >> $R/02-unit-tests-asan-ubsan.txt

out/cli-gcc   > $R/03-native-gcc.json
out/cli-clang > $R/03-native-clang.json
node web/run-node.mjs > $R/04-wasm-node.json 2>/dev/null
node web/run-browser.mjs > $R/05-wasm-chrome.json 2> $R/05-wasm-chrome-log.txt

node -e '
const fs=require("fs");const m=new WebAssembly.Module(fs.readFileSync("out/pitiq-spike.wasm"));
console.log("size_bytes", fs.statSync("out/pitiq-spike.wasm").size);
console.log("imports", JSON.stringify(WebAssembly.Module.imports(m)));
console.log("exports", WebAssembly.Module.exports(m).map(e=>e.name).join(","));' > $R/06-wasm-module.txt

{
  echo "Comparing native gcc, native clang, WASM in Node, WASM in Chrome:"
  for f in 03-native-clang.json 04-wasm-node.json 05-wasm-chrome.json; do
    if cmp -s $R/03-native-gcc.json $R/$f; then echo "IDENTICAL  03-native-gcc.json == $f"; else echo "DIFFERENT  03-native-gcc.json != $f"; fi
  done
  cat $R/03-native-gcc.json
} > $R/07-consistency.txt
cat $R/*.txt
