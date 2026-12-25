/* SPDX-License-Identifier: GPL-3.0-only */
/* Unit test of the bounded XPC dictionary reader: machsrv_dict_unit REGISTER.hex CHECK_IN.hex LOOK_UP.hex (probes/mach/fixtures).
 * Built with ASan and UBSan; each message sits in an exact-size heap block, so a read past its end is an error. */
#include "xpc_dict.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int bad;
static void expect(const char *what, long got, long want)
{
	if (got != want) { printf("FAIL %s: got %ld want %ld\n", what, got, want); bad = 1; } else printf("ok %s=%ld\n", what, got);
}
static void expect_str(const char *what, const char *got, const char *want)
{
	if (strcmp(got, want)) { printf("FAIL %s: got %s want %s\n", what, got, want); bad = 1; } else printf("ok %s=%s\n", what, got);
}

static unsigned char *load(const char *path, unsigned *n)
{
	FILE *f = fopen(path, "r");
	char line[256];
	unsigned char *b = malloc(4096);
	*n = 0;
	if (!f || !b) { perror(path); exit(2); }
	while (fgets(line, sizeof line, f))
		if (strncmp(line, "bits=", 5)) for (const char *p = line; p[0] && p[1] && p[1] != '\n'; p += 3) b[(*n)++] = (unsigned char)strtoul((char[]){ p[0], p[1], 0 }, 0, 16);
	fclose(f);
	return realloc(b, *n);
}
static unsigned char *copy(const unsigned char *m, unsigned n) { unsigned char *c = malloc(n ? n : 1); memcpy(c, m, n); return c; }
static void put(unsigned char *m, unsigned off, unsigned v) { memcpy(m + off, &v, 4); }

// "ndesc=N keys=k:tag,...,type:4000=7" of a message, or the open status as "open=N"
static const char *describe(const void *m, unsigned n)
{
	static char s[512];
	struct xd d;
	struct xd_item it;
	enum xd_status st = xd_open(&d, m, n);
	if (st) { snprintf(s, sizeof s, "open=%d", st); return s; }
	int len = snprintf(s, sizeof s, "ndesc=%u keys=", d.ndesc);
	for (int first = 1; (st = xd_next(&d, &it)) == XD_OK; first = 0) {
		len += snprintf(s + len, sizeof s - (unsigned)len, "%s%s:%x", first ? "" : ",", it.key, it.tag);
		if (it.tag == XD_U64 && !strcmp(it.key, "type")) len += snprintf(s + len, sizeof s - (unsigned)len, "=%llu", it.num);
	}
	snprintf(s + len, sizeof s - (unsigned)len, " end=%d", st);
	return s;
}

static unsigned dict_off(const unsigned char *m) { unsigned nd; memcpy(&nd, m + 24, 4); return 28 + 12 * nd; }

int main(int argc, char **argv)
{
	if (argc != 4) return 2;
	const char *name[3] = { "register", "check_in", "look_up" };
	const char *want[3] = {
		"ndesc=2 keys=handle:4000,flags:4000,name:9000,type:4000=7,port:d000,domain-port:d000 end=10",
		"ndesc=1 keys=handle:4000,flags:4000,name:9000,type:4000=7,domain-port:d000 end=10",
		"ndesc=1 keys=handle:4000,instance:a000,flags:4000,name:9000,type:4000=7,targetpid:3000,domain-port:d000 end=10" };
	unsigned char *fx[3];
	unsigned n[3];
	for (int i = 0; i < 3; i++) {
		fx[i] = load(argv[i + 1], &n[i]);
		char w[64];
		snprintf(w, sizeof w, "%s_keys", name[i]);
		expect_str(w, describe(fx[i], n[i]), want[i]);
	}
	for (int i = 0; i < 3; i++) { // every shorter message: the frame check refuses it (the dictionary length no longer fits)
		int accepted = 0;
		for (unsigned l = 0; l < n[i]; l++) { unsigned char *c = copy(fx[i], l); struct xd d; accepted += xd_open(&d, c, l) == XD_OK; free(c); }
		char w[64];
		snprintf(w, sizeof w, "%s_truncations_accepted", name[i]);
		expect(w, accepted, 0);
	}
	for (int i = 0; i < 3; i++) { // shorter messages whose dictionary length was rewritten to fit: no read past the end, bounded walk
		int runaway = 0;
		unsigned o = dict_off(fx[i]);
		for (unsigned l = o + 24; l < n[i]; l++) {
			unsigned char *c = copy(fx[i], l);
			put(c, o + 12, l - (o + 16));
			struct xd d; struct xd_item it; int items = 0;
			if (xd_open(&d, c, l) == XD_OK) while (xd_next(&d, &it) == XD_OK && items < 100) items++;
			runaway += items >= 100;
			free(c);
		}
		char w[64];
		snprintf(w, sizeof w, "%s_fitted_truncations_runaway", name[i]);
		expect(w, runaway, 0);
	}
	{ // typed views of the lookup fixture
		struct xd d; struct xd_item it; int sawname = 0, sawtype = 0;
		xd_open(&d, fx[2], n[2]);
		while (xd_next(&d, &it) == XD_OK) {
			if (it.tag == XD_STR && !strcmp(it.key, "name")) sawname = !strcmp(it.str, "darling.test.reg") && it.slen == 16;
			if (!strcmp(it.key, "type")) sawtype = it.num == 7;
		}
		expect("lookup_name_view", sawname, 1);
		expect("lookup_type_view", sawtype, 1);
		expect("end_is_sticky", xd_next(&d, &it), XD_END);
	}
	{ // a count one past the entries present: the dictionary has no bytes left, so the walk ends instead of reading on
		unsigned o = dict_off(fx[2]);
		unsigned char *c = copy(fx[2], n[2]);
		put(c, o + 16, 8);
		expect_str("count_past_dict", describe(c, n[2]), "ndesc=1 keys=handle:4000,instance:a000,flags:4000,name:9000,type:4000=7,targetpid:3000,domain-port:d000 end=10");
		put(c, o + 16, XD_MAX_KEYS + 1);
		expect("count_over_cap", xd_open(&(struct xd){ 0 }, c, n[2]), XD_COUNT);
		free(c);
	}
	{ // a string one byte longer than what is left of the dictionary
		unsigned char *c = copy(fx[2], n[2]);
		unsigned k = 0;
		while (memcmp(c + k, "name\0\0\0\0", 8)) k++;
		unsigned sl; memcpy(&sl, c + k + 12, 4);
		put(c, k + 12, n[2] - (k + 16) + 1);
		expect_str("string_one_past_end", describe(c, n[2]), "ndesc=1 keys=handle:4000,instance:a000,flags:4000 end=9");
		free(c);
	}
	return bad;
}
