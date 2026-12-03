import { open, mkdtemp, writeFile, rename, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { performance } from "node:perf_hooks";
import assert from "node:assert/strict";

const input = process.argv[2];
if (!input) throw Error("Usage: node probe.mjs ID_COLUMN_IMAGE");
const blockSizes = [4096, 65536, 1048576];
const file = await open(input, "r");
try {
    const {size} = await file.stat();
    const header = Buffer.alloc(16);
    assert.equal((await file.read(header, 0, 16, 0)).bytesRead, 16);
    assert.equal(header.toString("ascii", 0, 8), "SXMLID01");
    assert.equal(Number(header.readBigUInt64LE(8)) * 8 + 16, size);
    for (const blockSize of blockSizes) {
        const timings = [];
        for (let trial = 0; trial < 3; trial++) {
            // Fixed memory window. The host can copy into a Wasm instance
            // without exposing a native pointer to that instance.
            const pages = Math.ceil(blockSize / 65536);
            const memory = new WebAssembly.Memory({initial: pages, maximum: pages});
            const buffer = Buffer.from(memory.buffer);
            const view = new DataView(memory.buffer);
            const begin = performance.now();
            let requests = 0;
            let matches = 0;
            for (let offset = 16; offset < size; offset += blockSize) {
                const needed = Math.min(blockSize, size - offset);
                let used = 0;
                while (used < needed) {
                    const reply = await file.read(buffer, used, needed - used, offset + used);
                    assert(reply.bytesRead > 0, "Early EOF");
                    used += reply.bytesRead;
                    requests++;
                }
                for (let offset = 0; offset < needed; offset += 8) {
                    matches += Number(view.getBigInt64(offset, true) % 97n === 0n);
                }
            }
            assert.equal(matches, 43897);
            timings.push(performance.now() - begin);
            if (trial === 2) {
                timings.sort((a, b) => a - b);
                console.log({blockSize, requests, wasmBytes: memory.buffer.byteLength,
                             medianMs: timings[1], matches});
            }
        }
    }
} finally {
    await file.close();
}

// Open the generation, not the current path again for each read. A writer
// can replace the manifest while a reader still owns its prior generation.
const directory = await mkdtemp(join(tmpdir(), "sxml-snapshots-"));
try {
    const manifest = join(directory, "current");
    await writeFile(manifest, "one");
    const reader = await open(manifest, "r");
    try {
        await writeFile(join(directory, "draft"), "two");
        await rename(join(directory, "draft"), manifest);
        const next = await open(manifest, "r");
        try {
            assert.equal(await next.readFile("utf8"), "two");
            assert.equal(await reader.readFile("utf8"), "one");
        } finally {
            await next.close();
        }
    } finally {
        await reader.close();
    }
    console.log("Open old generation and newly published generation read correctly");
} finally {
    await rm(directory, {recursive: true});
}
