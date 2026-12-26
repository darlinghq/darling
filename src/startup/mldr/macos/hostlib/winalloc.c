/* SPDX-License-Identifier: GPL-3.0-only */
/* See winalloc.h. A sorted array of disjoint used ranges, adjacent ranges of one owner always merged. Every change
 * goes through edit(), which builds the replacement (including the merges with both neighbours) in a static scratch,
 * checks the table has room for the merged result, and only then splices, so a full table is reported with nothing
 * changed. */
#include "winalloc.h"
#include "../gmem.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct range {
    uint64_t lo, hi;
    uint32_t owner;
};

static struct range g_r[WIN_MAX_RANGES];
static struct range g_scratch[WIN_MAX_RANGES + 5];
static size_t g_n;
static uint64_t g_lo, g_hi;
static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;
/* the holder's pthread_self() as an integer, 0 when free: atomic so need_lock may read it without the mutex */
static _Atomic uintptr_t g_holder;

void win_lock(void) {
    pthread_mutex_lock(&g_mu);
    atomic_store_explicit(&g_holder, (uintptr_t)pthread_self(), memory_order_relaxed);
}

void win_unlock(void) {
    atomic_store_explicit(&g_holder, 0, memory_order_relaxed);
    pthread_mutex_unlock(&g_mu);
}

/* Only the holder ever stores its own id, so a thread that does not hold the lock never reads its own id here. */
static void need_lock(const char *fn) {
    if (atomic_load_explicit(&g_holder, memory_order_relaxed) == (uintptr_t)pthread_self()) return;
    fprintf(stderr, "winalloc: %s called without win_lock\n", fn);
    abort();
}

static uint64_t round_up(uint64_t v) { return (v + (GMEM_PAGE - 1)) & ~(uint64_t)(GMEM_PAGE - 1); }

/* [addr, addr+len) rounded up to pages and clamped to the area; returns 0 if nothing is left */
static int clamp(uint64_t addr, uint64_t len, uint64_t *a, uint64_t *b) {
    if (!len || addr >= g_hi) return 0;
    uint64_t end = len > UINT64_MAX - addr - (GMEM_PAGE - 1) ? g_hi : round_up(addr + len);
    *a = addr < g_lo ? g_lo : addr;
    *b = end > g_hi ? g_hi : end;
    return *a < *b;
}

/* first index whose range ends after a */
static size_t first_after(uint64_t a) {
    size_t lo = 0, hi = g_n;
    while (lo < hi) {
        size_t m = lo + (hi - lo) / 2;
        if (g_r[m].hi > a) hi = m; else lo = m + 1;
    }
    return lo;
}

int win_init(uint64_t area_lo, uint64_t area_hi) {
    need_lock("win_init");
    if (area_lo >= area_hi || (area_lo & (GMEM_PAGE - 1)) || (area_hi & (GMEM_PAGE - 1))) return WIN_EINVAL;
    g_lo = area_lo;
    g_hi = area_hi;
    g_n = 0;
    return 0;
}

/* Within [a, b), already clamped and page aligned. fill: the whole of [a, b) becomes `owner`'s. Otherwise the parts
 * held by `owner` (any owner if 0) are freed. */
static int edit(uint64_t a, uint64_t b, uint32_t owner, int fill) {
    size_t i = first_after(a), j = i, np = 0;
    while (j < g_n && g_r[j].lo < b) j++;
    size_t start = i ? i - 1 : 0, end = j < g_n ? j + 1 : j;
    if (i) g_scratch[np++] = g_r[i - 1];
    if (fill) {
        if (i < j && g_r[i].lo < a) g_scratch[np++] = (struct range){g_r[i].lo, a, g_r[i].owner};
        g_scratch[np++] = (struct range){a, b, owner};
        if (i < j && g_r[j - 1].hi > b) g_scratch[np++] = (struct range){b, g_r[j - 1].hi, g_r[j - 1].owner};
    } else {
        for (size_t k = i; k < j; k++) {
            struct range r = g_r[k];
            if (owner && r.owner != owner) {
                g_scratch[np++] = r;
                continue;
            }
            if (r.lo < a) g_scratch[np++] = (struct range){r.lo, a, r.owner};
            if (r.hi > b) g_scratch[np++] = (struct range){b, r.hi, r.owner};
        }
    }
    if (j < g_n) g_scratch[np++] = g_r[j];
    size_t w = 0;
    for (size_t k = 0; k < np; k++) {
        if (w && g_scratch[w - 1].owner == g_scratch[k].owner && g_scratch[w - 1].hi == g_scratch[k].lo)
            g_scratch[w - 1].hi = g_scratch[k].hi;
        else g_scratch[w++] = g_scratch[k];
    }
    if (start + w + (g_n - end) > WIN_MAX_RANGES) return WIN_ETABLE;
    memmove(&g_r[start + w], &g_r[end], (g_n - end) * sizeof g_r[0]);
    memcpy(&g_r[start], g_scratch, w * sizeof g_r[0]);
    g_n = start + w + (g_n - end);
    return 0;
}

int win_alloc(uint64_t len, uint64_t align, uint32_t owner, uint64_t *out) {
    need_lock("win_alloc");
    if (!g_hi || !owner || !out || !len) return WIN_EINVAL;
    if (!align) align = GMEM_PAGE;
    if ((align & (align - 1)) || align < GMEM_PAGE) return WIN_EINVAL;
    if (len > g_hi - g_lo) return WIN_ENOMEM;
    len = round_up(len);
    uint64_t s = g_lo;
    for (size_t k = 0; k <= g_n; k++) {
        uint64_t e = k < g_n ? g_r[k].lo : g_hi;
        uint64_t c = (s + (align - 1)) & ~(align - 1);
        if (c >= s && c < e && e - c >= len) {
            int rc = edit(c, c + len, owner, 1);
            if (rc) return rc;
            *out = c;
            return 0;
        }
        if (k < g_n) s = g_r[k].hi;
    }
    return WIN_ENOMEM;
}

int win_reserve(uint64_t addr, uint64_t len, uint32_t owner) {
    need_lock("win_reserve");
    uint64_t a, b;
    if (!g_hi || !owner || (addr & (GMEM_PAGE - 1))) return WIN_EINVAL;
    if (!clamp(addr, len, &a, &b)) return 0;
    return edit(a, b, owner, 1);
}

int win_free(uint64_t addr, uint64_t len, uint32_t owner_or_any) {
    need_lock("win_free");
    uint64_t a, b;
    if (!g_hi || (addr & (GMEM_PAGE - 1))) return WIN_EINVAL;
    if (!clamp(addr, len, &a, &b)) return 0;
    return edit(a, b, owner_or_any, 0);
}

uint32_t win_owner_at(uint64_t addr) {
    need_lock("win_owner_at");
    if (addr < g_lo || addr >= g_hi) return 0;
    size_t k = first_after(addr);
    return k < g_n && g_r[k].lo <= addr ? g_r[k].owner : 0;
}

int win_owned(uint64_t addr, uint64_t len, uint32_t tag) {
    need_lock("win_owned");
    if (!tag || !len || addr < g_lo || addr >= g_hi || len > g_hi - addr) return 0;
    size_t k = first_after(addr);
    return k < g_n && g_r[k].owner == tag && g_r[k].lo <= addr && g_r[k].hi >= addr + len;
}

size_t win_nranges(void) {
    need_lock("win_nranges");
    return g_n;
}
size_t win_capacity(void) { return WIN_MAX_RANGES; }
