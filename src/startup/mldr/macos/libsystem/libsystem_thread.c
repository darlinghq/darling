// SPDX-License-Identifier: GPL-3.0-only
// Threads of the private libSystem: the launcher's thread service starts them (public POSIX calls, launch.c), this file registers each
// one under its tpidrro_el0 value (read only, set by the kernel), runs its function and its cleanup. Sources: PROVENANCE.md, stage 6.
typedef unsigned long size_t;
typedef unsigned long u64;

extern long write(int, const void *, size_t);
extern void _exit(int);

struct service {
	int (*create)(void **t, void *(*entry)(void *, void *), void *fn, void *arg, size_t stack);
	int (*join)(void *t, void **ret);
	int (*detach)(void *t);
	void (*exit)(void *ret);
	void *(*self)(void);
};

struct thr { u64 key; void *host; };
enum { SLOTS = 256 };
static struct thr table[SLOTS]; // key 0 marks a free slot
static volatile int table_lock;  // short critical sections that never block
static struct service *svc;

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
	return v & ~7ul; // the low bits hold the CPU number
}

static void tlock(void) { while (__atomic_exchange_n(&table_lock, 1, __ATOMIC_ACQUIRE)) {} }
static void tunlock(void) { __atomic_store_n(&table_lock, 0, __ATOMIC_RELEASE); }

static void register_self(void)
{
	u64 k = self_key();
	tlock();
	for (int i = 0; i < SLOTS; i++)
		if (!table[i].key) { table[i].key = k; table[i].host = svc ? svc->self() : 0; tunlock(); return; }
	tunlock();
	die("libSystem: too many live threads\n");
}

static void unregister_self(void)
{
	u64 k = self_key();
	tlock();
	for (int i = 0; i < SLOTS; i++)
		if (table[i].key == k) table[i].key = 0;
	tunlock();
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

// The first code of every new thread, called by the launcher's start routine.
void *libsystem_thread_entry(void *fn, void *arg)
{
	register_self();
	void *r = ((void *(*)(void *))fn)(arg);
	unregister_self();
	return r;
}

// Without a thread service (a launcher that offers none) every call that needs one fails: spawn with ENOSYS, join with ESRCH.
int libsystem_thread_spawn(void *(*fn)(void *), void *arg, void **h)
{
	if (!svc) return 78;
	return svc->create(h, libsystem_thread_entry, (void *)fn, arg, 0);
}

int libsystem_thread_join(void *h, void **ret) { return svc ? svc->join(h, ret) : 3; }

// Reads thread_service=HEX from the apple vector (if any) and registers the main thread.
__attribute__((visibility("hidden"))) void libsystem_thread_init(char **apple)
{
	for (char **a = apple; a && *a; a++) {
		const char *s = *a, *p = "thread_service=";
		while (*p && *s == *p) s++, p++;
		if (*p) continue;
		u64 v = 0;
		for (; *s; s++) v = v * 16 + (u64)(*s <= '9' ? *s - '0' : *s - 'a' + 10);
		svc = (struct service *)v;
	}
	register_self();
}
