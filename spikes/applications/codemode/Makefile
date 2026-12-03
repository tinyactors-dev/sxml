SXML ?= sxml
ZIG ?= zig
export SXML ZIG

.PHONY: build demo check
build:
	../query-compile/compile app.xml --target wasm --out build
demo:
	node demo.mjs
check: build
	node test.mjs
	python3 tests/build.py
