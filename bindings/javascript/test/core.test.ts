// Tests of a processor over core alone (D342, D343): the package's calls
// through sxml_call, beside the host shim until the package moves over
// (ctest javascript/core, wasm preset). SXML_WASM_PATH names the
// sxml.wasm to load.
import assert from 'node:assert/strict';
import { env } from 'node:process';
import { describe, test } from 'node:test';
import { pathToFileURL } from 'node:url';

import * as C from '../src/core-types.ts';
import { CORE_ENUM } from '../src/core-types.ts';
import { CoreProcessor, type CoreAnswer, type CoreResourceRequest } from '../src/core-processor.ts';
import { load, SxmlError } from '../src/index.ts';

const wasmPath = env.SXML_WASM_PATH;
if (wasmPath === undefined) {
  throw new Error('set SXML_WASM_PATH to the sxml.wasm to test');
}
const sxml = await load({ wasm: pathToFileURL(wasmPath) });

/** Order documents by URI, one of them streamed a byte at a time. */
function orders(request: CoreResourceRequest): CoreAnswer {
  switch (request.absoluteUri) {
    case 'urn:order:1':
      return "<order><item qty='2'/><item qty='3'/></order>";
    case 'urn:order:2':
      return [...new TextEncoder().encode("<order><item qty='5'/></order>")].map((byte) => Uint8Array.of(byte));
    case 'urn:order:broken':
      throw new Error('the order service is down');
    default:
      return undefined;
  }
}

function coreProcessor(
  resolver: ((request: CoreResourceRequest) => CoreAnswer) | undefined,
  failingAllocationNumber = 0,
): CoreProcessor {
  return new CoreProcessor(sxml.core, {
    resolver,
    features: sxml.features,
    collationData: () => undefined,
    failingAllocationNumber,
    locations: 0,
    stepLimit: 0,
    codeLanguages: 0,
    error: (failure) => new SxmlError(failure),
  });
}

/** Compiles, evaluates and serializes by the text method, as sxml
 *  xpath does. */
function evaluateText(processor: CoreProcessor, expression: string): string {
  const compiled = processor.compile(expression, [], undefined, '');
  try {
    const value = processor.evaluate(compiled, undefined, []);
    try {
      const bytes = processor.calling((call) => {
        const request = call.arena.struct(C.SerializationRequest);
        request.value.copyFrom(value.sequence);
        request.serializationParameters.serializationMethod = CORE_ENUM.SerializationMethod.TEXT;
        request.errorRecord = call.record.coreAddress;
        return processor.writing(call, undefined, (stream) =>
          call.arena.call(C.SerializeSequenceFrame, (frame) => {
            frame.itemHeap = processor.itemHeap;
            frame.request = request.coreAddress;
            frame.outputStream.copyFrom(stream);
          }).returned,
        );
      });
      return new TextDecoder().decode(bytes);
    } finally {
      value.release();
    }
  } finally {
    compiled.release();
  }
}

describe('a processor over core', () => {
  test('answers fn:doc from the resolver, whole and streamed', () => {
    const processor = coreProcessor(orders);
    assert.equal(evaluateText(processor, "sum(doc('urn:order:1')//@qty)"), '5');
    assert.equal(evaluateText(processor, "sum(doc('urn:order:2')//@qty)"), '5');
    assert.equal(processor.destroy(), 0);
  });

  test("reads a static error's code and location from the error record", () => {
    const processor = coreProcessor(undefined);
    assert.throws(
      () => evaluateText(processor, '1 +'),
      (error: unknown) =>
        error instanceof SxmlError && error.status === 'STATIC_ERROR' && error.code === 'err:XPST0003' && error.lineNumber === 1,
    );
    assert.equal(processor.destroy(), 0);
  });

  test("binds its features' prefixes", () => {
    const processor = coreProcessor(undefined);
    assert.equal(evaluateText(processor, "namespace-uri-from-QName(xs:QName('lex:x'))"), 'urn:sxml:lex');
    assert.equal(processor.destroy(), 0);
  });

  test('rethrows what the resolver threw, and has no document without an answer', () => {
    const processor = coreProcessor(orders);
    assert.throws(() => evaluateText(processor, "doc('urn:order:broken')"), { message: 'the order service is down' });
    assert.throws(
      () => evaluateText(processor, "doc('urn:order:3')"),
      (error: unknown) => error instanceof SxmlError && error.codeLocalName === 'FODC0002',
    );
    assert.equal(processor.destroy(), 0);
  });

  test('leaves nothing allocated, and fails cleanly out of memory', () => {
    // Fail each allocation in turn until the whole run succeeds.
    let failing = 1;
    for (;;) {
      let processor: CoreProcessor;
      try {
        processor = coreProcessor(orders, failing);
      } catch (error) {
        assert.ok(error instanceof SxmlError && error.status === 'OUT_OF_MEMORY', String(error));
        failing += 1;
        continue;
      }
      let succeeded = false;
      try {
        assert.equal(evaluateText(processor, "sum(doc('urn:order:2')//@qty)"), '5');
        succeeded = true;
      } catch (error) {
        assert.ok(error instanceof SxmlError && error.status === 'OUT_OF_MEMORY', String(error));
      }
      assert.equal(processor.destroy(), 0, `allocation ${failing} leaked`);
      if (succeeded) {
        break;
      }
      failing += 1;
      assert.ok(failing < 100_000, 'the run never succeeded');
    }
    assert.ok(failing > 1);
  });
});
