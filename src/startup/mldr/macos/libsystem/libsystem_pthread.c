// SPDX-License-Identifier: GPL-3.0-only
// The POSIX thread calls of the private libSystem (create, join, detach, self, exit, mutexes), written from POSIX over the launcher's
// thread service (libsystem_thread.c) and the locks of libsystem_lock.c. Sources: PROVENANCE.md, stage 6.
typedef unsigned long size_t;
typedef unsigned long u64;
typedef unsigned int u32;
typedef void *pthread_t;

enum { EPERM = 1, EAGAIN = 35, EBUSY = 16, EINVAL = 22, EDEADLK = 11, ESRCH = 3, ETIMEDOUT = 60, STACK_UNIT = 0x4000 };
enum { T_NORMAL = 0, T_ERRORCHECK = 1, T_RECURSIVE = 2 };
enum { SCHED_OTHER = 1, SCHED_RR = 2, SCHED_FIFO = 4 };

typedef struct { size_t stack; int detach; int sched_policy; int sched_prio; } attr_t;
struct sched_param { int sched_priority; char opaque[4]; };
typedef struct { int type; } mattr_t;
typedef struct { u32 word, depth; u64 owner; int type; } mutex_t;

extern int libsystem_thread_create(void *(*)(void *), void *, size_t, pthread_t *);
extern int libsystem_thread_join(pthread_t, void **);
extern int libsystem_thread_detach(pthread_t);
extern pthread_t libsystem_thread_host_self(void);
extern void libsystem_thread_exit(void *) __attribute__((noreturn));
extern u64 libsystem_thread_key(void);
extern u32 libsystem_thread_mach_port(void *);
extern int libsystem_thread_policy(u32, int, const int *, u32);
extern int __bsdthread_ctl(u64, u64, u64, u64);
extern int __kqueue_workloop_ctl(u64, u64, void *, size_t);
extern int *__error(void);
extern void *libsystem_thread_stackaddr(void *);
extern void libsystem_lock(volatile u32 *);
extern void libsystem_unlock(volatile u32 *);
extern void libsystem_wait_word(volatile u32 *, u32);
extern long libsystem_wait_word_ns(volatile u32 *, u32, u64);
extern void libsystem_wake_word(volatile u32 *, int);
struct timespec { long tv_sec, tv_nsec; };
struct timeval { long tv_sec; int tv_usec; };
extern int gettimeofday(struct timeval *, void *);
extern int libsystem_key_create(unsigned long *, void (*)(void *));
extern int libsystem_key_delete(unsigned long);
extern int libsystem_key_set(unsigned long, const void *);
extern void *libsystem_key_get(unsigned long);
extern int libsystem_key_init(unsigned long, void (*)(void *));
extern int libsystem_thread_is_main(void);
extern int libsystem_thread_is_threaded(void);
extern int libsystem_thread_name(void *, char *, size_t);
typedef struct { u32 seq; } cond_t;
typedef struct { u32 state; } once_t;

int pthread_create(pthread_t *t, const attr_t *a, void *(*fn)(void *), void *arg)
{
	size_t stack = a ? a->stack : 0;
	int r = libsystem_thread_create(fn, arg, stack, t);
	if (!r && a && a->detach == 2) libsystem_thread_detach(*t);
	return r;
}
int pthread_join(pthread_t t, void **ret) { return libsystem_thread_join(t, ret); }
int pthread_detach(pthread_t t) { return libsystem_thread_detach(t); }
pthread_t pthread_self(void) { return libsystem_thread_host_self(); }
int pthread_equal(pthread_t a, pthread_t b) { return a == b; }
u32 pthread_mach_thread_np(pthread_t t) { return libsystem_thread_mach_port(t); }
void pthread_exit(void *ret) { libsystem_thread_exit(ret); }

int pthread_attr_init(attr_t *a) { a->stack = 0; a->detach = 1; a->sched_policy = SCHED_OTHER; a->sched_prio = 0; return 0; }
int pthread_attr_destroy(attr_t *a) { (void)a; return 0; }
// Stack sizes are rounded up to the 16 KiB page of this platform, as GMEM.md requires of every mapping.
int pthread_attr_setstacksize(attr_t *a, size_t n)
{
	if (n < STACK_UNIT) return EINVAL;
	a->stack = (n + STACK_UNIT - 1) & ~(size_t)(STACK_UNIT - 1);
	return 0;
}
int pthread_attr_getstacksize(const attr_t *a, size_t *n) { *n = a->stack ? a->stack : 512 * 1024; return 0; }
int pthread_attr_setdetachstate(attr_t *a, int s) { if (s != 1 && s != 2) return EINVAL; a->detach = s; return 0; }
int pthread_attr_getdetachstate(const attr_t *a, int *s) { *s = a->detach; return 0; }
int pthread_attr_getschedpolicy(const attr_t *a, int *policy)
{
	if (!a || !policy) return EINVAL;
	*policy = a->sched_policy;
	return 0;
}
int pthread_attr_getschedparam(const attr_t *a, struct sched_param *param)
{
	if (!a || !param) return EINVAL;
	param->sched_priority = a->sched_prio;
	return 0;
}
int pthread_attr_setschedparam(attr_t *a, const struct sched_param *param)
{
	if (!a || !param) return EINVAL;
	a->sched_prio = param->sched_priority;
	return 0;
}
int pthread_setschedparam(pthread_t t, int policy, const struct sched_param *param)
{
	if (!param) return EINVAL;
	u32 port = t ? libsystem_thread_mach_port(t) : 0;
	if (!port) return ESRCH;
	if (policy != SCHED_OTHER && policy != SCHED_RR && policy != SCHED_FIFO) return EINVAL;
	int base[2] = { param->sched_priority, 0 }; // the RR quantum is the opaque word, as libpthread passes it (the kernel ignores it)
	__builtin_memcpy(&base[1], param->opaque, 4);
	if (libsystem_thread_policy(port, policy, base, policy == SCHED_RR ? 2 : 1)) return EINVAL;
	return 0;
}
void *pthread_get_stackaddr_np(pthread_t t) { return libsystem_thread_stackaddr(t); }
// Darwin maps the QoS class to the kernel thread-QoS tier. Measured: user bit 1 is kernel cluster bit 4 (dropped when bit 0 is set) and
// bits above 1 are EINVAL; bit 0 (physical cores, else logical) follows libpthread's documented meaning, not observable without SMT.
int pthread_qos_max_parallelism(unsigned int qos, unsigned long flags)
{
	int tier;
	switch (qos) {
	case 0: case 0x15: tier = 4; break;
	case 0x21: tier = 6; break;
	case 0x19: tier = 5; break;
	case 0x11: tier = 3; break;
	case 0x09: tier = 2; break;
	case 0x05: tier = 1; break;
	default: *__error() = EINVAL; return -1;
	}
	if (flags & ~3ul) { *__error() = EINVAL; return -1; }
	unsigned long kflags = (flags & 1 ? 0 : 1) | (flags & 2 && !(flags & 1) ? 4 : 0);
	return __bsdthread_ctl(0x800, tier, kflags, 0); // BSDTHREAD_CTL_QOS_MAX_PARALLELISM
}
// KQ_WORKLOOP_DESTROY (2) with a 32-byte params struct; returns 0 or the errno.
int _pthread_workloop_destroy(unsigned long long handle)
{
	struct { int version, flags; u64 id; int sched_pri, sched_pol, cpu_percent, cpu_refillms; } p = { 32, 0, handle, 0, 0, 0, 0 };
	return __kqueue_workloop_ctl(2, 0, &p, sizeof p) < 0 ? *__error() : 0;
}

int pthread_mutexattr_init(mattr_t *a) { a->type = T_NORMAL; return 0; }
int pthread_mutexattr_destroy(mattr_t *a) { (void)a; return 0; }
int pthread_mutexattr_settype(mattr_t *a, int t) { if (t < T_NORMAL || t > T_RECURSIVE) return EINVAL; a->type = t; return 0; }
int pthread_mutex_init(mutex_t *m, const mattr_t *a) { *m = (mutex_t){ 0, 0, 0, a ? a->type : T_NORMAL }; return 0; }
int pthread_mutex_destroy(mutex_t *m) { return m->word ? EBUSY : 0; }

// A held lock word is 1 or 2 (libsystem_lock.c); anything larger is a static initialiser of the platform's own pthread.h (signatures around 0x32AAABA0), not ours.
int pthread_mutex_lock(mutex_t *m)
{
	if (__atomic_load_n(&m->word, __ATOMIC_RELAXED) > 2) return EINVAL;
	u64 me = libsystem_thread_key();
	if (__atomic_load_n(&m->owner, __ATOMIC_RELAXED) == me) {
		if (m->type == T_RECURSIVE) { m->depth++; return 0; }
		if (m->type == T_ERRORCHECK) return EDEADLK;
	}
	libsystem_lock(&m->word);
	__atomic_store_n(&m->owner, me, __ATOMIC_RELAXED);
	m->depth = 1;
	return 0;
}

int pthread_mutex_trylock(mutex_t *m)
{
	if (__atomic_load_n(&m->word, __ATOMIC_RELAXED) > 2) return EINVAL;
	u64 me = libsystem_thread_key();
	u32 c = 0;
	if (__atomic_load_n(&m->owner, __ATOMIC_RELAXED) == me && m->type == T_RECURSIVE) { m->depth++; return 0; }
	if (!__atomic_compare_exchange_n(&m->word, &c, 1, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) return EBUSY;
	__atomic_store_n(&m->owner, me, __ATOMIC_RELAXED);
	m->depth = 1;
	return 0;
}

int pthread_mutex_unlock(mutex_t *m)
{
	if (m->type != T_NORMAL && __atomic_load_n(&m->owner, __ATOMIC_RELAXED) != libsystem_thread_key()) return EPERM;
	if (m->type == T_RECURSIVE && --m->depth) return 0;
	__atomic_store_n(&m->owner, 0, __ATOMIC_RELAXED);
	libsystem_unlock(&m->word);
	return 0;
}

// A condition variable is a counter: a waiter sleeps while it still has the value it saw under the mutex, signal changes it and wakes.
int pthread_cond_init(cond_t *c, const void *a) { (void)a; c->seq = 0; return 0; }
int pthread_cond_destroy(cond_t *c) { (void)c; return 0; }
int pthread_cond_wait(cond_t *c, mutex_t *m)
{
	if (__atomic_load_n(&m->word, __ATOMIC_RELAXED) > 2) return EINVAL; // a platform initialiser, see pthread_mutex_lock
	if (__atomic_load_n(&m->owner, __ATOMIC_RELAXED) != libsystem_thread_key()) return EPERM; // not the owner: write nothing, do not sleep
	u32 seen = __atomic_load_n(&c->seq, __ATOMIC_ACQUIRE), depth = m->depth;
	m->depth = 1; // a recursive mutex held more than once is released in full while waiting
	pthread_mutex_unlock(m);
	libsystem_wait_word(&c->seq, seen);
	int r = pthread_mutex_lock(m);
	m->depth = depth;
	return r;
}
int pthread_cond_timedwait(cond_t *c, mutex_t *m, const struct timespec *abstime)
{
	if (__atomic_load_n(&m->word, __ATOMIC_RELAXED) > 2) return EINVAL;
	if (__atomic_load_n(&m->owner, __ATOMIC_RELAXED) != libsystem_thread_key()) return EPERM;
	if (!abstime || abstime->tv_nsec < 0 || abstime->tv_nsec >= 1000000000L) return EINVAL;
	struct timeval tv;
	gettimeofday(&tv, 0);
	if (abstime->tv_sec < tv.tv_sec) return ETIMEDOUT;
	u64 sec = (u64)abstime->tv_sec - (u64)tv.tv_sec;
	long nsec = abstime->tv_nsec - (long)tv.tv_usec * 1000L;
	if (nsec < 0) {
		if (sec == 0) return ETIMEDOUT;
		nsec += 1000000000L;
		sec--;
	}
	if (sec == 0 && nsec == 0) return ETIMEDOUT;
	// Cap below INT64_MAX nanoseconds (285 years) to avoid signedness ambiguity in SYS_ULOCK_WAIT2.
	u64 ns = sec > 9000000000ULL ? 9000000000ULL * 1000000000ULL : sec * 1000000000ULL + (u64)nsec;
	u32 seen = __atomic_load_n(&c->seq, __ATOMIC_ACQUIRE), depth = m->depth;
	m->depth = 1;
	pthread_mutex_unlock(m);
	long wr = libsystem_wait_word_ns(&c->seq, seen, ns);
	int r = pthread_mutex_lock(m);
	m->depth = depth;
	return wr == -ETIMEDOUT ? ETIMEDOUT : r;
}
int pthread_cond_signal(cond_t *c) { __atomic_add_fetch(&c->seq, 1, __ATOMIC_RELEASE); libsystem_wake_word(&c->seq, 0); return 0; }
int pthread_cond_broadcast(cond_t *c) { __atomic_add_fetch(&c->seq, 1, __ATOMIC_RELEASE); libsystem_wake_word(&c->seq, 1); return 0; }

// 0 not started, 1 running, 2 done
int pthread_once(once_t *o, void (*fn)(void))
{
	u32 z = 0;
	if (__atomic_load_n(&o->state, __ATOMIC_ACQUIRE) == 2) return 0;
	if (__atomic_compare_exchange_n(&o->state, &z, 1, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) {
		fn();
		__atomic_store_n(&o->state, 2, __ATOMIC_RELEASE);
		libsystem_wake_word(&o->state, 1);
		return 0;
	}
	while (__atomic_load_n(&o->state, __ATOMIC_ACQUIRE) != 2) libsystem_wait_word(&o->state, 1);
	return 0;
}

int pthread_key_create(unsigned long *k, void (*d)(void *)) { return libsystem_key_create(k, d); }
int pthread_key_delete(unsigned long k) { return libsystem_key_delete(k); }
int pthread_setspecific(unsigned long k, const void *v) { return libsystem_key_set(k, v); }
void *pthread_getspecific(unsigned long k) { return libsystem_key_get(k); }
int pthread_key_init_np(int k, void (*d)(void *)) { return k < 0 ? EINVAL : libsystem_key_init((unsigned long)k, d); }
int pthread_main_np(void) { return libsystem_thread_is_main(); }
int pthread_is_threaded_np(void) { return libsystem_thread_is_threaded(); }
int pthread_getname_np(pthread_t t, char *buf, size_t n) { return libsystem_thread_name(t, buf, n); }

// Writer-preferring rwlock; word sits first so SDK PTHREAD_RWLOCK_INITIALIZER (0x2DA8B3B4) fails with EINVAL.
typedef struct { u32 word; int readers; u32 writers_waiting, seq; u64 writer_owner; } rwlock_t;
static int rw_invalid(const rwlock_t *rw) { return __atomic_load_n(&rw->word, __ATOMIC_RELAXED) > 2; }

int pthread_rwlock_init(rwlock_t *rw, const void *a)
{
	(void)a;
	*rw = (rwlock_t){ 0, 0, 0, 0, 0 };
	return 0;
}

int pthread_rwlock_destroy(rwlock_t *rw)
{
	if (rw_invalid(rw)) return EINVAL;
	libsystem_lock(&rw->word);
	int busy = rw->readers != 0 || rw->writers_waiting != 0;
	libsystem_unlock(&rw->word);
	return busy ? EBUSY : 0;
}

int pthread_rwlock_rdlock(rwlock_t *rw)
{
	if (rw_invalid(rw)) return EINVAL;
	libsystem_lock(&rw->word);
	while (rw->readers < 0 || rw->writers_waiting > 0) {
		u32 seen = __atomic_load_n(&rw->seq, __ATOMIC_ACQUIRE);
		libsystem_unlock(&rw->word);
		libsystem_wait_word(&rw->seq, seen);
		libsystem_lock(&rw->word);
	}
	rw->readers++;
	libsystem_unlock(&rw->word);
	return 0;
}

int pthread_rwlock_tryrdlock(rwlock_t *rw)
{
	if (rw_invalid(rw)) return EINVAL;
	libsystem_lock(&rw->word);
	if (rw->readers < 0 || rw->writers_waiting > 0) { libsystem_unlock(&rw->word); return EBUSY; }
	rw->readers++;
	libsystem_unlock(&rw->word);
	return 0;
}

int pthread_rwlock_wrlock(rwlock_t *rw)
{
	if (rw_invalid(rw)) return EINVAL;
	u64 me = libsystem_thread_key();
	libsystem_lock(&rw->word);
	rw->writers_waiting++;
	while (rw->readers != 0) {
		u32 seen = __atomic_load_n(&rw->seq, __ATOMIC_ACQUIRE);
		libsystem_unlock(&rw->word);
		libsystem_wait_word(&rw->seq, seen);
		libsystem_lock(&rw->word);
	}
	rw->writers_waiting--;
	rw->readers = -1;
	rw->writer_owner = me;
	libsystem_unlock(&rw->word);
	return 0;
}

int pthread_rwlock_trywrlock(rwlock_t *rw)
{
	if (rw_invalid(rw)) return EINVAL;
	libsystem_lock(&rw->word);
	if (rw->readers != 0) { libsystem_unlock(&rw->word); return EBUSY; }
	rw->readers = -1;
	rw->writer_owner = libsystem_thread_key();
	libsystem_unlock(&rw->word);
	return 0;
}

int pthread_rwlock_unlock(rwlock_t *rw)
{
	if (rw_invalid(rw)) return EINVAL;
	libsystem_lock(&rw->word);
	int wake = 0;
	if (rw->readers < 0) {
		if (rw->writer_owner != libsystem_thread_key()) { libsystem_unlock(&rw->word); return EPERM; }
		rw->readers = 0;
		rw->writer_owner = 0;
		wake = 1;
	} else if (rw->readers > 0) {
		if (--rw->readers == 0) wake = 1;
	} else {
		libsystem_unlock(&rw->word);
		return EPERM;
	}
	if (wake) {
		__atomic_add_fetch(&rw->seq, 1, __ATOMIC_RELEASE);
		libsystem_wake_word(&rw->seq, 1);
	}
	libsystem_unlock(&rw->word);
	return 0;
}
