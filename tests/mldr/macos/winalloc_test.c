/* SPDX-License-Identifier: GPL-3.0-only */
/* Model test for winalloc: a randomised differential against a per-page owner array, plus directed cases. The model
 * is deliberately dumb (one owner byte per GMEM_PAGE page, first fit by scanning pages) so it can be checked by eye.
 * Build: cc -O2 -Wall -Wextra -Werror -I src/startup/mldr/macos tests/mldr/macos/winalloc_test.c
 *        src/startup/mldr/macos/winalloc.c   (once for each host arch). */
#include "winalloc.h"
#include "gmem.h"
#include <pthread.h>
#include <stdatomic.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int g_fail;
/* one bridge record's tag; each dh_map record gets its own */
#define BRIDGE (WIN_OWNER_BRIDGE_BASE + 1)
#define BRIDGE_REC(n) (WIN_OWNER_BRIDGE_BASE + (n))
#define CHECK(c) do { if (!(c)) { g_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

/* above 4 GiB on purpose: x86_64 guests live there */
#define BASE 0x300000000ULL
#define MPAGES 1024UL
static uint8_t m[MPAGES];

static uint64_t addr_of(size_t p) { return BASE + p * GMEM_PAGE; }

static void model_reset(void) { memset(m, 0, sizeof m); }

static int model_alloc(uint64_t len, uint64_t align, uint32_t owner, uint64_t *out) {
    size_t n = (len + GMEM_PAGE - 1) / GMEM_PAGE;
    for (size_t p = 0; p + n <= MPAGES; p++) {
        if (addr_of(p) % align) continue;
        size_t k = 0;
        while (k < n && !m[p + k]) k++;
        if (k == n) {
            memset(&m[p], owner, n);
            *out = addr_of(p);
            return 0;
        }
    }
    return WIN_ENOMEM;
}

static size_t model_runs(void) {
    size_t r = 0;
    for (size_t p = 0; p < MPAGES; p++)
        if (m[p] && (p == 0 || m[p - 1] != m[p])) r++;
    return r;
}

static void compare(const char *what, long step) {
    for (size_t p = 0; p < MPAGES; p++) {
        if (win_owner_at(addr_of(p)) != m[p] || win_owner_at(addr_of(p) + GMEM_PAGE - 1) != m[p]) {
            g_fail++;
            printf("FAIL step %ld after %s: page %zu owner %u model %u\n", step, what, p, win_owner_at(addr_of(p)), m[p]);
            exit(1);
        }
    }
    if (win_nranges() != model_runs()) {
        g_fail++;
        printf("FAIL step %ld after %s: nranges %zu model runs %zu\n", step, what, win_nranges(), model_runs());
        exit(1);
    }
}

static uint64_t rng = 0x9e3779b97f4a7c15ULL;
static uint64_t rnd(uint64_t n) {
    rng ^= rng << 13;
    rng ^= rng >> 7;
    rng ^= rng << 17;
    return rng % n;
}

static void test_random(void) {
    CHECK(win_init(BASE, BASE + MPAGES * GMEM_PAGE) == 0);
    model_reset();
    static const uint64_t aligns[] = {0, GMEM_PAGE, 2 * GMEM_PAGE, GMEM_HOST_PAGE, 16 * GMEM_PAGE, 4 * GMEM_HOST_PAGE};
    /* 16 * GMEM_PAGE is 64 KiB spelled on its own: it equals 4 * GMEM_HOST_PAGE only while GMEM_HOST_PAGE is
     * 16 KiB, and a 4 KiB host keeps this entry. */
    const unsigned naligns = sizeof aligns / sizeof aligns[0];
    for (long step = 0; step < 200000; step++) {
        const char *what;
        switch (rnd(4)) {
        case 0: { /* alloc */
            uint64_t len = 1 + rnd(40 * GMEM_PAGE), al = aligns[rnd(naligns)], a = 0, ma = 0;
            uint32_t o = 1 + rnd(2);
            int r = win_alloc(len, al, o, &a), mr = model_alloc(len, al ? al : GMEM_PAGE, o, &ma);
            CHECK(r == mr);
            if (!r && !mr) CHECK(a == ma);
            what = "alloc";
            break;
        }
        case 1: { /* reserve, sometimes straddling either area edge: it clamps like free */
            long p = (long)rnd(MPAGES + 40) - 20;
            size_t n = 1 + rnd(30);
            uint32_t o = 1 + rnd(2);
            CHECK(win_reserve(BASE + (uint64_t)((long long)p * (long long)GMEM_PAGE), n * GMEM_PAGE - rnd(GMEM_PAGE), o) == 0);
            for (size_t q = 0; q < n; q++) {
                long pg = p + (long)q;
                if (pg >= 0 && pg < (long)MPAGES) m[pg] = o;
            }
            what = "reserve";
            break;
        }
        case 2: { /* free by any or by a specific owner, possibly out of the area, with a ragged length */
            long p = (long)rnd(MPAGES + 40) - 20;
            size_t n = rnd(50);
            uint32_t o = rnd(3);
            uint64_t len = n * GMEM_PAGE - (n ? rnd(GMEM_PAGE) : 0);
            CHECK(win_free(BASE + (uint64_t)((long long)p * (long long)GMEM_PAGE), len, o) == 0);
            for (size_t q = 0; q < n; q++) {
                long pg = p + (long)q;
                if (pg >= 0 && pg < (long)MPAGES && (!o || m[pg] == o)) m[pg] = 0;
            }
            what = "free";
            break;
        }
        default: { /* free everything of one owner in a window: exercises coalescing after many splits */
            size_t p = rnd(MPAGES), n = rnd(MPAGES - p + 1);
            uint32_t o = 1 + rnd(2);
            CHECK(win_free(addr_of(p), n * GMEM_PAGE, o) == 0);
            for (size_t q = p; q < p + n; q++)
                if (m[q] == o) m[q] = 0;
            what = "free-owner";
        }
        }
        compare(what, step);
    }
}

static void test_directed(void) {
    uint64_t a, b, c;
    CHECK(win_init(BASE, BASE + 256 * GMEM_PAGE) == 0);

    /* reserve over an owned range: the new owner holds the pages, the old record's range shrinks around them */
    CHECK(win_alloc(8 * GMEM_PAGE, 0, BRIDGE, &a) == 0 && a == BASE);
    CHECK(win_reserve(a + 2 * GMEM_PAGE, 3 * GMEM_PAGE, WIN_OWNER_GUEST) == 0);
    CHECK(win_owner_at(a + GMEM_PAGE) == BRIDGE && win_owner_at(a + 2 * GMEM_PAGE) == WIN_OWNER_GUEST);
    CHECK(win_owner_at(a + 5 * GMEM_PAGE) == BRIDGE && win_nranges() == 3);
    /* the bridge freeing its whole old range must not take the guest's pages */
    CHECK(win_free(a, 8 * GMEM_PAGE, BRIDGE) == 0);
    CHECK(win_owner_at(a + 3 * GMEM_PAGE) == WIN_OWNER_GUEST && win_owner_at(a) == 0 && win_owner_at(a + 7 * GMEM_PAGE) == 0);
    CHECK(win_nranges() == 1);

    /* partial free in the middle splits, then the hole is reusable and freeing the rest coalesces back */
    CHECK(win_init(BASE, BASE + 64 * GMEM_PAGE) == 0);
    CHECK(win_alloc(16 * GMEM_PAGE, 0, WIN_OWNER_GUEST, &a) == 0);
    CHECK(win_free(a + 4 * GMEM_PAGE, 4 * GMEM_PAGE, WIN_OWNER_GUEST) == 0 && win_nranges() == 2);
    CHECK(win_alloc(4 * GMEM_PAGE, 0, BRIDGE, &b) == 0 && b == a + 4 * GMEM_PAGE);
    CHECK(win_free(b, 4 * GMEM_PAGE, BRIDGE) == 0);
    CHECK(win_alloc(4 * GMEM_PAGE, 0, WIN_OWNER_GUEST, &b) == 0 && b == a + 4 * GMEM_PAGE && win_nranges() == 1);

    /* double free, free of free space, wrong owner, outside the area, unaligned address */
    CHECK(win_free(a, 16 * GMEM_PAGE, WIN_OWNER_GUEST) == 0 && win_nranges() == 0);
    CHECK(win_free(a, 16 * GMEM_PAGE, WIN_OWNER_GUEST) == 0 && win_free(a, 16 * GMEM_PAGE, WIN_OWNER_ANY) == 0);
    CHECK(win_alloc(2 * GMEM_PAGE, 0, WIN_OWNER_GUEST, &a) == 0);
    CHECK(win_free(a, 2 * GMEM_PAGE, BRIDGE) == 0 && win_owner_at(a) == WIN_OWNER_GUEST);
    CHECK(win_alloc(2 * GMEM_PAGE, 0, BRIDGE, &b) == 0 && win_owner_at(b) == BRIDGE);
    CHECK(win_free(0, UINT64_MAX, BRIDGE) == 0 && win_owner_at(b) == 0 && win_owner_at(a) == WIN_OWNER_GUEST);
    CHECK(win_reserve(0, UINT64_MAX, BRIDGE) == 0 && win_owner_at(a) == BRIDGE && win_owner_at(BASE + 63 * GMEM_PAGE) == BRIDGE);
    CHECK(win_free(0, UINT64_MAX, WIN_OWNER_ANY) == 0 && win_nranges() == 0);
    CHECK(win_alloc(2 * GMEM_PAGE, 0, WIN_OWNER_GUEST, &a) == 0);
    CHECK(win_free(BASE - 8 * GMEM_PAGE, 10 * GMEM_PAGE, WIN_OWNER_ANY) == 0 && win_owner_at(a) == 0 && win_nranges() == 0);
    CHECK(win_free(BASE + 1, GMEM_PAGE, WIN_OWNER_ANY) == WIN_EINVAL);
    CHECK(win_free(BASE + 1000 * GMEM_PAGE, GMEM_PAGE, WIN_OWNER_ANY) == 0);

    /* free across two owners: any takes both, a specific owner takes only its part */
    CHECK(win_alloc(4 * GMEM_PAGE, 0, WIN_OWNER_GUEST, &a) == 0 && win_alloc(4 * GMEM_PAGE, 0, BRIDGE, &b) == 0);
    CHECK(b == a + 4 * GMEM_PAGE);
    CHECK(win_free(a + 2 * GMEM_PAGE, 4 * GMEM_PAGE, BRIDGE) == 0);
    CHECK(win_owner_at(a + 3 * GMEM_PAGE) == WIN_OWNER_GUEST && win_owner_at(b) == 0 && win_owner_at(b + 3 * GMEM_PAGE) == BRIDGE);
    CHECK(win_free(a + 2 * GMEM_PAGE, 4 * GMEM_PAGE, WIN_OWNER_ANY) == 0);
    CHECK(win_owner_at(a + GMEM_PAGE) == WIN_OWNER_GUEST && win_owner_at(a + 2 * GMEM_PAGE) == 0 && win_owner_at(b + GMEM_PAGE) == 0);
    CHECK(win_free(a, 64 * GMEM_PAGE, WIN_OWNER_ANY) == 0 && win_nranges() == 0);

    /* alignment: a 16 KiB-aligned request skips a hole that is page-aligned but not 16 KiB aligned, whatever the host page */
    const uint64_t a16 = 4 * GMEM_PAGE;
    CHECK(win_alloc(GMEM_PAGE, 0, WIN_OWNER_GUEST, &a) == 0 && a == BASE);
    CHECK(win_alloc(a16, a16, BRIDGE, &b) == 0);
    CHECK(b % a16 == 0 && b == BASE + a16 && win_nranges() == 2);
    CHECK(win_alloc(GMEM_PAGE, 0, WIN_OWNER_GUEST, &c) == 0 && c == BASE + GMEM_PAGE);
    CHECK(win_alloc(GMEM_PAGE, 3 * GMEM_PAGE, WIN_OWNER_GUEST, &c) == WIN_EINVAL); /* not a power of two */
    CHECK(win_alloc(GMEM_PAGE, 512, WIN_OWNER_GUEST, &c) == WIN_EINVAL);           /* below the unit */
    CHECK(win_alloc(0, 0, WIN_OWNER_GUEST, &c) == WIN_EINVAL && win_alloc(GMEM_PAGE, 0, 0, &c) == WIN_EINVAL);
    CHECK(win_alloc(65 * GMEM_PAGE, 0, WIN_OWNER_GUEST, &c) == WIN_ENOMEM);
    CHECK(win_alloc(UINT64_MAX, 0, WIN_OWNER_GUEST, &c) == WIN_ENOMEM);

    /* gmem_map failed after win_alloc: rolling back with the same owner leaves nothing behind, even if the guest
     * reserved over part of it in between */
    CHECK(win_init(BASE, BASE + 64 * GMEM_PAGE) == 0);
    CHECK(win_alloc(8 * GMEM_PAGE, GMEM_HOST_PAGE, BRIDGE, &a) == 0);
    CHECK(win_free(a, 8 * GMEM_PAGE, BRIDGE) == 0 && win_nranges() == 0);
    CHECK(win_alloc(64 * GMEM_PAGE, 0, WIN_OWNER_GUEST, &a) == 0 && a == BASE);
    CHECK(win_free(a, 64 * GMEM_PAGE, BRIDGE) == 0 && win_nranges() == 1); /* a stale rollback frees nothing */
    CHECK(win_free(a, 64 * GMEM_PAGE, WIN_OWNER_GUEST) == 0 && win_nranges() == 0);

    /* reserve clamps to the area like free: straddling either edge takes the inside part, outside is a no-op */
    CHECK(win_reserve(BASE - GMEM_PAGE, 2 * GMEM_PAGE, WIN_OWNER_GUEST) == 0 && win_owner_at(BASE) == WIN_OWNER_GUEST);
    CHECK(win_owner_at(BASE + GMEM_PAGE) == 0 && win_nranges() == 1);
    CHECK(win_reserve(BASE + 63 * GMEM_PAGE, 5 * GMEM_PAGE, WIN_OWNER_GUEST) == 0 && win_owner_at(BASE + 63 * GMEM_PAGE) == WIN_OWNER_GUEST);
    CHECK(win_reserve(BASE + 64 * GMEM_PAGE, GMEM_PAGE, WIN_OWNER_GUEST) == 0 && win_reserve(BASE - 9 * GMEM_PAGE, GMEM_PAGE, WIN_OWNER_GUEST) == 0);
    CHECK(win_nranges() == 2 && win_reserve(BASE, GMEM_PAGE, 0) == WIN_EINVAL && win_reserve(BASE + 1, GMEM_PAGE, 1) == WIN_EINVAL);
    CHECK(win_init(BASE + 1, BASE + 2 * GMEM_PAGE) == WIN_EINVAL);
}

/* 1 GiB area, 1 MiB allocations cycled with frees in a scrambled order: a bump allocator runs out in the first
 * round of this; here every round must find the same capacity and the area must end whole. */
static void test_exhaustion(void) {
    enum { N = 1024 };
    static uint64_t addr[N];
    const uint64_t mb = 1ULL << 20;
    CHECK(win_init(BASE, BASE + 1024 * mb) == 0);
    for (int round = 0; round < 8; round++) {
        int n = 0;
        while (n < N + 1) {
            uint64_t a;
            int r = win_alloc(mb, GMEM_PAGE, WIN_OWNER_GUEST, &a);
            if (r) {
                CHECK(r == WIN_ENOMEM);
                break;
            }
            addr[n++] = a;
        }
        CHECK(n == N);
        for (int k = 0; k < N; k++) CHECK(win_free(addr[(k * 389) % N], mb, WIN_OWNER_GUEST) == 0);
        CHECK(win_nranges() == 0);
    }
    uint64_t a;
    CHECK(win_alloc(1024 * mb, GMEM_HOST_PAGE, WIN_OWNER_GUEST, &a) == 0 && a == BASE);
    CHECK(win_alloc(GMEM_PAGE, 0, WIN_OWNER_GUEST, &a) == WIN_ENOMEM);
    CHECK(win_free(BASE, 1024 * mb, WIN_OWNER_ANY) == 0);
    /* odd sizes and free halves: fragmentation must not leak either */
    for (int round = 0; round < 50; round++) {
        int n = 0;
        uint64_t x;
        while (win_alloc((1 + (uint64_t)(n % 7)) * 300 * GMEM_PAGE, 0, BRIDGE, &x) == 0 && n < N) addr[n++] = x;
        for (int k = 0; k < n; k += 2) CHECK(win_free(addr[k], (1 + (uint64_t)(k % 7)) * 300 * GMEM_PAGE, BRIDGE) == 0);
        for (int k = 1; k < n; k += 2) CHECK(win_free(addr[k], (1 + (uint64_t)(k % 7)) * 300 * GMEM_PAGE, BRIDGE) == 0);
        CHECK(win_nranges() == 0);
    }
}

/* Fill the table with single pages separated by gaps: the next change must fail loud and change nothing. */
static void test_full_table(void) {
    size_t cap = win_capacity();
    CHECK(win_init(BASE, BASE + (2 * cap + 8) * GMEM_PAGE) == 0);
    for (size_t k = 0; k < cap; k++) CHECK(win_reserve(BASE + 2 * k * GMEM_PAGE, GMEM_PAGE, WIN_OWNER_GUEST) == 0);
    CHECK(win_nranges() == cap);
    uint64_t a = 123;
    CHECK(win_alloc(GMEM_PAGE, 0, BRIDGE, &a) == WIN_ETABLE && a == 123);
    CHECK(win_reserve(BASE + (2 * cap + 2) * GMEM_PAGE, GMEM_PAGE, BRIDGE) == WIN_ETABLE);
    CHECK(win_nranges() == cap && win_owner_at(BASE + (2 * cap + 2) * GMEM_PAGE) == 0 && win_owner_at(BASE) == WIN_OWNER_GUEST);
    /* freeing whole ranges still works, and then the table takes new entries again */
    CHECK(win_free(BASE, GMEM_PAGE, WIN_OWNER_GUEST) == 0 && win_nranges() == cap - 1);
    CHECK(win_alloc(GMEM_PAGE, 0, BRIDGE, &a) == 0 && a == BASE);
    CHECK(win_nranges() == cap);
    /* a split that needs one more entry than there is room for is refused, the range stays whole */
    CHECK(win_init(BASE, BASE + (2 * cap + 8) * GMEM_PAGE) == 0);
    CHECK(win_reserve(BASE, 3 * GMEM_PAGE, BRIDGE) == 0);
    for (size_t k = 1; k < cap; k++) CHECK(win_reserve(BASE + (2 * k + 2) * GMEM_PAGE, GMEM_PAGE, WIN_OWNER_GUEST) == 0);
    CHECK(win_nranges() == cap);
    CHECK(win_free(BASE + GMEM_PAGE, GMEM_PAGE, BRIDGE) == WIN_ETABLE);
    CHECK(win_owner_at(BASE + GMEM_PAGE) == BRIDGE && win_nranges() == cap);
}

/* Per-record tags: map A, the guest unmaps A, map B lands on the same address, then A's stale unmap runs. */
static void test_aba(void) {
    uint64_t a, b;
    CHECK(win_init(BASE, BASE + 64 * GMEM_PAGE) == 0);
    CHECK(win_alloc(4 * GMEM_PAGE, 0, BRIDGE_REC(1), &a) == 0);
    CHECK(win_free(a, 4 * GMEM_PAGE, WIN_OWNER_ANY) == 0); /* guest munmap */
    CHECK(win_alloc(4 * GMEM_PAGE, 0, BRIDGE_REC(2), &b) == 0 && b == a);
    CHECK(win_free(a, 4 * GMEM_PAGE, BRIDGE_REC(1)) == 0); /* stale dh_unmap of A */
    CHECK(win_owner_at(b) == BRIDGE_REC(2) && win_owner_at(b + 3 * GMEM_PAGE) == BRIDGE_REC(2) && win_nranges() == 1);
    CHECK(win_free(b, 4 * GMEM_PAGE, BRIDGE_REC(2)) == 0 && win_nranges() == 0);
}

/* On a full table a change that merges into its neighbours needs no new entry and must succeed. */
static void test_full_merge(void) {
    size_t cap = win_capacity();
    uint64_t a;
    CHECK(win_init(BASE, BASE + (2 * cap + 8) * GMEM_PAGE) == 0);
    for (size_t k = 0; k < cap; k++) CHECK(win_reserve(BASE + 2 * k * GMEM_PAGE, GMEM_PAGE, WIN_OWNER_GUEST) == 0);
    CHECK(win_nranges() == cap);
    CHECK(win_alloc(GMEM_PAGE, 0, WIN_OWNER_GUEST, &a) == 0 && a == BASE + GMEM_PAGE && win_nranges() == cap - 1);
    CHECK(win_reserve(BASE + 3 * GMEM_PAGE, GMEM_PAGE, WIN_OWNER_GUEST) == 0 && win_nranges() == cap - 2);
    CHECK(win_reserve(BASE + 5 * GMEM_PAGE, 3 * GMEM_PAGE, WIN_OWNER_GUEST) == 0 && win_nranges() == cap - 4);
    CHECK(win_owner_at(BASE + 4 * GMEM_PAGE) == WIN_OWNER_GUEST);
}

/* Two threads, each owning a tag, run the alloc, (stand-in for gmem_map), free sequence under the lock. */
static void *thread_main(void *arg) {
    uint32_t tag = (uint32_t)(uintptr_t)arg;
    uint64_t seed = tag * 0x9e3779b97f4a7c15ULL;
    for (int n = 0; n < 20000; n++) {
        uint64_t a, len = (1 + (seed = seed * 6364136223846793005ULL + 1442695040888963407ULL) % 16) * GMEM_PAGE;
        win_lock();
        if (win_alloc(len, GMEM_PAGE, tag, &a) == 0) {
            for (uint64_t p = a; p < a + len; p += GMEM_PAGE) CHECK(win_owner_at(p) == tag);
            CHECK(win_free(a, len, tag) == 0);
        }
        win_unlock();
    }
    return NULL;
}

static void test_threads(void) {
    pthread_t t[4];
    win_lock();
    CHECK(win_init(BASE, BASE + 256 * GMEM_PAGE) == 0);
    win_unlock();
    for (uintptr_t k = 0; k < 4; k++) pthread_create(&t[k], NULL, thread_main, (void *)(WIN_OWNER_BRIDGE_BASE + k));
    for (int k = 0; k < 4; k++) pthread_join(t[k], NULL);
    win_lock();
    CHECK(win_nranges() == 0);
    win_unlock();
}

/* A win_* call without the lock must abort, whatever the build flags. */
static _Atomic int g_hold_go, g_hold_stop;
static void *holder_main(void *x) {
    win_lock();
    g_hold_go = 1;
    while (!g_hold_stop) usleep(1000);
    win_unlock();
    return x;
}

/* win_owned: the lazy "is this record's range still wholly mine" check */
static void test_owned(void) {
    uint64_t a;
    CHECK(win_init(BASE, BASE + 64 * GMEM_PAGE) == 0);
    CHECK(win_alloc(8 * GMEM_PAGE, 0, BRIDGE, &a) == 0);
    CHECK(win_owned(a, 8 * GMEM_PAGE, BRIDGE) && win_owned(a + GMEM_PAGE, GMEM_PAGE, BRIDGE));
    CHECK(!win_owned(a, 8 * GMEM_PAGE, WIN_OWNER_GUEST) && !win_owned(a, 9 * GMEM_PAGE, BRIDGE) && !win_owned(a, 0, BRIDGE));
    CHECK(!win_owned(a, GMEM_PAGE, 0) && !win_owned(BASE - GMEM_PAGE, 2 * GMEM_PAGE, BRIDGE) && !win_owned(a, UINT64_MAX, BRIDGE));
    CHECK(win_reserve(a + 3 * GMEM_PAGE, GMEM_PAGE, WIN_OWNER_GUEST) == 0); /* guest MAP_FIXED over part of it */
    CHECK(!win_owned(a, 8 * GMEM_PAGE, BRIDGE) && !win_owned(a + 2 * GMEM_PAGE, 2 * GMEM_PAGE, BRIDGE));
    CHECK(win_owned(a, 3 * GMEM_PAGE, BRIDGE) && win_owned(a + 4 * GMEM_PAGE, 4 * GMEM_PAGE, BRIDGE));
    CHECK(win_free(a, 8 * GMEM_PAGE, WIN_OWNER_ANY) == 0 && !win_owned(a, GMEM_PAGE, BRIDGE));
}

static void test_lock_assert(void) {
    fflush(stdout);
    win_unlock();
    pid_t pid = fork();
    if (pid == 0) {
        freopen("/dev/null", "w", stderr);
        win_owner_at(BASE);
        _exit(0);
    }
    int st = 0;
    CHECK(waitpid(pid, &st, 0) == pid && WIFSIGNALED(st) && WTERMSIG(st) == SIGABRT);
    /* another thread holds it: still not ours */
    pthread_t t;
    pthread_create(&t, NULL, holder_main, NULL);
    while (!g_hold_go) usleep(1000);
    pid = fork();
    if (pid == 0) {
        freopen("/dev/null", "w", stderr);
        win_owner_at(BASE);
        _exit(0);
    }
    CHECK(waitpid(pid, &st, 0) == pid && WIFSIGNALED(st) && WTERMSIG(st) == SIGABRT);
    g_hold_stop = 1;
    pthread_join(t, NULL);
    win_lock();
}

int main(void) {
    win_lock(); /* the single-threaded tests hold it throughout, as a host would around each map */
    test_random();
    test_directed();
    test_exhaustion();
    test_full_table();
    test_full_merge();
    test_aba();
    test_owned();
    test_lock_assert();
    win_unlock();
    if (getenv("HL_THREADS") && !strcmp(getenv("HL_THREADS"), "1")) test_threads();
    else printf("winalloc_test: two-thread test skipped (HL_THREADS=1 to run)\n");
    if (g_fail) {
        printf("winalloc_test: %d failure(s)\n", g_fail);
        return 1;
    }
    printf("winalloc_test: ok (capacity %zu)\n", win_capacity());
    return 0;
}
