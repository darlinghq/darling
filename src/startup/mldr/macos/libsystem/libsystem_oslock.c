// SPDX-License-Identifier: GPL-3.0-only
// os_unfair_lock and the recursive lock objc uses, over the word wait of libsystem_lock.c. The word holds the owner's thread id
// (libsystem_thread_id, never 0) and bit 31 when a waiter sleeps on it; 0 is free.
typedef unsigned long size_t;
typedef unsigned int u32;
typedef struct { u32 word; } unfair_t;
typedef struct { u32 word, count; } recursive_t;

extern long write(int, const void *, size_t);
extern void abort(void);
extern int libsystem_thread_id(void);
extern void libsystem_wait_word(volatile u32 *, u32);
extern void libsystem_wake_word(volatile u32 *, int);

enum { WAITERS = 0x80000000u };

static void lock_die(const char *msg)
{
	size_t n = 0;
	while (msg[n]) n++;
	write(2, msg, n);
	abort();
}

static u32 me(void) { return (u32)libsystem_thread_id(); }

static int try_lock(volatile u32 *w, u32 id)
{
	u32 c = 0;
	return __atomic_compare_exchange_n(w, &c, id, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED);
}

static void lock(volatile u32 *w)
{
	u32 id = me(), tag = 0;
	if (try_lock(w, id)) return;
	for (;;) {
		u32 v = __atomic_load_n(w, __ATOMIC_RELAXED);
		if (!(v & ~WAITERS)) { // free: once we have slept, others may too, so keep the bit
			if (__atomic_compare_exchange_n(w, &v, id | tag, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) return;
			continue;
		}
		if ((v & ~WAITERS) == id) lock_die("os_unfair_lock: recursive lock\n");
		if (!(v & WAITERS) && !__atomic_compare_exchange_n(w, &v, v | WAITERS, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) continue;
		tag = WAITERS;
		libsystem_wait_word(w, v | WAITERS);
	}
}

static void unlock(volatile u32 *w)
{
	if (__atomic_exchange_n(w, 0, __ATOMIC_RELEASE) & WAITERS) libsystem_wake_word(w, 0);
}

// the count is a u32: a wrap would hand the lock to nobody
static void depth_up(recursive_t *l) { if (l->count == 0xffffffffu) lock_die("os_unfair_recursive_lock: depth overflow\n"); l->count++; }

static int owned(const unfair_t *l) { return (__atomic_load_n(&l->word, __ATOMIC_RELAXED) & ~WAITERS) == me(); }

void os_unfair_lock_lock(unfair_t *l) { lock(&l->word); }
void os_unfair_lock_lock_with_options(unfair_t *l, u32 options) { (void)options; lock(&l->word); }
int os_unfair_lock_trylock(unfair_t *l) { return try_lock(&l->word, me()); }
void os_unfair_lock_unlock(unfair_t *l)
{
	if (!owned(l)) lock_die("os_unfair_lock: unlock by a thread that does not own it\n");
	unlock(&l->word);
}
void os_unfair_lock_assert_owner(const unfair_t *l) { if (!owned(l)) lock_die("os_unfair_lock: not the owner\n"); }
void os_unfair_lock_assert_not_owner(const unfair_t *l) { if (owned(l)) lock_die("os_unfair_lock: owned by this thread\n"); }

// count is the recursion depth, touched only by the owner
void os_unfair_recursive_lock_lock_with_options(recursive_t *l, u32 options)
{
	(void)options;
	if (owned((unfair_t *)&l->word)) { depth_up(l); return; }
	lock(&l->word);
	l->count = 1;
}
int os_unfair_recursive_lock_trylock(recursive_t *l)
{
	if (owned((unfair_t *)&l->word)) { depth_up(l); return 1; }
	if (!try_lock(&l->word, me())) return 0;
	l->count = 1;
	return 1;
}
void os_unfair_recursive_lock_unlock(recursive_t *l)
{
	if (!owned((unfair_t *)&l->word)) lock_die("os_unfair_recursive_lock: unlock by a thread that does not own it\n");
	if (--l->count) return;
	unlock(&l->word);
}
// objc's unlock that reports a non-owner instead of aborting
int os_unfair_recursive_lock_tryunlock4objc(recursive_t *l)
{
	if (!owned((unfair_t *)&l->word)) return 0;
	os_unfair_recursive_lock_unlock(l);
	return 1;
}
