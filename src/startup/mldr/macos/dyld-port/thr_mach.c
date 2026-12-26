/* SPDX-License-Identifier: GPL-3.0-only */
/* Ours only: four threads, each with its own mach_thread_self name, look up their own service by name 200 times at the same moment
 * (every reply must be the port registered under the name asked) and send one message through mach_msg. Run by
 * tests/mldr/macos/libsystem_thr_mach.sh under machsrv and the guest dyld. */
#include "mach_guest.h"

extern u32 bootstrap_port;
extern int bootstrap_register(u32, const char *, u32);
extern int pthread_create(void **, const void *, void *(*)(void *), void *);
extern int pthread_join(void *, void **);

enum { N = 4, ROUNDS = 200 };
static const char *const names[N] = { "darling.thr.svc0", "darling.thr.svc1", "darling.thr.svc2", "darling.thr.svc3" };
static u32 svc[N], tname[N];
static long bad[N];
static volatile int arrived;

static void *worker(void *a)
{
	long i = (long)a;
	tname[i] = mach_thread_self();
	__atomic_add_fetch(&arrived, 1, __ATOMIC_SEQ_CST);
	while (arrived < N) {}
	for (int r = 0; r < ROUNDS; r++) {
		u32 p = 0;
		if (bootstrap_look_up(bootstrap_port, names[i], &p) || p != svc[i]) bad[i]++;
	}
	struct { hdr_t h; u32 v, pad[16]; } m = { { COPY_SEND, 28, svc[i], 0, 0, 0x41 }, 0x54480000u + (u32)i };
	if (mach_msg(&m, SEND, 28, 0, 0, 0, 0)) bad[i]++;
	return 0;
}

int main(void)
{
	u32 task = mach_task_self();
	void *t[N];
	for (int i = 0; i < N; i++) {
		mach_port_allocate(task, RIGHT_RECEIVE, &svc[i]);
		mach_port_insert_right(task, svc[i], svc[i], MAKE_SEND);
		outn("reg_kr", bootstrap_register(bootstrap_port, names[i], svc[i]));
	}
	for (long i = 0; i < N; i++) pthread_create(&t[i], 0, worker, (void *)i);
	for (int i = 0; i < N; i++) pthread_join(t[i], 0);
	long total = 0;
	for (int i = 0; i < N; i++) total += bad[i];
	outn("bad_lookups_and_sends", total);
	int distinct = 1;
	for (int i = 0; i < N; i++) {
		if (!tname[i]) distinct = 0;
		for (int j = 0; j < i; j++) if (tname[i] == tname[j]) distinct = 0;
	}
	outn("thread_names_distinct", distinct);
	for (int i = 0; i < N; i++) {
		struct { hdr_t h; u32 v, pad[16]; } m = { { 0 } };
		outn("recv_kr", mach_msg(&m, RCV | RCV_TIMEOUT, 0, sizeof m, svc[i], 2000, 0));
		outn("payload", m.v);
	}
	_exit(0);
	return 0;
}
