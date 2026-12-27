/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest memory layer: 4K guest pages over 16K host pages. Rules in GMEM.md. */
#include "gmem.h"
#include "sys_host.h"
#include "host/ha_cpu.h"
#include "host/ha_jit.h"

#define S_MAP 8u   /* table byte: bits 0-2 prot, S_MAP mapped, S_SHR shared file mapping */
#define S_SHR 16u
#define PERM 7u
#define HP_PAGES (GMEM_HOST_PAGE / GMEM_PAGE)
#define NOMAP_FLAGS (MAP_PRIVATE | MAP_ANON | MAP_FIXED)

enum { K_MAP, K_UNMAP, K_PROT };
struct op { uint64_t i0, i1; int kind; unsigned prot; };

static uint64_t g_base, g_size;
static uint8_t *g_tab;
static uint64_t g_tabsz;
static int g_strict;
static uint16_t *g_ref;  /* raises in force per host page */
static uint8_t *g_pend;  /* unmapped while raised: host includes RW until the last lower cleans up */
static uint32_t *g_gen;  /* changes per host page, so a retry is bounded by its own page only */
static uint8_t *g_stale; /* a release or clear failed: unmapped 4K pages may hold old memory, even a file's */
static uint64_t g_lock;

#define GEN(h) g_gen[h]

static int is_err(long r) { return r < 0 && r > -4096; }

static void die(const char *m, long n)
{
	sys_write(2, m, n);
	sys_exit(70);
}
#define DIE(m) die("gmem: " m "\n", sizeof("gmem: " m "\n") - 1)

/* The lock word is the owner, so a fault under the lock ends the process instead of spinning in the handler. */
static void lock(void)
{
	uint64_t me = ha_cpu_thread_id(), seen = 0;
	while (!__atomic_compare_exchange_n(&g_lock, &seen, me, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) {
		if (seen == me) DIE("fault while holding the table lock");
		seen = 0;
		ha_cpu_pause();
	}
}

static void unlock(void) { __atomic_store_n(&g_lock, 0, __ATOMIC_RELEASE); }

/* Under the lock: the table or the protection of these host pages is about to differ. */
static void changed(uint64_t h0, uint64_t h1)
{
	for (uint64_t h = h0; h <= h1; h++) __atomic_store_n(&GEN(h), GEN(h) + 1, __ATOMIC_RELAXED);
}

static unsigned nstate(uint64_t i, const struct op *o)
{
	unsigned s = g_tab[i];
	if (!o || i < o->i0 || i >= o->i1) return s;
	if (o->kind == K_MAP) return S_MAP | o->prot;
	if (o->kind == K_UNMAP) return 0;
	return (s & ~PERM) | o->prot;
}

/* union of the mapped pages of host page h under overlay o; *selfwx: one page itself asks W|X */
static unsigned hunion(uint64_t h, const struct op *o, int *selfwx, unsigned *nmapped)
{
	unsigned u = 0, n = 0;
	for (unsigned k = 0; k < HP_PAGES; k++) {
		unsigned s = nstate(h * HP_PAGES + k, o);
		if (!(s & S_MAP)) continue;
		n++;
		u |= s & PERM;
		if (selfwx && (s & (GMEM_PROT_WRITE | GMEM_PROT_EXEC)) == (GMEM_PROT_WRITE | GMEM_PROT_EXEC)) *selfwx = 1;
	}
	if (nmapped) *nmapped = n;
	return u;
}

static unsigned hinter(uint64_t h, const struct op *o)
{
	unsigned u = PERM;
	for (unsigned k = 0; k < HP_PAGES; k++) {
		unsigned s = nstate(h * HP_PAGES + k, o);
		u &= (s & S_MAP) ? (s & PERM) : 0;
	}
	return u;
}

static unsigned hprot(uint64_t h, const struct op *o)
{
	if (g_pend[h]) return (hunion(h, o, 0, 0) | GMEM_PROT_READ | GMEM_PROT_WRITE) & ~GMEM_PROT_EXEC;
	return g_strict && !g_ref[h] ? hinter(h, o) : hunion(h, o, 0, 0);
}

static uint64_t haddr(uint64_t h) { return g_base + h * GMEM_HOST_PAGE; }

static long chk_range(uint64_t a, uint64_t len)
{
	if (!len || ((a | len) & (GMEM_PAGE - 1))) return GMEM_EINVAL;
	if (a + len < a) return GMEM_EOVERFLOW;
	if (a < g_base || a + len > g_base + g_size) return GMEM_ERANGE;
	return 0;
}

static long wx_check(const struct op *o)
{
	for (uint64_t h = o->i0 / HP_PAGES; h <= (o->i1 - 1) / HP_PAGES; h++) {
		int selfwx = 0;
		unsigned u = hunion(h, o, &selfwx, 0);
		if ((u & GMEM_PROT_WRITE) && (u & GMEM_PROT_EXEC) && !selfwx) return GMEM_EWXUNION;
	}
	return 0;
}

/* Set host pages [ha,hb) to their union under overlay o (mode 1: old|new without X, plus RW, for
 * copy-in). Equal runs share one mprotect. */
static long sync_prot(uint64_t ha, uint64_t hb, const struct op *o, int mode)
{
	uint64_t rs = 0, rn = 0;
	unsigned rp = 0;
	long err = 0;
	for (uint64_t h = ha; h <= hb; h++) {
		unsigned u = 0;
		if (h < hb) {
			u = hprot(h, o);
			if (mode) u = ((u | hunion(h, 0, 0, 0)) & ~GMEM_PROT_EXEC) | GMEM_PROT_READ | GMEM_PROT_WRITE;
		}
		if (rn && (h == hb || u != rp)) {
			long r = sys_mprotect((void *)haddr(rs), rn * GMEM_HOST_PAGE, rp);
			if (is_err(r) && !err) err = r;
			rn = 0;
		}
		if (h < hb) {
			if (!rn) { rs = h; rp = u; }
			rn++;
		}
	}
	return err;
}

static long reserve(uint64_t addr, uint64_t len)
{
	long r = sys_mmap((void *)addr, (long)len, 0, NOMAP_FLAGS, -1, 0);
	return is_err(r) ? r : 0;
}

static void zero_range(uint64_t a, uint64_t len)
{
	for (uint64_t *p = (uint64_t *)a; p < (uint64_t *)(a + len); p++) *p = 0;
}

/* MAP_FIXED replaces atomically, so a host access in flight hits the old or the new memory, never nothing */
static long scratch(uint64_t h)
{
	long r = sys_mmap((void *)haddr(h), GMEM_HOST_PAGE, PROT_READ | PROT_WRITE, NOMAP_FLAGS, -1, 0);
	return is_err(r) ? r : 0;
}

/* Every release of host pages: a raised page gets scratch memory, the rest go back to the reservation. */
static long release(uint64_t hs, uint64_t hn)
{
	long err = 0;
	for (uint64_t h = hs, run = hs; h <= hs + hn; h++) {
		if (h < hs + hn && !g_ref[h]) { g_pend[h] = 0; continue; }
		if (h > run) {
			long r = reserve(haddr(run), (h - run) * GMEM_HOST_PAGE);
			if (r && !err) err = r;
			for (uint64_t i = run; i < h; i++) g_stale[i] = r != 0;
		}
		run = h + 1;
		if (h == hs + hn) break;
		long r = scratch(h);
		if (r && !err) err = r;
		g_stale[h] = r != 0;
		g_pend[h] = 1;
	}
	return err;
}

static void zero_unmapped(uint64_t h, const struct op *o)
{
	for (unsigned k = 0; k < HP_PAGES; k++)
		if (!(nstate(h * HP_PAGES + k, o) & S_MAP)) zero_range(haddr(h) + k * GMEM_PAGE, GMEM_PAGE);
}

/* The last lower of a page unmapped while raised: what was written into the holes meanwhile goes away. */
static long finish_pending(uint64_t h)
{
	unsigned n;
	hunion(h, 0, 0, &n);
	if (n) {
		long r = sys_mprotect((void *)haddr(h), GMEM_HOST_PAGE, PROT_READ | PROT_WRITE);
		if (is_err(r)) return r;
		zero_unmapped(h, 0);
	}
	g_pend[h] = 0;
	if (!n) return release(h, 1);
	long r = sys_mprotect((void *)haddr(h), GMEM_HOST_PAGE, hprot(h, 0));
	return is_err(r) ? r : 0;
}

static long lower_locked(uint64_t h0, uint64_t h1)
{
	long err = 0;
	for (uint64_t h = h0; h <= h1; h++) {
		if (!g_ref[h]) DIE("unpin without a pin");
		if (--g_ref[h]) continue;
		long r = 0;
		if (g_pend[h]) { changed(h, h); r = finish_pending(h); }
		else if (g_strict) {
			unsigned u = hunion(h, 0, 0, 0), inter = hinter(h, 0);
			if (u != inter) { changed(h, h); r = sys_mprotect((void *)haddr(h), GMEM_HOST_PAGE, inter); }
		}
		if (is_err(r) && !err) err = r;
	}
	return err ? GMEM_EIO : 0;
}

static long raise_locked(uint64_t h0, uint64_t h1)
{
	for (uint64_t h = h0; h <= h1; h++) {
		long r = 0;
		if (g_ref[h] == 0xffff) r = GMEM_ENOMEM;
		else if (!g_ref[h] && g_strict) {
			unsigned u = hunion(h, 0, 0, 0);
			if (u != hinter(h, 0)) { changed(h, h); r = sys_mprotect((void *)haddr(h), GMEM_HOST_PAGE, u); }
		}
		if (is_err(r)) {
			if (h > h0 && lower_locked(h0, h - 1)) r = GMEM_EIO;
			return r;
		}
		g_ref[h]++;
	}
	return 0;
}

static uint64_t hindex(uint64_t a) { return (a - g_base) / GMEM_HOST_PAGE; }

static void icache_inval(uint64_t a, uint64_t len)
{
	int raised = raise_locked(hindex(a), hindex(a + len - 1)) == 0;
	ha_jit_icache_inval(a, len);
	if (raised) (void)lower_locked(hindex(a), hindex(a + len - 1));
}

static void commit(const struct op *o, unsigned shr)
{
	for (uint64_t i = o->i0; i < o->i1; i++) g_tab[i] = (uint8_t)(nstate(i, o) | (o->kind == K_MAP ? shr : 0));
}

long gmem_init(uint64_t base, uint64_t size)
{
	if (g_tab) return GMEM_EBUSY;
	if (!size || ((base | size) & (GMEM_HOST_PAGE - 1))) return GMEM_EINVAL;
	if (base + size < base) return GMEM_EOVERFLOW;
	/* one byte per guest page; then a change record, a count, a pending and a stale byte per host page */
	uint64_t np = size / GMEM_PAGE, nh = size / GMEM_HOST_PAGE, tsz = np + nh * 8;
	long t = sys_mmap(0, (long)tsz, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	if (is_err(t)) return t;
	long w = sys_mmap((void *)base, (long)size, 0, MAP_PRIVATE | MAP_ANON, -1, 0);
	if (is_err(w)) { sys_munmap((void *)t, (long)tsz); return w; }
	if ((uint64_t)w != base) {
		sys_munmap((void *)w, (long)size);
		sys_munmap((void *)t, (long)tsz);
		return GMEM_EADDRNOTAVAIL;
	}
	g_base = base; g_size = size; g_tab = (uint8_t *)t; g_tabsz = tsz; g_strict = 0;
	g_gen = (uint32_t *)(void *)(g_tab + np); /* np is a multiple of 4 */
	g_ref = (uint16_t *)(void *)(g_gen + nh);
	g_pend = (uint8_t *)(g_ref + nh);
	g_stale = g_pend + nh;
	return 0;
}

/* teardown for the tests; the launcher never unmaps its window */
long gmem_fini(void)
{
	if (!g_tab) return GMEM_EINVAL;
	sys_munmap((void *)g_base, (long)g_size);
	sys_munmap(g_tab, (long)g_tabsz);
	g_tab = 0; g_base = g_size = g_tabsz = 0; g_strict = 0;
	return 0;
}

static long map_shared(const struct op *o, uint64_t a, uint64_t len, long fd, long off)
{
	uint64_t st[18]; /* struct stat: st_size is at byte 96 */
	long r = sys_call6(339, fd, (long)st, 0, 0, 0, 0);
	if (is_err(r)) return r;
	if ((uint64_t)off + len - GMEM_HOST_PAGE >= st[12]) return GMEM_EINVAL; /* last host page must start inside the file */
	r = sys_mmap((void *)a, (long)len, o->prot & ~GMEM_PROT_EXEC, MAP_FIXED | 1 /* MAP_SHARED */, fd, off);
	if (!is_err(r) && (o->prot & GMEM_PROT_EXEC)) r = sys_mprotect((void *)a, (long)len, o->prot);
	uint64_t h0 = o->i0 / HP_PAGES, hn = o->i1 / HP_PAGES - h0;
	if (is_err(r)) return release(h0, hn) ? GMEM_EIO : r;
	/* the replaced pages are the file's now: keeping RW on them would fail or reach the file */
	for (uint64_t h = h0; h < h0 + hn; h++) g_pend[h] = 0;
	for (uint64_t h = h0; h < h0 + hn; h++) g_stale[h] = 0;
	commit(o, S_SHR);
	return 0;
}

/* drop host pages that hold no mapped 4K page, so they are not left resident */
static long release_empty(uint64_t h0, uint64_t h1)
{
	uint64_t rs = 0, rn = 0;
	long err = 0;
	for (uint64_t h = h0; h <= h1; h++) {
		unsigned n = 1;
		if (h < h1) hunion(h, 0, 0, &n);
		if (rn && (n || h == h1)) { if (release(rs, rn)) err = GMEM_EIO; rn = 0; }
		if (!n && h < h1) { if (!rn) rs = h; rn++; }
	}
	return err;
}

static long map_copy(const struct op *o, uint64_t a, uint64_t len, long fd, long off, int anon)
{
	uint64_t h0 = o->i0 / HP_PAGES, h1 = (o->i1 - 1) / HP_PAGES + 1;
	long r = 0;
	/* a raised page may have taken late writes into the holes this map fills */
	for (uint64_t h = h0; h < h1; h++) {
		if (!g_pend[h] && !g_stale[h]) continue;
		unsigned n;
		hunion(h, 0, 0, &n);
		if (g_stale[h] && !n) { /* never zeroed in place: it may still be a shared file, so it is replaced */
			r = scratch(h);
			if (r) return r;
		} else { /* mapped 4K pages keep the host page private (shared maps go whole), so clearing the holes is safe */
			r = sys_mprotect((void *)haddr(h), GMEM_HOST_PAGE, PROT_READ | PROT_WRITE);
			if (is_err(r)) return r;
			zero_unmapped(h, 0);
		}
	}
	r = 0;
	if (!anon) {
		r = sync_prot(h0, h1, o, 1);
		for (uint64_t n = 0; !is_err(r) && n < len;) {
			long chunk = len - n > (1UL << 30) ? (1L << 30) : (long)(len - n); /* the host refuses counts over INT_MAX */
			long k = sys_pread(fd, (void *)(a + n), chunk, off + (long)n);
			if (k <= 0) { if (k < 0) r = k; break; } /* EOF: the rest stays zero */
			n += (uint64_t)k;
		}
	}
	if (!is_err(r)) r = sync_prot(h0, h1, o, 0);
	if (is_err(r)) {
		/* undo: freed pages must read zero, so clear them while the host page is writable */
		int lost = 0;
		if (!anon) {
			if (sync_prot(h0, h1, o, 1)) lost = 1;
			else zero_range(a, len);
		}
		if (sync_prot(h0, h1, 0, 0)) lost = 1;
		if (lost) for (uint64_t h = h0; h < h1; h++) g_stale[h] = 1; /* a release below clears it again */
		if (release_empty(h0, h1)) lost = 1;
		return lost ? GMEM_EIO : r;
	}
	for (uint64_t h = h0; h < h1; h++) g_stale[h] = 0;
	commit(o, 0);
	if (!anon && (o->prot & GMEM_PROT_EXEC)) icache_inval(a, len); /* a resident neighbour keeps the page, so the copy can run stale */
	return 0;
}

static long map_locked(uint64_t addr, uint64_t len, unsigned prot, unsigned flags, long fd, long off)
{
	if (!g_tab) return GMEM_EINVAL;
	unsigned vis = flags & (GMEM_MAP_SHARED | GMEM_MAP_PRIVATE);
	int anon = !!(flags & GMEM_MAP_ANON);
	if ((prot & ~PERM) || (flags & ~(GMEM_MAP_SHARED | GMEM_MAP_PRIVATE | GMEM_MAP_ANON))) return GMEM_EINVAL;
	if (vis != GMEM_MAP_SHARED && vis != GMEM_MAP_PRIVATE) return GMEM_EINVAL;
	if (anon && vis == GMEM_MAP_SHARED) return GMEM_EINVAL;
	if (!anon && (off < 0 || (off & (GMEM_PAGE - 1)))) return GMEM_EINVAL;
	if (vis == GMEM_MAP_SHARED && ((addr | len | (uint64_t)off) & (GMEM_HOST_PAGE - 1))) return GMEM_EINVAL;
	long r = chk_range(addr, len);
	if (r) return r;
	struct op o = { (addr - g_base) / GMEM_PAGE, (addr - g_base + len) / GMEM_PAGE, K_MAP, prot };
	for (uint64_t i = o.i0; i < o.i1; i++) if (g_tab[i] & S_MAP) return GMEM_EEXIST;
	r = wx_check(&o);
	if (r) return r;
	changed(o.i0 / HP_PAGES, (o.i1 - 1) / HP_PAGES);
	r = vis == GMEM_MAP_SHARED ? map_shared(&o, addr, len, fd, off) : map_copy(&o, addr, len, fd, off, anon);
	return r ? r : (long)addr;
}

long gmem_map(uint64_t addr, uint64_t len, unsigned prot, unsigned flags, long fd, long off)
{
	lock();
	long r = map_locked(addr, len, prot, flags, fd, off);
	unlock();
	return r;
}

static long protect_locked(uint64_t addr, uint64_t len, unsigned prot)
{
	if (!g_tab || (prot & ~PERM)) return GMEM_EINVAL;
	long r = chk_range(addr, len);
	if (r) return r;
	struct op o = { (addr - g_base) / GMEM_PAGE, (addr - g_base + len) / GMEM_PAGE, K_PROT, prot };
	for (uint64_t i = o.i0; i < o.i1; i++) if (!(g_tab[i] & S_MAP)) return GMEM_ENOMEM;
	r = wx_check(&o);
	if (r) return r;
	changed(o.i0 / HP_PAGES, (o.i1 - 1) / HP_PAGES);
	r = sync_prot(o.i0 / HP_PAGES, (o.i1 - 1) / HP_PAGES + 1, &o, 0);
	if (is_err(r)) return sync_prot(o.i0 / HP_PAGES, (o.i1 - 1) / HP_PAGES + 1, 0, 0) ? GMEM_EIO : r;
	commit(&o, 0);
	if (prot & GMEM_PROT_EXEC) icache_inval(addr, len);
	return 0;
}

long gmem_protect(uint64_t addr, uint64_t len, unsigned prot)
{
	lock();
	long r = protect_locked(addr, len, prot);
	unlock();
	return r;
}

static long unmap_locked(uint64_t addr, uint64_t len)
{
	if (!g_tab) return GMEM_EINVAL;
	long r = chk_range(addr, len);
	if (r) return r;
	struct op o = { (addr - g_base) / GMEM_PAGE, (addr - g_base + len) / GMEM_PAGE, K_UNMAP, 0 };
	uint64_t h0 = o.i0 / HP_PAGES, h1 = (o.i1 - 1) / HP_PAGES + 1;
	for (uint64_t h = h0; h < h1; h++) { /* a shared host page goes whole or not at all */
		unsigned shr = 0, in = 0;
		for (unsigned k = 0; k < HP_PAGES; k++) {
			uint64_t i = h * HP_PAGES + k;
			shr |= g_tab[i] & S_SHR;
			in += i >= o.i0 && i < o.i1;
		}
		if (shr && in != HP_PAGES) return GMEM_EINVAL;
	}
	long err = 0;
	uint64_t rs = 0, rn = 0;
	for (uint64_t h = h0; h < h1; h++) {
		unsigned oldm, newm;
		hunion(h, 0, 0, &oldm);
		hunion(h, &o, 0, &newm);
		unsigned old = hprot(h, 0), nw = hprot(h, &o), cur = old;
		if (oldm == newm) continue; /* nothing mapped in range */
		changed(h, h);
		if (!newm) { /* release() puts scratch memory under a raised page */
			if (rn && h == rs + rn) { rn++; continue; }
			r = release(rs, rn);
			if (r && !err) err = r;
			rs = h; rn = 1;
			continue;
		}
		if (g_ref[h]) { g_pend[h] = 1; nw = hprot(h, &o); }
		if (!(old & GMEM_PROT_WRITE)) {
			r = sys_mprotect((void *)haddr(h), GMEM_HOST_PAGE, GMEM_PROT_READ | GMEM_PROT_WRITE);
			if (is_err(r)) { if (!err) err = r; g_stale[h] = 1; continue; } /* cannot clear: report, do not fault */
			cur = GMEM_PROT_READ | GMEM_PROT_WRITE;
		}
		for (unsigned k = 0; k < HP_PAGES; k++) {
			uint64_t i = h * HP_PAGES + k;
			if (i >= o.i0 && i < o.i1) zero_range(g_base + i * GMEM_PAGE, GMEM_PAGE);
		}
		if (cur != nw) {
			r = sys_mprotect((void *)haddr(h), GMEM_HOST_PAGE, nw);
			if (is_err(r)) { g_stale[h] = 1; if (!err) err = r; } /* left writable */
		}
	}
	r = release(rs, rn);
	if (r && !err) err = r;
	commit(&o, 0);
	return err ? GMEM_EIO : 0; /* never the host's code: its EINVAL would read as a refusal */
}

long gmem_unmap(uint64_t addr, uint64_t len)
{
	lock();
	long r = unmap_locked(addr, len);
	unlock();
	return r;
}

static long query_locked(uint64_t addr)
{
	if (!g_tab) return GMEM_EINVAL;
	if (addr < g_base || addr >= g_base + g_size) return GMEM_ERANGE;
	unsigned s = g_tab[(addr - g_base) / GMEM_PAGE];
	return (s & S_MAP) ? (long)(s & PERM) : GMEM_ENOMEM;
}

long gmem_query(uint64_t addr)
{
	lock();
	long r = query_locked(addr);
	unlock();
	return r;
}

static long check_locked(uint64_t addr, uint64_t len, unsigned access)
{
	if (!g_tab || (access & ~PERM)) return GMEM_EINVAL;
	if (!len) return 0;
	if (addr + len < addr) return GMEM_EOVERFLOW;
	if (addr < g_base || addr + len > g_base + g_size) return GMEM_ERANGE;
	for (uint64_t i = (addr - g_base) / GMEM_PAGE; i <= (addr - g_base + len - 1) / GMEM_PAGE; i++) {
		unsigned s = g_tab[i];
		if (!(s & S_MAP)) return GMEM_EFAULT;
		if ((s & access) != access) return GMEM_EACCES;
	}
	return 0;
}

long gmem_check(uint64_t addr, uint64_t len, unsigned access)
{
	lock();
	long r = check_locked(addr, len, access);
	unlock();
	return r;
}

static long set_strict_locked(int on)
{
	if (!g_tab) return GMEM_EINVAL;
	g_strict = !!on;
	long err = 0;
	uint64_t nh = g_size / GMEM_HOST_PAGE;
	for (uint64_t h = 0; h < nh; h++) {
		uint64_t i0 = h * HP_PAGES;
		if (!(g_tab[i0] | g_tab[i0 + 1] | g_tab[i0 + 2] | g_tab[i0 + 3])) continue;
		unsigned u = hunion(h, 0, 0, 0), inter = hinter(h, 0);
		if (u == inter) continue;
		changed(h, h);
		long r = sys_mprotect((void *)haddr(h), GMEM_HOST_PAGE, hprot(h, 0));
		if (is_err(r) && !err) err = r;
	}
	return err ? GMEM_EIO : 0;
}

long gmem_set_strict(int on)
{
	lock();
	long r = set_strict_locked(on);
	unlock();
	return r;
}

long gmem_host_prot(uint64_t addr, unsigned *u_out, unsigned *i_out)
{
	long r = 0;
	lock();
	if (!g_tab) r = GMEM_EINVAL;
	else if (addr >= g_base + g_size || addr < g_base) r = GMEM_ERANGE;
	else {
		uint64_t h = hindex(addr);
		if (u_out) *u_out = hunion(h, 0, 0, 0);
		if (i_out) *i_out = hinter(h, 0);
	}
	unlock();
	return r;
}

static long span_check(uint64_t addr, uint64_t len)
{
	if (!g_tab) return GMEM_EINVAL;
	if (len > ~0ULL - addr) return GMEM_EOVERFLOW;
	if (addr >= g_base + g_size || addr < g_base || len > g_base + g_size - addr) return GMEM_ERANGE;
	return 0;
}

long gmem_host_sync(uint64_t addr, uint64_t len, int use_union)
{
	if (!len) return 0;
	lock();
	long r = span_check(addr, len);
	if (!r) {
		uint64_t h0 = hindex(addr), h1 = hindex(addr + len - 1);
		r = use_union ? raise_locked(h0, h1) : lower_locked(h0, h1);
	}
	unlock();
	return r;
}

long gmem_pin(uint64_t addr, uint64_t len, unsigned access)
{
	if (!len) return 0;
	lock();
	long r = check_locked(addr, len, access);
	if (!r) r = raise_locked(hindex(addr), hindex(addr + len - 1));
	unlock();
	return r ? GMEM_EFAULT : 0;
}

void gmem_unpin(uint64_t addr, uint64_t len)
{
	(void)gmem_host_sync(addr, len, 0);
}

uint64_t gmem_changes(uint64_t addr)
{
	if (!g_tab || addr < g_base || addr >= g_base + g_size) return 0;
	return __atomic_load_n(&GEN(hindex(addr)), __ATOMIC_RELAXED);
}
