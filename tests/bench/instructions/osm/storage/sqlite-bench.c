/* POSIX fixes the name of its feature-test macro. */
#define _POSIX_C_SOURCE 200809L /* NOLINT(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp,readability-identifier-naming) */
#include "bench.h"
#include "sqlite-api.h"

#include <expat.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

static void check(sqlite3 *database, int status, int expected) {
    if (status != expected) fail(sqlite3_errmsg(database));
}

static void execute(sqlite3 *database, const char *sql) {
    check(database, sqlite3_exec(database, sql, NULL, NULL, NULL), SQLITE_OK);
}

static sqlite3_stmt *prepare(sqlite3 *database, const char *sql) {
    sqlite3_stmt *stmt = NULL;
    check(database, sqlite3_prepare_v2(database, sql, -1, &stmt, NULL), SQLITE_OK);
    return stmt;
}

typedef struct {
    sqlite3 *database;
    sqlite3_stmt *node, *way, *relation, *ref, *tag;
    int depth, position;
    sqlite3_int64 current_way, way_order;
} loader;

static const char *attr(const char **attributes, const char *name) {
    for (; *attributes; attributes += 2) {
        if (strcmp(attributes[0], name) == 0) return attributes[1];
    }
    fail(name);
}

static sqlite3_int64 integer(const char *value) {
    char *end;
    const sqlite3_int64 result = strtoll(value, &end, 10);
    if (end == value || *end) fail("Invalid integer");
    return result;
}

static sqlite3_int64 coordinate(const char *value) {
    const int negative = *value == '-';
    const char *digits = value + negative;
    char *end;
    sqlite3_int64 number = strtoll(digits, &end, 10) * 10000000;
    if (end == digits) fail("Missing whole coordinate");
    if (*end == '.') {
        int position = 1000000;
        for (++end; *end && position; ++end, position /= 10) {
            if (*end < '0' || *end > '9') fail("Invalid coordinate");
            number += (sqlite3_int64)(*end - '0') * position;
        }
    }
    if (*end) fail("Coordinate needs more than seven decimal places");
    return negative ? -number : number;
}

/* An integer for one parameter of a prepared statement. */
typedef struct parameter_binding {
    sqlite3_stmt *stmt;
    int index;
    sqlite3_int64 value;
} parameter_binding;

static void bind_int(const loader *state, parameter_binding binding) {
    check(state->database, sqlite3_bind_int64(binding.stmt, binding.index, binding.value),
          SQLITE_OK);
}

static void insert(loader *state, sqlite3_stmt *stmt) {
    check(state->database, sqlite3_step(stmt), SQLITE_DONE);
    check(state->database, sqlite3_reset(stmt), SQLITE_OK);
}

static void start(void *opaque, const char *name, const char **attributes) {
    loader *state = opaque;
    ++state->depth;
    if (state->depth == 2 && strcmp(name, "node") == 0) {
        bind_int(state, (parameter_binding){state->node, 1, integer(attr(attributes, "id"))});
        bind_int(state, (parameter_binding){state->node, 2, coordinate(attr(attributes, "lat"))});
        bind_int(state, (parameter_binding){state->node, 3, coordinate(attr(attributes, "lon"))});
        insert(state, state->node);
    } else if (state->depth == 2 && strcmp(name, "way") == 0) {
        state->current_way = integer(attr(attributes, "id"));
        state->position = 0;
        bind_int(state, (parameter_binding){state->way, 1, state->current_way});
        bind_int(state, (parameter_binding){state->way, 2, ++state->way_order});
        insert(state, state->way);
    } else if (state->depth == 2 && strcmp(name, "relation") == 0) {
        bind_int(state, (parameter_binding){state->relation, 1, integer(attr(attributes, "id"))});
        insert(state, state->relation);
    } else if (state->depth == 3 && state->current_way && strcmp(name, "nd") == 0) {
        bind_int(state, (parameter_binding){state->ref, 1, state->current_way});
        bind_int(state, (parameter_binding){state->ref, 2, ++state->position});
        bind_int(state, (parameter_binding){state->ref, 3, integer(attr(attributes, "ref"))});
        insert(state, state->ref);
    } else if (state->depth == 3 && state->current_way && strcmp(name, "tag") == 0) {
        bind_int(state, (parameter_binding){state->tag, 1, state->current_way});
        /* SQLite copies the strings before Expat reuses its buffer. */
        const char *key = attr(attributes, "k");
        const char *value = attr(attributes, "v");
        check(state->database, sqlite3_bind_text(state->tag, 2, key, -1, SQLITE_TRANSIENT),
              SQLITE_OK);
        check(state->database, sqlite3_bind_text(state->tag, 3, value, -1, SQLITE_TRANSIENT),
              SQLITE_OK);
        insert(state, state->tag);
    }
}

static void end(void *opaque, const char *name) {
    loader *state = opaque;
    if (state->depth == 2 && strcmp(name, "way") == 0) state->current_way = 0;
    --state->depth;
}

static void load(sqlite3 *database, const char *path) {
    uint64_t time = now_ns();
    execute(database, "PRAGMA journal_mode=DELETE; BEGIN IMMEDIATE;"
        "CREATE TABLE node(id INTEGER PRIMARY KEY, lat INTEGER, lon INTEGER);"
        "CREATE TABLE way(id INTEGER PRIMARY KEY, seq INTEGER);"
        "CREATE TABLE relation(id INTEGER PRIMARY KEY);"
        "CREATE TABLE ref(way INTEGER, position INTEGER, node INTEGER, PRIMARY KEY(way,position)) WITHOUT ROWID;"
        "CREATE TABLE tag(way INTEGER, k TEXT, v TEXT);");
    loader state = {.database = database,
        .node = prepare(database, "INSERT INTO node VALUES(?,?,?)"),
        .way = prepare(database, "INSERT INTO way VALUES(?,?)"),
        .relation = prepare(database, "INSERT INTO relation VALUES(?)"),
        .ref = prepare(database, "INSERT INTO ref VALUES(?,?,?)"),
        .tag = prepare(database, "INSERT INTO tag VALUES(?,?,?)")};
    XML_Parser parser = XML_ParserCreate(NULL);
    FILE *source = fopen(path, "rb");
    if (!parser || !source) fail(path);
    XML_SetUserData(parser, &state);
    XML_SetElementHandler(parser, start, end);
    for (;;) {
        char bytes[65536];
        const size_t count = fread(bytes, 1, sizeof bytes, source);
        if (ferror(source)) fail(path);
        if (XML_Parse(parser, bytes, (int)count, feof(source)) != XML_STATUS_OK) {
            fail(XML_ErrorString(XML_GetErrorCode(parser)));
        }
        if (feof(source)) break;
    }
    (void)fclose(source);
    XML_ParserFree(parser);
    sqlite3_stmt *const inserts[] = {state.node, state.way, state.relation, state.ref, state.tag};
    for (size_t insert_index = 0; insert_index < sizeof inserts / sizeof inserts[0]; ++insert_index) {
        check(database, sqlite3_finalize(inserts[insert_index]), SQLITE_OK);
    }
    execute(database, "COMMIT");
    sample((bench_sample){.name = "setup", .phase = "import", .run = 0, .elapsed_nanoseconds = now_ns() - time});
    sample_memory("import");
    time = now_ns();
    execute(database, "BEGIN; CREATE INDEX tags_key_value_way ON tag(k,v,way); ANALYZE; COMMIT;");
    sample((bench_sample){.name = "setup", .phase = "index", .run = 0, .elapsed_nanoseconds = now_ns() - time});
    sample_memory("index");
}
static const struct {const char *name; const char *sql;} queries[] = {
    {"inventory", "SELECT 'nodes='||(SELECT count(*) FROM node)||char(10)||"
      "'ways='||(SELECT count(*) FROM way)||char(10)||'relations='||(SELECT count(*) FROM relation)"},
    {"highway-classes", "SELECT group_concat(line,char(10)) FROM "
      "(SELECT v||'='||count(*) AS line FROM tag WHERE k='highway' GROUP BY v ORDER BY v)"},
    {"resolve-way-nodes", "WITH ways AS (SELECT way.id FROM way JOIN tag ON tag.way=way.id "
      "WHERE k='highway' AND v='primary' GROUP BY way.id ORDER BY way.seq LIMIT 32), "
      "refs AS (SELECT DISTINCT node FROM ref JOIN ways ON ref.way=ways.id) "
      "SELECT 'ways='||(SELECT count(*) FROM ways)||char(10)||'distinct-refs='||"
      "(SELECT count(*) FROM refs)||char(10)||'resolved='||count(node.id)||char(10)||"
      "'latitude-total='||rtrim(rtrim(printf('%.7f',sum(lat)/10000000.0),'0'),'.')||char(10)||"
      "'longitude-total='||rtrim(rtrim(printf('%.7f',sum(lon)/10000000.0),'0'),'.') "
      "FROM refs LEFT JOIN node ON node.id=refs.node"},
    {"id-scan", "SELECT CAST(count(*) AS TEXT) FROM node WHERE id % 97 = 0"},
    {"lookup", "SELECT coalesce((SELECT CAST(id AS TEXT) FROM node WHERE id=?1),'')"}
};

/* Where run writes its results, its warm-up and measured runs, and
   whether it runs only the lookup query. */
typedef struct run_settings {
    const char *directory;
    int warmup;
    int count;
    bool only_lookup;
} run_settings;

/* The next node ID of ids, one per line. */
static sqlite3_int64 next_node_id(FILE *ids) {
    char line[64];
    if (fgets(line, sizeof line, ids) == NULL) fail("Missing test ID");
    const size_t line_length = strcspn(line, "\r\n");
    if (line_length < sizeof line) line[line_length] = '\0';
    return integer(line);
}

static void run(sqlite3 *database, const run_settings *settings) {
    const char *dir = settings->directory;
    execute(database, "PRAGMA cache_size=-262144; PRAGMA temp_store=MEMORY;");
    (void)fprintf(stderr, "SQLite %s\n", sqlite3_libversion());
    for (size_t query_index = 0; query_index < sizeof queries / sizeof queries[0]; ++query_index) {
        const char *query_name = queries[query_index].name;
        const char *query_sql = queries[query_index].sql;
        const int point = strcmp(query_name, "lookup") == 0;
        if (settings->only_lookup && !point) continue;
        char path[4096];
        (void)snprintf(path, sizeof path, "%s/%s.sqlite.txt", dir, query_name);
        FILE *result = fopen(path, "w");
        if (!result) fail(path);
        FILE *ids = NULL;
        if (point) {
            (void)snprintf(path, sizeof path, "%s/ids.txt", dir);
            ids = fopen(path, "r");
            if (!ids) fail(path);
        }
        char plan_sql[4096];
        (void)snprintf(plan_sql, sizeof plan_sql, "EXPLAIN QUERY PLAN %s", query_sql);
        sqlite3_stmt *plan = prepare(database, plan_sql);
        (void)fprintf(stderr, "%s\n", query_name);
        while (sqlite3_step(plan) == SQLITE_ROW) {
            (void)fprintf(stderr, "  %s\n", sqlite3_column_text(plan, 3));
        }
        check(database, sqlite3_finalize(plan), SQLITE_OK);
        const uint64_t prepare_begin = now_ns();
        sqlite3_stmt *stmt = prepare(database, query_sql);
        sample((bench_sample){.name = query_name, .phase = "prepare", .run = 0,
                              .elapsed_nanoseconds = now_ns() - prepare_begin});
        for (int repeat = -settings->warmup; repeat < settings->count; ++repeat) {
            const sqlite3_int64 node_id = point ? next_node_id(ids) : 0;
            const uint64_t begin = now_ns();
            if (point) check(database, sqlite3_bind_int64(stmt, 1, node_id), SQLITE_OK);
            check(database, sqlite3_step(stmt), SQLITE_ROW);
            const unsigned char *answer = sqlite3_column_text(stmt, 0);
            char saved[4096];
            if (!answer || snprintf(saved, sizeof saved, "%s", answer) >= (int)sizeof saved) fail("Invalid answer");
            check(database, sqlite3_step(stmt), SQLITE_DONE);
            check(database, sqlite3_reset(stmt), SQLITE_OK);
            const uint64_t elapsed = now_ns() - begin;
            if (repeat >= 0) (void)fprintf(result, "%s\n", saved);
            sample((bench_sample){.name = query_name, .phase = repeat < 0 ? "warmup" : "hot",
                                  .run = repeat, .elapsed_nanoseconds = elapsed});
        }
        check(database, sqlite3_finalize(stmt), SQLITE_OK);
        if (ids) (void)fclose(ids);
        (void)fclose(result);
    }
}

static void query_once(sqlite3 *database, const char *operation, const char *node_id) {
    const int is_lookup = strcmp(operation, "lookup") == 0;
    const char *sql = "SELECT coalesce((SELECT id||'|'||lat||'|'||lon FROM node WHERE id=?1),'')";
    if (!is_lookup) {
        sql = NULL;
        if (strcmp(operation, "join") != 0) fail("Expected lookup or join");
        for (size_t query_index = 0; query_index < sizeof queries / sizeof queries[0]; ++query_index) {
            if (strcmp(queries[query_index].name, "resolve-way-nodes") == 0) sql = queries[query_index].sql;
        }
        if (sql == NULL) fail("Missing join query");
    }
    sqlite3_stmt *stmt = prepare(database, sql);
    if (is_lookup) {
        if (node_id == NULL) fail("Expected a node ID");
        check(database, sqlite3_bind_int64(stmt, 1, integer(node_id)), SQLITE_OK);
    }
    check(database, sqlite3_step(stmt), SQLITE_ROW);
    const unsigned char *answer = sqlite3_column_text(stmt, 0);
    if (answer == NULL || puts((const char *)answer) == EOF) fail("Could not write result");
    check(database, sqlite3_step(stmt), SQLITE_DONE);
    check(database, sqlite3_finalize(stmt), SQLITE_OK);
    if (getenv("OSM_SQLITE_PAGE_METRICS") != NULL) {
        int misses, highwater;
        check(database, sqlite3_db_status(database, SQLITE_DBSTATUS_CACHE_MISS, &misses, &highwater, 0), SQLITE_OK);
        sqlite3_stmt *page_size = prepare(database, "PRAGMA page_size");
        check(database, sqlite3_step(page_size), SQLITE_ROW);
        (void)fprintf(stderr, "%d\t%d\n", misses, sqlite3_column_int(page_size, 0));
        check(database, sqlite3_finalize(page_size), SQLITE_OK);
    }
}

int main(int argc, char **argv) {
    if (argc != 4 && argc != 5 && argc != 6) {
        fail("Usage: sqlite-bench import DB OSM | run|lookup DB RESULTS WARMUP RUNS | once DB join|lookup [ID]");
    }
    sqlite3 *database = NULL;
    check(database, sqlite3_open(argv[2], &database), SQLITE_OK);
    if (argc == 4 && strcmp(argv[1], "import") == 0) load(database, argv[3]);
    else if (strcmp(argv[1], "once") == 0 &&
             ((argc == 4 && strcmp(argv[3], "join") == 0) ||
              (argc == 5 && strcmp(argv[3], "lookup") == 0))) {
        query_once(database, argv[3], argc == 5 ? argv[4] : NULL);
    }
    else if (argc == 6 && (strcmp(argv[1], "run") == 0 || strcmp(argv[1], "lookup") == 0)) {
        run(database, &(run_settings){.directory = argv[3],
                                      .warmup = count_argument(argv[4]),
                                      .count = count_argument(argv[5]),
                                      .only_lookup = strcmp(argv[1], "lookup") == 0});
    }
    else fail("Invalid command");
    check(database, sqlite3_close(database), SQLITE_OK);
    sample_memory("exit");
    return 0;
}
