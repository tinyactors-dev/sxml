#!/bin/sh
# Runs only the lint gates (docs/DECISIONS.md, D17): the ctest tests labelled
# `lint` in the debug preset (cmake/SxmlLint.cmake). A plain `ctest` in
# build/debug runs them too, with every other test.
# Usage: tools/lint.sh [ctest arguments, e.g. -j4 or -R clang-tidy/src/ir.c]
# Needs: the tools pinned in mise.toml (clang, conda:clang-tools,
#        conda:llvm-tools), cmake, ninja, python3 and `npm ci --prefix tools`.
set -eu

repository_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$repository_root"

cmake --preset debug >/dev/null
cmake --build --preset debug
ctest --preset debug -L lint "$@"
