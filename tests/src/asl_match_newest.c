// CFLAGS:
// ARGS:
// Copyright (C) 2026 Lubos Dolezel
//
// Reading the newest messages of the ASL database with asl_match(3) in the reverse direction: the count limits the
// result, the messages come back newest first, a further call that starts at (last - 1) continues where the previous one
// stopped, and a count larger than the number of matches returns all of them. A log viewer uses this to show the newest
// messages of a large database at once and to load the older ones afterwards. A reverse search that starts deep in the
// database must not be slower than a forward search from the same place.
// Needs syslogd. Prints PASS/FAIL lines; exits 1 on a failure.
#include <asl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <sys/time.h>
#include <time.h>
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

static asl_object_t sender_list(const char *sender)
{
	asl_object_t list = asl_new(ASL_TYPE_LIST);
	asl_object_t query = asl_new(ASL_TYPE_QUERY);

	if (sender != NULL) asl_set_query(query, ASL_KEY_SENDER, sender, ASL_QUERY_OP_EQUAL);
	asl_append(list, query);
	asl_release(query);
	return list;
}

static long count_all(const char *sender)
{
	asl_object_t query = asl_new(ASL_TYPE_QUERY);
	long n = 0;

	asl_set_query(query, ASL_KEY_SENDER, sender, ASL_QUERY_OP_EQUAL);
	asl_object_t result = asl_search(NULL, query);
	asl_release(query);
	while (result != NULL && asl_next(result) != NULL) n++;
	asl_release(result);
	return n;
}

// One reverse asl_match; fills in the message numbers of the test messages in the order they came back and the
// ids, and reports whether the ids were descending
static long match(asl_object_t list, size_t start, size_t count, size_t *last, long *numbers, int *descending, unsigned long long *firstID)
{
	asl_object_t result = asl_match(NULL, list, last, start, count, 0, ASL_MATCH_DIRECTION_REVERSE);
	asl_object_t m;
	long n = 0;
	unsigned long long previous = 0;

	*descending = 1;
	*firstID = 0;
	while (result != NULL && (m = asl_next(result)) != NULL)
	{
		const char *id = asl_get(m, ASL_KEY_MSG_ID), *text = asl_get(m, ASL_KEY_MSG);
		unsigned long long v = id ? strtoull(id, NULL, 10) : 0;
		long number = -1;

		if (n == 0) *firstID = v;
		if (previous != 0 && v >= previous) *descending = 0;
		previous = v;
		if (text != NULL) sscanf(text, "match test message %ld", &number);
		if (numbers != NULL) numbers[n] = number;
		n++;
	}
	asl_release(result);
	return n;
}

// The id of the oldest message that the list matches
static size_t oldest_id(asl_object_t list)
{
	size_t last = 0, id = 0;
	asl_object_t result = asl_match(NULL, list, &last, 0, 1, 0, ASL_MATCH_DIRECTION_FORWARD);
	asl_object_t m = result != NULL ? asl_next(result) : NULL;
	const char *text = m != NULL ? asl_get(m, ASL_KEY_MSG_ID) : NULL;

	if (text != NULL) id = (size_t) strtoull(text, NULL, 10);
	asl_release(result);
	return id;
}

int main(int argc, char **argv)
{
	char ident[64];
	const long total = 20000;
	long numbers[256];

	// the process ids repeat after the container restarts, and the database keeps what earlier runs wrote
	snprintf(ident, sizeof ident, "aslmatchtest%d_%ld", (int) getpid(), (long) time(NULL));
	openlog(ident, 0, LOG_USER);
	for (long i = 0; i < total; i++)
	{
		syslog(LOG_NOTICE, "match test message %ld", i);
		// syslogd takes the messages from a datagram socket, which drops them when it is overrun
		if (i % 200 == 199) usleep(3000);
	}
	closelog();

	// syslogd stores them in a moment
	long n = 0;
	for (int wait = 0; wait < 60 && n < total; wait++)
	{
		n = count_all(ident);
		if (n < total) sleep(1);
	}
	printf("%ld of %ld messages stored\n", n, total);
	expect(n == total, "all the messages of the sender are stored");

	asl_object_t mine = sender_list(ident);
	size_t last = 0, newest = (size_t)-1;	// a reverse search starts at the id it is given, the largest value is the newest message
	int descending;
	unsigned long long firstID;

	n = match(mine, newest, 100, &last, numbers, &descending, &firstID);
	expect(n == 100, "a reverse match with a count of 100 returns 100 messages");
	expect(descending, "they come back newest first");
	expect(n == 100 && numbers[0] == total - 1 && numbers[99] == total - 100, "they are the newest 100 messages of the sender");

	// continue where the previous call stopped, as the documentation of asl_match describes
	n = match(mine, last - 1, 100, &last, numbers, &descending, &firstID);
	expect(n == 100 && descending, "a second call at (last - 1) returns the next 100");
	expect(n == 100 && numbers[0] == total - 101 && numbers[99] == total - 200, "it continues right after the first 100, without a gap or a repeat");

	// everything, in steps, ends when nothing is left
	long collected = 200, steps = 0;
	size_t start = last - 1;
	while (steps++ < 1000)
	{
		n = match(mine, start, 5000, &last, NULL, &descending, &firstID);
		if (n <= 0) break;
		collected += n;
		if (last <= 1) break;
		start = last - 1;
	}
	expect(collected == total, "stepping back through the store visits every message exactly once");

	// a count larger than the number of matches returns them all
	n = match(mine, newest, 100000, &last, NULL, &descending, &firstID);
	expect(n == total && descending, "a count larger than the number of matches returns all of them, newest first");

	// without a query the newest messages of the whole database, the time following the count and not the size of the database
	asl_object_t any = sender_list(NULL);
	double t0 = now();
	n = match(any, newest, 100, &last, NULL, &descending, &firstID);
	double newestTime = now() - t0;
	expect(n == 100 && descending, "the newest 100 messages of the whole database come back newest first");
	t0 = now();
	long many = match(any, newest, 20000, &last, NULL, &descending, &firstID);
	double manyTime = now() - t0;
	printf("the newest 100 messages %.3f s, the newest %ld messages %.3f s\n", newestTime, many, manyTime);
	expect(many == 20000 && descending, "a count of 20000 returns 20000 messages, newest first");
	expect(newestTime * 10 < manyTime, "reading the newest 100 takes less than a tenth of the time of reading 20000");

	// starting at the oldest message of the sender, which is at least 20000 messages from the end of the database
	size_t oldest = oldest_id(mine);
	t0 = now();
	n = match(any, oldest + 10, 100, &last, NULL, &descending, &firstID);
	double deepReverse = now() - t0;
	expect(n == 100 && descending, "a reverse match that starts deep in the database returns 100 messages, newest first");
	t0 = now();
	n = match(any, oldest + 10, 100, &last, NULL, &descending, &firstID);
	double deepReverse2 = now() - t0;
	if (deepReverse2 < deepReverse) deepReverse = deepReverse2;
	asl_object_t forward = asl_match(NULL, any, &last, oldest + 10, 100, 0, ASL_MATCH_DIRECTION_FORWARD);
	t0 = now();
	asl_release(forward);
	forward = asl_match(NULL, any, &last, oldest + 10, 100, 0, ASL_MATCH_DIRECTION_FORWARD);
	double deepForward = now() - t0;
	asl_release(forward);
	printf("reverse match from deep in the database %.3f s, forward match from the same place %.3f s\n", deepReverse, deepForward);
	// it only has to go forwards through the files that hold messages after the start, and stepping backwards over
	// each message of those costs several times as much as going forwards
	expect(deepReverse < deepForward, "the reverse match is not slower than the forward match from the same place");
	asl_release(mine);
	asl_release(any);

	printf(failures ? "FAILED\n" : "PASSED\n");
	return failures != 0;
}
