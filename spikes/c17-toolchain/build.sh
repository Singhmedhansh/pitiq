#!/bin/sh
# Pure-C17 toolchain validation build. No C++ compiler is invoked.
set -eu
cd "$(dirname "$0")"
WARN="-std=c17 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes -Werror"
CORE="src/memory.c src/slist.c src/pcg32.c src/spike.c"
SYSROOT=../../../toolchain/wasi-sysroot-25.0
BUILTINS=../../../toolchain/libclang_rt.builtins-wasm32-wasi-25.0/libclang_rt.builtins-wasm32.a
mkdir -p out

gcc   $WARN -O2 -Isrc $CORE src/cli.c -o out/cli-gcc
clang $WARN -O2 -Isrc $CORE src/cli.c -o out/cli-clang
# Unity (third-party) is compiled on its own so engine code keeps -Werror.
gcc -std=c17 -O1 -g -fsanitize=address,undefined -c vendor/unity/unity.c -o out/unity.o
gcc   $WARN -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Isrc -Ivendor/unity \
      -Wno-missing-prototypes $CORE tests/test_slist.c out/unity.o -o out/test-asan
clang --target=wasm32-wasip1 --sysroot=$SYSROOT $WARN -Os -mexec-model=reactor \
      -Isrc $CORE src/api.c -nodefaultlibs -lc $BUILTINS -o out/pitiq-spike.wasm
echo "build ok"
