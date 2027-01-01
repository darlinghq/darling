/* SPDX-License-Identifier: GPL-3.0-only */
/* The guest of hostlib_run.sh: calls the test provider's functions (trivial.h) and prints what came back. Built two ways
 * from this one file: natively, against libtrivial (the golden), and as a guest of an emulator, against that emulator's
 * stub of the same table; the two outputs must be equal. What the guest ABI adds (how a function is reached, write, exit,
 * the checks that only a bridge can answer) is in the header HG_ARCH_H names; a new guest arch is a new header, not an
 * edit here. The file is freestanding: no libc, no stdint.h. */
#include HG_ARCH_H

struct th_rec { int a; unsigned b; short c, d; unsigned char e[4]; };
typedef char th_rec_is_16_bytes[sizeof(struct th_rec) == 16 ? 1 : -1];
struct th_pl { unsigned n; unsigned off[3]; int row[3]; };
struct th_pt { int x, y, w, h; };

HG_IMPORT(int, th_add, (int, int, int *));
HG_IMPORT(int, th_sum, (const unsigned char *, unsigned, unsigned *));
HG_IMPORT(int, th_strlen, (const char *, unsigned *));
HG_IMPORT(int, th_fill, (struct th_rec *));
HG_IMPORT(int, th_scale, (struct th_rec *, int));
HG_IMPORT(int, th_open, (int, unsigned *));
HG_IMPORT(int, th_close, (unsigned));
HG_IMPORT(int, th_ring_write, (unsigned, const unsigned char *, unsigned, unsigned *));
HG_IMPORT(int, th_ring_read, (unsigned, unsigned char *, unsigned, unsigned *));
HG_IMPORT(int, th_planes, (struct th_pl *));
HG_IMPORT(int, th_mix, (int, int, int, int, int, int, int, int *));
HG_IMPORT(int, th_rects, (const struct th_pt *, unsigned, unsigned *));

/* One write at the end, so the number of system calls a run makes is known: the traps, this write and the exit. */
static char obuf[4096];
static unsigned on;

static void put(const char *s)
{
	while (*s && on < sizeof obuf) obuf[on++] = *s++;
}

static void hex(unsigned v)
{
	char b[9];
	for (int i = 7; i >= 0; i--, v >>= 4) b[i] = "0123456789abcdef"[v & 15];
	b[8] = 0;
	put(b);
}

static void line(const char *tag, int rc, unsigned a, unsigned b)
{
	put(tag);
	put(" rc=");
	hex((unsigned)rc);
	put(" ");
	hex(a);
	put(" ");
	hex(b);
	put("\n");
}

static void rec(const char *tag, int rc, const struct th_rec *r)
{
	put(tag);
	put(" rc=");
	hex((unsigned)rc);
	put(" a=");
	hex((unsigned)r->a);
	put(" b=");
	hex(r->b);
	put(" c=");
	hex((unsigned)(unsigned short)r->c);
	put(" d=");
	hex((unsigned)(unsigned short)r->d);
	put(" e=");
	hex((unsigned)r->e[0] << 24 | (unsigned)r->e[1] << 16 | (unsigned)r->e[2] << 8 | r->e[3]);
	put("\n");
}

/* Cases both sides can make: the provider's answer must be the same natively and through the bridge. */
static void common(void)
{
	int sum = -1;
	int rc = TH(th_add)(2, 3, &sum);
	line("add", rc, (unsigned)sum, 0);
	rc = TH(th_add)(-1, 0x7fffffff, &sum);
	line("add wrap", rc, (unsigned)sum, 0);

	unsigned char buf[100];
	for (int i = 0; i < 100; i++) buf[i] = (unsigned char)(i * 7 + 1);
	unsigned out = 0xdeadbeef;
	rc = TH(th_sum)(buf, 100, &out);
	line("sum", rc, out, 0);
	out = 0xdeadbeef;
	rc = TH(th_sum)(buf, 0, &out);
	line("sum empty", rc, out, 0);
	out = 0xdeadbeef;
	rc = TH(th_sum)(0, 0, &out);
	line("sum null, length 0", rc, out, 0);
	out = 0xdeadbeef;
	rc = TH(th_sum)(0, 4, &out); /* NULL with a count is the provider's to refuse */
	line("sum null, length 4", rc, out, 0);

	out = 0xdeadbeef;
	rc = TH(th_strlen)("hello, bridge", &out);
	line("strlen", rc, out, 0);

	struct th_rec r = { 0x11111111, 0x22222222, 0x3333, 0x4444, { 1, 2, 3, 4 } };
	rc = TH(th_fill)(&r);
	rec("fill", rc, &r);
	rc = TH(th_scale)(&r, 3);
	rec("scale 3", rc, &r);
	rc = TH(th_scale)(&r, -2);
	rec("scale -2", rc, &r);

	unsigned h = 0, done = 0xdeadbeef;
	rc = TH(th_open)(7, &h);
	line("open", rc, h, 0);
	static const unsigned char msg[5] = { 'a', 'b', 'c', 'd', 'e' };
	rc = TH(th_ring_write)(h, msg, 5, &done); /* four arguments: the fourth is r6 on ppc, r10 on x86_64 */
	line("ring write", rc, done, 0);
	unsigned char back[8] = { 0 };
	done = 0xdeadbeef;
	rc = TH(th_ring_read)(h, back, 8, &done);
	line("ring read", rc, done, (unsigned)back[0] << 24 | (unsigned)back[1] << 16 | (unsigned)back[2] << 8 | back[3]);
	rc = TH(th_close)(h);
	line("close", rc, 0, 0);
	rc = TH(th_close)(h); /* a stale handle is refused by the provider */
	line("close again", rc, 0, 0);
	done = 0xdeadbeef;
	rc = TH(th_ring_write)(h, msg, 5, &done);
	line("write on a closed handle", rc, 0, 0);

	/* a struct of arrays of integers, in and out, at an address that is not a multiple of four */
	static unsigned char raw[40];
	struct th_pl *pl = (struct th_pl *)(raw + 2);
	pl->n = 3;
	for (int i = 0; i < 3; i++) { pl->off[i] = 0x01020300u + (unsigned)i; pl->row[i] = -100 - i; }
	rc = TH(th_planes)(pl);
	line("planes", rc, pl->n << 24 ^ pl->off[0] ^ pl->off[1] * 3 ^ pl->off[2] * 5, (unsigned)(pl->row[0] + pl->row[1] * 7 + pl->row[2] * 13));
	/* an array of structs: the limit of 16 and a count that would wrap */
	struct th_pt pt[17];
	for (int i = 0; i < 17; i++) { pt[i].x = i; pt[i].y = -i; pt[i].w = 0x1000 * i; pt[i].h = 7; }
	out = 0xdeadbeef;
	rc = TH(th_rects)(pt, 16, &out);
	line("rects 16", rc, out, 0);
	/* eight arguments, each with its own weight (r3 to r10 for ppc, stack words for i386): a lost or misplaced one changes both */
	rc = TH(th_mix)(1, 22, 333, 4444, 55555, 666666, 7777777, (int *)&out);
	line("mix", rc, out, 0);
}

#ifdef HG_BRIDGE_CASES
/* what a bridge call must leave alone (hg_regs_raw): r13 to r31, every field of CR, CTR, XER, LR; r3 holds the result */
static void hg_regs_cases(void)
{
	int out = 0;
	unsigned in[34], o[34], d = 0;
	for (int i = 0; i < 34; i++) { in[i] = 0xa5000000u + (unsigned)i * 0x10101u; o[i] = 0; }
	in[0] = HG_BASE; in[3] = (unsigned)-5; in[4] = (unsigned)-6; in[5] = (unsigned)&out;
	hg_regs_raw(in, o);
	line("regs: result and out", o[3], (unsigned)out, 0);
	line("regs: cr", o[0], 0, 0);
	line("regs: ctr xer lr", o[1], o[32], o[33]);
	line("regs: r13", o[13] ^ in[13], 0, 0);
	for (int i = 2; i < 32; i++) if (i != 3 && i != 13) d |= o[i] ^ in[i];
	line("regs: the others", d, 0, 0);
}

#define FAR_UNMAPPED ((void *)0x50000000u) /* inside the mmap arena, nothing mapped there */
static void hg_bridge_cases(void)
{
	unsigned out = 0xdeadbeef;
	int sum = 0x1234, rc;
	static const unsigned char ok[16] = { 1 };
	static struct th_pt pt[17]; /* static: a freestanding guest has no memset for an initializer */

	rc = TH(th_rects)(pt, 17, &out); /* the marshaller takes 16 structs at most: the provider does not run */
	line("rects 17", rc, out, 0);

	rc = TH(th_sum)(FAR_UNMAPPED, 16, &out);
	line("fault: unmapped buffer", rc, out, 0);
	rc = TH(th_sum)((const unsigned char *)0xfffffff8u, 16, &out); /* crosses the end of the 4 GiB window */
	line("fault: window edge", rc, out, 0);
	rc = TH(th_sum)(ok, 0x7fffffffu, &out); /* a mapped start, far more than is mapped */
	line("fault: over-length", rc, out, 0);
	rc = TH(th_sum)((const unsigned char *)0xeffffff0u, 0x20, &out); /* the top of the stack: half mapped, half not */
	line("fault: partly mapped", rc, out, 0);
	rc = TH(th_sum)((const unsigned char *)0x6000u, 0xfffffff0u, &out); /* mapped start; the end is past 32 bits */
	line("fault: end past 32 bits", rc, out, 0);
	rc = TH(th_add)(1, 2, (int *)FAR_UNMAPPED);
	line("fault: unmapped out pointer", rc, 0, 0);
	/* a page that may be read but not written is not a place for an output, also when the output starts in a writable one */
	unsigned char *pg = (unsigned char *)hg_sc6(197, 0, 0x2000, 3, 0x1002, -1, 0); /* mmap: two pages, read and write */
	hg_sc3(74, (long)(pg + 0x1000), 0x1000, 1); /* mprotect: the second one read only */
	rc = TH(th_add)(1, 2, (int *)(pg + 0x1000));
	line("fault: read-only output", rc, *(volatile unsigned *)(pg + 0x1000), 0);
	rc = TH(th_add)(1, 2, (int *)(pg + 0xffe)); /* the first two bytes in the writable page, the last two in the read-only one */
	line("fault: output across a read-only page", rc, *(volatile unsigned *)(pg + 0xffc), 0);
	rc = (int)hg_sc3(HG_BASE + HG_NFUNC, 1, 2, 3); /* the first number after the table's last function */
	line("fault: slot past the table", rc, 0, 0);
	rc = (int)hg_sc3(HG_BASE + HG_SPAN - 1, 1, 2, 3); /* the last number of the table's range */
	line("fault: last slot of the range", rc, 0, 0);
	hg_regs_cases();
	rc = TH(th_add)(1, 2, &sum);
	line("after the faults", rc, (unsigned)sum, 0);
	hg_so_kept((void *)TH(th_add));
}
#else
static void hg_bridge_cases(void) {}
#endif

int main(void)
{
	common();
	hg_bridge_cases();
	hg_write(1, obuf, on);
	return 0;
}
