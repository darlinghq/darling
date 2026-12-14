/* SPDX-License-Identifier: GPL-3.0-only */
/* gdate: clock, sleep and time_t checks. Corpus program. Usage: gdate --now | --sleep S | --usleep US | --diff A B | --cpu N | --spin US | --layout */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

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
		printf("clock_t %zu time_t %zu CLOCKS_PER_SEC %ld\n", sizeof(clock_t), sizeof(time_t), (long)CLOCKS_PER_SEC);
	} else {
		fputs("usage: gdate --now | --sleep S | --usleep US | --diff A B | --cpu N | --spin US | --layout\n", stderr);
		return 2;
	}
	return 0;
}
