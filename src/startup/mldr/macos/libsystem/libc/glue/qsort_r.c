// SPDX-License-Identifier: GPL-3.0-only
// qsort_r with the platform's argument order (context first, and the comparator's first argument), over musl's GNU-order __qsort_r.
#include <stddef.h>

typedef int (*cmp_fn)(void *, const void *, const void *);
struct thunk { void *ctx; cmp_fn cmp; };

extern void __qsort_r(void *, size_t, size_t, int (*)(const void *, const void *, void *), void *);

static int call(const void *a, const void *b, void *p)
{
	struct thunk *t = p;
	return t->cmp(t->ctx, a, b);
}

void qsort_r(void *base, size_t n, size_t width, void *ctx, cmp_fn cmp)
{
	struct thunk t = { ctx, cmp };
	__qsort_r(base, n, width, call, &t);
}
