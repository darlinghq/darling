/* SPDX-License-Identifier: GPL-3.0-only */
/* The guest of the m68k_bridge table test: calls the eleven functions through the stub, once with every argument a
 * different value (most with the top bit set) and once in the error mode of m68k_fake.c (first argument 0xbad0xxxx),
 * and prints what came back. Built like hostlib_guest.c, natively against the stand-in (the golden) and as a ppc guest. */
#include HG_ARCH_H

HG_IMPORT(int, m68kb_create, (unsigned, unsigned, unsigned, unsigned, unsigned, unsigned *));
HG_IMPORT(int, m68kb_set_time_zone, (unsigned, unsigned));
HG_IMPORT(int, m68kb_run, (unsigned, unsigned, unsigned, unsigned *));
HG_IMPORT(int, m68kb_destroy, (unsigned));
HG_IMPORT(int, m68kb_fault_address, (unsigned, unsigned *));
HG_IMPORT(int, m68kb_set_address_bits, (unsigned, unsigned, unsigned *));
HG_IMPORT(int, m68kb_set_stub, (unsigned, unsigned, unsigned, unsigned *));
HG_IMPORT(int, m68kb_trace_enabled, (unsigned, unsigned *));
HG_IMPORT(int, m68kb_trace_set_lowmem_map, (unsigned, unsigned, unsigned));
HG_IMPORT(int, m68kb_trace_set_traps, (unsigned, unsigned, unsigned));
HG_IMPORT(int, m68kb_clock_sync, (unsigned));

static char obuf[8192];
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
static void line(const char *tag, int rc, unsigned out)
{
	put(tag);
	put(" rc=");
	hex((unsigned)rc);
	put(" out=");
	hex(out);
	put("\n");
}

#ifdef HG_BRIDGE_CASES
/* Numbers of the bridge that no table answers: library 1's twelfth slot (it has eleven), and library 3's first (a library that
 * does not exist). Both are the bridge's HL_E_FAULT, and the provider is not called: the call count the stand-in answers to
 * m68kb_clock_sync(0x7e57c0de) goes up by that one call only. */
static void hg_bridge_cases_m68k(void)
{
	int c1 = TH(m68kb_clock_sync)(0x7e57c0deu);
	int f1 = (int)hg_sc3(0x4442100b, 1, 2, 3), f2 = (int)hg_sc3(0x44423000, 1, 2, 3), f3 = (int)hg_sc3(0x44421fff, 1, 2, 3);
	int c2 = TH(m68kb_clock_sync)(0x7e57c0deu);
	line("fault: past the eleven", f1, 0);
	line("fault: no such library", f2, 0);
	line("fault: end of library 1", f3, 0);
	line("the provider was not run", c2 == c1 + 1, 0);
}
#else
static void hg_bridge_cases_m68k(void) {}
#endif

int main(void)
{
	unsigned o;
	for (int bad = 0; bad < 2; bad++) {
		const unsigned h = bad ? 0xbad00000u : 0x80000000u; /* the first argument of every call but create's */
		const char *w = bad ? "error " : "";
#define OUT1(name, call) do { o = 0xdeadbeefu; int rc = (call); put(w); line(name, rc, o); } while (0)
#define PLAIN1(name, call) do { int rc = (call); put(w); line(name, rc, 0); } while (0)
		OUT1("create", TH(m68kb_create)(bad ? 0xbad00001u : 0x80000001u, 0x90000002u, 0xa0000003u, 0x40000004u, 0xffff8f80u, &o));
		PLAIN1("set_time_zone", TH(m68kb_set_time_zone)(h + 0x111u * 2, 0xfffe5f40u));
		OUT1("run", TH(m68kb_run)(h + 0x111u * 3, 0x00001000u, 0x000f4240u, &o));
		OUT1("fault_address", TH(m68kb_fault_address)(h + 0x111u * 4, &o));
		OUT1("set_address_bits", TH(m68kb_set_address_bits)(h + 0x111u * 5, 24, &o));
		OUT1("set_stub", TH(m68kb_set_stub)(h + 0x111u * 6, 0xc0000007u, 0x80000008u, &o));
		OUT1("trace_enabled", TH(m68kb_trace_enabled)(h + 0x111u * 9, &o));
		PLAIN1("trace_set_lowmem_map", TH(m68kb_trace_set_lowmem_map)(h + 0x111u * 10, 0xd000000au, 0x000000bbu));
		PLAIN1("trace_set_traps", TH(m68kb_trace_set_traps)(h + 0x111u * 11, 0xe000000cu, 0x000000ddu));
		PLAIN1("clock_sync", TH(m68kb_clock_sync)(h + 0x111u * 12));
		PLAIN1("destroy", TH(m68kb_destroy)(h + 0x111u * 13));
	}
	hg_bridge_cases_m68k();
	hg_write(1, obuf, on);
	return 0;
}
