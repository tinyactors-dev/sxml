// Cross-language host API scenarios from bindings/host/api.json.
// Verifies that the JavaScript binding matches the generated host contract
// and executes every declarative scenario in bindings/host/api.xml.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { env } from 'node:process';
import { describe, test, type TestContext } from 'node:test';
import { pathToFileURL } from 'node:url';

import {
  load,
  SxmlError,
  type BundleEntryEncoding,
  type BundleEntryKind,
  type ExiAlignment,
  type ProgramLanguage,
  type ResourceKind,
  type ValidationMode,
} from '../src/index.ts';
import { RESOURCE_KINDS, SXML_STATUS } from '../src/generated.ts';

const wasmPath = env.SXML_WASM_PATH;
if (wasmPath === undefined) {
  throw new Error('set SXML_WASM_PATH to the sxml.wasm to test');
}
const sxml = await load({ wasm: pathToFileURL(wasmPath) });

interface ApiScenario {
  id: string;
  summary: string;
  expectedFailures?: Record<string, string>;
  features: string[];
  documents: { uri: string; text: string }[];
  resources: { kind: ResourceKind; uri: string; text: string }[];
  step: {
    kind:
      | 'xpath'
      | 'xquery'
      | 'transform'
      | 'validate'
      | 'schematron'
      | 'exi-roundtrip'
      | 'bundle-run';
    text: string;
    baseUri?: string;
    mode?: ValidationMode;
    alignment?: ExiAlignment;
    entrypointUri?: string;
    entrypointLanguage?: ProgramLanguage;
    entryUri?: string;
    entries?: {
      path: string;
      uri: string;
      kind: BundleEntryKind;
      encoding: BundleEntryEncoding;
      text: string;
    }[];
  };
  expect: {
    status: string;
    code?: string;
    output?: string;
    validity?: string;
    valid?: boolean;
  };
}

interface ApiSpec {
  constants: Record<string, number>;
  enums: Record<string, { values: { name: string; label: string; value: number }[] }>;
  scenarios: ApiScenario[];
}

const apiSpec: ApiSpec = JSON.parse(
  readFileSync(new URL('../../host/api.json', import.meta.url), 'utf8'),
);

describe('host API contract', () => {
  test('generated ResourceKind list matches all sxml_resource_kind values', () => {
    const rkEnum = apiSpec.enums['sxml_resource_kind'];
    assert.ok(rkEnum !== undefined);
    const expected = rkEnum.values.map((v) => v.label);
    assert.deepEqual([...RESOURCE_KINDS], expected);
    assert.ok(RESOURCE_KINDS.includes('full-text-stop-words'));
    assert.ok(RESOURCE_KINDS.includes('full-text-thesaurus'));
    assert.ok(RESOURCE_KINDS.includes('exi-schema'));
  });

  test('generated SXML_STATUS constants match api.json', () => {
    const statusEnum = apiSpec.enums['sxml_status'];
    assert.ok(statusEnum !== undefined);
    for (const v of statusEnum.values) {
      const shortName = v.name.replace(/^SXML_STATUS_/, '') as keyof typeof SXML_STATUS;
      assert.equal(SXML_STATUS[shortName], v.value);
    }
  });
});

// The fields of api.json's scenarios this runner acts on. A scenario with any
// other field fails, so a field the runner would ignore cannot pass unseen.
const HANDLED_FIELDS = new Set([
  'id', 'summary', 'features', 'documents', 'documents[].uri', 'documents[].text',
  'resources', 'resources[].kind', 'resources[].uri', 'resources[].text',
  'step', 'step.kind', 'step.text', 'step.baseUri', 'step.mode', 'step.alignment',
  'step.entrypointUri', 'step.entrypointLanguage', 'step.entryUri', 'step.entries',
  'step.entries[].path', 'step.entries[].uri', 'step.entries[].kind',
  'step.entries[].encoding', 'step.entries[].text',
  'expect', 'expect.status', 'expect.code', 'expect.output', 'expect.validity', 'expect.valid',
  'expectedFailures',
]);

function fieldsOf(value: unknown, path: string): string[] {
  if (Array.isArray(value)) return value.flatMap((item) => fieldsOf(item, `${path}[]`));
  if (value === null || typeof value !== 'object' || path === 'expectedFailures') return [];
  return Object.entries(value).flatMap(([key, child]) => {
    const field = path === '' ? key : `${path}.${key}`;
    return [field, ...fieldsOf(child, field)];
  });
}

// Runs a scenario; one api.xml marks as failing in JavaScript must fail.
function expecting(t: TestContext, scenario: ApiScenario, run: () => void): void {
  const reason = scenario.expectedFailures?.javascript;
  const unhandled = [...new Set(fieldsOf(scenario, ''))].filter((field) => !HANDLED_FIELDS.has(field));
  const all = () => {
    if (unhandled.length > 0) assert.fail(`the runner does not handle ${unhandled.join(', ')}`);
    run();
  };
  if (reason === undefined) {
    all();
    return;
  }
  try {
    all();
  } catch (error) {
    t.diagnostic(`expected failure (${reason}): ${error instanceof Error ? error.message.split('\n')[0] : String(error)}`);
    return;
  }
  assert.fail(`${scenario.id} passes now: remove its <expected-failure binding="javascript"> (${reason}) from bindings/host/api.xml`);
}

describe('host API scenarios', () => {
  for (const scenario of apiSpec.scenarios) {
    test(`${scenario.id}: ${scenario.summary}`, (t) => expecting(t, scenario, () => {
      const resolverMap = new Map<string, { kind: ResourceKind; text: string }>();
      for (const r of scenario.resources) {
        resolverMap.set(`${r.kind}\0${r.uri}`, { kind: r.kind, text: r.text });
      }
      const processor = sxml.createProcessor({
        features: scenario.features.length > 0 ? scenario.features : undefined,
        resolver: (req) => resolverMap.get(`${req.kind}\0${req.absoluteUri}`)?.text,
      });

      const parsedDocs = scenario.documents.map((d) => processor.parse(d.text, { uri: d.uri }));
      const context = parsedDocs[0];
      const expectOk = scenario.expect.status === 'SXML_STATUS_OK';

      const runStep = () => {
        switch (scenario.step.kind) {
          case 'xpath': {
            const val = processor.evaluate(scenario.step.text, { context });
            try {
              const out = val.serialize({ method: 'text' });
              if (scenario.expect.output !== undefined) {
                assert.equal(out, scenario.expect.output);
              }
            } finally {
              val.dispose();
            }
            return;
          }
          case 'xquery': {
            const query = processor.compileQuery(scenario.step.text, {
              baseUri: scenario.step.baseUri,
            });
            try {
              const val = query.evaluate({ context });
              try {
                const out = query.serialize(val);
                if (scenario.expect.output !== undefined) {
                  assert.equal(out, scenario.expect.output);
                }
              } finally {
                val.dispose();
              }
            } finally {
              query.dispose();
            }
            return;
          }
          case 'transform': {
            const stylesheet = processor.compileStylesheet(scenario.step.text);
            try {
              const res = stylesheet.transform({
                source: context,
              });
              try {
                if (scenario.expect.output !== undefined) {
                  assert.equal(res.output, scenario.expect.output);
                }
              } finally {
                res.value?.dispose();
                for (const d of res.resultDocuments) {
                  d.value?.dispose();
                }
              }
            } finally {
              stylesheet.dispose();
            }
            return;
          }
          case 'validate': {
            assert.ok(context !== undefined);
            const schema = processor.compileSchema(scenario.step.text);
            try {
              const res = schema.validate(context, { mode: scenario.step.mode });
              try {
                if (scenario.expect.validity !== undefined) {
                  assert.equal(res.validity, scenario.expect.validity);
                }
              } finally {
                res.document?.dispose();
              }
            } finally {
              schema.dispose();
            }
            return;
          }
          case 'schematron': {
            assert.ok(context !== undefined);
            const sch = processor.compileSchematron(scenario.step.text);
            try {
              const res = sch.validate(context);
              if (scenario.expect.valid !== undefined) {
                assert.equal(res.valid, scenario.expect.valid);
              }
            } finally {
              sch.dispose();
            }
            return;
          }
          case 'exi-roundtrip': {
            assert.ok(context !== undefined);
            const bytes = processor.encodeExi(context, { alignment: scenario.step.alignment });
            const decoded = processor.parseExi(bytes);
            try {
              const out = decoded.serialize({ method: 'xml', 'omit-xml-declaration': true });
              if (scenario.expect.output !== undefined) {
                assert.equal(out, scenario.expect.output);
              }
            } finally {
              decoded.dispose();
            }
            return;
          }
          case 'bundle-run': {
            const entries = (scenario.step.entries ?? []).map((entry) => ({
              path: entry.path,
              uri: entry.uri,
              kind: entry.kind,
              encoding: entry.encoding,
              content: entry.text,
            }));
            const archive = processor.writeBundle({
              entrypointUri: scenario.step.entrypointUri,
              entrypointLanguage: scenario.step.entrypointLanguage,
              entries,
            });
            const value = processor.runBundle(archive, {
              entryUri: scenario.step.entryUri,
              context,
            });
            try {
              const out = value.serialize();
              if (scenario.expect.output !== undefined) {
                assert.equal(out, scenario.expect.output);
              }
            } finally {
              value.dispose();
            }
            return;
          }
        }
      };

      try {
        if (expectOk) {
          runStep();
        } else {
          assert.throws(runStep, (err: unknown) => {
            assert.ok(err instanceof SxmlError, `expected SxmlError, got ${String(err)}`);
            const expectedStatus = scenario.expect.status.replace(/^SXML_STATUS_/, '');
            assert.equal(err.status, expectedStatus);
            if (scenario.expect.code !== undefined) {
              assert.equal(err.code, scenario.expect.code);
            }
            return true;
          });
        }
      } finally {
        for (const d of parsedDocs) {
          d.dispose();
        }
        processor.dispose();
      }
    }));
  }
});
