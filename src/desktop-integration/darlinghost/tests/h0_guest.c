// SPDX-License-Identifier: GPL-3.0-only
// h0_guest: native arm64 guest for h0.sh, built once per -DCASE=n against libdarlinghost.dylib and run under launch + dyld.
//   1 the API   2 one connect (H0_FLAGS, expecting H0_WANT, and mode H0_MODE if set)   3 4 threads x 50 connects
//   4 a stopped provider is killed during a connect   6 the provider is killed while connected (4 and 6 kill DH_TEST_PROVIDER_PID themselves)
//   7 a region and a doorbell of the test provider's region kind, through the guest library's dh_map and dh_doorbell_port
#include "darlinghost.h"
#include "region_kind.h"
#include <mach/mach.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/time.h>
#include <time.h>
extern int dprintf(int, const char *, ...);
extern void _exit(int) __attribute__((noreturn));
enum { NCALL = 23, NH1 = 4 }; // the channel prototypes that are still stubs, and dh_doorbell_port, dh_map, dh_sync and dh_unmap, which work on channels (case 1 tests them apart); h0.sh passes the header's count as H0_NCALLS
extern int32_t dh_test_rk_open(uint32_t conn, uint32_t flags, uint32_t size, uint32_t ring_off, uint32_t cap, uint32_t *ch);
extern int32_t dh_test_rk_ctl(uint32_t conn, uint32_t ch, uint32_t op, uint32_t a, uint32_t b, uint32_t *w);
extern int32_t dh_test_rk_close(uint32_t conn, uint32_t ch);
static int fails;
static void check(const char *name, long got, long want) { dprintf(1, got == want ? "ok   %s\n" : "FAIL %s: got %ld, want %ld\n", name, got, want); fails += got != want; }
static long now_ms(void) { struct timeval tv; gettimeofday(&tv, 0); return tv.tv_sec * 1000L + tv.tv_usec / 1000; }
static void nap_ms(long ms) { struct timespec ts = { ms / 1000, ms % 1000 * 1000000 }; nanosleep(&ts, 0); }
static int env_int(const char *n, int dflt) { const char *v = getenv(n); return v ? atoi(v) : dflt; }

// Every channel call once with buf and n for the buffer arguments; isbuf marks the 9 calls that take one.
static const char isbuf[NCALL] = { 0, 1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 1, 0, 1, 0, 0, 0, 0 };
static void calls(uint32_t c, const void *buf, uint32_t n, int32_t *r)
{
	int i = 0;
	r[i++] = dh_window_create(c, 0, 0);
	r[i++] = dh_window_set(c, 0, 0, 0, buf, n);       r[i++] = dh_window_destroy(c, 0);
	r[i++] = dh_screen_info(c, 0, 0);                 r[i++] = dh_present(c, 0, 0, buf, n, 0, 0);
	r[i++] = dh_next_event(c, 0, 0, 0);               r[i++] = dh_readback(c, 0, (void *)buf, n, 0, 0, 0, 0);
	r[i++] = dh_inject_event(c, 0, 0);                r[i++] = dh_test_readback(c, 0, (void *)buf, n, 0, 0, 0, 0);
	r[i++] = dh_test_inject(c, 0, 0);                 r[i++] = dh_audio_open(c, 0, 0);
	r[i++] = dh_audio_write(c, 0, buf, n, 0, 0);      r[i++] = dh_audio_clock(c, 0, 0);
	r[i++] = dh_audio_read_offscreen(c, 0, (void *)buf, n, 0); r[i++] = dh_audio_close(c, 0);
	r[i++] = dh_vdec_create(c, 0, buf, n, 0);         r[i++] = dh_vdec_submit(c, 0, 0, buf, n, 0);
	r[i++] = dh_vdec_next(c, 0, 0, 0);                r[i++] = dh_vdec_copy_frame(c, 0, 0, (void *)buf, n, 0);
	r[i++] = dh_vdec_release(c, 0, 0);                r[i++] = dh_vdec_flush(c, 0, 0, 0, 0);
	r[i++] = dh_vdec_destroy(c, 0);                   r[i++] = dh_audio_get_device(c, 0);
}
// Calls that did not give plain (withbuf for the buffer calls); the first miss is printed.
static long wrong(uint32_t c, const void *buf, uint32_t n, int32_t plain, int32_t withbuf)
{
	int32_t r[NCALL]; long bad = 0;
	calls(c, buf, n, r);
	for (int i = 0; i < NCALL; i++) {
		// The audio calls (10 to 14, and dh_audio_get_device, 22) are real: with the zero arguments of this sweep the arguments fail first (DH_E_INVAL), and dh_audio_close, which has none, finds no
		// channel 0 (DH_E_HANDLE, on a stale connection too). Good arguments, so that the rule of the handle shows, are the rows after the sweep (the provider of h0 has the audio kind); what the kind does is proven by tests/audio_channel.sh.
		int32_t want = (i >= 10 && i <= 13) || i == 22 ? DH_E_INVAL : i == 14 ? DH_E_HANDLE : isbuf[i] ? withbuf : plain;
		if (r[i] != want && !bad++) dprintf(1, "  call %d gave %d, want %d\n", i, r[i], want);
	}
	return bad;
}
static void *worker(void *a)
{
	uint32_t c, v, m;
	for (int i = 0; i < 50; i++) if (dh_connect(DH_API_VERSION, 0, &c, &v, &m) != DH_OK || dh_disconnect(c) != DH_OK) { *(long *)a = i + 1; break; }
	return a;
}
static void *connector(void *a) { uint32_t c, v, m; ((long *)a)[0] = dh_connect(DH_API_VERSION, 0, &c, &v, &m); ((long *)a)[1] = now_ms(); return 0; }

int main(void)
{
	uint32_t c = 0, c2 = 0, v = 0, m = 0, u = 0, buf[4] = { 0 };
#if CASE == 1
	check("connect", dh_connect(DH_API_VERSION, 0, &c, &v, &m), DH_OK); check("provider_version", v, DH_API_VERSION);
	check("the tested channel calls cover the header", NCALL + NH1, env_int("H0_NCALLS", -1));
	check("dh_doorbell_port: NULL is INVAL, the connection queue is not offered, no such channel", (dh_doorbell_port(c, 0, 0) != DH_E_INVAL) + (dh_doorbell_port(c, 0, &u) != DH_E_UNSUPPORTED) + (dh_doorbell_port(c, 5, &u) != DH_E_HANDLE), 0);
	check("dh_map, dh_sync, dh_unmap: arguments first, then the channel", (dh_map(c, 5, 1, DH_MAP_READ, &u, &v, &m) != DH_E_HANDLE) + (dh_map(c, 5, 0, DH_MAP_READ, &u, &v, &m) != DH_E_INVAL) + (dh_map(c, 5, 1, 0, &u, &v, &m) != DH_E_INVAL) + (dh_map(c, 5, 1, DH_MAP_READ, 0, &v, &m) != DH_E_INVAL) + (dh_sync(c, 5, 1, DH_SYNC_TO_PROVIDER, 0, 0) != DH_E_HANDLE) + (dh_sync(c, 5, 1, 0, 0, 0) != DH_E_INVAL) + (dh_unmap(c, 5, 1) != DH_E_HANDLE) + (dh_unmap(c, 5, 0) != DH_E_INVAL), 0);
	check("every channel call gives DH_E_UNSUPPORTED (misses)", wrong(c, buf, 16, DH_E_UNSUPPORTED, DH_E_UNSUPPORTED), 0);
	check("NULL buffer with a size gives DH_E_INVAL on the buffer calls (misses)", wrong(c, 0, 16, DH_E_UNSUPPORTED, DH_E_INVAL), 0);
	check("NULL buffer with size 0 is accepted (misses)", wrong(c, 0, 0, DH_E_UNSUPPORTED, DH_E_UNSUPPORTED), 0);
	{ // the audio calls with good arguments: an unknown channel of a live connection, and a stale connection (the rule of the handle comes first, also for open and get_device)
		uint32_t f = 7, n = 7, och = 9; static float fb[64]; dh_audio_clock_t ck; dh_audio_device_info di; dh_audio_desc ad = { .channels = 2, .format = DH_AFMT_S16LE, .ring_frames = 1024 };
		check("audio, good arguments, unknown channel 5 of a live connection: write, clock, read and close are DH_E_HANDLE and write says nothing was written", (dh_audio_write(c, 5, fb, 16, 0, &f) != DH_E_HANDLE) + (f != 0) + (dh_audio_clock(c, 5, &ck) != DH_E_HANDLE) + (dh_audio_read_offscreen(c, 5, fb, 16, &n) != DH_E_HANDLE) + (dh_audio_close(c, 5) != DH_E_HANDLE), 0);
		int32_t gd = dh_audio_get_device(c, &di);
		check("audio: dh_audio_get_device on a live connection answers (DH_OK, or DH_E_PROVIDER without a device)", gd == DH_OK || gd == DH_E_PROVIDER, 1);
		(void)ad; (void)och;
	}
	dh_rect rc[17] = { { 0 } }; check("dh_present rects: NULL with 1 or 17 is INVAL, 16 is the stub, 17 is LIMIT, 0 needs no array (misses)", (dh_present(c, 0, 0, buf, 16, 0, 1) != DH_E_INVAL) + (dh_present(c, 0, 0, buf, 16, 0, 17) != DH_E_INVAL) + (dh_present(c, 0, 0, buf, 16, rc, 16) != DH_E_UNSUPPORTED) + (dh_present(c, 0, 0, buf, 16, rc, 17) != DH_E_LIMIT) + (dh_present(c, 0, 0, buf, 16, 0, 0) != DH_E_UNSUPPORTED), 0);
	check("unknown flag bit", dh_connect(DH_API_VERSION, 0x80, &u, &v, &m), DH_E_INVAL);
	check("NULL conn, version and mode", dh_connect(DH_API_VERSION, 0, 0, &v, &m) + dh_connect(DH_API_VERSION, 0, &u, 0, &m) + dh_connect(DH_API_VERSION, 0, &u, &v, 0), 3 * DH_E_INVAL);
	check("api major mismatch", dh_connect(5u << 16, 0, &u, &v, &m), DH_E_VERSION); check("other handle is stale", dh_window_create(c + 1, 0, &u), DH_E_HANDLE);
	check("disconnect", dh_disconnect(c), DH_OK); check("disconnect again", dh_disconnect(c), DH_E_HANDLE);
	check("every channel call on the stale handle gives DH_E_HANDLE (misses)", wrong(c, buf, 16, DH_E_HANDLE, DH_E_HANDLE), 0);
	{
		uint32_t f = 7, n = 7, och = 9; static float fb[64]; dh_audio_clock_t ck; dh_audio_device_info di; dh_audio_desc ad = { .channels = 2, .format = DH_AFMT_S16LE, .ring_frames = 1024 };
		check("audio, good arguments, on the stale handle: open, write, clock, read, close and get_device are all DH_E_HANDLE", (dh_audio_open(c, &ad, &och) != DH_E_HANDLE) + (dh_audio_write(c, 5, fb, 16, 0, &f) != DH_E_HANDLE) + (dh_audio_clock(c, 5, &ck) != DH_E_HANDLE)
		       + (dh_audio_read_offscreen(c, 5, fb, 16, &n) != DH_E_HANDLE) + (dh_audio_close(c, 5) != DH_E_HANDLE) + (dh_audio_get_device(c, &di) != DH_E_HANDLE), 0);
	}
	check("dh_doorbell_port, dh_map, dh_sync and dh_unmap on the stale handle give DH_E_HANDLE", (dh_doorbell_port(c, 0, &u) != DH_E_HANDLE) + (dh_map(c, 5, 1, DH_MAP_READ, &u, &v, &m) != DH_E_HANDLE) + (dh_sync(c, 5, 1, DH_SYNC_TO_PROVIDER, 0, 0) != DH_E_HANDLE) + (dh_unmap(c, 5, 1) != DH_E_HANDLE), 0);
	check("garbage handle", dh_disconnect(0xdeadbeef), DH_E_HANDLE);
	check("reconnect gives a new handle", dh_connect(DH_API_VERSION, 0, &c2, &v, &m) + (c2 == c), DH_OK);
	check("the old handle stays stale after reuse", dh_disconnect(c), DH_E_HANDLE); check("disconnect the new one", dh_disconnect(c2), DH_OK);
#elif CASE == 2
	const char *name = getenv("H0_NAME"), *want_mode = getenv("H0_MODE");
	int rc = dh_connect(DH_API_VERSION, (uint32_t)env_int("H0_FLAGS", 0), &c, &v, &m);
	check(name ? name : "connect", rc, env_int("H0_WANT", 0));
	if (!rc && want_mode && *want_mode) check("provider_mode", m, atoi(want_mode));
	if (!rc) dh_disconnect(c);
#elif CASE == 3
	pthread_t t[4]; long bad[4] = { 0 };
	for (int i = 0; i < 4; i++) pthread_create(&t[i], 0, worker, &bad[i]);
	for (int i = 0; i < 4; i++) pthread_join(t[i], 0);
	check("4 threads x 50 connect/disconnect (first failing iteration)", bad[0] + bad[1] + bad[2] + bad[3], 0);
#elif CASE == 4
	long res[2] = { 99, 0 }, t_kill; pthread_t t; int pp = env_int("DH_TEST_PROVIDER_PID", 0);
	if (pp <= 1) { check("DH_TEST_PROVIDER_PID names the provider", 0, 1); _exit(1); } // kill(0) would hit our own group
	kill(pp, SIGSTOP); pthread_create(&t, 0, connector, res);
	nap_ms(1000); // the connect is now waiting on a provider that cannot answer
	t_kill = now_ms(); kill(pp, SIGKILL); pthread_join(t, 0);
	check("connect waiting on a stopped provider that is then killed", res[0], DH_E_PROVIDER_GONE);
	check("it returned within 2 s of the kill", res[1] - t_kill < 2000, 1);
#elif CASE == 6
	int pp = env_int("DH_TEST_PROVIDER_PID", 0);
	if (pp <= 1) { check("DH_TEST_PROVIDER_PID names the provider", 0, 1); _exit(1); } // kill(0) would hit our own group
	check("connect", dh_connect(DH_API_VERSION, 0, &c, &v, &m), DH_OK);
	kill(pp, SIGKILL);
	int r = DH_E_UNSUPPORTED;
	for (int i = 0; i < 2000 && r == DH_E_UNSUPPORTED; i++) { nap_ms(2); r = dh_window_create(c, 0, &u); }
	check("call after the provider's death", r, DH_E_PROVIDER_GONE);
	{ dh_audio_clock_t ck; check("the next call", dh_audio_clock(c, 0, &ck), DH_E_PROVIDER_GONE); } check("disconnect", dh_disconnect(c), DH_E_PROVIDER_GONE);
	check("then the handle is stale", dh_disconnect(c), DH_E_HANDLE); check("a new connect", dh_connect(DH_API_VERSION, 0, &c, &v, &m), DH_E_PROVIDER);
#elif CASE == 7
	uint32_t ch = 0, lo = 0, hi = 0, len = 0, port = 0, w[4] = { 0 };
	check("connect to the test provider", dh_connect(DH_API_VERSION, 0, &c, &v, &m), DH_OK);
	check("open a channel with a region of 3 MiB", dh_test_rk_open(c, 0, 3 << 20, 0, 0, &ch), DH_OK);
	check("dh_doorbell_port gives a port name", dh_doorbell_port(c, ch, &port) + (port == 0), DH_OK);
	check("dh_map region 1 read-write", dh_map(c, ch, 1, DH_MAP_READ | DH_MAP_WRITE, &lo, &hi, &len), DH_OK);
	check("the length is 3 MiB", len, 3 << 20);
	volatile unsigned char *p = (volatile unsigned char *)(unsigned long)dh_u64(lo, hi);
	check("the provider writes the last byte, the guest reads it", dh_test_rk_ctl(c, ch, RK_WRITE, len - 1, 0x5c, 0) + p[len - 1], 0x5c);
	p[5] = 0x77;
	check("the guest writes a byte, the provider reads it", dh_test_rk_ctl(c, ch, RK_READ, 5, 0, w) + (int)w[0], 0x77);
	check("dh_sync", dh_sync(c, ch, 1, DH_SYNC_FROM_PROVIDER, 0, len), DH_OK);
	check("the provider rings the guest's bell 0", dh_test_rk_ctl(c, ch, RK_RING, 0, 0, 0), DH_OK);
	union { mach_msg_header_t h; char b[128]; } mb;
	kern_return_t kr = mach_msg(&mb.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof mb, (mach_port_t)port, 5000, MACH_PORT_NULL);
	check("a doorbell arrives on the port dh_doorbell_port gave", kr == 0 ? mb.h.msgh_id : -(int)kr, DH_MSG_DOORBELL);
	check("dh_unmap", dh_unmap(c, ch, 1), DH_OK);
	check("dh_map again after the unmap shows the same memory", dh_map(c, ch, 1, DH_MAP_READ, &lo, &hi, &len) + (((volatile unsigned char *)(unsigned long)dh_u64(lo, hi))[5] != 0x77), DH_OK);
	dh_unmap(c, ch, 1);
	check("close the channel", dh_test_rk_close(c, ch), DH_OK);
	check("dh_map on the closed channel", dh_map(c, ch, 1, DH_MAP_READ, &lo, &hi, &len), DH_E_HANDLE);
	check("disconnect", dh_disconnect(c), DH_OK);
#endif
	_exit(fails ? 1 : 0);
}
