/*
 * Precompiled programs and application bundles over core (D342, D343):
 * .sxmlc images (include/sxml/program.h) and .fast bundles
 * (include/sxml/bundle.h), as the Kotlin binding writes them (Program.kt,
 * Bundle.kt). A bundle belongs to no processor: it is opened with
 * sxml.wasm's malloc and mounted on processors as their first resolver.
 */
import { type Core, CoreArena } from './core-call.ts';
import * as C from './core-types.ts';
import { CORE_ENUM } from './core-types.ts';
import { type CoreCall, CoreExpression, type CoreOwned, type CoreProcessor, type ChunkedOutput } from './core-processor.ts';
import { CoreQuery, CoreSchematron, CoreStylesheet } from './core-languages.ts';

const OK = CORE_ENUM.Status.OK;

/** A compiled program: an expression, a query, a stylesheet or a
 *  Schematron schema. */
export type CoreProgram = CoreExpression | CoreQuery | CoreStylesheet | CoreSchematron;

/** The header of a .sxmlc image (sxml_program_header_info), its enums as
 *  core's numbers. */
export interface CoreProgramHeader {
  language: number;
  codeFormat: number;
  formatVersion: number;
  requiredOptionalFeaturesMask: number;
  payloadByteCount: number;
  nativeTableFingerprint: bigint;
  featuresFingerprint: bigint;
}

/** The header of a .sxmlc image, or the status that refused it. */
export function inspectProgram(core: Core, image: Uint8Array): CoreProgramHeader | number {
  return core.scoped((arena) => {
    const header = arena.struct(C.ProgramHeaderInfo);
    const status = arena.call(C.ProgramImageInspectFrame, (frame) => {
      arena.put(frame.imageBytes, image);
      frame.headerInfo = header.coreAddress;
    }).returned;
    if (status !== OK) {
      return status;
    }
    return {
      language: header.language,
      codeFormat: header.codeFormat,
      formatVersion: header.formatVersion,
      requiredOptionalFeaturesMask: header.requiredOptionalFeaturesMask,
      payloadByteCount: header.payloadByteCount,
      nativeTableFingerprint: header.nativeTableFingerprint,
      featuresFingerprint: header.featuresFingerprint,
    };
  });
}

/** The request that loads image into the processor of call. */
function loadRequest(call: CoreCall, image: Uint8Array): C.ProgramLoadRequest {
  const request = call.arena.struct(C.ProgramLoadRequest);
  request.processor = call.core.processor;
  call.arena.put(request.imageBytes, image);
  request.diagnostic = call.record.diagnostic.coreAddress;
  return request;
}

/** Loads a precompiled XPath expression and the names of its variables,
 *  NCName or Q{uri}local. */
export function loadExpression(core: CoreProcessor, image: Uint8Array): [CoreExpression, string[]] {
  return core.calling((call) => {
    const slot = call.slot();
    call.check(
      call.arena.call(C.XpathExpressionLoadFrame, (frame) => {
        frame.allocator.copyFrom(core.allocator);
        frame.request = loadRequest(call, image).coreAddress;
        frame.expression = slot;
      }).returned,
    );
    return expressionOf(core, call, call.read(slot));
  });
}

/** The expression loaded, which a call made, and the names of its
 *  variables, NCName or Q{uri}local; destroyed when they cannot be read. */
export function expressionOf(core: CoreProcessor, call: CoreCall, loaded: number): [CoreExpression, string[]] {
  const count = call.arena.call(C.XpathExpressionVariableCountFrame, (frame) => (frame.expression = loaded)).returned;
  const names: number[] = [];
  const variables: string[] = [];
  try {
    for (let index = 0; index < count; index += 1) {
      const declaration = call.arena.struct(C.VariableDeclaration);
      call.check(
        call.arena.call(C.XpathExpressionGetVariableFrame, (frame) => {
          frame.expression = loaded;
          frame.variableIndex = index;
          frame.declaration = declaration.coreAddress;
        }).returned,
      );
      names.push(declaration.variableName.index);
      variables.push(core.nameText(call, declaration.variableName.index));
    }
  } catch (failure) {
    call.arena.call(C.XpathExpressionDestroyFrame, (frame) => (frame.expression = loaded));
    throw failure;
  }
  return [new CoreExpression(core, loaded, names), variables];
}

export function loadQuery(core: CoreProcessor, image: Uint8Array): CoreQuery {
  return core.calling((call) => {
    const slot = call.slot();
    call.check(
      call.arena.call(C.XqueryQueryLoadFrame, (frame) => {
        frame.allocator.copyFrom(core.allocator);
        frame.request = loadRequest(call, image).coreAddress;
        frame.query = slot;
      }).returned,
    );
    return new CoreQuery(core, call.read(slot));
  });
}

export function loadStylesheet(core: CoreProcessor, image: Uint8Array): CoreStylesheet {
  return core.calling((call) => {
    const slot = call.slot();
    call.check(
      call.arena.call(C.XsltStylesheetLoadFrame, (frame) => {
        frame.allocator.copyFrom(core.allocator);
        frame.request = loadRequest(call, image).coreAddress;
        frame.stylesheet = slot;
      }).returned,
    );
    return new CoreStylesheet(core, call.read(slot));
  });
}

export function loadSchematron(core: CoreProcessor, image: Uint8Array): CoreSchematron {
  return core.calling((call) => {
    const slot = call.slot();
    call.check(
      call.arena.call(C.SchematronLoadFrame, (frame) => {
        frame.allocator.copyFrom(core.allocator);
        frame.request = loadRequest(call, image).coreAddress;
        frame.schematron = slot;
      }).returned,
    );
    return new CoreSchematron(core, call.read(slot));
  });
}

/** The program view of a compiled program. */
function programView(arena: CoreArena, program: CoreProgram): C.ProgramView {
  if (program instanceof CoreExpression) {
    return arena.call(C.XpathExpressionProgramFrame, (frame) => (frame.expression = program.expression)).returned;
  }
  if (program instanceof CoreQuery) {
    return arena.call(C.XqueryQueryProgramFrame, (frame) => (frame.query = program.query)).returned;
  }
  if (program instanceof CoreStylesheet) {
    return arena.call(C.XsltStylesheetProgramFrame, (frame) => (frame.stylesheet = program.stylesheet)).returned;
  }
  return arena.call(C.SchematronProgramFrame, (frame) => (frame.schematron = program.schematron)).returned;
}

/** Saves program as .sxmlc: returns the bytes, or writes them to output
 *  and returns none. */
export function saveProgram(core: CoreProcessor, program: CoreProgram, output: ChunkedOutput | undefined): Uint8Array {
  return core.calling((call) =>
    core.writing(call, output, (stream) => {
      const arena = call.arena;
      if (program instanceof CoreExpression) {
        return arena.call(C.XpathExpressionSaveFrame, (frame) => {
          frame.expression = program.expression;
          frame.outputStream.copyFrom(stream);
        }).returned;
      }
      if (program instanceof CoreQuery) {
        return arena.call(C.XqueryQuerySaveFrame, (frame) => {
          frame.query = program.query;
          frame.outputStream.copyFrom(stream);
        }).returned;
      }
      if (program instanceof CoreStylesheet) {
        return arena.call(C.XsltStylesheetSaveFrame, (frame) => {
          frame.stylesheet = program.stylesheet;
          frame.outputStream.copyFrom(stream);
        }).returned;
      }
      return arena.call(C.SchematronSaveFrame, (frame) => {
        frame.schematron = program.schematron;
        frame.outputStream.copyFrom(stream);
      }).returned;
    }),
  );
}

/** How to disassemble a program (sxml_program_disassembly_options). */
export interface CoreDisassembly {
  format: number;
  omitSourceLocations: boolean;
  omitConstants: boolean;
  functionIndex: number;
}

/** Disassembles program: returns the bytes, or writes them to output and
 *  returns none. */
export function disassembleProgram(
  core: CoreProcessor,
  program: CoreProgram,
  options: CoreDisassembly,
  output: ChunkedOutput | undefined,
): Uint8Array {
  return core.calling((call) =>
    core.writing(call, output, (stream) =>
      call.arena.call(C.ProgramDisassembleFrame, (frame) => {
        frame.view.copyFrom(programView(call.arena, program));
        const disassembly = call.arena.struct(C.ProgramDisassemblyOptions);
        disassembly.format = options.format;
        disassembly.omitSourceLocations = options.omitSourceLocations;
        disassembly.omitConstants = options.omitConstants;
        disassembly.functionIndex = options.functionIndex;
        frame.options = disassembly.coreAddress;
        frame.outputStream.copyFrom(stream);
      }).returned,
    ),
  );
}

// --------------------------------------------------------------- Bundles

/** An opened sxml_bundle and the archive bytes an uncompressed .tar's
 *  entries view, which live as long as it. */
export class CoreBundle implements CoreOwned {
  readonly bundle: number;
  private readonly core: Core;
  private readonly archive: number;

  constructor(core: Core, bundle: number, archive: number) {
    this.core = core;
    this.bundle = bundle;
    this.archive = archive;
  }

  release(): void {
    this.core.scoped((arena) => arena.call(C.BundleDestroyFrame, (frame) => (frame.bundle = this.bundle)));
    if (this.archive !== 0) {
      this.core.free(this.archive);
    }
  }

  /** The bundle's metadata, read at once by the caller. */
  info<R>(read: (info: C.BundleInfo) => R): R {
    return this.core.scoped((arena) => {
      const info = arena.struct(C.BundleInfo);
      if (arena.call(C.BundleGetInfoFrame, (frame) => {
        frame.bundle = this.bundle;
        frame.info = info.coreAddress;
      }).returned !== OK) {
        throw new Error('sxml: failed to read bundle metadata');
      }
      return read(info);
    });
  }

  /** The metadata of entry index, read at once by the caller. */
  entry<R>(index: number, read: (entry: C.BundleEntryInfo) => R): R {
    return this.core.scoped((arena) => {
      const entry = arena.struct(C.BundleEntryInfo);
      if (arena.call(C.BundleGetEntryFrame, (frame) => {
        frame.bundle = this.bundle;
        frame.entryIndex = index;
        frame.entry = entry.coreAddress;
      }).returned !== OK) {
        throw new Error('sxml: failed to read bundle entry metadata');
      }
      return read(entry);
    });
  }

  /** The index of the entry of uri; undefined when it has none. */
  find(uri: string): number | undefined {
    return this.core.scoped((arena) => {
      const index = arena.allocate(8);
      const status = arena.call(C.BundleFindUriFrame, (frame) => {
        frame.bundle = this.bundle;
        arena.put(frame.uri, uri);
        frame.entryIndex = index;
      }).returned;
      return status === OK ? new DataView(this.core.memory.buffer).getUint32(index, true) : undefined;
    });
  }

  /** A copy of the payload of entry index, or the status that refused it. */
  read(index: number): Uint8Array | number {
    return this.core.scoped((arena) => {
      const bytes = arena.struct(C.ByteView);
      const status = arena.call(C.BundleReadEntryFrame, (frame) => {
        frame.bundle = this.bundle;
        frame.entryIndex = index;
        frame.bytes = bytes.coreAddress;
      }).returned;
      return status === OK ? this.core.copy(bytes) : status;
    });
  }
}

/** Opens archive, a .fast bundle, or reads only its fast.xml when
 *  inspectOnly; returns the bundle, or the status that refused it. */
export function openBundle(
  core: Core,
  archive: Uint8Array,
  inspectOnly: boolean,
  maximumUncompressedByteCount: number,
): CoreBundle | number {
  return core.scoped((arena) => {
    const isGzip = archive.byteLength >= 2 && archive[0] === 0x1f && archive[1] === 0x8b;
    // The entries of an uncompressed .tar opened from bytes view them.
    const kept = !inspectOnly && !isGzip ? core.allocate(archive.byteLength) : 0;
    const request = arena.struct(C.BundleOpenRequest);
    request.allocator.copyFrom(arena.call(C.DefaultAllocatorFrame).returned);
    if (kept !== 0) {
      core.bytes().set(archive, kept);
      request.bytes.bytes = kept;
      request.bytes.byteCount = archive.byteLength;
    } else {
      arena.put(request.bytes, archive);
    }
    request.maximumUncompressedByteCount = maximumUncompressedByteCount;
    const slot = arena.allocate(8);
    const status = inspectOnly
      ? arena.call(C.BundleInspectFrame, (frame) => {
          frame.request = request.coreAddress;
          frame.bundle = slot;
        }).returned
      : arena.call(C.BundleOpenFrame, (frame) => {
          frame.request = request.coreAddress;
          frame.bundle = slot;
        }).returned;
    const bundle = new DataView(core.memory.buffer).getUint32(slot, true);
    if (status !== OK || bundle === 0) {
      if (kept !== 0) {
        core.free(kept);
      }
      return status === OK ? CORE_ENUM.Status.MALFORMED_INPUT : status;
    }
    return new CoreBundle(core, bundle, kept);
  });
}

/** The program of a bundle entry (sxml_bundle_program): its language and
 *  the compiled program, which the caller owns; or the status that
 *  refused it. */
export function bundleProgram(
  core: CoreProcessor,
  bundle: CoreBundle,
  entryUri: string,
): { language: number; program: CoreProgram | undefined } | number {
  return core.calling((call) => {
    const program = call.arena.struct(C.BundleProgram);
    const status = call.arena.call(C.BundleProgramCreateFrame, (frame) => {
      frame.allocator.copyFrom(core.allocator);
      const request = call.arena.struct(C.BundleProgramRequest);
      request.processor = core.processor;
      request.bundle = bundle.bundle;
      call.arena.put(request.entryUri, entryUri);
      request.errorRecord = call.record.coreAddress;
      frame.request = request.coreAddress;
      frame.program = program.coreAddress;
    }).returned;
    if (status === CORE_ENUM.Status.INVALID_ARGUMENT) {
      return status;
    }
    call.check(status);
    const language = program.language;
    let taken: CoreProgram | undefined;
    // The program changes hands: what is left in the struct is destroyed.
    if (language === CORE_ENUM.ProgramLanguage.XPATH) {
      const loaded = program.expression;
      program.expression = 0;
      taken = expressionOf(core, call, loaded)[0];
    } else if (language === CORE_ENUM.ProgramLanguage.XQUERY) {
      taken = new CoreQuery(core, program.query);
      program.query = 0;
    } else if (language === CORE_ENUM.ProgramLanguage.XSLT) {
      taken = new CoreStylesheet(core, program.stylesheet);
      program.stylesheet = 0;
    }
    call.arena.call(C.BundleProgramDestroyFrame, (frame) => (frame.program = program.coreAddress));
    return { language, program: taken };
  });
}

/** One entry of a bundle to write, its enums as core's numbers. */
export interface CoreBundleEntry {
  path: string;
  uri: string;
  mediaType: string;
  phase: string;
  kind: number;
  encoding: number;
  content: string | Uint8Array;
}

/** A bundle to write, its enums as core's numbers. */
export interface CoreBundleRequest {
  compression: number;
  name: string;
  baseUri: string;
  entrypointUri: string;
  entrypointLanguage: number;
  entries: readonly CoreBundleEntry[];
}

/** Packages written into a .fast bundle; returns its bytes. */
export function writeBundle(core: CoreProcessor, written: CoreBundleRequest): Uint8Array {
  return core.calling((call) => {
    const arena = call.arena;
    const [entries, elements] = arena.array(C.BundleWriteEntry, written.entries.length);
    written.entries.forEach((entry, index) => {
      const element = elements[index] as C.BundleWriteEntry;
      arena.put(element.path, entry.path);
      arena.put(element.uri, entry.uri);
      arena.put(element.mediaType, entry.mediaType);
      arena.put(element.phase, entry.phase);
      element.kind = entry.kind;
      element.encoding = entry.encoding;
      arena.put(element.content, entry.content);
    });
    const request = arena.struct(C.BundleWriteRequest);
    request.allocator.copyFrom(core.allocator);
    request.compression = written.compression;
    arena.put(request.name, written.name);
    arena.put(request.baseUri, written.baseUri);
    arena.put(request.entrypointUri, written.entrypointUri);
    request.entrypointLanguage = written.entrypointLanguage;
    request.entries = entries;
    request.entryCount = written.entries.length;
    return core.writing(call, undefined, (stream) => {
      request.outputStream.copyFrom(stream);
      return arena.call(C.BundleWriteFrame, (frame) => (frame.request = request.coreAddress)).returned;
    });
  });
}
