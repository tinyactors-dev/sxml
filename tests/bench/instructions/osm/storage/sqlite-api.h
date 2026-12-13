#if __has_include("sqlite3.h")
#include <sqlite3.h>
#else
/* Subset of the stable SQLite C ABI for systems with only the runtime library.
   SQLite fixes these signatures, so some take more than three parameters. */
typedef struct sqlite3 sqlite3;
typedef struct sqlite3_stmt sqlite3_stmt;
typedef long long sqlite3_int64;
#define SQLITE_TRANSIENT ((void (*)(void *))-1)
enum { SQLITE_OK = 0, SQLITE_ROW = 100, SQLITE_DONE = 101 };
#define SQLITE_DBSTATUS_CACHE_MISS 8
int sqlite3_open(const char *, sqlite3 **);
int sqlite3_close(sqlite3 *);
const char *sqlite3_errmsg(sqlite3 *);
const char *sqlite3_libversion(void);
// ast-grep-ignore: too-many-parameters
int sqlite3_exec(sqlite3 *, const char *, int (*)(void *, int, char **, char **), void *, char **);
// ast-grep-ignore: too-many-parameters
int sqlite3_prepare_v2(sqlite3 *, const char *, int, sqlite3_stmt **, const char **);
int sqlite3_bind_int64(sqlite3_stmt *, int, sqlite3_int64);
// ast-grep-ignore: too-many-parameters
int sqlite3_bind_text(sqlite3_stmt *, int, const char *, int, void (*)(void *));
int sqlite3_step(sqlite3_stmt *);
int sqlite3_reset(sqlite3_stmt *);
int sqlite3_finalize(sqlite3_stmt *);
// ast-grep-ignore: too-many-parameters
int sqlite3_db_status(sqlite3 *, int, int *, int *, int);
int sqlite3_column_int(sqlite3_stmt *, int);
const unsigned char *sqlite3_column_text(sqlite3_stmt *, int);
#endif
