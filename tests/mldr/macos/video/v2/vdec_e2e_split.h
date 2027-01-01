/* SPDX-License-Identifier: GPL-3.0-only */
/* The two processes of the end-to-end test (vdec_core_test.m built with -DVDEC_E2E). The PARENT is the provider: the real channel core,
 * vdec_ctl.m, the rings, the engine and VideoToolbox, in this process; it receives the guest's requests on a service port and hands them
 * to the core, as dh_provider.c does. The CHILD is the guest: vdec_e2e.h, the same binary started with --guest, holding the receive
 * rights of its doorbells itself, so that the core's own dh_bell_target_ok (which refuses a receive right in the provider's process) is
 * the one that runs. The service port reaches the child as a registered port, which every child inherits.
 *
 * With E2E_HOSTILE=1 the child is a hostile guest too:
 *   - before CREATE: a doorbell that is a kernel object (a memory entry, a semaphore, the host port, a task name, the clock) is refused
 *     with DH_E_INVAL, each time, and the provider goes on;
 *   - after CREATE, before START, and again all the time while it decodes: the cache mode of every entry it holds (the ring's and the
 *     slots') is changed, modes 2 (IO) and 4 (WCOMB) first, with read and write and then with read only. It must work on the ring's
 *     entry (else the test proves nothing) and must be refused on every slot entry;
 *   - while the session starts and drains another request is timed (DESTROY of a handle that does not exist): it is answered at once.
 * The guest's frames must still come out right, and the provider must end with every name back. */
#ifndef VDEC_E2E_SPLIT_H
#define VDEC_E2E_SPLIT_H
#include <mach/mach_time.h>
#include <spawn.h>
#include <sys/wait.h>
#include <mach-o/dyld.h>
#include <mach/semaphore.h>
#include <mach/clock.h>

extern char **environ;

/* ---- the child ---- */
static mach_port_t g_svc;

/* The request as create() and handle_call() built it (the form the provider receives it in) becomes the request as a guest sends it. */
static void core_request_child(mach_msg_header_t *h)
{
	mach_port_t so = h->msgh_remote_port;
	h->msgh_bits = (h->msgh_bits & MACH_MSGH_BITS_COMPLEX) | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MOVE_SEND_ONCE);
	h->msgh_remote_port = g_svc, h->msgh_local_port = so;
	kern_return_t kr = mach_msg(h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, h->msgh_size, 0, MACH_PORT_NULL, 5000, MACH_PORT_NULL);
	CHECK(!kr, @"the provider did not take the request: %x", kr);
}

/* E2E_HOSTILE is a list of words: bells (kernel objects as doorbells), modes (cache modes), latency (another request is timed). */
static int e2e_hostile_has(const char *w)
{
	const char *v = getenv("E2E_HOSTILE");
	return v && strstr(v, w);
}
static int e2e_hostile(void) { return getenv("E2E_HOSTILE") != NULL; }

static atomic_int g_hostile_stop, g_hostile_kicks;
static atomic_uint g_hostile_max_us, g_hostile_n;

static kern_return_t change_mode(mach_port_t entry, int mode, vm_prot_t prot)
{
	memory_object_size_t n = 16384;
	mach_port_t x = MACH_PORT_NULL;
	kern_return_t kr = mach_make_memory_entry_64(mach_task_self(), &n, 0, MAP_MEM_ONLY | (mode << 24) | prot, &x, entry);
	if (x)
		mach_port_deallocate(mach_task_self(), x);
	return kr;
}

/* Every entry the guest holds: read and write first, then read only, as a guest that tries both. 0 if either works. */
static kern_return_t try_change(mach_port_t entry, int mode)
{
	return change_mode(entry, mode, VM_PROT_READ | VM_PROT_WRITE) == KERN_SUCCESS ? KERN_SUCCESS : change_mode(entry, mode, VM_PROT_READ);
}

static const int g_modes[] = { MAP_MEM_IO, MAP_MEM_WCOMB, MAP_MEM_INNERWBACK, MAP_MEM_POSTED, MAP_MEM_WTHRU, MAP_MEM_COPYBACK };

static void hostile_round(const dh_msg_vdec_create_reply *r, int first_only)
{
	for (unsigned m = 0; m < sizeof g_modes / sizeof *g_modes; m++) {
		if (first_only && g_modes[m] != MAP_MEM_IO && g_modes[m] != MAP_MEM_WCOMB)
			continue;
		CHECK(try_change(r->ports[VDEC_RP_RING].name, g_modes[m]) == KERN_SUCCESS,
		    @"the test cannot change the cache mode %d of the ring entry: it proves nothing", g_modes[m]);
		for (uint32_t i = 0; i < r->body.slots; i++)
			CHECK(try_change(r->ports[VDEC_RP_SLOT0 + i].name, g_modes[m]) != KERN_SUCCESS, @"the guest changed the cache mode %d of slot %u", g_modes[m], i);
	}
}

static dh_msg_vdec_create_reply g_hreply;
/* One mode at a time, each held for a moment, so that the provider's copies meet every mode, not only the last one of a round. */
static void *hostile_main(void *p)
{
	(void)p;
	while (!atomic_load(&g_hostile_stop))
		for (unsigned m = 0; m < sizeof g_modes / sizeof *g_modes && !atomic_load(&g_hostile_stop); m++) {
			CHECK(try_change(g_hreply.ports[VDEC_RP_RING].name, g_modes[m]) == KERN_SUCCESS, @"the mode %d of the ring entry cannot be changed", g_modes[m]);
			for (uint32_t i = 0; i < g_hreply.body.slots; i++)
				CHECK(try_change(g_hreply.ports[VDEC_RP_SLOT0 + i].name, g_modes[m]) != KERN_SUCCESS, @"the guest changed mode %d of slot %u", g_modes[m], i);
			atomic_fetch_add(&g_hostile_kicks, 1);
			usleep(700);
		}
	return NULL;
}

/* Another request while this session starts and drains: its answer time. */
static void *latency_main(void *p)
{
	(void)p;
	mach_port_t rr = rx_new(0);
	while (!atomic_load(&g_hostile_stop)) {
		uint64_t t0 = mach_absolute_time();
		msg_buf m;
		handle_call(rr, DH_MSG_VDEC_DESTROY, 0x7fffff00u);
		get_reply(rr, DH_MSG_VDEC_DESTROY_REPLY, sizeof(dh_msg_vdec_destroy_reply), &m);
		mach_timebase_info_data_t tb;
		mach_timebase_info(&tb);
		unsigned us = (unsigned)((mach_absolute_time() - t0) * tb.numer / tb.denom / 1000), o = atomic_load(&g_hostile_max_us);
		while (us > o && !atomic_compare_exchange_weak(&g_hostile_max_us, &o, us))
			;
		atomic_fetch_add(&g_hostile_n, 1);
		usleep(2000);
	}
	return NULL;
}

static pthread_t g_ht, g_lt;

static void hostile_kobject_bells(const dh_vdec_desc *d)
{
	mach_port_t obj[5] = { 0 };
	memory_object_size_t n = 16384;
	semaphore_t sem;
	CHECK(!mach_make_memory_entry_64(mach_task_self(), &n, 0, VM_PROT_READ | VM_PROT_WRITE | MAP_MEM_NAMED_CREATE, &obj[0], MACH_PORT_NULL) &&
	    !semaphore_create(mach_task_self(), &sem, SYNC_POLICY_FIFO, 0), @"objects");
	obj[1] = sem;
	obj[2] = mach_host_self();
	CHECK(!task_name_for_pid(mach_task_self(), getpid(), &obj[3]), @"task name");
	CHECK(!host_get_clock_service(mach_host_self(), SYSTEM_CLOCK, &obj[4]), @"clock");
	for (int k = 0; k < 5; k++)
		for (int which = 0; which < 2; which++) { /* as the space doorbell, and as the descriptor doorbell */
			mach_port_t good = rx_new(1);
			dh_msg_vdec_create_reply r;
			int32_t st = create(rx_new(0), d, which ? good : obj[k], which ? obj[k] : good, &r);
			CHECK(st == DH_E_INVAL, @"kernel object %d as doorbell %d: status %d, want DH_E_INVAL", k, which, st);
		}
}

static void hostile_after_create(const dh_msg_vdec_create_reply *r)
{
	if (!e2e_hostile_has("modes"))
		return;
	g_hreply = *r;
	hostile_round(r, 1);
}

static void hostile_after_start(const dh_msg_vdec_create_reply *r)
{
	(void)r;
	if (e2e_hostile_has("modes"))
		pthread_create(&g_ht, NULL, hostile_main, NULL);
	if (e2e_hostile_has("latency"))
		pthread_create(&g_lt, NULL, latency_main, NULL);
}

static void hostile_end(void)
{
	atomic_store(&g_hostile_stop, 1);
	if (e2e_hostile_has("modes")) {
		pthread_join(g_ht, NULL);
		CHECK(atomic_load(&g_hostile_kicks) >= 5 * (int)(sizeof g_modes / sizeof *g_modes), @"only %d mode changes while decoding, want at least five full cycles", atomic_load(&g_hostile_kicks));
	}
	if (e2e_hostile_has("latency")) {
		pthread_join(g_lt, NULL);
		CHECK(atomic_load(&g_hostile_max_us) < 500000, @"another client's request took %u us", atomic_load(&g_hostile_max_us));
	}
	if (e2e_hostile())
		printf("hostile guest (%s): %d mode rounds while decoding, %u other requests answered, the slowest in %u us\n", getenv("E2E_HOSTILE"),
		    atomic_load(&g_hostile_kicks), atomic_load(&g_hostile_n), atomic_load(&g_hostile_max_us));
}
#define E2E_AFTER_CREATE(r) hostile_after_create(r)
#define E2E_AFTER_START(r) hostile_after_start(r)
#define E2E_AT_END() hostile_end()

/* ---- the parent ---- */
static pid_t g_child;

static void spawn_guest(mach_port_t svc, int argc, char **argv)
{
	mach_port_t reg[1] = { svc };
	CHECK(!mach_ports_register(mach_task_self(), reg, 1), @"register the service port");
	char path[4096];
	uint32_t n = sizeof path;
	CHECK(!_NSGetExecutablePath(path, &n), @"path");
	char *av[64];
	int k = 0;
	av[k++] = path, av[k++] = (char *)"--guest";
	for (int i = 1; i < argc && k < 62; i++)
		av[k++] = argv[i];
	av[k] = NULL;
	CHECK(!posix_spawn(&g_child, path, NULL, NULL, av, environ), @"spawn the guest");
	mach_port_t none[1] = { MACH_PORT_NULL };
	mach_ports_register(mach_task_self(), none, 0); /* later children do not get the service port */
}

/* Serves the guest's requests until it exits; 0 if it ended well. */
static int serve_guest(mach_port_t svc)
{
	for (;;) {
		union { mach_msg_header_t h; uint8_t b[2048]; } m;
		kern_return_t kr = mach_msg(&m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof m, svc, 100, MACH_PORT_NULL);
		if (!kr) {
			core_request(&m.h);
			continue;
		}
		CHECK(kr == MACH_RCV_TIMED_OUT, @"receive: %x", kr);
		int status = 0;
		if (waitpid(g_child, &status, WNOHANG) == g_child)
			return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
	}
}
#endif
