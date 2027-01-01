// SPDX-License-Identifier: GPL-3.0-only
// win_proc: a second process for the window tests. The provider refuses a doorbell whose receive right is in its own process
// (dh_bell_target_ok), so a test guest cannot hold its doorbell itself. This header starts the test program again as a helper that
//   - makes a doorbell port, holds its receive right and forwards every ring to a port of the test (win_proc_bell), and
//   - acts as a hostile guest on a region and a provider doorbell it is given (win_proc_cache, win_proc_frame, win_proc_scribble).
// Include it once, in a test program, after win_helpers.h. The helper starts before main (constructor) when WIN_PROC_CHILD is set.
#ifndef WIN_PROC_H
#define WIN_PROC_H
#include <crt_externs.h>
#include <errno.h>
#include <mach-o/dyld.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include "dh_hostile.h"
#include "dh_window_shm.h"

extern char **environ;
enum { WP_HELLO = 1, WP_BELL, WP_BELL_R, WP_CACHE, WP_FRAME, WP_SCRIBBLE, WP_DRAIN, WP_DONE, WP_QUIT };
typedef struct { mach_msg_header_t h; mach_msg_body_t body; mach_msg_port_descriptor_t d[2]; uint32_t op, a[6]; } wp_out;
typedef struct { wp_out m; mach_msg_trailer_t t; char pad[64]; } wp_in;

static mach_port_t wp_send_desc(mach_port_t to, int op, mach_port_t p0, int disp0, mach_port_t p1, int disp1, const uint32_t *a) {
	wp_out m; memset(&m, 0, sizeof m);
	m.h.msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
	m.h.msgh_size = sizeof m; m.h.msgh_remote_port = to; m.body.msgh_descriptor_count = 2;
	m.d[0] = (mach_msg_port_descriptor_t){ .name = p0, .disposition = (uint8_t)(p0 ? disp0 : MACH_MSG_TYPE_COPY_SEND), .type = MACH_MSG_PORT_DESCRIPTOR };
	m.d[1] = (mach_msg_port_descriptor_t){ .name = p1, .disposition = (uint8_t)(p1 ? disp1 : MACH_MSG_TYPE_COPY_SEND), .type = MACH_MSG_PORT_DESCRIPTOR };
	m.op = (uint32_t)op; if (a) memcpy(m.a, a, sizeof m.a);
	return mach_msg(&m.h, MACH_SEND_MSG, sizeof m, 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
}

// ---- the helper process ----
static void wp_child(void) {
	mach_port_array_t ra; mach_msg_type_number_t rn; mach_ports_lookup(mach_task_self(), &ra, &rn);
	mach_port_t R = ra[0], K, PS;
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &K);
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_PORT_SET, &PS);
	mach_port_move_member(mach_task_self(), K, PS);
	wp_send_desc(R, WP_HELLO, K, MACH_MSG_TYPE_MAKE_SEND, MACH_PORT_NULL, 0, NULL);
	enum { MAXB = 256 }; mach_port_t fwd_to[MAXB], fwd_from[MAXB]; int nb = 0;
	uint8_t *reg = NULL; uint32_t reg_bytes = 0; mach_port_t pbell = MACH_PORT_NULL; uint64_t rnd = 88172645463325252ull;
	for (;;) {
		wp_in in; memset(&in, 0, sizeof in);
		kern_return_t kr = mach_msg(&in.m.h, MACH_RCV_MSG | MACH_RCV_LARGE | MACH_RCV_TIMEOUT, 0, sizeof in, PS, 1000, MACH_PORT_NULL);
		if (kr == MACH_RCV_TIMED_OUT) { if (getppid() == 1) _exit(0); continue; }
		if (kr) _exit(3);
		mach_port_t lp = in.m.h.msgh_local_port;
		if (lp != K) { for (int i = 0; i < nb; i++) if (fwd_from[i] == lp) dh_bell_ring(fwd_to[i]); continue; } // a ring: pass it on
		uint32_t res = 0;
		switch (in.m.op) {
		case WP_BELL: {
			mach_port_t c; mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &c); mach_port_move_member(mach_task_self(), c, PS);
			if (nb < MAXB) { fwd_from[nb] = c; fwd_to[nb] = in.m.d[0].name; nb++; }
			wp_send_desc(R, WP_BELL_R, c, MACH_MSG_TYPE_MAKE_SEND, MACH_PORT_NULL, 0, NULL);
			continue; }
		case WP_CACHE: { // entry in d[0], pbell in d[1]; a: mode, via, region bytes
			mach_vm_address_t a = 0; reg_bytes = in.m.a[2]; pbell = in.m.d[1].name;
			res = (uint32_t)dh_hostile_cache(in.m.d[0].name, reg_bytes, in.m.a[0], (int)in.m.a[1]);
			reg = NULL;
			if (!mach_vm_map(mach_task_self(), &a, reg_bytes, 0, VM_FLAGS_ANYWHERE, in.m.d[0].name, 0, 0, 3, 3, VM_INHERIT_NONE)) reg = (uint8_t *)a;
			break; }
		case WP_FRAME: // a: w, h, x0 (y0 = x0), scribble the pixels first; the lock words are not touched. Only aligned volatile stores.
		case WP_SCRIBBLE: {
			if (!reg) { res = 99; break; }
			uint32_t w = in.m.a[0], h = in.m.a[1], x0 = in.m.a[2], rounds = in.m.a[3];
			volatile uint64_t *px = (volatile uint64_t *)(reg + DHW_OFF_PIXELS);
			uint64_t words = (uint64_t)(reg_bytes - DHW_OFF_PIXELS) / 8;
			for (uint32_t r = 0; r < rounds; r++) for (uint64_t i = 0; i < words; i += 7) { rnd ^= rnd << 13; rnd ^= rnd >> 7; rnd ^= rnd << 17; px[i] = rnd; }
			if (in.m.op == WP_FRAME) {
				volatile uint32_t *hd = (volatile uint32_t *)reg; // dhw_region fields by offset: w 128, h 132, scale 136, count 140, x0 144, y0 148, x1 152, y1 156, notify 160
				hd[32] = w; hd[33] = h; hd[34] = 100; hd[36] = x0; hd[37] = x0; hd[38] = w; hd[39] = h; hd[40] = 1; hd[35] = hd[35] + 1;
				dh_bell_ring(pbell);
			}
			break; }
		case WP_DRAIN: // the guest reads every event: its tail becomes the head (aligned volatile accesses)
			if (!reg) { res = 99; break; }
			*(volatile uint32_t *)(reg + DHW_OFF_TAIL) = *(volatile uint32_t *)(reg + DHW_OFF_HEAD);
			break;
		case WP_QUIT: _exit(0);
		}
		wp_send_desc(R, WP_DONE, MACH_PORT_NULL, 0, MACH_PORT_NULL, 0, &res);
	}
}
__attribute__((constructor)) static void wp_ctor(void) { if (getenv("WIN_PROC_CHILD")) { wp_child(); _exit(0); } }

// ---- the test side ----
static struct { mach_port_t R, K; pid_t pid; pthread_mutex_t mu; } WP = { 0, 0, 0, PTHREAD_MUTEX_INITIALIZER };
static int wp_wait(wp_in *in) {
	memset(in, 0, sizeof *in);
	return mach_msg(&in->m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof *in, WP.R, 30000, MACH_PORT_NULL);
}
static void wp_start(void) {
	if (WP.pid) return;
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &WP.R);
	mach_port_insert_right(mach_task_self(), WP.R, WP.R, MACH_MSG_TYPE_MAKE_SEND);
	mach_port_t s = WP.R; mach_ports_register(mach_task_self(), &s, 1);
	char path[4096]; uint32_t n = sizeof path; _NSGetExecutablePath(path, &n);
	char *av[] = { path, NULL }; setenv("WIN_PROC_CHILD", "1", 1);
	if (posix_spawn(&WP.pid, path, NULL, NULL, av, environ)) { fprintf(stderr, "spawn failed\n"); exit(2); }
	unsetenv("WIN_PROC_CHILD");
	wp_in in; if (wp_wait(&in) || in.m.op != WP_HELLO) { fprintf(stderr, "helper did not start\n"); exit(2); }
	WP.K = in.m.d[0].name;
}
// A send right to a doorbell whose receive right is in the helper; every ring is forwarded to `fwd` (a port of ours with a send right).
static mach_port_t wp_bell(mach_port_t fwd) {
	pthread_mutex_lock(&WP.mu); wp_start();
	wp_send_desc(WP.K, WP_BELL, fwd, MACH_MSG_TYPE_COPY_SEND, MACH_PORT_NULL, 0, NULL);
	wp_in in; mach_port_t p = MACH_PORT_NULL;
	if (!wp_wait(&in) && in.m.op == WP_BELL_R) p = in.m.d[0].name;
	pthread_mutex_unlock(&WP.mu); return p;
}
static uint32_t wp_call(int op, mach_port_t p0, mach_port_t p1, const uint32_t *a) {
	pthread_mutex_lock(&WP.mu); wp_start();
	wp_send_desc(WP.K, op, p0, MACH_MSG_TYPE_COPY_SEND, p1, MACH_MSG_TYPE_COPY_SEND, a);
	wp_in in; uint32_t r = 0xFFFFFFFFu;
	if (!wp_wait(&in) && in.m.op == WP_DONE) r = in.m.a[0];
	pthread_mutex_unlock(&WP.mu); return r;
}
// The helper must end by itself, with exit status 0, when it is told to quit: a crash, a sanitizer exit or a hang of the helper is a failure of the test.
static int win_proc_finish(void) {
	if (!WP.pid) return 0;
	pthread_mutex_lock(&WP.mu);
	wp_send_desc(WP.K, WP_QUIT, MACH_PORT_NULL, 0, MACH_PORT_NULL, 0, NULL);
	int st = 0, done = 0; pid_t r;
	for (int i = 0; i < 30000 && !done; i++) { r = waitpid(WP.pid, &st, WNOHANG); if (r == WP.pid) done = 1; else if (r < 0 && errno != EINTR) break; else usleep(1000); }
	pthread_mutex_unlock(&WP.mu);
	if (!done) { kill(WP.pid, SIGKILL); waitpid(WP.pid, &st, 0); printf("FAIL helper: did not end after WP_QUIT\n"); WP.pid = 0; return 1; }
	WP.pid = 0;
	if (!WIFEXITED(st) || WEXITSTATUS(st) != 0) { printf("FAIL helper: ended by %s %d, expected exit 0\n", WIFSIGNALED(st) ? "signal" : "exit", WIFSIGNALED(st) ? WTERMSIG(st) : WEXITSTATUS(st)); return 1; }
	printf("ok   helper: ended with exit 0\n"); return 0;
}
// The helper changes the cache mode of the region's memory object (on the entry, or through its own mapping) and maps it. 0: it worked.
static uint32_t win_proc_cache(mach_port_t entry, mach_port_t pbell, uint32_t bytes, uint32_t mode, int via_mapping) {
	uint32_t a[6] = { mode, (uint32_t)via_mapping, bytes, 0, 0, 0 }; return wp_call(WP_CACHE, entry, pbell, a);
}
// The helper scribbles over the pixels (rounds times), then writes a header for a w x h frame with damage from (x0, x0) and rings the provider.
static uint32_t win_proc_frame(uint32_t w, uint32_t h, uint32_t x0, uint32_t rounds) { uint32_t a[6] = { w, h, x0, rounds, 0, 0 }; return wp_call(WP_FRAME, MACH_PORT_NULL, MACH_PORT_NULL, a); }
static uint32_t win_proc_drain(void) { return wp_call(WP_DRAIN, MACH_PORT_NULL, MACH_PORT_NULL, NULL); }
static uint32_t win_proc_scribble(uint32_t rounds) { uint32_t a[6] = { 0, 0, 0, rounds, 0, 0 }; return wp_call(WP_SCRIBBLE, MACH_PORT_NULL, MACH_PORT_NULL, a); }
#endif
