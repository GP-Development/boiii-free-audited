#!/bin/sh
# Run from the repository root: sh tests/registry_key_test.sh
# Runs the Windows code on Linux, with a new and empty registry that is deleted
# afterwards. Needs wine64 and the mingw-w64 g++
set -eu
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
# The included headers are ones that MSVC's own headers bring in
x86_64-w64-mingw32-g++-posix -std=c++23 -fpermissive -w -static -Isrc/common \
  -include cstring -include stdexcept -include utility \
  tests/registry_key_test.cpp src/common/utils/nt.cpp \
  src/common/utils/string.cpp src/common/utils/memory.cpp -o "$out/test.exe"
env -i PATH="$PATH" HOME="$out" WINEPREFIX="$out/wine" WINEDEBUG=-all \
  "$(command -v wine64 || echo /usr/lib/wine/wine64)" "$out/test.exe"
