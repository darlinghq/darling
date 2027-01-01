// Copyright (C) 2026 Lubos Dolezel
//
// The defaults of PRAGMA synchronous in macOS's libsqlite3: NORMAL (1) for a
// database in WAL mode, also when it is opened again, and FULL (2)
// otherwise. A value that the program sets is kept. The same on macOS
// 10.14.4 and 26.7.3 (PRAGMA compile_options has DEFAULT_WAL_SYNCHRONOUS=1).
//
// With NORMAL, a commit to a database in WAL mode doesn't wait for the disk,
// so many small transactions are quick on any disk.
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int g_failures;

static int integer(sqlite3 *db, const char *sql)
{
	sqlite3_stmt *statement = NULL;
	int value = -1;
	if (sqlite3_prepare_v2(db, sql, -1, &statement, NULL) == SQLITE_OK && sqlite3_step(statement) == SQLITE_ROW)
		value = sqlite3_column_int(statement, 0);
	sqlite3_finalize(statement);
	return value;
}

static void check(const char *what, int got, int wanted)
{
	printf("%s: %s: %d", got == wanted ? "ok" : "FAIL", what, got);
	if (got != wanted) {
		printf(", wanted %d", wanted);
		g_failures++;
	}
	printf("\n");
}

int main(void)
{
	char directory[] = "/tmp/sqlite_wal_synchronous.XXXXXX", path[128], other[160];
	if (mkdtemp(directory) == NULL) {
		perror("mkdtemp");
		return 1;
	}
	snprintf(path, sizeof(path), "%s/test.db", directory);

	sqlite3 *db = NULL;
	check("open", sqlite3_open(path, &db), SQLITE_OK);
	check("synchronous with a rollback journal", integer(db, "PRAGMA synchronous"), 2);
	check("create", sqlite3_exec(db, "PRAGMA journal_mode = WAL; CREATE TABLE t (a)", NULL, NULL, NULL), SQLITE_OK);
	check("synchronous in WAL mode", integer(db, "PRAGMA synchronous"), 1);
	sqlite3_close(db);

	check("open again", sqlite3_open(path, &db), SQLITE_OK);
	check("rows", integer(db, "SELECT count(*) FROM t"), 0);
	check("synchronous of a new connection", integer(db, "PRAGMA synchronous"), 1);
	sqlite3_close(db);

	check("open with a value", sqlite3_open(path, &db), SQLITE_OK);
	check("set", sqlite3_exec(db, "PRAGMA synchronous = FULL", NULL, NULL, NULL), SQLITE_OK);
	check("rows", integer(db, "SELECT count(*) FROM t"), 0);
	check("synchronous that was set", integer(db, "PRAGMA synchronous"), 2);
	sqlite3_close(db);

	const char *const suffixes[] = { "", "-wal", "-shm" };
	for (int i = 0; i < 3; i++) {
		snprintf(other, sizeof(other), "%s%s", path, suffixes[i]);
		unlink(other);
	}
	rmdir(directory);
	printf("%s\n", g_failures == 0 ? "PASS" : "FAIL");
	return g_failures != 0;
}
