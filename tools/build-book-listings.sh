#!/bin/sh
# Publish text from the same archive readers download for the workbook.
set -eu
cd "$(dirname "$0")/.."
archive=website/public/book/assets/workbook-compiler.tar.gz
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT HUP INT TERM
mkdir -p "$scratch/download"
tar -xzf "$archive" -C "$scratch/download"
node website/.vitepress/build-book-listings.mjs "$scratch/download"
