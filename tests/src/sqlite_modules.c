/* Copyright (C) 2026 Lubos Dolezel
 *
 * The modules and functions applications expect of the system's libsqlite3.
 * The expectations hold on macOS 26.7.3. */
#include <sqlite3.h>
#include <stdio.h>

static int run(sqlite3 *db, const char *sql)
{
	char *message = NULL;
	if (sqlite3_exec(db, sql, NULL, NULL, &message) == SQLITE_OK)
		return 0;
	fprintf(stderr, "FAIL: %s: %s\n", sql, message);
	sqlite3_free(message);
	return 1;
}

int main(void)
{
	static const char *statements[] = {
		"create virtual table three using fts3(body)",
		"create virtual table four using fts4(body)",
		"create virtual table five using fts5(body)",
		"insert into four values ('the quick brown fox')",
		/* parentheses and AND/NOT: the enhanced query syntax */
		"create table hits as select * from four where four match '(quick OR slow) NOT dog'",
		/* the tokenizers, and the function that registers further ones */
		"create virtual table stems using fts4(body, tokenize=porter)",
		"create virtual table words using fts4(body, tokenize=unicode61)",
		"create table tokenizer as select fts3_tokenizer('simple')",
		"create virtual table boxes using rtree(id, low, high)",
		"create table numbers as select sqrt(4.0), floor(1.5), pi()",
		"create table json as select json_extract('{\"a\":1}', '$.a')",
	};
	sqlite3 *db = NULL;
	int failures = 0;

	if (sqlite3_open(":memory:", &db) != SQLITE_OK)
		return 1;
	for (unsigned i = 0; i < sizeof(statements) / sizeof(statements[0]); i++)
		failures += run(db, statements[i]);
	sqlite3_stmt *count = NULL;
	if (sqlite3_prepare_v2(db, "select count(*) from hits", -1, &count, NULL) != SQLITE_OK
	    || sqlite3_step(count) != SQLITE_ROW || sqlite3_column_int(count, 0) != 1) {
		fprintf(stderr, "FAIL: the query did not match the row\n");
		failures++;
	}
	sqlite3_finalize(count);
	sqlite3_close(db);
	if (failures == 0)
		puts("PASS");
	return failures != 0;
}
