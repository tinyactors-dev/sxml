#!/bin/sh
set -eu
cd "$(dirname "$0")"
sxml=${SXML:-sxml}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"$sxml" xquery --context-item=wire.xml lower.xq > "$tmp/plan.xml"
for target in js c; do
  "$sxml" xquery --method=text --context-item="$tmp/plan.xml" --param=target="$target" emit.xq > "$tmp/$target"
done
cp "$tmp/js" wire.mjs
cp "$tmp/c" wire.h
"${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror -ffreestanding -fno-builtin -c h2.c -o "$tmp/h2.o"
"${AR:-ar}" rcs "$tmp/libh2wire.a" "$tmp/h2.o"
cp "$tmp/libh2wire.a" libh2wire.a
if [ -n "${ZIG:-}" ]; then
  "$ZIG" cc -target wasm32-freestanding -O2 -ffreestanding -fno-builtin -nostdlib \
    -Wl,--no-entry -Wl,--export=h2_init -Wl,--export=h2_feed -Wl,--export=h2_finish \
    -Wl,--export=h2_reader_size -Wl,--export=__heap_base h2.c -o "$tmp/h2.wasm"
  cp "$tmp/h2.wasm" h2.wasm
fi
