/* SPDX-License-Identifier: GPL-3.0-only */
/* Unit test of the lookup parser and reply builders. The fixture is the request a public-API client sent for the name
 * darling.test.echo, captured with probes/mach/capture.c (228 bytes). The hostile shapes follow probes/mach/e2_hostile.c. */
#include "xpc_lookup.h"
#include <stdio.h>
#include <string.h>

static const unsigned char fixture[228] = {
	0x12,0x11,0x00,0x80,0xe4,0x00,0x00,0x00,0x03,0x0a,0x00,0x00,0x03,0x1d,0x00,0x00,
	0x00,0x00,0x00,0x00,0xcf,0x00,0x00,0x40,0x01,0x00,0x00,0x00,0x03,0x1d,0x00,0x00,
	0x00,0x00,0x00,0x00,0x00,0x00,0x11,0x00,0x43,0x50,0x58,0x40,0x05,0x00,0x00,0x00,
	0x00,0xf0,0x00,0x00,0xac,0x00,0x00,0x00,0x07,0x00,0x00,0x00,0x68,0x61,0x6e,0x64,
	0x6c,0x65,0x00,0x00,0x00,0x40,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
	0x69,0x6e,0x73,0x74,0x61,0x6e,0x63,0x65,0x00,0x00,0x00,0x00,0x00,0xa0,0x00,0x00,
	0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
	0x66,0x6c,0x61,0x67,0x73,0x00,0x00,0x00,0x00,0x40,0x00,0x00,0x00,0x00,0x00,0x00,
	0x00,0x00,0x00,0x00,0x6e,0x61,0x6d,0x65,0x00,0x00,0x00,0x00,0x00,0x90,0x00,0x00,
	0x12,0x00,0x00,0x00,0x64,0x61,0x72,0x6c,0x69,0x6e,0x67,0x2e,0x74,0x65,0x73,0x74,
	0x2e,0x65,0x63,0x68,0x6f,0x00,0x00,0x00,0x74,0x79,0x70,0x65,0x00,0x00,0x00,0x00,
	0x00,0x40,0x00,0x00,0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x74,0x61,0x72,0x67,
	0x65,0x74,0x70,0x69,0x64,0x00,0x00,0x00,0x00,0x30,0x00,0x00,0x00,0x00,0x00,0x00,
	0x00,0x00,0x00,0x00,0x64,0x6f,0x6d,0x61,0x69,0x6e,0x2d,0x70,0x6f,0x72,0x74,0x00,
	0x00,0xd0,0x00,0x00,
};

static int bad;
static void expect(const char *what, int got, int want)
{
	if (got != want) { printf("FAIL %s: got %d want %d\n", what, got, want); bad = 1; } else printf("ok %s=%d\n", what, got);
}

static unsigned m[2000];
/* a lookup with {name: str}; overrides as in e2_hostile.c: 0 means honest. strbuf, when set, is the raw string value */
static unsigned build(const char *nm, unsigned nlen, unsigned ndesc, unsigned dict_len, unsigned str_len, int no_nul, unsigned size)
{
	unsigned *p = m + 6, *lenp;
	memset(m, 0, sizeof m);
	m[0] = 0x80000000u | 0x1112; *p++ = ndesc;
	for (unsigned i = 0; i < ndesc; i++) { *p++ = 0; *p++ = 0; *p++ = 19u << 16; }
	*p++ = 0x40585043; *p++ = 5; *p++ = 0xf000; lenp = p++; *p++ = 1;
	memcpy(p, "name\0\0\0\0", 8); p += 2;
	*p++ = 0x9000;
	unsigned n = nlen + (no_nul ? 0 : 1);
	*p++ = str_len ? str_len : n;
	memcpy(p, nm, nlen); p += (n + 3) / 4;
	*lenp = dict_len ? dict_len : (unsigned)((char *)p - (char *)(lenp + 1));
	m[1] = size ? size : (unsigned)((char *)p - (char *)m);
	return m[1];
}

static void run(const char *what, unsigned size, int want)
{
	const char *name = 0; unsigned len = 0;
	expect(what, xl_parse_lookup(m, size, &name, &len), want);
}

int main(void)
{
	const char *name = 0; unsigned len = 0;
	expect("fixture", xl_parse_lookup(fixture, sizeof fixture, &name, &len), XL_OK);
	expect("fixture_name", name && len == 17 && !strcmp(name, "darling.test.echo"), 1);
	unsigned s;
	s = build("darling.test.echo", 17, 1, 0, 0, 0, 0); run("honest", s, XL_OK);
	build("evil", 4, 1, 0, 0, 0, 0); run("short", 20, XL_SHORT);
	m[0] = 0x1112; run("not_complex", m[1], XL_NOT_COMPLEX);
	s = build("evil", 4, 5, 0, 0, 0, 0); run("five_descriptors", s, XL_DESCRIPTORS);
	build("evil", 4, 1, 0, 0, 0, 0); run("truncated_dict", 28 + 12 + 8, XL_DICT_TRUNCATED);
	s = build("evil", 4, 1, 0x7ffffff0, 0, 0, 0); run("dict_len_huge", s, XL_DICT_LENGTH);
	s = build("evil", 4, 1, 0xfffffff0, 0, 0, 0); run("dict_len_wraps", s, XL_DICT_LENGTH);
	s = build("evil", 4, 1, 0, 0x10000000, 0, 0); run("string_len_huge", s, XL_STRING);
	s = build("evilevil", 8, 1, 0, 0, 1, 0); run("no_nul", s, XL_STRING);
	s = build("evil", 4, 1, 0, 9, 0, 0); run("string_len_one_past_dict", s, XL_STRING); /* 8 bytes padded, 9 declared */
	s = build("evil", 4, 1, 0, 0, 0, 0); m[13] = 12; run("key_without_value", s, XL_KEY); /* dict ends right after the key */
	s = build("darling.test.echo", 17, 1, 0, 0, 0, 0); m[10] ^= 1; run("bad_magic", s, XL_DICT_HEADER);
	static char big[XL_NAME_MAX + 8];
	memset(big, 'a', sizeof big);
	s = build(big, XL_NAME_MAX, 1, 0, 0, 0, 0); run("name_at_cap", s, XL_OK);
	s = build(big, XL_NAME_MAX + 1, 1, 0, 0, 0, 0); run("name_over_cap", s, XL_NAME_TOO_LONG);
	{ char pad[8] = "ab\0cd\0"; s = build(pad, 5, 1, 0, 0, 0, 0); run("embedded_nul", s, XL_NAME_NUL); }
	/* replies */
	unsigned char r[512];
	unsigned n = xl_reply_ok(r, sizeof r, 0x1103, 0x2203, 77);
	expect("reply_ok_size", n > 40 && n % 4 == 0 && n < 200, 1);
	expect("reply_ok_hdr", ((unsigned *)r)[0] == (0x80000000u | 18) && ((unsigned *)r)[1] == n && ((unsigned *)r)[2] == 0x1103 && ((int *)r)[5] == 0x20000000, 1);
	expect("reply_ok_port", ((unsigned *)r)[6] == 1 && ((unsigned *)r)[7] == 0x2203 && ((unsigned *)r)[9] == (19u << 16), 1);
	expect("reply_ok_too_small", xl_reply_ok(r, 40, 1, 2, 3), 0);
	n = xl_reply_error(r, sizeof r, 0x1103, 1102, 77);
	expect("reply_err_hdr", n > 24 && ((unsigned *)r)[0] == 18 && ((unsigned *)r)[2] == 0x1103 && ((unsigned *)r)[5] == 0x20000000, 1);
	return bad;
}
