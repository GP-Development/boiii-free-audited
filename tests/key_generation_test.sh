#!/bin/sh
# Run from the repository root: sh tests/key_generation_test.sh
# Runs the Windows code on Linux. Needs clang, wine64 and the mingw-w64 g++, and
# the submodules gsl-lite, libtomcrypt and libtommath
set -eu
crypt=deps/libtomcrypt/src
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
mkdir "$out/lib"
gcc=x86_64-w64-mingw32-gcc-posix
gxx=x86_64-w64-mingw32-g++-posix
gxx_headers="$(dirname "$($gxx -print-libgcc-file-name)")/include/c++"
# The same defines as deps/premake/libtomcrypt.lua and libtommath.lua
flags="-w -DLTC_NO_FAST -DLTC_NO_PROTOTYPES -DLTC_NO_RSA_BLINDING -DLTC_NO_FILE
  -DARGTYPE=4 -DLTM_DESC -DUSE_LTM -I$crypt/headers -Ideps/libtommath"
# Headers that MSVC's own headers bring in
cxxflags="-std=c++23 -fpermissive -Isrc/common -Ideps/gsl-lite/include
  -include cstring -include stdexcept -include utility -include optional"

{
  find "$crypt" -name '*.c' ! -name '*tab.c' ! -path '*/ocb3/*'
  ls deps/libtommath/*.c
} | xargs -P "$(nproc)" -I{} sh -c \
  "$gcc -c -O1 $(echo $flags) -DLTC_SOURCE {} -o $out/lib/\$(echo {} | tr / _).o"
x86_64-w64-mingw32-ar rcs "$out/lib.a" "$out"/lib/*.o

for name in nt string memory; do
  $gxx -c $flags $cxxflags "src/common/utils/$name.cpp" -o "$out/$name.o" &
done
clang="clang++ --target=x86_64-w64-mingw32 -fms-extensions
  -fdelayed-template-parsing -isystem $gxx_headers
  -isystem $gxx_headers/x86_64-w64-mingw32"
$clang -c $flags $cxxflags tests/key_generation_test.cpp -o "$out/test.o" &
$clang -c $flags $cxxflags src/common/utils/cryptography.cpp -o "$out/crypt.o" &

# Windows' random number generator fails
$clang -c $flags $cxxflags -DBCryptGenRandom=failing_generator \
  src/common/utils/cryptography.cpp -o "$out/crypt_unseeded.o" &
echo 'long __stdcall failing_generator() { return 0xC0000001; }
  void *__imp_failing_generator = failing_generator;' >"$out/generator.c"
$gcc -c "$out/generator.c" -o "$out/generator.o"

# The library fails halfway through making a key
echo 'int failing_number() { return 9; }' >"$out/number.c"
$gcc -c "$out/number.c" -o "$out/number.o"
$gcc -c $flags -DLTC_SOURCE -Drand_bn_upto=failing_number \
  "$crypt/pk/ecc/ecc_make_key.c" -o "$out/make_key.o"

wait # A failed compilation leaves an object out, which stops the first link

link() { # name, objects
  name="$1"
  shift
  $gxx -static -o "$out/$name.exe" "$out/test.o" "$out/nt.o" "$out/string.o" \
    "$out/memory.o" "$@" "$out/lib.a" -lbcrypt -lversion 2>"$out/link.log" ||
    { cat "$out/link.log" && exit 1; }
}
link normal "$out/crypt.o"
link unseeded "$out/crypt_unseeded.o" "$out/generator.o"
link generation "$out/crypt.o" "$out/make_key.o" "$out/number.o"

run() { # Uses a new, empty Windows folder and registry
  env -i PATH="$PATH" HOME="$out" WINEPREFIX="$out/wine" WINEDEBUG=-all \
    "$(command -v wine64 || echo /usr/lib/wine/wine64)" "$@"
}
run "$out/normal.exe"
run "$out/generation.exe" generation-fails
# Has to stop before it can make a key
if run "$out/unseeded.exe" >"$out/unseeded.log" 2>&1 ||
  grep -q passed "$out/unseeded.log"; then
  echo "FAILED: runs without a seed"
  exit 1
fi
grep -q "Failed to seed" "$out/unseeded.log" ||
  { cat "$out/unseeded.log" && exit 1; }
echo "passed: stops without a seed"
