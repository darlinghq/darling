// CFLAGS:
// ARGS:
// Copyright (C) 2026 Lubos Dolezel
//
// Searching the ASL database (asl_search): the messages of one sender come back in order with their text, and a search for
// the messages after an id takes a small part of the time of a search of the whole database (a client that polls for new
// messages, like a log viewer, does that every few seconds; it used to read the whole database every time).
// Needs syslogd. Prints PASS/FAIL lines; exits 1 on a failure.
#include <asl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <sys/time.h>
#include <unistd.h>

static int failures;

static void expect(int ok, const char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok) failures++;
}

static double now(void)
{
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return tv.tv_sec + tv.tv_usec / 1e6;
}

// The messages of the sender (or after the id); returns how many, with the id of the last one and whether they
// came back in the order they were written, with their text
static long search(const char *sender, const char *afterID, unsigned long long *last, int *ordered)
{
	asl_object_t query = asl_new(ASL_TYPE_QUERY);
	long n = 0;

	*last = 0;
	*ordered = 1;
	if (sender != NULL) asl_set_query(query, ASL_KEY_SENDER, sender, ASL_QUERY_OP_EQUAL);
	if (afterID != NULL) asl_set_query(query, ASL_KEY_MSG_ID, afterID, ASL_QUERY_OP_GREATER | ASL_QUERY_OP_NUMERIC);
	asl_object_t result = asl_search(NULL, query);
	asl_release(query);
	asl_object_t m;
	while (result != NULL && (m = asl_next(result)) != NULL)
	{
		const char *id = asl_get(m, ASL_KEY_MSG_ID), *text = asl_get(m, ASL_KEY_MSG);
		unsigned long long v = id ? strtoull(id, NULL, 10) : 0;

		if (v <= *last) *ordered = 0;
		*last = v;
		if (sender != NULL && afterID == NULL)
		{
			char expected[64];
			snprintf(expected, sizeof expected, "search test message %ld", n);
			if (text == NULL || strcmp(text, expected) != 0) *ordered = 0;
		}
		n++;
	}
	asl_release(result);
	return n;
}

int main(int argc, char **argv)
{
	char ident[64];
	const long total = 20000;

	snprintf(ident, sizeof ident, "aslsearchtest%d", (int) getpid());
	openlog(ident, 0, LOG_USER);
	for (long i = 0; i < total; i++)
		syslog(LOG_NOTICE, "search test message %ld", i);
	closelog();

	// syslogd stores them in a moment
	unsigned long long last;
	int ordered;
	long n = 0;
	for (int wait = 0; wait < 60 && n < total; wait++)
	{
		n = search(ident, NULL, &last, &ordered);
		if (n < total) sleep(1);
	}
	expect(n == total, "all the messages of the sender are found");
	expect(ordered, "they come back in order with their text");

	char after[32];
	snprintf(after, sizeof after, "%llu", last - 100);
	double t0 = now();
	unsigned long long newest;
	long tail = search(NULL, after, &newest, &ordered);
	double tailTime = now() - t0;
	t0 = now();
	search(NULL, NULL, &newest, &ordered);
	double wholeTime = now() - t0;
	printf("a search of the whole database %.3f s, of the messages after an id %.3f s (%ld found)\n", wholeTime, tailTime, tail);
	expect(tail >= 100 && tail < 5000, "the search after an id finds the newest messages");
	expect(tailTime * 10 < wholeTime, "the search after an id takes less than a tenth of the time of the whole database");
	printf(failures ? "FAILED\n" : "PASSED\n");
	return failures != 0;
}
