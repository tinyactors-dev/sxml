#!/bin/sh
# Freeze or verify the actual command help used by the website.
set -eu
cd "$(dirname "$0")/.."
program=${1:-build/release/apps/sxml}
mode=${2:---check}
case "$mode" in --check|--write) ;; *) echo "Use --check or --write" >&2; exit 2 ;; esac
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT HUP INT TERM
LC_ALL=C "$program" --help >"$scratch/index.txt"
commands=$(sed -n 's/^[[:space:]]*&sxml_\([a-z]*\)_command,.*$/\1/p' apps/sxml/program.c)
for command in help $commands; do
    LC_ALL=C "$program" help "$command" >"$scratch/$command.txt"
done
destination=website/documentation/cli-help
if [ "$mode" = --check ]; then
    diff -ru "$destination" "$scratch"
else
    mkdir -p "$destination"
    for old in "$destination"/*.txt; do
        if [ -f "$old" ] && [ ! -f "$scratch/${old##*/}" ]; then rm "$old"; fi
    done
    cp "$scratch"/*.txt "$destination/"
fi
