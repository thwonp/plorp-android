#!/bin/bash
# On the build host: build/out/corerun, the core test tool.
set -eu; cd "$(dirname "$0")/../.."; mkdir -p build/out
"$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android29-clang" -O2 -Wall -Iexternal/diatom/src \
  -o build/out/corerun cores/harness/corerun.c -lEGL -lGLESv3 -ldl
