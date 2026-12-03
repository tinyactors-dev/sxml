#!/bin/sh
# Publish text from the same archive readers download for the workbook.
set -eu
cd "$(dirname "$0")/.."
archive=website/public/book/assets/workbook-compiler.tar.gz
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT HUP INT TERM
mkdir -p "$scratch/download"
tar -xzf "$archive" -C "$scratch/download"
mkdir -p "$scratch/download/c-lab"
cp docs/book/c-lab/example.c docs/book/c-lab/*.xml docs/book/c-lab/example.ll \
    spikes/c-bootstrap/emit.xsl "$scratch/download/c-lab/"
node website/.vitepress/build-book-listings.mjs "$scratch/download"
