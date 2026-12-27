/* SPDX-License-Identifier: GPL-3.0-only */
/* Clean-room intra-libdispatch glue for HAVE_MACH=1 / VOUCHER_USE_MACH_VOUCHER=0 bring-up:
 * missing TSD keys declared in src/shims/tsd.h:193-194, workgroup cleanup stub,
 * and unsigned 128-bit division helper (__udivti3). */
#include <mach/mach_traps.h>
#include <mach/port.h>
#include <pthread.h>
#include <stdint.h>

pthread_key_t dispatch_priority_key;
pthread_key_t dispatch_r2k_key;

static pthread_key_t g_special_reply_key;
static pthread_once_t g_special_reply_once = PTHREAD_ONCE_INIT;

static void
srp_tsd_dtor(void *val)
{
	mach_port_t port = (mach_port_t)(uintptr_t)val;
	if (port != MACH_PORT_NULL) {
		(void)thread_destruct_special_reply_port(port, THREAD_SPECIAL_REPLY_PORT_ALL);
	}
}

static void
special_reply_key_init(void)
{
	if (pthread_key_create(&g_special_reply_key, srp_tsd_dtor) != 0) {
		__builtin_trap();
	}
}

/* libsystem_thread.c rejects unregistered TSD keys, so allocate a real pthread_key_t lazily. */
__attribute__((visibility("hidden"))) pthread_key_t
_dispatch_mach_special_reply_key(void)
{
	if (pthread_once(&g_special_reply_once, special_reply_key_init) != 0) {
		__builtin_trap();
	}
	return g_special_reply_key;
}

void
_os_workgroup_tsd_cleanup(void *ctxt)
{
	(void)ctxt;
}

__attribute__((visibility("hidden"))) unsigned __int128
__udivti3(unsigned __int128 n, unsigned __int128 d)
{
	if (d == 0) {
		__builtin_trap();
	}
	if (n < d) {
		return 0;
	}
	if (d == 1) {
		return n;
	}
	if ((uint64_t)(n >> 64) == 0 && (uint64_t)(d >> 64) == 0) {
		return (unsigned __int128)((uint64_t)n / (uint64_t)d);
	}
	unsigned __int128 q = 0;
	unsigned __int128 r = 0;
	for (int i = 127; i >= 0; i--) {
		r = (r << 1) | ((n >> i) & 1u);
		if (r >= d) {
			r -= d;
			q |= ((unsigned __int128)1) << i;
		}
	}
	return q;
}
