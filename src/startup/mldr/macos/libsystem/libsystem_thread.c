// SPDX-License-Identifier: GPL-3.0-only
// Threads of the private libSystem: the launcher's thread service starts them (launch.c); each is registered under its tpidrro_el0 value
// (read only, kernel-set), runs its function, then its cleanup.
typedef unsigned long size_t;
typedef unsigned long u64;
#include "libsystem_thread.h"

extern long write(int, const void *, size_t);
extern void _exit(int);
extern void exit(int);
extern unsigned int mach_thread_self(void);
extern unsigned int mach_task_self(void);
extern int mach_port_deallocate(unsigned int, unsigned int);
extern void libsystem_wait_word(volatile unsigned int *, unsigned int);
extern void libsystem_wake_word(volatile unsigned int *, int);

struct service {
	int (*create)(void **t, void *(*entry)(void *, void *), void *fn, void *arg, size_t stack);
	int (*join)(void *t, void **ret);
	int (*detach)(void *t);
	void (*exit)(void *ret);
	void *(*self)(void);
};

enum { SLOTS = 256, KEYS = 128, DTOR_ROUNDS = 4 };
enum { RESERVED_LO = 40, RESERVED_HI = 59 }; // Apple's objc (40-49) and CoreFoundation (50-59) keys: never handed out by key_create; always valid
_Static_assert(RESERVED_HI < KEYS, "reserved keys must fit the key table");
struct thr { u64 key; void *host; unsigned int mach_port; int err; int dl_depth; void *stack_top; struct tlv_state tlv; const void *vals[KEYS]; };
static int fallback_errno; // before the thread is registered
static struct thr table[SLOTS]; // key 0 marks a free slot (see known-issues.md, stage 6: a thread whose masked tpidrro_el0 is 0 would not register)
static volatile int table_lock;  // short critical sections that never block
static struct service *svc;
static u64 main_key; // the thread that ran libsystem_thread_init
static int threaded; // a thread has been created

static void die(const char *msg)
{
	size_t n = 0;
	while (msg[n]) n++;
	write(2, msg, n);
	_exit(74);
}

static u64 self_key(void)
{
	u64 v;
	__asm__ volatile("mrs %0, tpidrro_el0" : "=r"(v));
	return v & ~7ul; // the low 3 bits are masked off as rt_sys.c does; what the kernel keeps there is not claimed
}

static void tlock(void) { while (__atomic_exchange_n(&table_lock, 1, __ATOMIC_ACQUIRE)) {} }
static void tunlock(void) { __atomic_store_n(&table_lock, 0, __ATOMIC_RELEASE); }

static void register_self(void *stack_top)
{
	u64 k = self_key();
	unsigned int mp = mach_thread_self();
	tlock();
	for (int i = 0; i < SLOTS; i++)
		if (!table[i].key) { table[i].key = k; table[i].host = svc ? svc->self() : 0; table[i].mach_port = mp; table[i].stack_top = stack_top; for (int v = 0; v < KEYS; v++) table[i].vals[v] = 0; table[i].err = fallback_errno; table[i].dl_depth = 0; table[i].tlv = (struct tlv_state){ 0, 0, 0 }; tunlock(); return; }
	tunlock();
	die("libSystem: too many live threads\n");
}

static void unregister_self(void)
{
	u64 k = self_key();
	unsigned int mp = 0;
	tlock();
	for (int i = 0; i < SLOTS; i++)
		if (table[i].key == k) { mp = table[i].mach_port; table[i].mach_port = 0; table[i].stack_top = 0; table[i].key = 0; break; }
	tunlock();
	if (mp) mach_port_deallocate(mach_task_self(), mp);
}

unsigned int libsystem_thread_mach_port(void *host)
{
	unsigned int mp = 0;
	tlock();
	for (int i = 0; i < SLOTS; i++)
		if (table[i].key && table[i].host == host) { mp = table[i].mach_port; break; }
	tunlock();
	return mp;
}

void *libsystem_thread_stackaddr(void *host)
{
	void *top = 0;
	if (!host) return 0;
	tlock();
	for (int i = 0; i < SLOTS; i++)
		if (table[i].key && table[i].host == host) { top = table[i].stack_top; break; }
	tunlock();
	return top;
}

// Whether the calling thread has an entry in the table.
int libsystem_thread_registered(void)
{
	u64 k = self_key();
	int found = 0;
	tlock();
	for (int i = 0; i < SLOTS; i++)
		if (table[i].key == k) found = 1;
	tunlock();
	return found;
}

u64 libsystem_thread_key(void) { return self_key(); }
int libsystem_thread_is_main(void) { return self_key() == main_key; }
int libsystem_thread_is_threaded(void) { return __atomic_load_n(&threaded, __ATOMIC_RELAXED); }
// Threads have no names here: a live thread's name is empty, any other handle is ESRCH.
int libsystem_thread_name(void *host, char *buf, size_t n)
{
	int found = 0;
	tlock();
	for (int i = 0; i < SLOTS; i++)
		if (table[i].key && table[i].host == host) found = 1;
	tunlock();
	if (!host || !found) return 3;
	if (!n) return 34; // ERANGE
	buf[0] = 0;
	return 0;
}

// The number of threads in the table.
int libsystem_thread_live(void)
{
	int n = 0;
	tlock();
	for (int i = 0; i < SLOTS; i++) n += table[i].key != 0;
	tunlock();
	return n;
}

static struct thr *self_thr(void)
{
	u64 k = self_key();
	for (int i = 0; i < SLOTS; i++)
		if (__atomic_load_n(&table[i].key, __ATOMIC_RELAXED) == k) return &table[i];
	return 0;
}

// errno lives in the thread's table entry; the syscall stubs reach it through these.
__attribute__((visibility("hidden"))) int *libsystem_errno_ptr(void)
{
	struct thr *t = self_thr();
	return t ? &t->err : &fallback_errno;
}
__attribute__((visibility("hidden"))) long libsystem_set_errno(int e)
{
	*libsystem_errno_ptr() = e;
	return -1;
}
// A small number unique among the live threads, never 0: the owner word of a stdio lock.
__attribute__((visibility("hidden"))) int libsystem_thread_id(void)
{
	struct thr *t = self_thr();
	return t ? (int)(t - table) + 1 : 0x3fffffff;
}

// The calling thread's own stack top, 0 for a thread the table does not know. test_no_top forces that case; only a LS_TEST_HOOKS build
// exports the switch.
static int test_no_top;
void libsystem_test_no_stack_top(int on) { test_no_top = on; }
__attribute__((visibility("hidden"))) void *libsystem_thread_self_stack_top(void)
{
	struct thr *t = test_no_top ? 0 : self_thr();
	return t ? t->stack_top : 0;
}

// How many dlopen calls the calling thread is inside (an initialiser may dlopen or dlclose again).
__attribute__((visibility("hidden"))) int libsystem_dl_depth_add(int d)
{
	static int fallback;
	struct thr *t = self_thr();
	int *p = t ? &t->dl_depth : &fallback;
	return *p += d;
}

static struct tlv_state fallback_tlv; // before the thread is registered
struct tlv_state *libsystem_tlv_state(void)
{
	struct thr *t = self_thr();
	return t ? &t->tlv : &fallback_tlv;
}

// Thread-specific keys: KEYS per process, 0 and the reserved range never handed out by key_create, each with an optional destructor that runs at thread exit.
static void (*key_dtor[KEYS])(void *);
static char key_used[KEYS];
static volatile int key_lock;

int libsystem_key_create(unsigned long *key, void (*dtor)(void *))
{
	while (__atomic_exchange_n(&key_lock, 1, __ATOMIC_ACQUIRE)) {}
	for (int i = 1; i < KEYS; i++) {
		if (i >= RESERVED_LO && i <= RESERVED_HI) continue;
		if (!key_used[i]) { key_used[i] = 1; key_dtor[i] = dtor; *key = (unsigned long)i; __atomic_store_n(&key_lock, 0, __ATOMIC_RELEASE); return 0; }
	}
	__atomic_store_n(&key_lock, 0, __ATOMIC_RELEASE);
	write(2, "libSystem: pthread_key_create: out of keys (EAGAIN)\n", 52);
	return 35; // EAGAIN
}
// Reserved keys are always valid (objc4 writes some without pthread_key_init_np); init only registers the destructor.
static int key_valid(unsigned long key) { return key < KEYS && (key_used[key] || (key >= RESERVED_LO && key <= RESERVED_HI)); }
int libsystem_key_init(unsigned long key, void (*dtor)(void *))
{
	if (key < RESERVED_LO || key > RESERVED_HI) return 22;
	while (__atomic_exchange_n(&key_lock, 1, __ATOMIC_ACQUIRE)) {}
	key_dtor[key] = dtor;
	__atomic_store_n(&key_lock, 0, __ATOMIC_RELEASE);
	return 0;
}
int libsystem_key_delete(unsigned long key) // a later key with the same number must start empty in every thread
{
	int r = 22;
	if (key >= KEYS) return r;
	while (__atomic_exchange_n(&key_lock, 1, __ATOMIC_ACQUIRE)) {}
	if (key_used[key]) {
		key_used[key] = 0; key_dtor[key] = 0;
		for (int i = 0; i < SLOTS; i++) table[i].vals[key] = 0;
		r = 0;
	}
	__atomic_store_n(&key_lock, 0, __ATOMIC_RELEASE);
	return r;
}
int libsystem_key_set(unsigned long key, const void *v)
{
	struct thr *t = self_thr();
	if (!key_valid(key) || !t) return 22;
	t->vals[key] = v;
	return 0;
}
void *libsystem_key_get(unsigned long key)
{
	struct thr *t = self_thr();
	return key_valid(key) && t ? (void *)t->vals[key] : 0;
}

// What every thread runs last, whether its function returned or called pthread_exit: key destructors, then the table entry.
static void thread_cleanup(void)
{
	struct thr *t = self_thr();
	for (int round = 0; round < DTOR_ROUNDS; round++) {
		int ran = 0;
		for (int i = 0; i < KEYS; i++) {
			const void *v = t->vals[i];
			if (!v || !key_valid(i) || !key_dtor[i]) continue;
			t->vals[i] = 0;
			key_dtor[i]((void *)v);
			ran = 1;
		}
		if (!ran) break;
	}
	libsystem_tlv_thread_exit(); // last: a destructor above may have touched thread-local variables
	unregister_self();
}

// The first code of every new thread, called by the launcher's start routine.
void *libsystem_thread_entry(void *fn, void *arg)
{
	volatile char stack_marker = 0;
	register_self((void *)((u64)&stack_marker & ~15ul));
	void *r = ((void *(*)(void *))fn)(arg);
	thread_cleanup();
	return r;
}

__attribute__((noreturn)) void libsystem_thread_exit(void *ret)
{
	if (!svc) exit(0); // the only thread, in a launcher without a thread service
	thread_cleanup();
	svc->exit(ret);
	__builtin_unreachable();
}

// Without a thread service (a launcher that offers none) every call that needs one fails: create with ENOSYS, the others with ESRCH.
// create returns only once the child is registered, so the handle is usable (setschedparam, mach_thread_np) as soon as it is returned.
struct boot { void *(*fn)(void *); void *arg; volatile unsigned int done; };
static void *boot_run(void *p)
{
	struct boot *b = p;
	void *(*fn)(void *) = b->fn;
	void *arg = b->arg;
	__atomic_store_n(&b->done, 1, __ATOMIC_RELEASE);
	// the parent may already have returned: waking a dead stack address is harmless (ulock_wake never reads it, waiters loop)
	libsystem_wake_word(&b->done, 1);
	return fn(arg);
}
int libsystem_thread_create(void *(*fn)(void *), void *arg, size_t stack, void **h)
{
	if (!svc) return 78;
	__atomic_store_n(&threaded, 1, __ATOMIC_RELAXED);
	struct boot b = { fn, arg, 0 };
	int r = svc->create(h, libsystem_thread_entry, (void *)boot_run, &b, stack);
	if (r) return r;
	while (!__atomic_load_n(&b.done, __ATOMIC_ACQUIRE)) libsystem_wait_word(&b.done, 0);
	return 0;
}
int libsystem_thread_join(void *h, void **ret) { return svc ? svc->join(h, ret) : 3; }
int libsystem_thread_detach(void *h) { return svc ? svc->detach(h) : 3; }
void *libsystem_thread_host_self(void) { return svc ? svc->self() : 0; }

// Reads thread_service=HEX from the apple vector (if any; trusted: only the launcher writes the vector) and registers the main thread.
__attribute__((visibility("hidden"))) void libsystem_thread_init(char **apple)
{
	volatile char stack_marker = 0;
	u64 sp = (u64)&stack_marker;
	u64 top = sp & ~15ul;
	u64 ap = (u64)apple;
	// launch.c places the apple vector on the main stack above dyld's entry frame.
	if (ap > sp && ap - sp < (16ul << 20)) top = ap & ~15ul;
	for (char **a = apple; a && *a; a++) {
		const char *s = *a, *p = "thread_service=";
		while (*p && *s == *p) s++, p++;
		if (*p) continue;
		u64 v = 0;
		for (; *s; s++) v = v * 16 + (u64)(*s <= '9' ? *s - '0' : *s - 'a' + 10);
		svc = (struct service *)v;
	}
	register_self((void *)top);
	main_key = self_key();
}
