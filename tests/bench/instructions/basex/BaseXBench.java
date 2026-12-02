import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Comparator;

import org.basex.build.xml.XMLParser;
import org.basex.core.Context;
import org.basex.core.MainOptions;
import org.basex.core.StaticOptions;
import org.basex.core.cmd.CreateDB;
import org.basex.io.IOContent;
import org.basex.io.IOFile;
import org.basex.query.QueryProcessor;
import org.basex.query.value.Value;
import org.basex.query.value.node.DBNode;

public final class BaseXBench {
    private static volatile Value sink;

    private static native void begin();
    private static native void end();

    private static QueryProcessor prepare(String source, Context context, DBNode document)
            throws Exception {
        QueryProcessor query = new QueryProcessor(source, context);
        try {
            query.context(document);
            query.optimize();
            query.qc.exprCaches.clear();
            return query;
        } catch (Exception failure) {
            query.close();
            throw failure;
        }
    }

    private static int count(String name, int fallback, int minimum) {
        String configured = System.getenv(name);
        int value = configured == null ? fallback : Integer.parseInt(configured);
        if (value < minimum || value > 32) {
            throw new IllegalArgumentException(name + " is out of range");
        }
        return value;
    }

    private static void evaluate(String source, Context context, DBNode document) throws Exception {
        int evaluationsCount = count("SXML_BENCH_EVALUATIONS", 3, 1);
        int warmupCount = count("SXML_BENCH_BASEX_WARMUP", 24, 0);
        boolean keepPathCache = Boolean.getBoolean("sxml.benchmark.keepPathCache");
        try (QueryProcessor warm = prepare(source, context, document)) {
            for (int repeat = 0; repeat < warmupCount; ++repeat) {
                if (!keepPathCache) {
                    warm.qc.exprCaches.clear();
                }
                sink = warm.value();
            }
            if (keepPathCache) {
                begin();
                for (int repeat = 0; repeat < evaluationsCount; ++repeat) {
                    sink = warm.value();
                }
                end();
            } else {
                QueryProcessor[] evaluations = new QueryProcessor[evaluationsCount];
                try {
                    for (int repeat = 0; repeat < evaluations.length; ++repeat) {
                        evaluations[repeat] = prepare(source, context, document);
                    }
                    begin();
                    for (QueryProcessor query : evaluations) {
                        sink = query.value();
                    }
                    end();
                } finally {
                    for (QueryProcessor query : evaluations) {
                        if (query != null) {
                            query.close();
                        }
                    }
                }
            }
            Object result = sink.toJava();
            if (!(result instanceof String text)) {
                throw new IllegalStateException("Expected a single string result");
            }
            System.out.write(text.getBytes(StandardCharsets.UTF_8));
            if (Boolean.getBoolean("sxml.benchmark.plan")) {
                System.err.println(warm.toXml().serialize());
            }
        }
    }

    public static void main(String[] args) throws Exception {
        boolean indexed = args.length == 4 && args[3].equals("indexed");
        if (args.length != 3 && !indexed) {
            throw new IllegalArgumentException("Usage: BaseXBench QUERY DOCUMENT MARKER_LIBRARY [indexed]");
        }
        System.load(Path.of(args[2]).toAbsolutePath().toString());
        String phase = System.getenv("SXML_BENCH_PHASE");
        boolean loadsOnly = "load".equals(phase);
        boolean preparesOnly = "prepare".equals(phase);
        if ((phase != null && !loadsOnly && !preparesOnly && !"evaluate".equals(phase)) ||
                (indexed && (loadsOnly || preparesOnly))) {
            throw new IllegalArgumentException("SXML_BENCH_PHASE must be evaluate, prepare, or load (in-memory XML only)");
        }
        Context context = new Context(false);
        Path database = indexed ? Files.createTempDirectory("sxml-basex-index") : null;
        try {
            context.options.set(MainOptions.STRIPWS, false);
            DBNode document;
            if (indexed) {
                context.soptions.set(StaticOptions.DBPATH, database.toString());
                context.options.set(MainOptions.ATTRINDEX, true);
                new CreateDB("xmark", args[1]).execute(context);
                document = new DBNode(context.data());
            } else if (loadsOnly) {
                IOContent xml = new IOContent(Files.readAllBytes(Path.of(args[1])), args[1]);
                begin();
                try {
                    document = new DBNode(new XMLParser(xml, context.options));
                } finally {
                    end();
                }
            } else {
                document = new DBNode(new XMLParser(new IOFile(args[1]), context.options));
            }
            try {
                if (loadsOnly) {
                    System.out.print("loaded");
                } else {
                    String source = Files.readString(Path.of(args[0]));
                    if (preparesOnly) {
                        QueryProcessor query;
                        begin();
                        try {
                            query = prepare(source, context, document);
                        } finally {
                            end();
                        }
                        query.close();
                        System.out.print("prepared");
                    } else {
                        evaluate(source, context, document);
                    }
                }
            } finally {
                if (!indexed) {
                    document.data().close();
                }
            }
        } finally {
            context.close();
            if (database != null) {
                try (var files = Files.walk(database)) {
                    for (Path path : files.sorted(Comparator.reverseOrder()).toList()) {
                        Files.delete(path);
                    }
                }
            }
        }
    }
}
