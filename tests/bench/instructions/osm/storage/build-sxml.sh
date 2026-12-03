#!/usr/bin/env bash
set -euo pipefail
if (( $# < 3 || $# > 4 )); then
  echo 'Usage: build-sxml.sh SXML_SOURCE SXML_RELEASE_BUILD OUTPUT [direct]' >&2
  exit 2
fi
root=$(cd "$(dirname "$0")" && pwd)
source=$1
build=$2
output=$3
flags=()
if [[ ${4:-} == direct ]]; then flags+=(-DBENCH_DIRECT_READER); fi
"${CC:-cc}" -O3 -Wall -Wextra -Werror "${flags[@]}" -I"$source/include" "$root/sxml-bench.c" "$root/native.c" \
  -Wl,--start-group "$build/libsxml.a" "$build"/grammars/*.a \
  "$build/third_party/libsxml_tree_sitter.a" "$build/third_party/mpdecimal/libsxml_mpdecimal.a" \
  -Wl,--end-group -lm -o "$output"
