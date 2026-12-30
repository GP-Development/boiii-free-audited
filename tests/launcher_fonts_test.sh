#!/bin/sh
# The launcher's fonts go into both programs, and ImGui's font reader isn't made
# for files from strangers. So they have to stay the reviewed ones.
# Run from the repository root: sh tests/launcher_fonts_test.sh
set -eu

cd src/client/resources/fonts

# Lines such as "<hash>  <file>.ttf" in the README
hashes="$(grep -E '^[0-9a-f]{64}  [A-Za-z-]+\.ttf$' README.md)"
echo "$hashes" | sha256sum --check --strict

# Every font needs a hash
for font in *.ttf; do
  echo "$hashes" | grep -qF "  $font" || {
    echo "$font has no hash in README.md"
    exit 1
  }
done
