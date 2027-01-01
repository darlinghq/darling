/* SPDX-License-Identifier: GPL-3.0-only */
/* gdate: clock, sleep and calendar checks. Corpus program. Usage: gdate [-n SIZE] EPOCH FORMAT | --zones | --now | --sleep S | --usleep US | --diff A B | --norm[-set] YEAR MON MDAY HOUR | --cpu N | --spin US | --layout */
#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int same_tm(const struct tm *a, const struct tm *b)
{
	return a->tm_sec == b->tm_sec && a->tm_min == b->tm_min && a->tm_hour == b->tm_hour && a->tm_mday == b->tm_mday && a->tm_mon == b->tm_mon &&
		a->tm_year == b->tm_year && a->tm_wday == b->tm_wday && a->tm_yday == b->tm_yday && a->tm_isdst == b->tm_isdst;
}

/* timegm over fields outside their ranges: the result and what timegm wrote back */
static int normalise(char **a, int set) /* set: fields that timegm has to reset are nonzero */
{
	struct tm t = { 0 };
	if (set) { t.tm_isdst = 1; t.tm_gmtoff = 7200; }
	t.tm_year = atoi(a[0]); t.tm_mon = atoi(a[1]); t.tm_mday = atoi(a[2]); t.tm_hour = atoi(a[3]);
	t.tm_wday = t.tm_yday = -1;
	time_t r = timegm(&t);
	printf("timegm %ld: %d-%02d-%02d %02d:%02d:%02d wday %d yday %d isdst %d gmtoff %ld zone %s\n", (long)r, t.tm_year, t.tm_mon, t.tm_mday, t.tm_hour,
		t.tm_min, t.tm_sec, t.tm_wday, t.tm_yday, t.tm_isdst, t.tm_gmtoff, t.tm_zone ? t.tm_zone : "(null)");
	return 0;
}

/* EPOCH as UTC fields, then the same through gmtime and timegm, then FORMAT in a buffer of SIZE bytes */
static int calendar(const char *epoch, const char *fmt, size_t size)
{
	time_t t = (time_t)strtoll(epoch, NULL, 10), back;
	struct tm cell[3], copy, *g;
	unsigned char *raw = (unsigned char *)cell;
	char *buf;
	size_t n;
	memset(cell, 0xa5, sizeof cell);
	errno = 0;
	if (!gmtime_r(&t, &cell[1])) { printf("gmtime_r failed, errno %d\n", errno); return 1; }
	printf("canary %d\n", raw[0] == 0xa5 && raw[sizeof cell[0] - 1] == 0xa5 && raw[2 * sizeof cell[0]] == 0xa5 && raw[3 * sizeof cell[0] - 1] == 0xa5);
	printf("%d-%02d-%02d %02d:%02d:%02d wday %d yday %d isdst %d gmtoff %ld zone %s\n", cell[1].tm_year, cell[1].tm_mon, cell[1].tm_mday, cell[1].tm_hour,
		cell[1].tm_min, cell[1].tm_sec, cell[1].tm_wday, cell[1].tm_yday, cell[1].tm_isdst, cell[1].tm_gmtoff, cell[1].tm_zone ? cell[1].tm_zone : "(null)");
	g = gmtime(&t);
	printf("gmtime agrees %d\n", g && same_tm(g, &cell[1]));
	copy = cell[1];
	back = timegm(&copy);
	printf("timegm round trip %d, fields kept %d, zone %s\n", back == t, same_tm(&copy, &cell[1]), copy.tm_zone ? copy.tm_zone : "(null)");
	if (!(buf = malloc(size + 1))) return 1;
	memset(buf, 'X', size + 1);
	n = strftime(buf, size, fmt, &cell[1]);
	if (n) printf("strftime %zu [%s]\n", n, buf); else printf("strftime 0\n");
	printf("guard %d\n", buf[size] == 'X');
	free(buf);
	return 0;
}

int main(int argc, char **argv)
{
	const char *m = argc > 1 ? argv[1] : "";
	if (!strcmp(m, "--now") && argc == 2) {
		time_t t = 0, r = time(&t);
		printf("%ld %d\n", (long)t, r == t && time(NULL) >= r);
	} else if (!strcmp(m, "--sleep") && argc == 3) {
		printf("sleep returned %u\n", sleep((unsigned)atoi(argv[2])));
	} else if (!strcmp(m, "--usleep") && argc == 3) {
		printf("usleep returned %d\n", usleep((unsigned)atoi(argv[2])));
	} else if (!strcmp(m, "--diff") && argc == 4) {
		printf("%.1f\n", difftime((time_t)atoll(argv[2]), (time_t)atoll(argv[3])));
	} else if (!strcmp(m, "--cpu") && argc == 3) {
		clock_t c0 = clock();
		volatile unsigned long x = 0;
		for (long i = 0; i < atol(argv[2]); i++) x += (unsigned long)i * 3;
		clock_t c1 = clock();
		printf("monotone %d cpu_us %lu\n", c1 > c0, (unsigned long)(c1 - c0));
	} else if (!strcmp(m, "--spin") && argc == 3) {
		clock_t c0 = clock(), prev = c0, c;
		volatile unsigned long x = 0;
		for (;;) {
			for (long i = 0; i < 1000000; i++) x += (unsigned long)i * 3;
			c = clock();
			if (c < prev) { puts("clock went backwards"); return 0; }
			if (c - prev > 500000) { puts("clock jumped"); return 0; }
			if ((prev = c) - c0 >= (clock_t)atol(argv[2])) break;
		}
		puts("spun");
	} else if (!strcmp(m, "--layout") && argc == 2) {
		printf("tm %zu sec %zu min %zu hour %zu mday %zu mon %zu year %zu wday %zu yday %zu isdst %zu gmtoff %zu zone %zu\n", sizeof(struct tm),
			offsetof(struct tm, tm_sec), offsetof(struct tm, tm_min), offsetof(struct tm, tm_hour), offsetof(struct tm, tm_mday),
			offsetof(struct tm, tm_mon), offsetof(struct tm, tm_year), offsetof(struct tm, tm_wday), offsetof(struct tm, tm_yday),
			offsetof(struct tm, tm_isdst), offsetof(struct tm, tm_gmtoff), offsetof(struct tm, tm_zone));
		struct tm z = { 0 };
		printf("clock_t %zu time_t %zu CLOCKS_PER_SEC %ld size %zu is clock_t %d, tm_zone is char * %d\n", sizeof(clock_t), sizeof(time_t), (long)CLOCKS_PER_SEC,
			sizeof(CLOCKS_PER_SEC), _Generic(CLOCKS_PER_SEC, clock_t: 1, default: 0), _Generic(z.tm_zone, char *: 1, default: 0));
	} else if (!strcmp(m, "--zones") && argc == 2) {
		struct tm z = {0};
		char buf[64];
		strftime(buf, sizeof buf, "%Z|%z", &z);
		printf("zero [%s]\n", buf);
		z.tm_gmtoff = 3600;
		strftime(buf, sizeof buf, "%Z|%z", &z);
		printf("gmtoff [%s]\n", buf);
		z.tm_zone = "XYZ";
		strftime(buf, sizeof buf, "%Z|%z", &z);
		printf("named [%s]\n", buf);
		z.tm_isdst = -1;
		strftime(buf, sizeof buf, "%Z|%z", &z);
		printf("negdst-named [%s]\n", buf);
		z.tm_zone = NULL;
		strftime(buf, sizeof buf, "%Z|%z", &z);
		printf("negdst-null [%s]\n", buf);
	} else if ((!strcmp(m, "--norm") || !strcmp(m, "--norm-set")) && argc == 6) {
		return normalise(argv + 2, !strcmp(m, "--norm-set"));
	} else if (argc == 3 && strncmp(m, "--", 2)) {
		return calendar(argv[1], argv[2], 128);
	} else if (argc == 5 && !strcmp(m, "-n")) {
		return calendar(argv[3], argv[4], (size_t)atoi(argv[2]));
	} else {
		fputs("usage: gdate [-n SIZE] EPOCH FORMAT | --zones | --now | --sleep S | --usleep US | --diff A B | --norm YEAR MON MDAY HOUR | --cpu N | --spin US | --layout\n", stderr);
		return 2;
	}
	return 0;
}
