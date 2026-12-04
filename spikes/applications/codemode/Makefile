SXML ?= $(or $(wildcard $(abspath ../query-compile/build/sxml/apps/sxml)),sxml)
ZIG ?= zig
export SXML ZIG

.PHONY: build demo check check-reference
build:
	../query-compile/sxml compile . --target all --out build/compiled
demo: build
	node demo.mjs
check: build
	node tests/compiled.mjs
check-reference:
	../query-compile/compile-reference app.xml --target wasm --out build
	node test.mjs
	python3 tests/build.py
