/* SPDX-License-Identifier: GPL-3.0-only */
/* Time zones: localtime_r, tzset, timezone and tzname for the zone named by TZ (argv[1], or unset for "-unset"), diffed against the host.
 * Timestamps sit around the 2026 US and EU DST changes, in a southern zone, at a historical offset change, and at 0, negative and far-future values. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>

static const long long stamps[] = {
	0, -1, -86400LL * 365 * 40, 4102444800LL, 32503680000LL, -2208988800LL,
	2147483647LL, 2147483648LL, /* just after the last transition of a zone file that ends in 2037 */
	100000000000LL, /* November 5138: after the last transition of a file that runs to the year 4700 */
	1773554399, 1773554400, 1773554401, /* US spring forward 2026-03-08 07:00 UTC */
	1793512799, 1793512800, 1793512801, /* US fall back 2026-11-01 06:00 UTC */
	1774749599, 1774749600, 1774749601, /* EU spring 2026-03-29 01:00 UTC */
	1792112399, 1792112400, 1792112401, /* EU fall 2026-10-25 01:00 UTC */
	1483228826LL, 870000000LL, /* a leap second in a file with a leap table; July 1997, which a file with two transitions of 1996 and 1997 swapped gets wrong */
	1775330399, 1775330400, 1791000000, /* southern hemisphere: Sydney ends DST 2026-04-05 */
	-1262304000LL, -631152000LL, 1000000000, 1700000000, 2000000000,
	-772000000LL, -315619200LL, -157766400LL, /* 1945, 1960 and 1965: before 1970, where a zone file's history ends and a rule starts */
	-15854400LL, 15681600LL, 18918360000LL, 18949896000LL, 32519361600LL, /* July of 1969, 1970, 2569, 2570 and 3000: a TZ rule applies to 1970 through 2569 only */
};

/* tzname as it is before any call of ours, then strftime as the first call after TZ changes: it reads TZ itself */
static void initial(void)
{
	printf("before tzset: tzname \"%s\" \"%s\" timezone %ld\n", tzname[0], tzname[1], timezone);
	struct tm tm; char f[64]; memset(&tm, 0, sizeof tm); tm.tm_mday = 1;
	setenv("TZ", "Asia/Tokyo", 1); strftime(f, sizeof f, "%z %Z", &tm);
	printf("strftime first: %s, timezone %ld\n", f, timezone);
}

/* one instant in the current zone, with the zone's offset and name for either isdst on a hand-built tm */
static void at(long long stamp)
{
	time_t t = (time_t)stamp; struct tm tm; static char f[600], d0[600], d1[600], dm[600]; /* names run to 511 letters */
	if (!localtime_r(&t, &tm)) { printf(" null"); return; }
	strftime(f, sizeof f, "%z %Z", &tm);
	struct tm h = tm; h.tm_zone = 0; h.tm_gmtoff = 99999;
	h.tm_isdst = 0; strftime(d0, sizeof d0, "%z %Z", &h);
	h.tm_isdst = 1; strftime(d1, sizeof d1, "%z %Z", &h);
	h.tm_isdst = -1; strftime(dm, sizeof dm, "%z %Z", &h);
	printf(" [%04d-%02d-%02d %02d:%02d %s | %s | %s | %s]", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, f, d0, d1, dm);
}

/* %s of a tm filled by hand, and of one moved across a DST change: the zone decides, not tm_gmtoff */
static void seconds(void)
{
	static const char *z[] = { "Europe/Berlin", "America/New_York" };
	for (int i = 0; i < 2; i++) {
		struct tm tm, l; char f[32]; time_t t = 1700000000; /* November 2023, standard time */
		setenv("TZ", z[i], 1); tzset();
		memset(&tm, 0, sizeof tm); tm.tm_year = 126; tm.tm_mon = 6; tm.tm_mday = 3; tm.tm_hour = 12; tm.tm_isdst = -1;
		strftime(f, sizeof f, "%s", &tm); printf("%s: by hand %s", z[i], f);
		for (tm.tm_isdst = 0; tm.tm_isdst < 2; tm.tm_isdst++) { strftime(f, sizeof f, "%s", &tm); printf(", isdst %d %s", tm.tm_isdst, f); }
		localtime_r(&t, &l); l.tm_mday += 250; l.tm_isdst = -1; /* into the next summer */
		strftime(f, sizeof f, "%s", &l); printf(", moved %s, gmtoff still %ld\n", f, l.tm_gmtoff);
	}
}

/* every zone name in the file argv[2], one per line: tzname, timezone and instants before, inside and after the transitions */
static void sweep(const char *list)
{
	static const long long in[] = { -5364662400LL, -772000000LL, -315619200LL, 1782864000LL, 4118601600LL };
	FILE *f = fopen(list, "r"); char z[256]; int n = 0;
	if (!f) { printf("no list\n"); return; }
	while (fgets(z, sizeof z, f)) {
		z[strcspn(z, "\n")] = 0;
		setenv("TZ", z, 1); tzset();
		printf("%s: \"%s\" \"%s\" %ld", z, tzname[0], tzname[1], timezone);
		for (unsigned i = 0; i < sizeof in / sizeof *in; i++) at(in[i]);
		printf("\n"); n++;
	}
	fclose(f);
	printf("zones %d\n", n);
}

static int copy(const char *from, const char *to)
{
	static char b[1 << 16];
	FILE *f = fopen(from, "r"); if (!f) return -1;
	size_t n = fread(b, 1, sizeof b, f); fclose(f);
	if (!(f = fopen(to, "w"))) return -1; /* truncates and writes the same inode */
	fwrite(b, 1, n, f); fclose(f);
	return 0;
}

static void away_and_back(const char *tz)
{
	setenv("TZ", "UTC", 1); tzset();
	setenv("TZ", tz, 1); tzset();
}

/* A loaded zone file that is truncated or rewritten in place (argv[2] is a scratch path): no fault; the data is a copy,
 * read again when TZ names something else and then this file. Ours only: the platform is told of the change by notifyd. */
static void in_place(const char *path)
{
	if (copy("/usr/share/zoneinfo/Europe/Berlin", path)) { printf("no copy\n"); return; }
	setenv("TZ", path, 1); tzset();
	printf("loaded:"); at(1782864000); printf("\n");
	FILE *f = fopen(path, "w"); if (f) fclose(f);
	printf("truncated:"); at(1782864000); at(-315619200LL); printf("\n");
	away_and_back(path);
	printf("truncated, read again:"); at(1782864000); printf("\n");
	copy("/usr/share/zoneinfo/Asia/Tokyo", path);
	printf("rewritten:"); at(1782864000); printf("\n");
	away_and_back(path);
	printf("rewritten, read again:"); at(1782864000); printf("\n");
}

/* One thread moves TZ between two zones by swapping environ's pointer (so this checks the zone lock, not setenv: see
 * env_races) while others convert one instant: every result must be wholly one zone's or the other's. */
extern char **environ;
static volatile int stop;
static void *reader(void *out)
{
	int bad = 0; time_t t = 1782864000;
	for (int i = 0; i < 4000; i++) {
		struct tm tm; localtime_r(&t, &tm);
		int berlin = tm.tm_gmtoff == 7200 && tm.tm_hour == 2 && tm.tm_isdst == 1;
		int tokyo = tm.tm_gmtoff == 32400 && tm.tm_hour == 9 && tm.tm_isdst == 0;
		bad += !(berlin || tokyo) || tm.tm_mday != 1;
	}
	*(int *)out = bad;
	return 0;
}
static void *writer(void *a)
{
	static char berlin[] = "TZ=Europe/Berlin", tokyo[] = "TZ=Asia/Tokyo";
	for (int i = 0; !stop; i++) { __atomic_store_n(&environ[0], i & 1 ? tokyo : berlin, __ATOMIC_RELEASE); tzset(); }
	return a;
}
static void threads(void)
{
	static char first[] = "TZ=Europe/Berlin", *env[] = { first, 0 };
	environ = env; tzset();
	pthread_t w, r[4]; int bad[4], sum = 0;
	pthread_create(&w, 0, writer, 0);
	for (int i = 0; i < 4; i++) pthread_create(&r[i], 0, reader, &bad[i]);
	for (int i = 0; i < 4; i++) { pthread_join(r[i], 0); sum += bad[i]; }
	stop = 1; pthread_join(w, 0);
	printf("threads done, mixed results: %s\n", sum ? "some" : "none");
}

/* The real setenv and unsetenv against readers: they free the old strings, which localtime_r must not be copying. */
static char big[200000];
static long good[3];
static void *offsets(void *out)
{
	int bad = 0; time_t t = 1782864000;
	for (int i = 0; out ? i < 4000 : !stop; i++) {
		struct tm tm; localtime_r(&t, &tm);
		bad += tm.tm_gmtoff != good[0] && tm.tm_gmtoff != good[1] && tm.tm_gmtoff != good[2];
	}
	if (out) *(int *)out = bad;
	return (void *)(long)bad;
}
static void *tz_writer(void *a)
{
	static const char *z[] = { "Europe/Berlin", "Asia/Tokyo", "America/New_York" };
	for (int i = 0; !stop; i++) setenv("TZ", z[i % 3], 1);
	return a;
}
/* readers run while this thread rewrites, and with unset also removes, a large unrelated variable */
static int churn(int unset)
{
	pthread_t r[4]; void *b; int sum = 0;
	stop = 0;
	for (int i = 0; i < 4; i++) pthread_create(&r[i], 0, offsets, 0);
	for (int i = 0; i < 2000; i++) {
		big[i] = 'y'; setenv("AAA", big, 1);
		if (unset) unsetenv("AAA");
	}
	stop = 1;
	for (int i = 0; i < 4; i++) { pthread_join(r[i], &b); sum += (int)(long)b; }
	return sum;
}
static void env_races(void)
{
	pthread_t w, r[4]; int bad[4], sum = 0;
	setenv("TZ", "Asia/Tokyo", 1); tzset();
	good[0] = 7200; good[1] = 32400; good[2] = -14400;
	stop = 0;
	pthread_create(&w, 0, tz_writer, 0);
	for (int i = 0; i < 4; i++) pthread_create(&r[i], 0, offsets, &bad[i]);
	for (int i = 0; i < 4; i++) { pthread_join(r[i], 0); sum += bad[i]; }
	stop = 1; pthread_join(w, 0);
	printf("setenv of TZ: wrong results %s\n", sum ? "some" : "none"); fflush(stdout);
	memset(big, 'x', sizeof big - 1);
	unsetenv("TZ"); setenv("AAA", big, 1); setenv("TZ", "Asia/Tokyo", 1); /* TZ after the large one in the array */
	good[0] = good[1] = good[2] = 32400;
	printf("setenv of another variable: wrong results %s\n", churn(0) ? "some" : "none"); fflush(stdout);
	/* with TZ unset every lookup walks the whole environment */
	unsetenv("TZ"); unsetenv("AAA"); tzset();
	time_t t = 1782864000; struct tm tm; localtime_r(&t, &tm);
	good[0] = good[1] = good[2] = tm.tm_gmtoff;
	printf("unsetenv of another variable: wrong results %s\n", churn(1) ? "some" : "none");
}

/* A name of n letters with an empty DST name fills the abbreviation table; with argv[3], a zone file loaded before it. */
static void long_name(int n, const char *first)
{
	static char tz[700];
	if (first) { setenv("TZ", first, 1); tzset(); }
	memset(tz, 'a', n); strcpy(tz + n, "5,M3.2.0,M11.1.0");
	setenv("TZ", tz, 1); tzset();
	printf("name of %d: tzname lengths %d %d, timezone %ld\n", n, (int)strlen(tzname[0]), (int)strlen(tzname[1]), timezone);
	at(1782864000); at(1773554399); printf("\n");
}

/* TZ unset: print, wait for a line while the caller replaces the default zone's link, print again */
static void swap(void)
{
	char line[16];
	unsetenv("TZ");
	at(1782864000); printf("\n"); fflush(stdout);
	if (!fgets(line, sizeof line, stdin)) return;
	at(1782864000); printf("\n");
}

int main(int argc, char **argv)
{
	const char *tz = argc > 1 ? argv[1] : "-unset";
	if (!strcmp(tz, "-initial")) { initial(); return 0; }
	if (!strcmp(tz, "-seconds")) { seconds(); return 0; }
	if (!strcmp(tz, "-threads")) { threads(); return 0; }
	if (!strcmp(tz, "-setenv")) { env_races(); return 0; }
	if (!strcmp(tz, "-longname")) { long_name(argc > 2 ? atoi(argv[2]) : 511, argc > 3 ? argv[3] : 0); return 0; }
	if (!strcmp(tz, "-swap")) { swap(); return 0; }
	if (!strcmp(tz, "-inplace")) { in_place(argc > 2 ? argv[2] : ""); return 0; }
	if (!strcmp(tz, "-sweep")) { sweep(argc > 2 ? argv[2] : ""); return 0; }
	if (strcmp(tz, "-unset")) setenv("TZ", tz, 1); else unsetenv("TZ");
	tzset();
	printf("TZ %s: tzname[0] \"%s\" tzname[1] \"%s\" timezone %ld\n", tz, tzname[0], tzname[1], timezone);
	for (unsigned i = 0; i < sizeof stamps / sizeof *stamps; i++) {
		time_t t = (time_t)stamps[i];
		struct tm tm; memset(&tm, 0x5a, sizeof tm);
		struct tm *r = localtime_r(&t, &tm);
		if (!r) { printf("%lld: null\n", stamps[i]); continue; }
		char f[96], g[96], h[96];
		struct tm gm; gmtime_r(&t, &gm);
		struct tm hb = tm; hb.tm_zone = 0; hb.tm_gmtoff = 99999; /* hand built: no zone name, a wrong gmtoff */
		struct tm hn = tm; hn.tm_zone = "XYZ"; hn.tm_isdst = -1;
		strftime(f, sizeof f, "[%z %Z]", &tm); strftime(g, sizeof g, "[%z %Z]", &gm); strftime(h, sizeof h, "[%z %Z]", &hb);
		printf("  strftime local %s gmtime %s hand-built %s ", f, g, h);
		strftime(h, sizeof h, "[%z %Z]", &hn); printf("negative isdst %s\n", h);
		for (int d = 0; d < 2; d++) { /* either isdst on a hand-built tm: the zone's standard and DST names and offsets */
			struct tm hd = hb; hd.tm_isdst = d; strftime(h, sizeof h, "[%z %Z]", &hd); printf("  isdst %d %s\n", d, h);
		}
		printf("%lld: %04d-%02d-%02d %02d:%02d:%02d wday %d yday %d isdst %d gmtoff %ld zone \"%s\"\n", stamps[i],
			r->tm_year + 1900, r->tm_mon + 1, r->tm_mday, r->tm_hour, r->tm_min, r->tm_sec, r->tm_wday, r->tm_yday,
			r->tm_isdst, r->tm_gmtoff, r->tm_zone ? r->tm_zone : "(null)");
	}
	/* tzset picks up a changed TZ: names and offset follow it */
	setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1); tzset();
	printf("after TZ change: tzname \"%s\" \"%s\" timezone %ld\n", tzname[0], tzname[1], timezone);
	return 0;
}
