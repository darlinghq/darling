// SPDX-License-Identifier: GPL-3.0-only
// time, setlocale and memset_pattern16 of the private libSystem, written from their documented behaviour.
typedef unsigned long size_t;
typedef long time_t;
struct ls_timeval { long tv_sec; int tv_usec; int pad; };
extern int gettimeofday(struct ls_timeval *, void *);

time_t time(time_t *t)
{
	struct ls_timeval tv;
	if (gettimeofday(&tv, 0)) return -1;
	if (t) *t = tv.tv_sec;
	return tv.tv_sec;
}

// Only the "C" and "POSIX" locales exist, so only they succeed: "" (the environment's locale) means "C", and any other name is NULL.
// Which of the two is set is one flag, the same for every category.
static int posix_name;
char *setlocale(int category, const char *locale)
{
	if (category < 0 || category > 6) return 0;
	if (locale && *locale) {
		if (locale[0] == 'C' && !locale[1]) posix_name = 0;
		else if (!__builtin_strcmp(locale, "POSIX")) posix_name = 1;
		else return 0;
	} else if (locale) posix_name = 0;
	return (char *)(posix_name ? "POSIX" : "C");
}

// b[0..len) is the 16-byte pattern repeated; a last partial copy is cut short.
void memset_pattern16(void *b, const void *pattern16, size_t len)
{
	unsigned char *d = b;
	const unsigned char *p = pattern16;
	for (size_t i = 0; i < len; i++) d[i] = p[i & 15];
}
