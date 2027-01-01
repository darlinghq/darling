/* SPDX-License-Identifier: GPL-3.0-only */
/* Host-only test of guest_mach.{h,c}: fixed byte images for x86_64, i386 and PPC in both directions, then random messages. */
#include "guest_mach.h"
#include <mach/mach_vm.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc/malloc.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } } while (0)

#define LE32(v) (uint8_t)(v), (uint8_t)((v) >> 8), (uint8_t)((v) >> 16), (uint8_t)((v) >> 24)
#define BE32(v) (uint8_t)((v) >> 24), (uint8_t)((v) >> 16), (uint8_t)((v) >> 8), (uint8_t)(v)
#define BODY 0xde, 0xad, 0xbe, 0xef, 1, 2, 3, 4

/* ---- fixed images, written by hand from the SDK's mach_msg_*32_t and *64_t layouts ----
 * header bits 0x80001113: complex, remote COPY_SEND (19), local MOVE_SEND (17). Two descriptors: a port (name 0x1103,
 * MOVE_SEND) and a guarded port (context, name 0x2203, flags 3, MOVE_SEND), then 8 body bytes. */
static const uint8_t host64[] = { /* the host layout, and the x86_64 guest's */
	LE32(0x80001113), LE32(64), LE32(0xa03), LE32(0xb03), LE32(0), LE32(0x01020304), LE32(2),
	LE32(0x1103), LE32(0), 0, 0, 0x11, 0,
	0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, 3, 0, 0x11, 4, LE32(0x2203), BODY };
static const uint8_t host32[] = { /* the host layout of a message a 32-bit guest sent: context zero-extended */
	LE32(0x80001113), LE32(64), LE32(0xa03), LE32(0xb03), LE32(0), LE32(0x01020304), LE32(2),
	LE32(0x1103), LE32(0), 0, 0, 0x11, 0,
	0x44, 0x33, 0x22, 0x11, 0, 0, 0, 0, 3, 0, 0x11, 4, LE32(0x2203), BODY };
static const uint8_t i386msg[] = {
	LE32(0x80001113), LE32(60), LE32(0xa03), LE32(0xb03), LE32(0), LE32(0x01020304), LE32(2),
	LE32(0x1103), LE32(0), 0, 0, 0x11, 0,
	0x44, 0x33, 0x22, 0x11, LE32(0x2203), 3, 0, 0x11, 4, BODY };
static const uint8_t ppcmsg[] = {
	BE32(0x80001113), BE32(60), BE32(0xa03), BE32(0xb03), BE32(0), BE32(0x01020304), BE32(2),
	BE32(0x1103), BE32(0), 0, 0, 0x11, 0,
	0x11, 0x22, 0x33, 0x44, BE32(0x2203), 0, 3, 0x11, 4, BODY };

/* the AV trailer (type 7): the host's is 68 bytes with an 8-byte context, a 32-bit guest's is 64 with a 4-byte one */
#define AUDIT(F) F(1), F(2), F(3), F(4), F(5), F(6), F(7), F(8)
#define L(v) LE32(v)
#define B(v) BE32(v)
static const uint8_t trl_host[] = { L(0), L(68), L(5), L(0x1f5), L(0x14), AUDIT(L),
	0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, L(0x0a0b0c0d), L(0x0e0f1011) };
static const uint8_t trl_i386[] = { L(0), L(64), L(5), L(0x1f5), L(0x14), AUDIT(L), 0x88, 0x77, 0x66, 0x55, L(0x0a0b0c0d), L(0x0e0f1011) };
static const uint8_t trl_ppc[] = { B(0), B(64), B(5), B(0x1f5), B(0x14), AUDIT(B), 0x55, 0x66, 0x77, 0x88, B(0x0a0b0c0d), B(0x0e0f1011) };

struct abi_case {
	const char *name;
	enum guest_mach_abi abi;
	const uint8_t *guest, *host_of_guest, *host_recv, *trl;
	uint32_t gsize, hsize, trlsize;
	bool be;
};
static const struct abi_case cases[] = {
	{ "x86_64", GM_ABI_X86_64, host64, host64, host64, trl_host, sizeof host64, sizeof host64, sizeof trl_host, false },
	{ "i386", GM_ABI_I386, i386msg, host32, host32, trl_i386, sizeof i386msg, sizeof host32, sizeof trl_i386, false },
	{ "ppc", GM_ABI_PPC, ppcmsg, host32, host32, trl_ppc, sizeof ppcmsg, sizeof host32, sizeof trl_ppc, true },
};

/* ---- a fake host context: a window of guest memory with a hole, a map that hands out regions, a log of unmaps ---- */
enum { WIN = 0x100000, HOLE_LO = 0x40000, HOLE_HI = 0x48000, SLOT_LO = 0x80000, SLOT_HI = 0x84000, MAP_LO = 0x10000, MAP_HI = 0x30000 };
static uint8_t *win;
static uint64_t win_size = WIN;
static void *guard;
static int pins, pin_calls, pins_r, pins_w, bad_unpin;
static struct { uint64_t g, len; } live[4096];
static int nlive;
static uint64_t pinlog[16];
static int npinlog;
static uint64_t deny_lo, deny_hi; /* a range pin refuses, to make the guest's own array "gone" */
static uint64_t map_next = MAP_LO, map_limit = MAP_HI;
static struct { uint64_t a, l; } unmapped[64];
static int nunmapped;
static struct { uint64_t a, l; } asked[64];
static int nasked;
static bool f_can_unmap(void *arg, uint64_t g, uint64_t len)
{
	(void)arg;
	asked[nasked].a = g; asked[nasked++].l = len;
	return g + len <= SLOT_LO || g >= SLOT_HI; /* the guest may not lose the commpage slot */
}

static void *f_pin(void *arg, uint64_t g, uint64_t len, bool w)
{
	(void)arg; (void)w;
	pin_calls++;
	if (npinlog < 16) pinlog[npinlog++] = len;
	if (w) pins_w++; else pins_r++;
	uint8_t *alias = g >= 0xfffff000u && g + len <= 0x100000000ull ? win + 0x90000 + (g - 0xfffff000u)
	    : g >= 0x100000000ull && g + len <= 0x100001000ull ? win + 0x91000 + (g - 0x100000000ull) : NULL; /* the page below 4 GiB, and the one above */
	if (alias) { pins++; live[nlive].g = g; live[nlive++].len = len; return alias; }
	if (g < deny_hi && g + len > deny_lo) return NULL;
	if (g < 0x1000 || g > win_size || len > win_size - g || (g < HOLE_HI && g + len > HOLE_LO)) return NULL;
	pins++;
	live[nlive].g = g; live[nlive++].len = len;
	return win + g;
}
static void f_unpin(void *arg, uint64_t g, uint64_t len)
{
	(void)arg;
	int i = nlive;
	while (i-- > 0 && !(live[i].g == g && live[i].len == len)) {}
	if (i < 0) bad_unpin++; /* an unpin that matches no pin, or a wrong length */
	else live[i] = live[--nlive];
	pins--;
}
static int f_map(void *arg, uint64_t len, uint64_t *g)
{
	(void)arg;
	len = (len + 0xfff) & ~0xfffull;
	if (map_next < HOLE_HI && map_next + len > HOLE_LO) map_next = HOLE_HI;
	if (map_next + len > map_limit) return 12;
	*g = map_next;
	map_next += len;
	if (*g + len <= WIN) memset(win + *g, 0, len);
	return 0;
}
static int f_unmap(void *arg, uint64_t g, uint64_t len) { (void)arg; unmapped[nunmapped].a = g; unmapped[nunmapped++].l = len; return 0; }

static struct guest_mach mk(enum guest_mach_abi abi)
{
	struct guest_mach gm = { .abi = abi, .ops = { .pin = f_pin, .unpin = f_unpin, .map = f_map, .unmap = f_unmap, .can_unmap = f_can_unmap, .guard = guard } };
	return gm;
}

static void reset_ctx(void) { memset(win, 0, WIN); pins = nunmapped = nasked = pin_calls = pins_r = pins_w = nlive = npinlog = 0; deny_lo = deny_hi = 0; map_next = MAP_LO; map_limit = MAP_HI; }

static void put32(uint8_t *p, uint32_t v, bool be) { for (int i = 0; i < 4; i++) p[be ? 3 - i : i] = (uint8_t)(v >> (8 * i)); }

static void put_n(uint8_t *p, uint64_t v, int width, bool be) { for (int i = 0; i < width; i++) p[be ? width - 1 - i : i] = (uint8_t)(v >> (8 * i)); }

static void fixed_inline(void)
{
	for (unsigned c = 0; c < 3; c++) {
		const struct abi_case *k = &cases[c];
		struct guest_mach gm = mk(k->abi);
		/* guest to host */
		uint8_t h[256]; uint32_t hs = 0; struct guest_mach_send st;
		kern_return_t kr = guest_mach_send_prepare(&gm, k->guest, k->gsize, h, sizeof h, &hs, &st);
		CHECK(kr == MACH_MSG_SUCCESS && hs == k->hsize && !memcmp(h, k->host_of_guest, k->hsize), "%s to host kr=%#x size %u", k->name, kr, hs);
		/* host to guest, every trailer size the kernel produces */
		static const uint32_t tsz[] = { 8, 12, 20, 52, 60, 68 };
		for (unsigned t = 0; t < 6; t++) {
			uint8_t hb[256], gb[256], want[256];
			memcpy(hb, k->host_recv, k->hsize);
			memcpy(hb + k->hsize, trl_host, tsz[t]);
			put32(hb + k->hsize + 4, tsz[t], false);
			uint32_t gt = 0;
			kr = guest_mach_recv_convert(&gm, hb, k->hsize + tsz[t], gb, sizeof gb, &gt);
			/* the expected trailer: the 68-byte image cut where the kernel cuts, context narrowed for 32 bits */
			uint32_t wt = k->abi == GM_ABI_X86_64 || tsz[t] < 60 ? tsz[t] : tsz[t] - 4;
			memcpy(want, k->guest, k->gsize);
			memcpy(want + k->gsize, k->trl, wt);
			put32(want + k->gsize + 4, wt, k->be);
			CHECK(kr == MACH_MSG_SUCCESS && gt == k->gsize + wt && !memcmp(gb, want, gt), "%s from host trailer %u kr=%#x total %u", k->name, tsz[t], kr, gt);
		}
	}
}

/* Runs fn in a child: a row that can crash the module reports a FAIL line instead of killing the test. */
static bool child_ok(bool (*fn)(void))
{
	fflush(stdout);
	pid_t pid = fork();
	if (pid == 0) _exit(fn() ? 0 : 1);
	int s = 0;
	return pid > 0 && waitpid(pid, &s, 0) == pid && WIFEXITED(s) && WEXITSTATUS(s) == 0;
}

/* i386 message of 0xfffffffc bytes, 64 guarded ports: the tail length plus the host's offset wraps 32 bits */
static bool huge_i386(void)
{
	struct guest_mach gm = mk(GM_ABI_I386);
	uint8_t g[28 + 64 * 12] = { 0 }, h[4096]; uint32_t n; struct guest_mach_send st;
	put_n(g, MACH_MSGH_BITS_COMPLEX, 4, false); put_n(g + 24, 64, 4, false);
	for (int i = 0; i < 64; i++) g[28 + 12 * i + 11] = MACH_MSG_GUARDED_PORT_DESCRIPTOR;
	return guest_mach_send_prepare(&gm, g, 0xfffffffcu, h, sizeof h, &n, &st) == MACH_SEND_TOO_LARGE;
}

static void sizes_and_errors(void)
{
	CHECK(child_ok(huge_i386), "a 4 GiB i386 message is refused before its tail is copied");
	struct guest_mach gm = mk(GM_ABI_I386);
	uint8_t h[256], g[256]; uint32_t n = 0; struct guest_mach_send st;
	CHECK(guest_mach_send_prepare(&gm, i386msg, 20, h, sizeof h, &n, &st) == MACH_SEND_MSG_TOO_SMALL, "short header");
	CHECK(guest_mach_send_prepare(&gm, i386msg, 58, h, sizeof h, &n, &st) == MACH_SEND_MSG_TOO_SMALL, "unaligned size");
	CHECK(guest_mach_send_prepare(&gm, i386msg, 40, h, sizeof h, &n, &st) == MACH_SEND_MSG_TOO_SMALL, "descriptor cut off");
	CHECK(guest_mach_send_prepare(&gm, i386msg, sizeof i386msg, h, 62, &n, &st) == MACH_SEND_TOO_LARGE, "host buffer too small");
	memcpy(g, i386msg, sizeof i386msg); g[28 + 11] = 7;
	CHECK(guest_mach_send_prepare(&gm, g, sizeof i386msg, h, sizeof h, &n, &st) == MACH_SEND_INVALID_TYPE, "unknown descriptor type");
	memcpy(g, i386msg, sizeof i386msg); g[24] = 0xff;
	CHECK(guest_mach_send_prepare(&gm, g, sizeof i386msg, h, sizeof h, &n, &st) == MACH_SEND_MSG_TOO_SMALL, "descriptor count beyond the message");
	memcpy(h, host32, sizeof host32); memcpy(h + sizeof host32, trl_host, 68); put32(h + sizeof host32 + 4, 68, false);
	uint32_t gt = 0;
	CHECK(guest_mach_recv_convert(&gm, h, sizeof host32 + 68, g, 100, &gt) == MACH_RCV_TOO_LARGE && gt == 60 + 64, "guest buffer too small: %u", gt);
	put32(h + sizeof host32 + 4, 40, false);
	CHECK(guest_mach_recv_convert(&gm, h, sizeof host32 + 68, g, sizeof g, &gt) == MACH_RCV_INVALID_DATA, "trailer size the kernel never sends");
}

/* ---- out-of-line memory and port arrays ---- */
#define HDR_C(sz) LE32(0x80001113), LE32(sz), LE32(0xa03), LE32(0xb03), LE32(0), LE32(0x01020304), LE32(2)
/* an OOL memory descriptor (0x30 bytes at 0x2000, deallocate, virtual copy) and a port array (3 names at 0x3000, MOVE_SEND) */
static const uint8_t ool_x86[] = { HDR_C(60), 0, 0x20, 0, 0, 0, 0, 0, 0, 1, 1, 0, 1, LE32(0x30), 0, 0x30, 0, 0, 0, 0, 0, 0, 0, 1, 0x11, 2, LE32(3) };
static const uint8_t ool_i386[] = { HDR_C(52), LE32(0x2000), LE32(0x30), 1, 1, 0, 1, LE32(0x3000), LE32(3), 0, 1, 0x11, 2 };
static const uint8_t ool_ppc[] = { BE32(0x80001113), BE32(52), BE32(0xa03), BE32(0xb03), BE32(0), BE32(0x01020304), BE32(2),
	BE32(0x2000), BE32(0x30), 1, 1, 0, 1, BE32(0x3000), BE32(3), 0, 1, 0x11, 2 };
/* the host's view of it: deallocate cleared, 16-byte descriptors, addresses filled in by the test */
static const uint8_t ool_host[] = { HDR_C(60), 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, LE32(0x30), 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0x11, 2, LE32(3) };
static const struct { const uint8_t *img; uint32_t size; uint32_t at2; } ool_cases[] = { { ool_x86, sizeof ool_x86, 44 }, { ool_i386, sizeof ool_i386, 40 }, { ool_ppc, sizeof ool_ppc, 40 } };
static const uint32_t names[3] = { 0x1103, 0x2203, 0x3303 };

static uint64_t get_n(const uint8_t *p, int width, bool be) { uint64_t v = 0; for (int i = 0; i < width; i++) v |= (uint64_t)p[be ? width - 1 - i : i] << (8 * i); return v; }
/* Regions made by host_region carry a marker after their data, so a freed region whose address was reused (seen under
 * Rosetta, whose translator allocates too) is not mistaken for a live one. */
static struct { uint64_t a, at; } marked[4096];
static unsigned nmarked;
static bool unreadable(uint64_t a) { char c; vm_size_t n; return vm_read_overwrite(mach_task_self(), (vm_address_t)a, 1, (vm_address_t)&c, &n) != KERN_SUCCESS; }
static bool gone(uint64_t a)
{
	vm_size_t n; uint64_t v = 0;
	if (unreadable(a)) return true;
	for (unsigned i = nmarked, j = 0; i-- > 0 && j < 512; j++)
		if (marked[i % 4096].a == a) return vm_read_overwrite(mach_task_self(), (vm_address_t)marked[i % 4096].at, 8, (vm_address_t)&v, &n) != KERN_SUCCESS || v != a;
	return false;
}
static uint8_t *host_region(uint32_t len, int seed, bool ports)
{
	mach_vm_address_t a = 0;
	if (mach_vm_allocate(mach_task_self(), &a, len, VM_FLAGS_ANYWHERE)) { puts("FAIL: host allocation"); exit(2); }
	for (uint32_t i = 0; i < len; i++) ((uint8_t *)a)[i] = (uint8_t)(i * 7 + seed);
	if (ports) for (int i = 0; i < 3; i++) put_n((uint8_t *)a + 4 * i, names[i], 4, false);
	memcpy((uint8_t *)a + len, &a, 8);
	marked[nmarked % 4096].a = a; marked[nmarked++ % 4096].at = a + len;
	return (uint8_t *)a;
}

static void fixed_ool(void)
{
	for (unsigned c = 0; c < 3; c++) {
		const struct abi_case *k = &cases[c];
		struct guest_mach gm = mk(k->abi);
		const uint32_t size = ool_cases[c].size, at2 = ool_cases[c].at2;
		const bool wide = k->abi == GM_ABI_X86_64;
		reset_ctx();
		for (int i = 0; i < 0x30; i++) win[0x2000 + i] = (uint8_t)(i * 7 + 1);
		for (int i = 0; i < 3; i++) put_n(win + 0x3000 + 4 * i, names[i], 4, k->be);
		uint8_t h[256], want[256], g[256]; uint32_t hs = 0; struct guest_mach_send st;
		kern_return_t kr = guest_mach_send_prepare(&gm, ool_cases[c].img, size, h, sizeof h, &hs, &st);
		uint64_t a1 = get_n(h + 28, 8, false), a2 = get_n(h + 44, 8, false);
		memcpy(want, ool_host, sizeof ool_host); put_n(want + 28, a1, 8, false); put_n(want + 44, a2, 8, false);
		CHECK(kr == MACH_MSG_SUCCESS && hs == sizeof ool_host && !memcmp(h, want, hs), "%s ool to host kr=%#x", k->name, kr);
		CHECK(pins_w == 0 && npinlog == 2 && pinlog[0] == 0x30 && pinlog[1] == 12, "%s: a send reads 0x30 and 12 bytes of the guest, never writes (%d writes, %d pins)", k->name, pins_w, npinlog);
		CHECK(a1 == (uint64_t)(uintptr_t)win + 0x2000 && pins == (k->be ? 1 : 2), "%s ool address and pins %d", k->name, pins);
		CHECK(k->be || a2 == (uint64_t)(uintptr_t)win + 0x3000, "%s ports array is sent from the window", k->name);
		for (int i = 0; i < 3; i++) CHECK(get_n((uint8_t *)(uintptr_t)a2 + 4 * i, 4, false) == names[i], "%s name %d reaches the kernel little endian", k->name, i);
		kr = guest_mach_send_finish(&gm, &st, MACH_MSG_SUCCESS, NULL, NULL);
		CHECK(kr == MACH_MSG_SUCCESS && pins == 0 && nunmapped == 1 && unmapped[0].a == 0x2000 && unmapped[0].l == 0x1000, "%s finish: pins %d unmaps %d", k->name, pins, nunmapped);
		/* host to guest: the kernel's copies arrive as fresh regions; the guest gets its own, the host's are freed */
		reset_ctx();
		uint8_t *r1 = host_region(0x30, 1, false), *r2 = host_region(0x30, 0, true);
		memcpy(h, ool_host, sizeof ool_host); put_n(h + 28, (uintptr_t)r1, 8, false); put_n(h + 44, (uintptr_t)r2, 8, false);
		h[36] = 1; h[37] = 0; put_n(h + 60, 0, 4, false); put_n(h + 64, 8, 4, false);
		memcpy(want, ool_cases[c].img, size);
		put_n(want + 28, MAP_LO, wide ? 8 : 4, k->be); put_n(want + at2, MAP_LO + 0x1000, wide ? 8 : 4, k->be);
		want[37] = 0; /* the host's flags pass through: deallocate set, copy clear */
		put_n(want + size, 0, 4, k->be); put_n(want + size + 4, 8, 4, k->be);
		uint32_t gt = 0;
		kr = guest_mach_recv_convert(&gm, h, 68, g, sizeof g, &gt);
		CHECK(kr == MACH_MSG_SUCCESS && gt == size + 8 && !memcmp(g, want, gt), "%s ool from host kr=%#x", k->name, kr);
		CHECK(pins_r == 2 - 2 && pins_w == 2, "%s: a receive only writes the guest (%d reads, %d writes)", k->name, pins_r, pins_w);
		int bad = 0;
		for (int i = 0; i < 0x30; i++) bad += win[MAP_LO + i] != (uint8_t)(i * 7 + 1);
		for (int i = 0; i < 3; i++) bad += get_n(win + MAP_LO + 0x1000 + 4 * i, 4, k->be) != names[i];
		CHECK(!bad && gone((uintptr_t)r1) && gone((uintptr_t)r2) && pins == 0, "%s received contents %d, host copies freed, pins %d", k->name, bad, pins);
		/* too small: nothing is consumed */
		reset_ctx();
		r1 = host_region(0x30, 1, false); r2 = host_region(0x30, 0, true);
		put_n(h + 28, (uintptr_t)r1, 8, false); put_n(h + 44, (uintptr_t)r2, 8, false);
		CHECK(guest_mach_recv_convert(&gm, h, 68, g, size, &gt) == MACH_RCV_TOO_LARGE && gt == size + 8 && !gone((uintptr_t)r1) && map_next == MAP_LO, "%s too small leaves the message alone", k->name);
		/* window full: the first region is given back, both host regions and the rights are destroyed */
		map_limit = MAP_LO + 0x1000;
		kr = guest_mach_recv_convert(&gm, h, 68, g, sizeof g, &gt);
		CHECK(kr == (MACH_RCV_BODY_ERROR | MACH_MSG_VM_SPACE) && nunmapped == 1 && unmapped[0].a == MAP_LO && unmapped[0].l == 0x1000 && gone((uintptr_t)r1) && gone((uintptr_t)r2) && pins == 0,
		    "%s window full kr=%#x unmaps %d %#llx %#llx gone %d %d pins %d", k->name, kr, nunmapped, unmapped[0].a, unmapped[0].l, gone((uintptr_t)r1), gone((uintptr_t)r2), pins);
	}
}

static void ool_edges(void)
{
	uint8_t h[256], m[64]; uint32_t hs; struct guest_mach_send st;
	struct guest_mach gm = mk(GM_ABI_I386);
	/* empty range: any address, nothing pinned, the kernel sees address 0 */
	reset_ctx();
	memcpy(m, ool_i386, sizeof ool_i386); put_n(m + 28, 0xdead0000u, 4, false); put_n(m + 32, 0, 4, false);
	CHECK(guest_mach_send_prepare(&gm, m, sizeof ool_i386, h, sizeof h, &hs, &st) == MACH_MSG_SUCCESS && get_n(h + 28, 8, false) == 0 && pins == 1, "empty range");
	guest_mach_send_finish(&gm, &st, MACH_MSG_SUCCESS, NULL, NULL);
	/* a range in the hole: sent from the guard so the kernel fails the send and consumes the rights */
	reset_ctx();
	memcpy(m, ool_i386, sizeof ool_i386); put_n(m + 28, HOLE_LO + 8, 4, false);
	CHECK(guest_mach_send_prepare(&gm, m, sizeof ool_i386, h, sizeof h, &hs, &st) == MACH_MSG_SUCCESS && get_n(h + 28, 8, false) == (uintptr_t)guard && pins == 1, "unreadable range goes to the guard");
	guest_mach_send_finish(&gm, &st, MACH_SEND_INVALID_MEMORY, NULL, NULL);
	CHECK(pins == 0 && nunmapped == 0, "nothing unmapped after a refused send");
	/* PPC: a port array too long for the kernel is not copied; it reaches the kernel as it is and is refused there */
	gm = mk(GM_ABI_PPC);
	memcpy(m, ool_ppc, sizeof ool_ppc); put_n(m + 44, 0x10000 / 4, 4, true); /* names */
	CHECK(guest_mach_send_prepare(&gm, m, sizeof ool_ppc, h, sizeof h, &hs, &st) == MACH_MSG_SUCCESS && get_n(h + 44, 8, false) == (uintptr_t)guard, "long port array");
	guest_mach_send_finish(&gm, &st, MACH_SEND_TOO_LARGE, NULL, NULL);
	/* an OOL descriptor cut off */
	CHECK(guest_mach_send_prepare(&gm, ool_ppc, 44, h, sizeof h, &hs, &st) == MACH_SEND_MSG_TOO_SMALL && pins == 0, "cut-off OOL descriptor");
}

/* ---- random messages: a model, written out independently as a guest image and as a host image ---- */
static uint64_t rng = 0x9e3779b97f4a7c15ull;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return (uint32_t)(rng >> 16); }

enum { MAXD = 256 };
struct model {
	uint32_t bits, rp, lp, vp, id, nd, blen;
	struct { int kind; /* 0 port, 1 guarded port, 2 OOL memory, 3 OOL ports */ uint32_t name, disp, flags, size; uint64_t ctx, addr; uint8_t dealloc, copy; } d[MAXD];
	uint8_t body[64];
};

/* Writes the model; ha (host modes) replaces the OOL addresses, clear drops deallocate; off gets each descriptor's offset. */
static uint32_t render(const struct model *m, uint8_t *o, bool wide, bool be, const uint64_t *ha, bool clear, uint32_t *off)
{
	uint32_t hdr[6] = { m->bits, 0, m->rp, m->lp, m->vp, m->id }, at = 24;
	for (int i = 0; i < 6; i++) put_n(o + 4 * i, hdr[i], 4, be);
	if (m->bits & MACH_MSGH_BITS_COMPLEX) {
		put_n(o + at, m->nd, 4, be); at += 4;
		for (uint32_t i = 0; i < m->nd; i++) {
			uint8_t *p = o + at; memset(p, 0, 16); off[i] = at;
			typeof(m->d[0]) d = m->d[i];
			if (d.kind == 0) { put_n(p, d.name, 4, be); p[10] = (uint8_t)d.disp; p[11] = 0; at += 12; }
			else if (d.kind == 1 && wide) { put_n(p, d.ctx, 8, be); put_n(p + 8, d.flags, 2, be); p[10] = (uint8_t)d.disp; p[11] = 4; put_n(p + 12, d.name, 4, be); at += 16; }
			else if (d.kind == 1) { put_n(p, d.ctx, 4, be); put_n(p + 4, d.name, 4, be); put_n(p + 8, d.flags, 2, be); p[10] = (uint8_t)d.disp; p[11] = 4; at += 12; }
			else {
				put_n(p, ha ? ha[i] : d.addr, wide ? 8 : 4, be); put_n(p + (wide ? 12 : 4), d.size, 4, be);
				p[8] = clear ? 0 : d.dealloc; p[9] = clear && d.kind == 2 && d.dealloc ? 1 : d.copy; p[10] = d.kind == 3 ? (uint8_t)d.disp : 0; p[11] = d.kind == 3 ? 2 : (d.flags & 1) ? 3 : 1;
				at += wide ? 16 : 12;
			}
		}
	}
	memcpy(o + at, m->body, m->blen);
	at += m->blen;
	put_n(o + 4, at, 4, be);
	return at;
}

static void random_msgs(void)
{
	for (int iter = 0; iter < 3000; iter++) {
		const struct abi_case *k = &cases[iter % 3];
		struct guest_mach gm = mk(k->abi);
		const bool wide = k->abi == GM_ABI_X86_64, bad = rnd() % 16 == 0;
		reset_ctx();
		map_limit = WIN;
		struct model m = { .bits = (rnd() & 0x1f1f) | ((rnd() & 1) ? MACH_MSGH_BITS_COMPLEX : 0), .rp = rnd(), .lp = rnd(), .vp = rnd(), .id = rnd(), .blen = (rnd() % 16) * 4 };
		m.nd = m.bits & MACH_MSGH_BITS_COMPLEX ? (iter % 100 == 7 ? 150 + rnd() % 100 : rnd() % 9) : 0;
		for (uint32_t i = 0; i < m.nd; i++) {
			int kind = rnd() % 4;
			m.d[i] = (typeof(m.d[0])){ kind, rnd(), rnd() & 0xff, rnd() & 0xffff, kind == 2 ? rnd() % 200 : rnd() % 6, wide ? ((uint64_t)rnd() << 32 | rnd()) : rnd(), 0, (uint8_t)(rnd() & 1), (uint8_t)(rnd() % 3) };
			if (kind >= 2) {
				m.d[i].addr = bad ? HOLE_LO : 0x1000 + rnd() % 0xd000;
				for (int j = 0; j < 220; j++) win[m.d[i].addr % WIN + j] = (uint8_t)rnd(); /* fills the hole's edge too: the fake ignores it */
				if (m.d[i].size == 0) m.d[i].addr = rnd() & 0xfffff000u;
			}
		}
		for (uint32_t i = 0; i < m.blen; i++) m.body[i] = (uint8_t)rnd();
		static uint8_t g[8192], want[8192], h[8192], back[8200];
		uint32_t goff[MAXD], hoff[MAXD], gs = render(&m, g, wide, k->be, NULL, false, goff), hs = 0;
		struct guest_mach_send st;
		kern_return_t kr = guest_mach_send_prepare(&gm, g, gs, h, sizeof h, &hs, &st);
		/* what the kernel should be given: the window address, 0 for an empty range, the guard for an unreadable one */
		uint64_t ha[MAXD] = { 0 }, len[MAXD] = { 0 };
		render(&m, want, true, false, ha, true, hoff);
		bool ok = kr == MACH_MSG_SUCCESS;
		for (uint32_t i = 0; ok && i < m.nd; i++) {
			if (m.d[i].kind < 2) continue;
			len[i] = (uint64_t)m.d[i].size * (m.d[i].kind == 3 ? 4 : 1);
			uint64_t a = ha[i] = get_n(h + hoff[i], 8, false), swapped = k->be && m.d[i].kind == 3;
			ok &= a == (len[i] == 0 ? 0 : bad ? (uintptr_t)guard : swapped ? a : (uintptr_t)win + m.d[i].addr);
			for (uint32_t w = 0; ok && !bad && len[i] && swapped && w < m.d[i].size; w++)
				ok &= get_n((uint8_t *)(uintptr_t)a + 4 * w, 4, false) == get_n(win + m.d[i].addr + 4 * w, 4, true);
		}
		uint32_t hs2 = render(&m, want, true, false, ha, true, hoff);
		CHECK(ok && hs == hs2 && !memcmp(h, want, hs), "random %d %s to host kr=%#x", iter, k->name, kr);
		if (kr != MACH_MSG_SUCCESS) continue;
		kr = guest_mach_send_finish(&gm, &st, bad ? MACH_SEND_INVALID_MEMORY : MACH_MSG_SUCCESS, NULL, NULL);
		uint32_t nu = 0; bool uok = true;
		for (uint32_t i = 0; i < m.nd; i++) {
			if (m.d[i].kind < 2 || bad || !len[i] || !m.d[i].dealloc) continue;
			uint64_t lo = m.d[i].addr & ~0xfffull, hi = (m.d[i].addr + len[i] + 0xfff) & ~0xfffull;
			uok &= nu < (uint32_t)nunmapped && unmapped[nu].a == lo && unmapped[nu].l == hi - lo;
			nu++;
		}
		CHECK(uok && nu == (uint32_t)nunmapped && pins == 0, "random %d %s finish: %d unmaps for %u, pins %d", iter, k->name, nunmapped, nu, pins);
		if (bad) continue;
		/* host to guest: the kernel's copies (pattern data) land in fresh guest regions and are freed */
		static uint8_t r[8200], exp[MAXD][220]; uint64_t hr[MAXD] = { 0 };
		for (uint32_t i = 0; i < m.nd; i++) {
			if (!len[i]) continue;
			uint8_t *s = host_region((uint32_t)len[i], (int)i + 1, false);
			memcpy(exp[i], s, len[i]);
			hr[i] = (uintptr_t)s;
		}
		render(&m, r, true, false, hr, false, hoff);
		put_n(r + hs2, 0, 4, false); put_n(r + hs2 + 4, 8, 4, false);
		uint32_t gt = 0;
		kr = guest_mach_recv_convert(&gm, r, hs2 + 8, back, sizeof back, &gt);
		uint64_t ga[MAXD] = { 0 };
		for (uint32_t i = 0; kr == MACH_MSG_SUCCESS && i < m.nd; i++)
			if (len[i]) ga[i] = get_n(back + goff[i], wide ? 8 : 4, k->be);
		uint32_t gs2 = render(&m, want, wide, k->be, ga, false, goff);
		put_n(want + gs2, 0, 4, k->be); put_n(want + gs2 + 4, 8, 4, k->be);
		ok = kr == MACH_MSG_SUCCESS && gs2 == gs && gt == gs + 8 && !memcmp(back, want, gt);
		for (uint32_t i = 0; ok && i < m.nd; i++) {
			if (!len[i]) continue;
			ok &= ga[i] >= MAP_LO && ga[i] < map_next && gone(hr[i]);
			for (uint32_t j = 0; ok && j < len[i]; j += m.d[i].kind == 3 ? 4 : 1)
				ok &= m.d[i].kind == 3 ? get_n(win + ga[i] + j, 4, k->be) == get_n(exp[i] + j, 4, false) : win[ga[i] + j] == exp[i][j];
		}
		CHECK(ok && pins == 0, "random %d %s from host kr=%#x", iter, k->name, kr);
	}
}

/* ---- failed sends, on real ports of this task ---- */
static bool has_receive(uint32_t name)
{
	mach_port_type_t ty = 0;
	return mach_port_type(mach_task_self(), name, &ty) == KERN_SUCCESS && (ty & MACH_PORT_TYPE_RECEIVE);
}

/* a port whose queue is full (limit 1), with a send right to itself */
static mach_port_t full_port(void)
{
	mach_port_t q; mach_port_limits_t lim = { .mpl_qlimit = 1 };
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &q);
	mach_port_insert_right(mach_task_self(), q, q, MACH_MSG_TYPE_MAKE_SEND);
	mach_port_set_attributes(mach_task_self(), q, MACH_PORT_LIMITS_INFO, (mach_port_info_t)&lim, MACH_PORT_LIMITS_INFO_COUNT);
	mach_msg_header_t f = { .msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), .msgh_size = sizeof f, .msgh_remote_port = q };
	mach_msg(&f, MACH_SEND_MSG, sizeof f, 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
	return q;
}

static void failed_sends(void)
{
	for (unsigned c = 0; c < 3; c++) {
		const struct abi_case *k = &cases[c];
		struct guest_mach gm = mk(k->abi);
		const bool wide = k->abi == GM_ABI_X86_64;
		reset_ctx();
		mach_port_t q = full_port(), a[3], x;
		for (int i = 0; i < 3; i++) mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &a[i]);
		mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &x);
		/* a port array of three receive rights, an inline receive right, and 0x30 bytes to deallocate */
		struct model m = { .bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), .rp = q, .id = 7, .nd = 3 };
		m.d[0] = (typeof(m.d[0])){ 3, 0, MACH_MSG_TYPE_MOVE_RECEIVE, 0, 3, 0, 0x3000, 0, 1 };
		m.d[1] = (typeof(m.d[1])){ 0, x, MACH_MSG_TYPE_MOVE_RECEIVE, 0, 0, 0, 0, 0, 0 };
		m.d[2] = (typeof(m.d[2])){ 2, 0, 0, 0, 0x30, 0, 0x2000, 1, 0 };
		for (int i = 0; i < 0x30; i++) win[0x2000 + i] = (uint8_t)(i + 3);
		for (int i = 0; i < 3; i++) put_n(win + 0x3000 + 4 * i, a[i], 4, k->be);
		uint8_t g[256], h[256], back[256], want[256]; uint32_t goff[3], hoff[3], gs = render(&m, g, wide, k->be, NULL, false, goff), hs = 0;
		struct guest_mach_send st;
		kern_return_t kr = guest_mach_send_prepare(&gm, g, gs, h, sizeof h, &hs, &st);
		CHECK(kr == MACH_MSG_SUCCESS, "%s prepare", k->name);
		kr = mach_msg((mach_msg_header_t *)h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, hs, 0, MACH_PORT_NULL, 20, MACH_PORT_NULL);
		CHECK(kr == MACH_SEND_TIMED_OUT, "%s host send kr=%#x", k->name, kr);
		uint64_t hcopy[3] = { 0 };
		uint64_t dummy[8] = { 0 };
		render(&m, want, true, false, dummy, true, hoff);
		for (int i = 0; i < 3; i += 2) hcopy[i] = get_n(h + hoff[i], 8, false);
		uint32_t newx = (uint32_t)get_n(h + hoff[1], 4, false);
		memcpy(back, g, gs);
		kr = guest_mach_send_finish(&gm, &st, kr, h, back);
		CHECK(kr == MACH_SEND_TIMED_OUT && pins == 0 && nunmapped == 0, "%s finish: unmaps %d pins %d", k->name, nunmapped, pins);
		/* the guest sees its own addresses and flags, and the new names of the rights the kernel moved back */
		uint32_t bad = 0;
		for (int i = 0; i < 3; i++) {
			uint32_t n = (uint32_t)get_n(win + 0x3000 + 4 * i, 4, k->be);
			bad += !has_receive(n);
		}
		uint64_t ga = get_n(back + goff[0], wide ? 8 : 4, k->be), gb = get_n(back + goff[2], wide ? 8 : 4, k->be);
		uint32_t gx = (uint32_t)get_n(back + goff[1], 4, k->be);
		CHECK(bad == 0, "%s port array holds %u names that are not receive rights (old names restored?)", k->name, bad);
		CHECK(ga == 0x3000 && gb == 0x2000 && gx == newx && has_receive(gx) && back[goff[2] + 8] == 1 && back[goff[2] + 9] == 0 && back[goff[0] + 8] == 0, "%s returned message: %#llx %#llx inline %#x", k->name, ga, gb, gx);
		CHECK(unreadable(hcopy[0]) && unreadable(hcopy[2]), "%s host copies are freed", k->name);
		uint32_t same = 0;
		for (int i = 0; i < 0x30; i++) same += win[0x2000 + i] == (uint8_t)(i + 3);
		CHECK(same == 0x30, "%s the guest's memory is untouched", k->name);
		/* an unreadable range after a deallocate range: the kernel fails the send at the second, taking the first */
		reset_ctx();
		m.nd = 2;
		m.d[0] = (typeof(m.d[0])){ 2, 0, 0, 0, 0x30, 0, 0x2000, 1, 1 };
		m.d[1] = (typeof(m.d[1])){ 2, 0, 0, 0, 0x30, 0, HOLE_LO + 8, 1, 1 };
		m.rp = q;
		mach_port_t fresh; mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &fresh);
		mach_port_insert_right(mach_task_self(), fresh, fresh, MACH_MSG_TYPE_MAKE_SEND);
		m.rp = fresh;
		gs = render(&m, g, wide, k->be, NULL, false, goff);
		kr = guest_mach_send_prepare(&gm, g, gs, h, sizeof h, &hs, &st);
		kr = kr ? kr : mach_msg((mach_msg_header_t *)h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, hs, 0, MACH_PORT_NULL, 20, MACH_PORT_NULL);
		CHECK(kr == MACH_SEND_INVALID_MEMORY, "%s send from the guard kr=%#x", k->name, kr);
		guest_mach_send_finish(&gm, &st, kr, h, back);
		CHECK(nunmapped == 1 && unmapped[0].a == 0x2000 && unmapped[0].l == 0x1000 && pins == 0, "%s first range is gone: %d unmaps", k->name, nunmapped);
	}
}

/* 8 MiB and more with deallocate: the kernel refuses a physical copy of this size, so the module sends a virtual one */
static void big_dealloc(void)
{
	enum { BIG = 64 << 20 };
	uint8_t *small = win;
	for (unsigned c = 0; c < 3; c++) {
		const struct abi_case *k = &cases[c];
		struct guest_mach gm = mk(k->abi);
		win = mmap(NULL, BIG, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
		win_size = BIG;
		for (uint32_t len = 8u << 20; len <= 32u << 20; len <<= 2) {
			reset_ctx();
			mach_port_t q;
			mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &q);
			mach_port_insert_right(mach_task_self(), q, q, MACH_MSG_TYPE_MAKE_SEND);
			struct model m = { .bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), .rp = q, .nd = 1 };
			m.d[0] = (typeof(m.d[0])){ 2, 0, 0, 0, len, 0, 0x100000, 1, 0 }; /* deallocate, physical copy */
			uint8_t g[64], h[64]; uint32_t goff[1], gs = render(&m, g, k->abi == GM_ABI_X86_64, k->be, NULL, false, goff), hs = 0;
			struct guest_mach_send st;
			kern_return_t kr = guest_mach_send_prepare(&gm, g, gs, h, sizeof h, &hs, &st);
			kr = kr ? kr : mach_msg((mach_msg_header_t *)h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, hs, 0, MACH_PORT_NULL, 100, MACH_PORT_NULL);
			guest_mach_send_finish(&gm, &st, kr, h, g);
			CHECK(kr == MACH_MSG_SUCCESS && nunmapped == 1 && unmapped[0].l == len, "%s %u MiB with deallocate: kr=%#x unmaps %d", k->name, len >> 20, kr, nunmapped);
			mach_port_mod_refs(mach_task_self(), q, MACH_PORT_RIGHT_RECEIVE, -1);
		}
		munmap(win, BIG);
		win = small;
		win_size = WIN;
	}
}

/* A bad name: the kernel has taken the deallocate ranges before the first descriptor with a right, and with only one
 * such descriptor its own port array too. Two or more is a known difference: nothing is guessed. */
static void invalid_right(void)
{
	for (unsigned c = 0; c < 3; c++) {
		const struct abi_case *k = &cases[c];
		struct guest_mach gm = mk(k->abi);
		for (int variant = 0; variant < 4; variant++) {
			reset_ctx();
			mach_port_t q;
			mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &q);
			mach_port_insert_right(mach_task_self(), q, q, MACH_MSG_TYPE_MAKE_SEND);
			struct model m = { .bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), .rp = q, .nd = 2 };
			typeof(m.d[0]) mem = { 2, 0, 0, 0, 0x30, 0, 0x2000, 1, 1 }, bad = { 0, 0xdead, MACH_MSG_TYPE_MOVE_SEND, 0, 0, 0, 0, 0, 0 };
			typeof(m.d[0]) arr = { 3, 0, MACH_MSG_TYPE_MOVE_SEND, 0, 1, 0, 0x3000, 1, 1 };
			if (variant == 0) { m.d[0] = mem; m.d[1] = bad; }      /* range first: gone */
			else if (variant == 1) { m.d[0] = bad; m.d[1] = mem; } /* range after the bad name: kept */
			else if (variant == 2) { m.nd = 1; m.d[0] = arr; }    /* the only rights descriptor: its array is gone */
			else { m.d[0] = arr; m.d[1] = bad; }                  /* two rights descriptors: the known difference, nothing unmapped */
			put_n(win + 0x3000, 0xdead, 4, k->be);
			uint8_t g[128], h[128]; uint32_t goff[2], gs = render(&m, g, k->abi == GM_ABI_X86_64, k->be, NULL, false, goff), hs = 0;
			struct guest_mach_send st;
			kern_return_t kr = guest_mach_send_prepare(&gm, g, gs, h, sizeof h, &hs, &st);
			kr = kr ? kr : mach_msg((mach_msg_header_t *)h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, hs, 0, MACH_PORT_NULL, 100, MACH_PORT_NULL);
			guest_mach_send_finish(&gm, &st, kr, h, g);
			const int want = variant == 1 || variant == 3 ? 0 : 1;
			CHECK(kr == MACH_SEND_INVALID_RIGHT && nunmapped == want && (want == 0 || unmapped[0].a == (variant == 0 ? 0x2000 : 0x3000)),
			    "%s variant %d: kr=%#x unmaps %d", k->name, variant, kr, nunmapped);
			mach_port_mod_refs(mach_task_self(), q, MACH_PORT_RIGHT_RECEIVE, -1);
		}
	}
}

/* no fixed limit: 3000 port descriptors and then a range to deallocate, whose index is far above any small array */
static void many_descriptors(void)
{
	enum { N = 3000 };
	static uint8_t g[28 + N * 12 + 16], h[28 + N * 16 + 16];
	for (unsigned c = 0; c < 3; c++) {
		const struct abi_case *k = &cases[c];
		struct guest_mach gm = mk(k->abi);
		const bool wide = k->abi == GM_ABI_X86_64;
		reset_ctx();
		memset(g, 0, sizeof g);
		put_n(g, MACH_MSGH_BITS_COMPLEX | 0x13, 4, k->be); put_n(g + 24, N + 1, 4, k->be);
		for (int i = 0; i < N; i++) { put_n(g + 28 + 12 * i, 0x1103, 4, k->be); g[28 + 12 * i + 10] = 19; }
		uint8_t *o = g + 28 + 12 * N;
		put_n(o, 0x2000, wide ? 8 : 4, k->be); put_n(o + (wide ? 12 : 4), 0x30, 4, k->be); o[8] = 1; o[9] = 1; o[11] = 1;
		uint32_t gs = 28 + 12 * N + (wide ? 16 : 12), hs = 0; struct guest_mach_send st;
		put_n(g + 4, gs, 4, k->be);
		kern_return_t kr = guest_mach_send_prepare(&gm, g, gs, h, sizeof h, &hs, &st);
		CHECK(kr == MACH_MSG_SUCCESS && hs == 28 + 12 * N + 16 && st.nool == 1, "%s 3000 descriptors kr=%#x size %u", k->name, kr, hs);
		guest_mach_send_finish(&gm, &st, MACH_MSG_SUCCESS, NULL, NULL);
		CHECK(nunmapped == 1 && unmapped[0].a == 0x2000 && pins == 0 && st.ool == NULL, "%s the range after them is unmapped (%d)", k->name, nunmapped);
	}
}

/* ---- P1: the names of all port arrays together count against the kernel's limit, not each array alone ---- */
static uint64_t malloc_in_use(void)
{
	malloc_statistics_t st;
	malloc_zone_statistics(NULL, &st);
	return st.size_in_use;
}

/* PPC message of descriptors (type, size, guest address): true when every port array went out from the guard exactly when
 * all_guard says so and every memory descriptor never did; max_growth (if not 0) bounds what malloc holds after prepare. */
static bool mixed_of(uint32_t k, const uint8_t *type, const uint32_t *size, const uint32_t *addr, bool all_guard, uint64_t max_growth)
{
	static uint8_t g[28 + 12 * 20000], h[28 + 16 * 20000];
	struct guest_mach gm = mk(GM_ABI_PPC);
	struct guest_mach_send st; uint32_t hs = 0;
	reset_ctx();
	memset(g, 0, 28 + 12 * (size_t)k);
	put_n(g, MACH_MSGH_BITS_COMPLEX | 0x13, 4, true); put_n(g + 24, k, 4, true);
	for (uint32_t i = 0; i < k; i++) {
		uint8_t *d = g + 28 + 12 * i;
		put_n(d, addr[i], 4, true); put_n(d + 4, size[i], 4, true); d[9] = 1; d[11] = type[i];
	}
	uint32_t gs = 28 + 12 * k;
	put_n(g + 4, gs, 4, true);
	const uint64_t before = malloc_in_use();
	if (guest_mach_send_prepare(&gm, g, gs, h, sizeof h, &hs, &st) != MACH_MSG_SUCCESS) return false;
	const uint64_t grown = malloc_in_use() - before;
	bool ok = max_growth == 0 || grown < max_growth;
	for (uint32_t i = 0; i < k; i++) {
		const bool from_guard = get_n(h + 28 + 16 * i, 8, false) == (uintptr_t)guard;
		ok = ok && (type[i] == MACH_MSG_OOL_PORTS_DESCRIPTOR ? from_guard == all_guard : !from_guard);
	}
	guest_mach_send_finish(&gm, &st, all_guard ? MACH_SEND_TOO_LARGE : MACH_MSG_SUCCESS, NULL, NULL);
	return ok && pins == 0 && nlive == 0;
}

/* k port arrays of n names each on one guest range */
static bool arrays_of(uint32_t k, uint32_t n, bool all_guard, uint64_t max_growth)
{
	static uint8_t type[20000]; static uint32_t size[20000], addr[20000];
	for (uint32_t i = 0; i < k; i++) { type[i] = MACH_MSG_OOL_PORTS_DESCRIPTOR; size[i] = n; addr[i] = 0x2000; }
	return mixed_of(k, type, size, addr, all_guard, max_growth);
}
static bool arrays_at_limit(void) { return arrays_of(2, 8192, true, 0); }
static bool arrays_below_limit(void) { return arrays_of(2, 8191, false, 0) && arrays_of(1, 8191, false, 0); }
static bool arrays_one_above(void) { return arrays_of(2, 8193, true, 0); }
/* 1500 arrays of one name fewer than the limit would be 94 MiB of copies if counted per array; the list for them is under 0.1 MiB */
static bool arrays_bounded(void) { return arrays_of(1500, 0x10000 / 4 - 1, true, 8u << 20); }
/* 8192 + 8192 + 0xffffc000 names add up to 2^32: a 32-bit sum is 0 and lets the first two through */
static bool arrays_wrapping(void)
{
	const uint8_t type[3] = { MACH_MSG_OOL_PORTS_DESCRIPTOR, MACH_MSG_OOL_PORTS_DESCRIPTOR, MACH_MSG_OOL_PORTS_DESCRIPTOR };
	const uint32_t size[3] = { 8192, 8192, 0xffffc000u }, addr[3] = { 0x2000, 0x2000, 0x2000 };
	return mixed_of(3, type, size, addr, true, 0);
}
/* 3 names and 20000 bytes of memory: the bytes are not names, so the array is copied, not refused */
static bool arrays_and_memory(void)
{
	const uint8_t type[2] = { MACH_MSG_OOL_PORTS_DESCRIPTOR, MACH_MSG_OOL_DESCRIPTOR };
	const uint32_t size[2] = { 3, 20000 }, addr[2] = { 0x3000, 0x10000 };
	return mixed_of(2, type, size, addr, false, 0);
}

static void port_array_totals(void)
{
	CHECK(child_ok(arrays_at_limit), "two arrays of 8192 names reach the limit together");
	CHECK(child_ok(arrays_below_limit), "8191 + 8191 names stay under the limit and are copied");
	CHECK(child_ok(arrays_one_above), "two arrays of 8193 names");
	CHECK(child_ok(arrays_bounded), "1500 arrays just under the limit: malloc grows by under 8 MiB and all go out from the guard");
	CHECK(child_ok(arrays_wrapping), "8192 + 8192 + 0xffffc000 names: the sum does not wrap, all three from the guard");
	CHECK(child_ok(arrays_and_memory), "3 names and 20000 bytes: the bytes are not counted as names");
}

/* ---- who owns a received message: real ports, real rights, real host memory ---- */
struct snap { uint32_t names, receives, refs; };
static struct snap snap_of(mach_port_t p)
{
	struct snap s = { 0 };
	mach_port_name_array_t n; mach_port_type_array_t ty; mach_msg_type_number_t nn, nt;
	mach_port_names(mach_task_self(), &n, &nn, &ty, &nt);
	s.names = nn;
	for (uint32_t i = 0; i < nn; i++) s.receives += (ty[i] & MACH_PORT_TYPE_RECEIVE) != 0;
	vm_deallocate(mach_task_self(), (vm_address_t)n, nn * sizeof *n);
	vm_deallocate(mach_task_self(), (vm_address_t)ty, nt * sizeof *ty);
	mach_port_urefs_t r = 0;
	mach_port_get_refs(mach_task_self(), p, MACH_PORT_RIGHT_SEND, &r);
	s.refs = r;
	return s;
}
static bool same_snap(struct snap a, struct snap b) { return a.names == b.names && a.receives == b.receives && a.refs == b.refs; }
static bool present(uint64_t a, const void *want, size_t n) { return !unreadable(a) && !memcmp((void *)(uintptr_t)a, want, n); }

/* sends a message with an inline send right, two port arrays (send, and a receive right), memory and VOLATILE memory to a port
 * of ours and receives it. *sent is the state while it is queued; the returned state is the one with everything delivered. */
static struct snap deliver(uint8_t *rbuf, uint32_t *hlen, mach_port_t p, mach_port_t q, struct snap *sent, uint64_t a[5], const uint8_t *data)
{
	mach_port_t r1;
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &r1);
	mach_port_t sa[2] = { p, p };
	struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t p; mach_msg_ool_ports_descriptor_t as, ar; mach_msg_ool_descriptor_t mem, vol, e1; mach_msg_ool_ports_descriptor_t e2, big; } m;
	memset(&m, 0, sizeof m);
	m.h.msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0); m.h.msgh_size = sizeof m; m.h.msgh_remote_port = q;
	m.b.msgh_descriptor_count = 8;
	m.p = (mach_msg_port_descriptor_t){ .name = p, .disposition = MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	m.as = (mach_msg_ool_ports_descriptor_t){ .address = sa, .count = 2, .copy = MACH_MSG_VIRTUAL_COPY, .disposition = MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_OOL_PORTS_DESCRIPTOR };
	m.ar = (mach_msg_ool_ports_descriptor_t){ .address = &r1, .count = 1, .copy = MACH_MSG_VIRTUAL_COPY, .disposition = MACH_MSG_TYPE_MOVE_RECEIVE, .type = MACH_MSG_OOL_PORTS_DESCRIPTOR };
	m.mem = (mach_msg_ool_descriptor_t){ .address = (void *)data, .size = 0x30, .copy = MACH_MSG_VIRTUAL_COPY, .type = MACH_MSG_OOL_DESCRIPTOR };
	m.vol = (mach_msg_ool_descriptor_t){ .address = (void *)data, .size = 0x30, .copy = MACH_MSG_VIRTUAL_COPY, .type = MACH_MSG_OOL_VOLATILE_DESCRIPTOR };
	/* an empty range, an empty array, and 5000 names: longer than the 16 KiB page the first 4096 fit in */
	static mach_port_t many[5000];
	for (int i = 0; i < 5000; i++) many[i] = p;
	m.e1 = (mach_msg_ool_descriptor_t){ .address = NULL, .size = 0, .copy = MACH_MSG_VIRTUAL_COPY, .type = MACH_MSG_OOL_DESCRIPTOR };
	m.e2 = (mach_msg_ool_ports_descriptor_t){ .address = NULL, .count = 0, .copy = MACH_MSG_VIRTUAL_COPY, .disposition = MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_OOL_PORTS_DESCRIPTOR };
	m.big = (mach_msg_ool_ports_descriptor_t){ .address = many, .count = 5000, .copy = MACH_MSG_VIRTUAL_COPY, .disposition = MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_OOL_PORTS_DESCRIPTOR };
	mach_msg(&m.h, MACH_SEND_MSG, sizeof m, 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
	*sent = snap_of(p);
	mach_msg_header_t *rh = (mach_msg_header_t *)rbuf;
	mach_msg(rh, MACH_RCV_MSG, 0, 512, q, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
	*hlen = rh->msgh_size + 8;
	const uint8_t *d = rbuf + 24 + 4;
	for (int i = 0; i < 4; i++) a[i] = get_n(d + 12 + 16 * i, 8, false);
	a[4] = get_n(d + 12 + 16 * 6, 8, false);
	return snap_of(p);
}

static void ownership(void)
{
	static const uint8_t data[0x30] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20 };
	mach_port_t p, q;
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &p);
	mach_port_insert_right(mach_task_self(), p, p, MACH_MSG_TYPE_MAKE_SEND);
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &q);
	mach_port_insert_right(mach_task_self(), q, q, MACH_MSG_TYPE_MAKE_SEND);
	for (unsigned c = 0; c < 3; c++) {
		const struct abi_case *k = &cases[c];
		struct guest_mach gm = mk(k->abi);
		for (int variant = 0; variant < 3; variant++) {
			reset_ctx();
			uint8_t rbuf[512], keep[512], g[512]; uint32_t hlen, gt = 0; uint64_t a[5];
			struct snap sent, got = deliver(rbuf, &hlen, p, q, &sent, a, data);
			CHECK(got.refs == sent.refs + 5003 && got.names == sent.names + 1 && got.receives == sent.receives + 1, "%s delivery: refs %u -> %u", k->name, sent.refs, got.refs);
			memcpy(keep, rbuf, hlen);
			kern_return_t kr;
			if (variant == 0) { /* does not fit: the message is complete and unchanged, and the caller can still destroy it */
				kr = guest_mach_recv_convert(&gm, rbuf, hlen, g, 40, &gt);
				CHECK(kr == MACH_RCV_TOO_LARGE && !memcmp(rbuf, keep, hlen) && same_snap(snap_of(p), got), "%s too large keeps the message", k->name);
				CHECK(present(a[2], data, 0x30) && present(a[3], data, 0x30) && present(a[0], &(uint32_t){ p }, 4), "%s host memory is still there", k->name);
				CHECK(map_next == MAP_LO && nunmapped == 0, "%s nothing was mapped for the guest", k->name);
				guest_mach_destroy_host(rbuf, hlen);
			} else if (variant == 1) { /* a trailer size the kernel never sends: destroyed by the module */
				put_n(rbuf + hlen - 8 + 4, 40, 4, false);
				kr = guest_mach_recv_convert(&gm, rbuf, hlen, g, sizeof g, &gt);
				CHECK(kr == MACH_RCV_INVALID_DATA, "%s bad trailer size kr=%#x", k->name, kr);
			} else { /* window full */
				map_limit = MAP_LO + 0x1000;
				kr = guest_mach_recv_convert(&gm, rbuf, hlen, g, sizeof g, &gt);
				CHECK(kr == (MACH_RCV_BODY_ERROR | MACH_MSG_VM_SPACE), "%s window full kr=%#x", k->name, kr);
			}
			CHECK(same_snap(snap_of(p), sent), "%s variant %d: rights are back to the state before the receive (%u refs, %u names, %u receive)", k->name, variant, snap_of(p).refs, snap_of(p).names, snap_of(p).receives);
			CHECK(!present(a[2], data, 0x30) && !present(a[3], data, 0x30), "%s variant %d: host memory is released", k->name, variant);
			CHECK(unreadable(a[4] + 4 * 4999), "%s variant %d: the whole 5000-name array is released", k->name, variant);
		}
	}
}

/* A deallocate range over the commpage slot is refused before anything is sent, asked in whole guest pages. */
static void slot_refusal(void)
{
	static const struct { uint64_t addr; uint32_t len; bool ok; const char *what; } rows[] = {
		{ SLOT_LO - 0x40, 0x40, true, "ends right before the slot" },
		{ SLOT_LO - 0x40, 0x41, false, "one byte into the slot" },
		{ SLOT_HI + 0x10, 0x10, true, "starts inside the page after the slot" },
		{ SLOT_HI - 0x10, 0x20, false, "straddles the end of the slot" },
		{ SLOT_LO + 0x100, 0x30, false, "inside the slot" },
	};
	for (unsigned c = 0; c < 3; c++) {
		const struct abi_case *k = &cases[c];
		struct guest_mach gm = mk(k->abi);
		const bool wide = k->abi == GM_ABI_X86_64;
		for (unsigned r = 0; r < sizeof rows / sizeof *rows; r++) {
			reset_ctx();
			mach_port_t q;
			mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &q);
			mach_port_insert_right(mach_task_self(), q, q, MACH_MSG_TYPE_MAKE_SEND);
			/* a good range first, the row's range, a good range after it (asked too), and one without deallocate over the slot */
			struct model m = { .bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), .rp = q, .nd = 4 };
			m.d[0] = (typeof(m.d[0])){ 2, 0, 0, 0, 0x30, 0, 0x2000, 1, 1 };
			m.d[1] = (typeof(m.d[1])){ 2, 0, 0, 0, rows[r].len, 0, rows[r].addr, 1, 1 };
			m.d[2] = (typeof(m.d[2])){ 2, 0, 0, 0, 0x30, 0, 0x3000, 1, 1 };
			m.d[3] = (typeof(m.d[3])){ 2, 0, 0, 0, 0x30, 0, SLOT_LO, 0, 1 };
			uint8_t g[128], h[128]; uint32_t goff[4], gs = render(&m, g, wide, k->be, NULL, false, goff), hs = 0;
			struct guest_mach_send st;
			kern_return_t kr = guest_mach_send_prepare(&gm, g, gs, h, sizeof h, &hs, &st);
			bool aligned = true;
			for (int i = 0; i < nasked; i++) aligned &= !(asked[i].a & 0xfff) && !(asked[i].l & 0xfff);
			CHECK(kr == MACH_MSG_SUCCESS && nasked == 3 && aligned && asked[0].a == 0x2000 && asked[0].l == 0x1000,
			    "%s %s: %d questions, whole pages %d", k->name, rows[r].what, nasked, aligned);
			CHECK(get_n(h + 44, 8, false) == (rows[r].ok ? (uintptr_t)win + rows[r].addr : (uintptr_t)guard), "%s %s: host address", k->name, rows[r].what);
			kr = kr ? kr : mach_msg((mach_msg_header_t *)h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, hs, 0, MACH_PORT_NULL, 100, MACH_PORT_NULL);
			guest_mach_send_finish(&gm, &st, kr, h, g);
			if (rows[r].ok) CHECK(kr == MACH_MSG_SUCCESS && nunmapped == 3, "%s %s: kr=%#x unmaps %d", k->name, rows[r].what, kr, nunmapped);
			else CHECK(kr == MACH_SEND_INVALID_MEMORY && nunmapped == 1 && unmapped[0].a == 0x2000, "%s %s: kr=%#x unmaps %d, only the range before it", k->name, rows[r].what, kr, nunmapped);
			mach_port_mod_refs(mach_task_self(), q, MACH_PORT_RIGHT_RECEIVE, -1);
		}
	}
}

/* Restoring a message the kernel handed back, without a kernel: the test edits the host message as the kernel would. */
/* P2: the kernel hands a timed-out send back with a port array at address 0 but a count, and memory at address 0 with size 0.
 * Simulated: the real kernel was not brought to do it. The array must never be read; the guest sees an empty array and its own
 * memory length and address. */
static bool zero_address(void)
{
	for (unsigned c = 0; c < 3; c++) {
		const struct abi_case *k = &cases[c];
		struct guest_mach gm = mk(k->abi);
		const bool wide = k->abi == GM_ABI_X86_64;
		reset_ctx();
		struct model m = { .bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), .rp = 0x303, .nd = 2, .blen = 8, .body = { 1, 2, 3, 4, 5, 6, 7, 8 } };
		m.d[0] = (typeof(m.d[0])){ 3, 0, MACH_MSG_TYPE_MOVE_RECEIVE, 0, 3, 0, 0x3000, 0, 1 };
		m.d[1] = (typeof(m.d[1])){ 2, 0, 0, 0, 0x30, 0, 0x2000, 1, 1 };
		uint8_t g[96], h[96], back[96]; uint32_t goff[2], hoff[2], gs = render(&m, g, wide, k->be, NULL, false, goff), hs = 0;
		uint64_t dummy[2] = { 0, 0 };
		render(&m, back, true, false, dummy, true, hoff);
		struct guest_mach_send st;
		if (guest_mach_send_prepare(&gm, g, gs, h, sizeof h, &hs, &st) != MACH_MSG_SUCCESS) return false;
		put_n(h + hoff[0], 0, 8, false); /* the array: address 0, count kept */
		put_n(h + hoff[1], 0, 8, false); /* the memory: address 0 ... */
		put_n(h + hoff[1] + 12, 0, 4, false); /* ... and size 0 */
		memset(back, 0xee, sizeof back);
		guest_mach_send_finish(&gm, &st, MACH_SEND_TIMED_OUT, h, back);
		if (get_n(back + goff[0], wide ? 8 : 4, k->be) != 0x3000) return false;
		if (get_n(back + goff[1], wide ? 8 : 4, k->be) != 0x2000) return false;
		/* the count of the array: 64-bit layout has the size at +12, 32-bit at +4 */
		if (get_n(back + goff[0] + (wide ? 12 : 4), 4, k->be) != 0) return false;
		if (get_n(back + goff[1] + (wide ? 12 : 4), 4, k->be) != 0x30) return false;
		if (pins != 0) return false;
	}
	return true;
}

/* P3: what a real failed send unmaps when the bad descriptor is not the first one */
static void unmap_rules(void)
{
	for (unsigned c = 0; c < 3; c++) {
		const struct abi_case *k = &cases[c];
		struct guest_mach gm = mk(k->abi);
		for (int variant = 0; variant < 2; variant++) {
			reset_ctx();
			mach_port_t q;
			mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &q);
			mach_port_insert_right(mach_task_self(), q, q, MACH_MSG_TYPE_MAKE_SEND);
			struct model m = { .bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), .rp = q, .nd = 3 };
			typeof(m.d[0]) bad = { 0, 0xdead, MACH_MSG_TYPE_MOVE_SEND, 0, 0, 0, 0, 0, 0 };
			typeof(m.d[0]) guarded = { 1, 0xdead, MACH_MSG_TYPE_MOVE_RECEIVE, MACH_MSG_GUARD_FLAGS_IMMOVABLE_RECEIVE, 0, 0x1234, 0, 0, 0 };
			typeof(m.d[0]) mem = { 2, 0, 0, 0, 0x30, 0, 0x2000, 1, 1 }, hole = { 2, 0, 0, 0, 0x30, 0, HOLE_LO + 8, 1, 1 };
			if (variant == 0) { m.d[0] = bad; m.d[1] = mem; m.d[2] = hole; }  /* bad right, a range, an unreadable range */
			else { m.d[0] = guarded; m.d[1] = mem; m.d[2] = bad; }            /* bad guarded port, a range, a bad port */
			uint8_t g[160], h[160]; uint32_t goff[3], gs = render(&m, g, k->abi == GM_ABI_X86_64, k->be, NULL, false, goff), hs = 0;
			struct guest_mach_send st;
			kern_return_t kr = guest_mach_send_prepare(&gm, g, gs, h, sizeof h, &hs, &st);
			kr = kr ? kr : mach_msg((mach_msg_header_t *)h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, hs, 0, MACH_PORT_NULL, 100, MACH_PORT_NULL);
			guest_mach_send_finish(&gm, &st, kr, h, g);
			/* the kernel stops at the bad right, before the range or the unreadable range behind it: nothing of ours is gone */
			CHECK(kr == MACH_SEND_INVALID_RIGHT && nunmapped == 0, "%s variant %d: kr=%#x unmaps %d", k->name, variant, kr, nunmapped);
			mach_port_mod_refs(mach_task_self(), q, MACH_PORT_RIGHT_RECEIVE, -1);
		}
	}
}

static void restore_cases(void)
{
	for (unsigned c = 0; c < 3; c++) {
		const struct abi_case *k = &cases[c];
		struct guest_mach gm = mk(k->abi);
		const bool wide = k->abi == GM_ABI_X86_64;
		for (int variant = 0; variant < 6; variant++) {
			reset_ctx();
			struct model m = { .bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), .rp = 0x303, .nd = 1, .blen = 8, .body = { 1, 2, 3, 4, 5, 6, 7, 8 } };
			m.d[0] = (typeof(m.d[0])){ 3, 0, MACH_MSG_TYPE_MOVE_RECEIVE, 0, 3, 0, 0x3000, 0, 1 };
			for (int i = 0; i < 3; i++) put_n(win + 0x3000 + 4 * i, names[i], 4, k->be);
			uint8_t g[64], h[64], back[64]; uint32_t goff[1], hoff[1], gs = render(&m, g, wide, k->be, NULL, false, goff), hs = 0;
			uint64_t dummy[1] = { 0 };
			render(&m, back, true, false, dummy, true, hoff);
			struct guest_mach_send st;
			CHECK(guest_mach_send_prepare(&gm, g, gs, h, sizeof h, &hs, &st) == MACH_MSG_SUCCESS, "%s prepare", k->name);
			uint64_t sent = get_n(h + hoff[0], 8, false);
			uint32_t fr[3] = { 0, 0, 0 }; /* the rights the kernel moved back, under new names */
			const int v = variant == 5 ? 1 : variant; /* 5: the same, interrupted */
			kern_return_t kr = variant == 5 ? MACH_SEND_INTERRUPTED : MACH_SEND_TIMED_OUT;
			if (v != 0) { /* the kernel's new copy, with the rights under new names */
				uint8_t *s = host_region(12, 0, false);
				for (int i = 0; i < 3; i++) { mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &fr[i]); put_n(s + 4 * i, fr[i], 4, false); }
				put_n(h + hoff[0], (uintptr_t)s, 8, false);
			}
			if (v == 1 && variant == 1) kr |= MACH_MSG_IPC_SPACE; /* a copy-out error ORed into the code */
			if (v >= 2) { deny_lo = 0x3000; deny_hi = 0x3010; } /* the guest's array is gone: a new one is needed */
			if (v == 3) { map_next = 0x100000000ull; map_limit = 1ull << 40; }
			if (v == 4) { map_limit = map_next; } /* and the window is full */
			const uint64_t newhost = get_n(h + hoff[0], 8, false);
			memset(back, 0xee, sizeof back); /* the restore must write every byte */
			guest_mach_send_finish(&gm, &st, kr, h, back);
			const uint64_t ga = get_n(back + goff[0], wide ? 8 : 4, k->be);
			if (v == 0) { /* returned unchanged (the same address): nothing freed, names as they were */
				bool ok = !unreadable((uintptr_t)win + 0x3000) && newhost == sent;
				for (int i = 0; ok && i < 3; i++) ok &= get_n(win + 0x3000 + 4 * i, 4, k->be) == names[i];
				CHECK(ok && ga == 0x3000 && nunmapped == 0 && !memcmp(back, g, gs) && pins_w == 1, "%s unchanged return: window intact, names kept, message as sent", k->name);
			} else if (v == 1) {
				bool ok = true;
				for (int i = 0; i < 3; i++) ok &= get_n(win + 0x3000 + 4 * i, 4, k->be) == fr[i];
				CHECK(ok && ga == 0x3000 && gone(newhost) && !memcmp(back, g, gs), "%s code %#x still restores (size, body, addresses), host copy freed", k->name, kr);
				for (int i = 0; i < 3; i++) mach_port_mod_refs(mach_task_self(), fr[i], MACH_PORT_RIGHT_RECEIVE, -1);
			} else if (v == 2) {
				bool ok = true;
				for (int i = 0; i < 3; i++) ok &= get_n(win + MAP_LO + 4 * i, 4, k->be) == fr[i];
				CHECK(ok && ga == MAP_LO && back[goff[0] + 8] == 1 && gone(newhost), "%s new array: address %#llx, deallocate %d", k->name, ga, back[goff[0] + 8]);
				for (int i = 0; i < 3; i++) ok &= has_receive(fr[i]);
				CHECK(ok, "%s the rights are in the new array", k->name);
			} else if (v == 3 && wide) { /* a 64-bit guest may have its new array above 4 GiB */
				CHECK(ga == 0x100000000ull && has_receive(fr[0]) && back[goff[0] + 8] == 1, "x86_64 new array above 4 GiB: %#llx", ga);
			} else { /* above 4 GiB for a 32-bit guest, or no room: the array is given up, with its rights */
				CHECK(ga == 0x3000 && back[goff[0] + 8] == 0 && gone(newhost) && pins == 0, "%s no new array: address %#llx", k->name, ga);
				CHECK(!has_receive(fr[0]) && !has_receive(fr[1]) && !has_receive(fr[2]), "%s the rights nobody can be told about are given up", k->name);
				if (v == 3) CHECK(pin_calls == (wide ? 3 : 2) && nunmapped == 1 && unmapped[0].a == 0x100000000ull, "%s above 4 GiB: %d pins, %d unmaps", k->name, pin_calls, nunmapped);
			}
		}
	}
}

/* a region that ends exactly at 4 GiB is still below it */
static void top_of_32_bits(void)
{
	static const uint8_t data[0x30] = { 9, 8, 7, 6 };
	for (unsigned c = 0; c < 3; c++) {
		const struct abi_case *k = &cases[c];
		struct guest_mach gm = mk(k->abi);
		reset_ctx();
		map_next = 0xfffff000u; map_limit = 0x200000000ull;
		struct model m = { .bits = MACH_MSGH_BITS_COMPLEX, .nd = 1 };
		m.d[0] = (typeof(m.d[0])){ 2, 0, 0, 0, 0x30, 0, 0, 0, 1 };
		uint8_t *s = host_region(0x30, 0, false);
		memcpy(s, data, sizeof data);
		uint64_t hr[1] = { (uintptr_t)s };
		uint8_t r[64], back[64]; uint32_t hoff[1], goff[1], hs = render(&m, r, true, false, hr, false, hoff), gt = 0;
		put_n(r + hs, 0, 4, false); put_n(r + hs + 4, 8, 4, false);
		kern_return_t kr = guest_mach_recv_convert(&gm, r, hs + 8, back, sizeof back, &gt);
		render(&m, r, k->abi == GM_ABI_X86_64, k->be, NULL, false, goff);
		CHECK(kr == MACH_MSG_SUCCESS && get_n(back + goff[0], k->abi == GM_ABI_X86_64 ? 8 : 4, k->be) == 0xfffff000u && !memcmp(win + 0x90000, data, 16), "%s region ending at 4 GiB: kr=%#x", k->name, kr);
	}
}

/* Every bound of the module, with a message cut or stretched at the place each check guards. */
/* N1: count 3, the second descriptor cut (12 of its 16 bytes). Without the end check the walk moves past hsize, the difference
 * wraps, and the next descriptor is read beyond the buffer; the message sits against an unreadable page so that read crashes. */
static bool cut_descriptor(void)
{
	const size_t pg = (size_t)getpagesize();
	uint8_t *base = mmap(NULL, 2 * pg, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	if (base == MAP_FAILED || mprotect(base + pg, pg, PROT_NONE)) return false;
	enum { HSIZE = 28 + 12 + 12, HLEN = HSIZE + 8 };
	uint8_t *h = base + pg - HLEN, g[256];
	memset(h, 0, HLEN);
	put_n(h, MACH_MSGH_BITS_COMPLEX, 4, false); put_n(h + 4, HSIZE, 4, false); put_n(h + 24, 3, 4, false);
	h[28 + 11] = MACH_MSG_PORT_DESCRIPTOR; h[40 + 11] = MACH_MSG_OOL_DESCRIPTOR;
	put_n(h + HSIZE + 4, 8, 4, false);
	struct guest_mach gm = mk(GM_ABI_I386);
	uint32_t gt = 0;
	return guest_mach_recv_convert(&gm, h, HLEN, g, sizeof g, &gt) == MACH_RCV_INVALID_DATA;
}

/* N4: guest_mach_destroy_host on messages that are not what the kernel delivers. Each runs in a child with the message against an
 * unreadable page, so a read past hlen crashes. The first descriptor is a host region that must be freed in all three. */
static bool destroy_broken(int what)
{
	const size_t pg = (size_t)getpagesize();
	uint8_t *base = mmap(NULL, 2 * pg, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	if (base == MAP_FAILED || mprotect(base + pg, pg, PROT_NONE)) return false;
	uint8_t *region = host_region(64, 1, false);
	const uint32_t hlen = 28 + 16 + (what == 2 ? 12 : 0);
	uint8_t *h = base + pg - hlen;
	memset(h, 0, hlen);
	put_n(h, MACH_MSGH_BITS_COMPLEX, 4, false);
	put_n(h + 4, what == 0 ? 0x10000 : hlen, 4, false); /* 0: the size field claims more than was received */
	put_n(h + 24, 3, 4, false); /* a count the message does not hold */
	put_n(h + 28, (uintptr_t)region, 8, false); h[28 + 8] = 1; h[28 + 11] = MACH_MSG_OOL_DESCRIPTOR; put_n(h + 28 + 12, 64, 4, false);
	if (what == 2) h[44 + 11] = 0x7f; /* a descriptor type that is none */
	guest_mach_destroy_host(h, hlen);
	return unreadable((uintptr_t)region) && get_n(h + 28, 8, false) == 0;
}
static bool destroy_long(void) { return destroy_broken(0); }
static bool destroy_count(void) { return destroy_broken(1); }
static bool destroy_type(void) { return destroy_broken(2); }

/* N4: can_unmap may be NULL; every deallocate range is then sent, and unmapped after a success */
static bool no_can_unmap(void)
{
	for (unsigned c = 0; c < 3; c++) {
		struct guest_mach gm = mk(cases[c].abi);
		gm.ops.can_unmap = NULL;
		reset_ctx();
		uint8_t m[128], h[128]; uint32_t hs = 0; struct guest_mach_send st;
		memcpy(m, ool_cases[c].img, ool_cases[c].size);
		if (guest_mach_send_prepare(&gm, m, ool_cases[c].size, h, sizeof h, &hs, &st) != MACH_MSG_SUCCESS || nasked != 0 || pins != (cases[c].abi == GM_ABI_PPC ? 1 : 2)) return false;
		guest_mach_send_finish(&gm, &st, MACH_MSG_SUCCESS, NULL, NULL);
		if (nasked != 0 || pins != 0 || nunmapped < 1) return false;
	}
	return true;
}

static void bounds(void)
{
	uint8_t h[256], g[256], m[128], trl[8] = { 0, 0, 0, 0, 8, 0, 0, 0 }; uint32_t n = 0, gt = 0; struct guest_mach_send st;
	struct guest_mach x = mk(GM_ABI_X86_64), i3 = mk(GM_ABI_I386);
	/* send: a 16-byte descriptor of which only 12 bytes are there; a host buffer with room for the guest's 12 but not the host's 16 */
	memcpy(m, host64, sizeof host64);
	CHECK(guest_mach_send_prepare(&x, m, 28 + 12 + 12, h, sizeof h, &n, &st) == MACH_SEND_MSG_TOO_SMALL, "x86_64 descriptor end beyond the message");
	memcpy(m, i386msg, sizeof i386msg);
	CHECK(guest_mach_send_prepare(&i3, m, sizeof i386msg, h, 28 + 12 + 15, &n, &st) == MACH_SEND_TOO_LARGE, "host capacity for the second descriptor");
	CHECK(guest_mach_send_prepare(&i3, m, sizeof i386msg, h, 28 + 12 + 16 + 8 - 1, &n, &st) == MACH_SEND_TOO_LARGE, "host capacity for the body");
	CHECK(guest_mach_send_prepare(&i3, m, sizeof i386msg, h, 28 + 12 + 16 + 8, &n, &st) == MACH_MSG_SUCCESS && n == 64, "host capacity exactly enough");
	/* receive: the same host message cut in the descriptors, a count beyond it, a type that is none, a trailer beyond the buffer */
	struct { const char *what; uint32_t at, v, hsize, hlen; kern_return_t kr; } rows[] = {
		{ "descriptor end", 0, 0, 52, 60, MACH_RCV_INVALID_DATA }, /* also caught by the total; the row pins the result */
		{ "descriptor count", 28 - 4, 1000, 64, 72, MACH_RCV_INVALID_DATA },
		{ "descriptor type", 28 + 8, 0x07000000u, 64, 72, MACH_RCV_INVALID_TYPE },
		{ "trailer beyond the buffer", 0, 0, 64, 64 + 20, MACH_RCV_INVALID_DATA },
	};
	for (unsigned i = 0; i < sizeof rows / sizeof *rows; i++) {
		memcpy(h, host32, sizeof host32);
		memcpy(h + rows[i].hsize, trl, 8);
		if (rows[i].at) put_n(h + rows[i].at, rows[i].v, 4, false);
		put_n(h + 4, rows[i].hsize, 4, false);
		if (i == 3) put_n(h + rows[i].hsize + 4, 68, 4, false);
		kern_return_t kr = guest_mach_recv_convert(&i3, h, rows[i].hlen, g, sizeof g, &gt);
		CHECK(kr == rows[i].kr, "receive, %s: kr=%#x", rows[i].what, kr);
	}
	CHECK(child_ok(cut_descriptor), "receive: count 3 with the second descriptor cut is refused without reading past the buffer");
	CHECK(child_ok(destroy_long), "destroy: a size field beyond hlen frees the region and reads nothing past hlen");
	CHECK(child_ok(destroy_count), "destroy: a descriptor count beyond the message");
	CHECK(child_ok(destroy_type), "destroy: a descriptor of no type frees what came before");
	CHECK(child_ok(no_can_unmap), "can_unmap NULL: ranges are pinned, sent and unmapped without a question");
	/* a send that ends in any code but the three the module knows unmaps nothing */
	static const kern_return_t codes[] = { MACH_SEND_INVALID_TYPE, MACH_SEND_TOO_LARGE, MACH_SEND_INVALID_DEST, MACH_SEND_NO_BUFFER, MACH_SEND_MSG_TOO_SMALL };
	for (unsigned i = 0; i < sizeof codes / sizeof *codes; i++) {
		reset_ctx();
		CHECK(guest_mach_send_prepare(&i3, ool_i386, sizeof ool_i386, h, sizeof h, &n, &st) == MACH_MSG_SUCCESS, "prepare");
		guest_mach_send_finish(&i3, &st, codes[i], h, g);
		CHECK(nunmapped == 0 && pins == 0, "send ended %#x: %d unmaps", codes[i], nunmapped);
	}
}

/* no malloc block survives a send or a receive */
static void no_leaks(void)
{
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
	return; /* AddressSanitizer's allocator keeps freed blocks in quarantine: its own run reports leaks and misuse instead */
#endif
#endif
	for (unsigned c = 0; c < 3; c++) {
		struct guest_mach gm = mk(cases[c].abi);
		uint8_t h[256], g[256]; uint32_t n; struct guest_mach_send st;
		malloc_statistics_t a, b;
		for (int round = 0; round < 2; round++) {
			if (round == 1) malloc_zone_statistics(NULL, &a);
			for (int i = 0; i < 500; i++) {
				reset_ctx();
				guest_mach_send_prepare(&gm, ool_cases[c].img, ool_cases[c].size, h, sizeof h, &n, &st);
				guest_mach_send_finish(&gm, &st, MACH_SEND_TIMED_OUT, h, g);
				guest_mach_send_prepare(&gm, ool_cases[c].img, ool_cases[c].size, h, sizeof h, &n, &st);
				guest_mach_send_finish(&gm, &st, MACH_MSG_SUCCESS, h, g);
			}
		}
		malloc_zone_statistics(NULL, &b);
		CHECK(b.blocks_in_use < a.blocks_in_use + 100, "%s: %u malloc blocks left by 1000 sends", cases[c].name, (unsigned)(b.blocks_in_use - a.blocks_in_use));
	}
}

/* a received region above 4 GiB: fine for an x86_64 guest, a full window for the others */
static void recv_high(void)
{
	for (unsigned c = 0; c < 3; c++) {
		const struct abi_case *k = &cases[c];
		struct guest_mach gm = mk(k->abi);
		reset_ctx();
		map_next = 0x100000000ull; map_limit = 1ull << 40;
		struct model m = { .bits = MACH_MSGH_BITS_COMPLEX, .nd = 1 };
		m.d[0] = (typeof(m.d[0])){ 2, 0, 0, 0, 0x30, 0, 0, 0, 1 };
		uint8_t *s = host_region(0x30, 3, false);
		uint64_t hr[1] = { (uintptr_t)s };
		uint8_t r[64], back[64]; uint32_t hoff[1], hs = render(&m, r, true, false, hr, false, hoff), gt = 0;
		put_n(r + hs, 0, 4, false); put_n(r + hs + 4, 8, 4, false);
		kern_return_t kr = guest_mach_recv_convert(&gm, r, hs + 8, back, sizeof back, &gt);
		if (k->abi == GM_ABI_X86_64) CHECK(kr == MACH_MSG_SUCCESS && win[0x91000 + 5] == (uint8_t)(5 * 7 + 3), "x86_64 accepts a region above 4 GiB: kr=%#x", kr);
		else CHECK(kr == (MACH_RCV_BODY_ERROR | MACH_MSG_VM_SPACE) && nunmapped == 1 && unmapped[0].a == 0x100000000ull && gone((uintptr_t)s) && pin_calls == 0, "%s refuses it: kr=%#x, %d unmaps, %d pins", k->name, kr, nunmapped, pin_calls);
	}
}

int main(void)
{
	win = mmap(NULL, WIN, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	guard = mmap(NULL, WIN, PROT_NONE, MAP_ANON | MAP_PRIVATE, -1, 0);
	if (win == MAP_FAILED || guard == MAP_FAILED) { puts("FAIL: mmap"); return 2; }
	fixed_inline();
	sizes_and_errors();
	fixed_ool();
	ool_edges();
	random_msgs();
	failed_sends();
	big_dealloc();
	invalid_right();
	many_descriptors();
	port_array_totals();
	ownership();
	slot_refusal();
	restore_cases();
	unmap_rules();
	CHECK(child_ok(zero_address), "a returned array at address 0 is never read; memory at address 0 gets its length back");
	top_of_32_bits();
	bounds();
	no_leaks();
	recv_high();
	CHECK(bad_unpin == 0, "%d unpins matched no pin (wrong range)", bad_unpin);
	printf("%s: %d checks, %d failed\n", fails ? "FAIL" : "ok", checks, fails);
	return fails ? 1 : 0;
}
