/* SPDX-License-Identifier: GPL-3.0-only */
/* malformed lookup requests to our bootstrap port (run it behind miniserver). Each must be refused
 * with an error reply and the server must keep serving; "evil" in a log line means a parser check failed. */
#include "mach_raw.h"

static u32 m[20000];

/* sends one lookup-id message; ndesc null-port descriptors; the dict is {name: str}. Overrides: 0 = honest. */
static long send_case(u32 bs, const char *nm, u32 ndesc, u32 dict_len, u32 str_len, int no_nul, u32 size)
{
	u32 *p = m + 6, rp = (u32)T(N_REPLY_PORT), n = 0, *lenp;
	for (u32 i = 0; i < 64; i++) m[i] = 0;
	*p++ = ndesc;
	for (u32 i = 0; i < ndesc; i++) { *p++ = 0; *p++ = 0; *p++ = COPY_SEND << 16; }
	*p++ = 0x40585043; *p++ = 5; *p++ = 0xf000; lenp = p++; *p++ = 1;
	{ const char k[8] = { 'n', 'a', 'm', 'e', 0, 0, 0, 0 }; *p++ = *(const u32 *)k; *p++ = *(const u32 *)(k + 4); }
	*p++ = 0x9000;
	while (nm[n]) n++;
	n += no_nul ? 0 : 1;
	*p++ = str_len ? str_len : n;
	{ char *d = (char *)p; for (u32 i = 0; i < n; i++) d[i] = nm[i]; p += (n + 3) / 4; }
	*lenp = dict_len ? dict_len : (u32)((char *)p - (char *)(lenp + 1));
	hdr_t *h = (hdr_t *)m;
	h->bits = COMPLEX | BITS(COPY_SEND, MAKE_ONCE); h->remote = bs; h->local = rp; h->id = 0x400000cf;
	h->size = size ? size : (u32)((char *)p - (char *)m);
	long kr = mmsg(m, O_SEND | O_RCV | O_RCV_TIMEOUT, h->size, rp, sizeof m, 1000, ndesc);
	T(N_PORT_MOD_REFS, task_self(), rp, RECEIVE, -1);
	return kr;
}

int main(void)
{
	u32 bs = get_bootstrap();
	outn("warmup_kr", send_case(bs, "darling.test.echo", 1, 0, 0, 0, 0));       /* valid: primes the buffer with a real dict */
	outn("truncated_kr", send_case(bs, "evil", 1, 0, 0, 0, 28 + 12 + 8));       /* ends inside the dict header */
	outn("dict_len_huge_kr", send_case(bs, "evil", 1, 0x7ffffff0, 0, 0, 0));
	outn("many_descriptors_kr", send_case(bs, "evil", 5, 0, 0, 0, 0));
	outn("string_len_huge_kr", send_case(bs, "evil", 1, 0, 0x10000000, 0, 0));
	outn("no_nul_kr", send_case(bs, "evilevil", 1, 0, 0, 1, 0));
	outn("oversize_kr", send_case(bs, "evil", 1, 0, 0, 0, 70000));               /* larger than the server's buffer: dropped, no reply */
	hdr_t j = { BITS(COPY_SEND, 0), 24, bs, 0, 0, 0x7fff0002 };
	outn("junk_kr", mmsg(&j, O_SEND | O_SEND_TIMEOUT, 24, 0, 0, 1000, 0));      /* not on the echo port */
	outn("final_kr", send_case(bs, "darling.test.echo", 1, 0, 0, 0, 0));       /* the server still answers */
	sys(1, 0, 0, 0);
	return 0;
}
