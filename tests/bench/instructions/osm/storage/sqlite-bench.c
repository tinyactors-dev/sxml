#define _POSIX_C_SOURCE 200809L
#include "bench.h"
#include "sqlite-api.h"

#include <expat.h>
#include <stdint.h>
#include <string.h>

static void check(sqlite3 *db, int status, int expected) {
    if (status != expected) fail(sqlite3_errmsg(db));
}

static void execute(sqlite3 *db, const char *sql) {
    check(db, sqlite3_exec(db, sql, NULL, NULL, NULL), SQLITE_OK);
}

static sqlite3_stmt *prepare(sqlite3 *db, const char *sql) {
    sqlite3_stmt *stmt = NULL;
    check(db, sqlite3_prepare_v2(db, sql, -1, &stmt, NULL), SQLITE_OK);
    return stmt;
}

typedef struct {
    sqlite3 *db;
    sqlite3_stmt *node, *way, *relation, *ref, *tag;
    int depth, position;
    sqlite3_int64 current_way, way_order;
} loader;

static const char *attr(const char **attributes, const char *name) {
    for (; *attributes; attributes += 2) {
        if (strcmp(attributes[0], name) == 0) return attributes[1];
    }
    fail(name);
    return NULL;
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
            number += (*end - '0') * position;
        }
    }
    if (*end) fail("Coordinate needs more than seven decimal places");
    return negative ? -number : number;
}

static void bind_int(loader *state, sqlite3_stmt *stmt, int index, sqlite3_int64 value) {
    check(state->db, sqlite3_bind_int64(stmt, index, value), SQLITE_OK);
}

static void insert(loader *state, sqlite3_stmt *stmt) {
    check(state->db, sqlite3_step(stmt), SQLITE_DONE);
    check(state->db, sqlite3_reset(stmt), SQLITE_OK);
}

static void start(void *opaque, const char *name, const char **attributes) {
    loader *s = opaque;
    ++s->depth;
    if (s->depth == 2 && strcmp(name, "node") == 0) {
        bind_int(s, s->node, 1, integer(attr(attributes, "id")));
        bind_int(s, s->node, 2, coordinate(attr(attributes, "lat")));
        bind_int(s, s->node, 3, coordinate(attr(attributes, "lon")));
        insert(s, s->node);
    } else if (s->depth == 2 && strcmp(name, "way") == 0) {
        s->current_way = integer(attr(attributes, "id"));
        s->position = 0;
        bind_int(s, s->way, 1, s->current_way);
        bind_int(s, s->way, 2, ++s->way_order);
        insert(s, s->way);
    } else if (s->depth == 2 && strcmp(name, "relation") == 0) {
        bind_int(s, s->relation, 1, integer(attr(attributes, "id")));
        insert(s, s->relation);
    } else if (s->depth == 3 && s->current_way && strcmp(name, "nd") == 0) {
        bind_int(s, s->ref, 1, s->current_way);
        bind_int(s, s->ref, 2, ++s->position);
        bind_int(s, s->ref, 3, integer(attr(attributes, "ref")));
        insert(s, s->ref);
    } else if (s->depth == 3 && s->current_way && strcmp(name, "tag") == 0) {
        bind_int(s, s->tag, 1, s->current_way);
        /* SQLite copies the strings before Expat reuses its buffer. */
        const char *key = attr(attributes, "k");
        const char *value = attr(attributes, "v");
        check(s->db, sqlite3_bind_text(s->tag, 2, key, -1, SQLITE_TRANSIENT), SQLITE_OK);
        check(s->db, sqlite3_bind_text(s->tag, 3, value, -1, SQLITE_TRANSIENT), SQLITE_OK);
        insert(s, s->tag);
    }
}

static void end(void *opaque, const char *name) {
    loader *s = opaque;
    if (s->depth == 2 && strcmp(name, "way") == 0) s->current_way = 0;
    --s->depth;
}

static void load(sqlite3 *db, const char *path) {
    uint64_t time = now_ns();
    execute(db, "PRAGMA journal_mode=DELETE; BEGIN IMMEDIATE;"
        "CREATE TABLE node(id INTEGER PRIMARY KEY, lat INTEGER, lon INTEGER);"
        "CREATE TABLE way(id INTEGER PRIMARY KEY, seq INTEGER);"
        "CREATE TABLE relation(id INTEGER PRIMARY KEY);"
        "CREATE TABLE ref(way INTEGER, position INTEGER, node INTEGER, PRIMARY KEY(way,position)) WITHOUT ROWID;"
        "CREATE TABLE tag(way INTEGER, k TEXT, v TEXT);");
    loader state = {.db = db,
        .node = prepare(db, "INSERT INTO node VALUES(?,?,?)"),
        .way = prepare(db, "INSERT INTO way VALUES(?,?)"),
        .relation = prepare(db, "INSERT INTO relation VALUES(?)"),
        .ref = prepare(db, "INSERT INTO ref VALUES(?,?,?)"),
        .tag = prepare(db, "INSERT INTO tag VALUES(?,?,?)")};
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
    fclose(source);
    XML_ParserFree(parser);
    sqlite3_stmt *const inserts[] = {state.node, state.way, state.relation, state.ref, state.tag};
    for (size_t i = 0; i < sizeof inserts / sizeof inserts[0]; ++i) {
        check(db, sqlite3_finalize(inserts[i]), SQLITE_OK);
    }
    execute(db, "COMMIT");
    sample("setup", "import", 0, now_ns() - time);
    sample_memory("import");
    time = now_ns();
    execute(db, "BEGIN; CREATE INDEX tags_key_value_way ON tag(k,v,way); ANALYZE; COMMIT;");
    sample("setup", "index", 0, now_ns() - time);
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

static void run(sqlite3 *db, const char *dir, int warmup, int count, int only_lookup) {
    execute(db, "PRAGMA cache_size=-262144; PRAGMA temp_store=MEMORY;");
    fprintf(stderr, "SQLite %s\n", sqlite3_libversion());
    for (size_t i = 0; i < sizeof queries / sizeof queries[0]; ++i) {
        const int point = strcmp(queries[i].name, "lookup") == 0;
        if (only_lookup && !point) continue;
        char path[4096];
        snprintf(path, sizeof path, "%s/%s.sqlite.txt", dir, queries[i].name);
        FILE *result = fopen(path, "w");
        if (!result) fail(path);
        FILE *ids = NULL;
        if (point) {
            snprintf(path, sizeof path, "%s/ids.txt", dir);
            ids = fopen(path, "r");
            if (!ids) fail(path);
        }
        char plan_sql[4096];
        snprintf(plan_sql, sizeof plan_sql, "EXPLAIN QUERY PLAN %s", queries[i].sql);
        sqlite3_stmt *plan = prepare(db, plan_sql);
        fprintf(stderr, "%s\n", queries[i].name);
        while (sqlite3_step(plan) == SQLITE_ROW) fprintf(stderr, "  %s\n", sqlite3_column_text(plan, 3));
        check(db, sqlite3_finalize(plan), SQLITE_OK);
        const uint64_t prepare_begin = now_ns();
        sqlite3_stmt *stmt = prepare(db, queries[i].sql);
        sample(queries[i].name, "prepare", 0, now_ns() - prepare_begin);
        for (int j = -warmup; j < count; ++j) {
            sqlite3_int64 id = 0;
            if (point && fscanf(ids, "%lld", &id) != 1) fail("Missing test ID");
            const uint64_t begin = now_ns();
            if (point) check(db, sqlite3_bind_int64(stmt, 1, id), SQLITE_OK);
            check(db, sqlite3_step(stmt), SQLITE_ROW);
            const unsigned char *answer = sqlite3_column_text(stmt, 0);
            char saved[4096];
            if (!answer || snprintf(saved, sizeof saved, "%s", answer) >= (int)sizeof saved) fail("Invalid answer");
            check(db, sqlite3_step(stmt), SQLITE_DONE);
            check(db, sqlite3_reset(stmt), SQLITE_OK);
            const uint64_t elapsed = now_ns() - begin;
            if (j >= 0) fprintf(result, "%s\n", saved);
            sample(queries[i].name, j < 0 ? "warmup" : "hot", j, elapsed);
        }
        check(db, sqlite3_finalize(stmt), SQLITE_OK);
        if (ids) fclose(ids);
        fclose(result);
    }
}

static void query_once(sqlite3 *db, const char *operation, const char *id) {
    const int is_lookup = strcmp(operation, "lookup") == 0;
    const char *sql = "SELECT coalesce((SELECT id||'|'||lat||'|'||lon FROM node WHERE id=?1),'')";
    if (!is_lookup) {
        sql = NULL;
        if (strcmp(operation, "join") != 0) fail("Expected lookup or join");
        for (size_t i = 0; i < sizeof queries / sizeof queries[0]; ++i) {
            if (strcmp(queries[i].name, "resolve-way-nodes") == 0) sql = queries[i].sql;
        }
        if (sql == NULL) fail("Missing join query");
    }
    sqlite3_stmt *stmt = prepare(db, sql);
    if (is_lookup) check(db, sqlite3_bind_int64(stmt, 1, integer(id)), SQLITE_OK);
    check(db, sqlite3_step(stmt), SQLITE_ROW);
    const unsigned char *answer = sqlite3_column_text(stmt, 0);
    if (answer == NULL || puts((const char *)answer) == EOF) fail("Could not write result");
    check(db, sqlite3_step(stmt), SQLITE_DONE);
    check(db, sqlite3_finalize(stmt), SQLITE_OK);
    if (getenv("OSM_SQLITE_PAGE_METRICS") != NULL) {
        int misses, highwater;
        check(db, sqlite3_db_status(db, SQLITE_DBSTATUS_CACHE_MISS, &misses, &highwater, 0), SQLITE_OK);
        sqlite3_stmt *page_size = prepare(db, "PRAGMA page_size");
        check(db, sqlite3_step(page_size), SQLITE_ROW);
        fprintf(stderr, "%d\t%d\n", misses, sqlite3_column_int(page_size, 0));
        check(db, sqlite3_finalize(page_size), SQLITE_OK);
    }
}

int main(int argc, char **argv) {
    if (argc != 4 && argc != 5 && argc != 6) {
        fail("Usage: sqlite-bench import DB OSM | run|lookup DB RESULTS WARMUP RUNS | once DB join|lookup [ID]");
    }
    sqlite3 *db = NULL;
    check(db, sqlite3_open(argv[2], &db), SQLITE_OK);
    if (argc == 4 && strcmp(argv[1], "import") == 0) load(db, argv[3]);
    else if (strcmp(argv[1], "once") == 0 &&
             ((argc == 4 && strcmp(argv[3], "join") == 0) ||
              (argc == 5 && strcmp(argv[3], "lookup") == 0))) {
        query_once(db, argv[3], argc == 5 ? argv[4] : NULL);
    }
    else if (argc == 6 && (strcmp(argv[1], "run") == 0 || strcmp(argv[1], "lookup") == 0)) {
        run(db, argv[3], atoi(argv[4]), atoi(argv[5]), strcmp(argv[1], "lookup") == 0);
    }
    else fail("Invalid command");
    check(db, sqlite3_close(db), SQLITE_OK);
    sample_memory("exit");
    return 0;
}
