// SPDX-License-Identifier: GPL-3.0-only
// audio_channel_test: the audio channel (provider/audio/dh_audio_channel.c and client/dh_client_audio.c) against a real dh-provider --test.
// Usage: audio_channel_test PROVIDER LOG MODE   MODE: main (tone, formats, ring, clock, close, limits, hostile, rounds), mem (byte caps),
//        device (one muted run on the real device, a host without one skips), offscreen (a provider with --offscreen only), kill (last: the provider dies)
//        audio_channel_test --kid WHAT ARG   (internal: the client processes: tone FILE, play)
// One line per case: "ok NAME" or "FAIL NAME: got G, want W". The provider's stderr is LOG; its counters are read with SIGUSR1. Nothing is played: the
// channels are offscreen, and the device case feeds the device digital silence.
#include "../client/dh_client_audio.h"
#include "../client/dh_client_region.h"
#include "darlinghost_host.h"
#include "dh_audio_proto.h"
#include "dh_bell.h"
#include "dh_bootstrap_raw.h"
#include "machsrv.h"
#include <mach/memory_object_types.h>
#include "dh_client_chan.h"
#include <spawn.h>
#include "dh_test_spawn.h"
#include <fcntl.h>
#include <mach/mach_vm.h>
#include <math.h>
#include <dirent.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define T mach_task_self()
#ifdef __x86_64__
#define WOBBLE 12 // Rosetta frees the ports of dead threads late and moves its translation caches (known-issues.md); the 300 rounds would show any leak of a channel
#else
#define WOBBLE 0
#endif
#if defined(__has_feature) && __has_feature(thread_sanitizer)
#define VSLACK 16 // the provider runs under TSan in this build: its allocator and shadow bookkeeping move the virtual size by a few units (MiB). A leaked ring object was 12 MiB in 300 rounds, under the slack, so TSan runs 4 times the rounds: the leak is 48 then, and red
#else
#define VSLACK 0
#endif
#if defined(__has_feature) && __has_feature(thread_sanitizer)
#define ROUNDS 1200
#else
#define ROUNDS 300
#endif
typedef union { mach_msg_header_t h; dha_open o; dha_open_rep orep; dha_read rd; dha_read_rep rrep; dha_destroy ds; char b[1024]; } buf_t;
static struct machsrv S;
static pthread_mutex_t sm = PTHREAD_MUTEX_INITIALIZER;
static const char *logpath, *self_path;
static pid_t prov, kid;
static int fails, ncases;
static mach_port_t svc;
static buf_t B;
static uint32_t CONN;

static void on_kill(int sig) { if (prov > 0) kill(prov, SIGKILL); if (kid > 0) kill(kid, SIGKILL); _exit(128 + sig); }
static void expect(const char *name, long got, long want) { ncases++; if (got == want) printf("ok   %s\n", name); else { printf("FAIL %s: got %ld, want %ld\n", name, got, want); fails++; } }
// A case that waits for a fix that is not in this stack yet (named where it is used): green if it passes, else printed as WAIT, neither a pass nor a failure.
static long now_ms(void) { return (long)(clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000000); }
static void pause_ms(int ms) { usleep(ms * 1000); }

// The provider's counters: one SIGUSR1, then the next complete stats line in the log.
static char line[2500];
static int stats(void)
{
	static char b[1 << 16];
	int fd = open(logpath, O_RDONLY), ok = 0; off_t at = lseek(fd, 0, SEEK_END);
	if (prov > 0) kill(prov, SIGUSR1);
	for (int i = 0; i < 3000 && !ok; i++) {
		ssize_t n = pread(fd, b, sizeof b - 1, at); char *p, *e; b[n > 0 ? n : 0] = 0;
		if ((p = strstr(b, "stats conns=")) && (e = strchr(p, '\n'))) { *e = 0; snprintf(line, sizeof line, "%s ", p + 6); ok = 1; } else usleep(5000);
	}
	close(fd); return ok;
}
static int val(const char *key) { char k[32]; snprintf(k, sizeof k, "%s=", key); for (char *p = line; (p = strstr(p, k)); p++) if (p == line || p[-1] == ' ') return atoi(p + strlen(k)); return -1; }

// The provider is back where it was: no channels, no bytes, every closed channel done, and the same ports, threads and memory. 0, or the number of things off.
static int b_refs, b_recv, b_ent, b_thr, b_virt;
static int back(int conns)
{
	int off = 9; long end = now_ms() + 15000;
	while (off && now_ms() < end) {
		if (off < 9) pause_ms(20);
		off = !stats() || (val("conns") != conns) + (val("chans") != 0) + (val("bytes") != 0) + (val("aopens") != val("adone")) + (val("acloses") != val("aopens")) +
		      (val("arefs") > b_refs + 2 + WOBBLE) + (val("arecv") > b_recv + 1 + WOBBLE) + (val("aentries") > b_ent) + (val("athreads") > b_thr + 3) + (val("avirt") > b_virt + 4 + VSLACK + 2 * WOBBLE);
	}
	if (off) printf("  %s\n  base refs=%d recv=%d ent=%d thr=%d virt=%d\n", line, b_refs, b_recv, b_ent, b_thr, b_virt);
	return off;
}
static void rebase(void) { for (int i = 0, same = 0; i < 100 && same < 3; i++) { int r = b_refs, t = b_thr; stats(); b_refs = val("arefs"); b_recv = val("arecv"); b_ent = val("aentries"); b_thr = val("athreads"); b_virt = val("avirt"); same = r == b_refs && t == b_thr ? same + 1 : 0; pause_ms(50); } }

static mach_port_t recv_right(void) { mach_port_t p = 0; mach_port_allocate(T, MACH_PORT_RIGHT_RECEIVE, &p); return p; }
static void drop_recv(mach_port_t p) { mach_port_mod_refs(T, p, MACH_PORT_RIGHT_RECEIVE, -1); }

static atomic_int stop;
static void *pump(void *a) { while (!stop) { pthread_mutex_lock(&sm); machsrv_step(&S, 5); pthread_mutex_unlock(&sm); usleep(1000); } return a; }
static int spawn_kid(const char *what, const char *arg)
{
	char *av[] = { (char *)self_path, "--kid", (char *)what, (char *)arg, NULL }; int r;
	pthread_mutex_lock(&sm); r = machsrv_spawn(&S, av, &kid); pthread_mutex_unlock(&sm);
	if (r || kid <= 0) { kid = 0; expect("spawn a client", 0, 1); return -1; }
	return 0;
}
static int end_kid(int ms, int sig) // its status, or -1; ends it after ms (sig: at once)
{
	int st = 0; pid_t w = 0; long end = now_ms() + ms;
	if (sig && kid > 0) kill(kid, SIGKILL);
	while (kid > 0 && !(w = waitpid(kid, &st, WNOHANG)) && now_ms() < end) pause_ms(5);
	if (kid > 0 && !w) { kill(kid, SIGKILL); waitpid(kid, &st, 0); st = -1; }
	kid = 0; return st == -1 ? -1 : WIFEXITED(st) ? WEXITSTATUS(st) : 200 + WTERMSIG(st);
}

// The A0 tone (plans/audio-ladder.md): frame n as two signed 16-bit samples, written from the description, not from a table.
static void a0(uint32_t n, int *l, int *r)
{
	uint32_t p = n % 200;
	if (n % 4800 == 0) { *l = *r = 0x7FFF; return; }
	*l = n % 96 < 48 ? 8000 : -8000; *r = p < 100 ? -10000 + 200 * (int)p : 10000 - 200 * (int)(p - 100);
}
static float golden(uint32_t n, uint32_t c) { int l, r; a0(n, &l, &r); return (float)(c ? r : l) / 32768.0f; }
// Frames [from, from + n) of the tone in the guest's format, channels and byte order.
static void tone(uint32_t fmt, uint32_t ch, uint32_t from, uint32_t n, void *out)
{
	uint8_t *o = out;
	for (uint32_t i = 0; i < n; i++) for (uint32_t c = 0; c < ch; c++) {
		int l, r; a0(from + i, &l, &r); int v = c ? r : l;
		if (fmt == DH_AFMT_S16LE || fmt == DH_AFMT_S16BE) { uint16_t u = (uint16_t)(int16_t)v; if (fmt == DH_AFMT_S16BE) u = __builtin_bswap16(u); memcpy(o, &u, 2); o += 2; }
		else { float f = (float)v / 32768.0f; uint32_t u; memcpy(&u, &f, 4); if (fmt == DH_AFMT_F32BE) u = __builtin_bswap32(u); memcpy(o, &u, 4); o += 4; }
	}
}
static int tone_ok(const float *got, uint32_t ch, uint32_t from, uint32_t n) { for (uint32_t i = 0; i < n; i++) for (uint32_t c = 0; c < ch; c++) if (memcmp(&got[i * ch + c], &(float){ golden(from + i, c) }, 4)) return 0; return 1; }

static void resolve(const char *service, const char *mode)
{
	if (S.service) bootstrap_port = S.service;
	if (mode) setenv("DH_PROVIDER_MODE", mode, 1); else unsetenv("DH_PROVIDER_MODE");
	setenv("DH_PROVIDER_SERVICE", service, 1);
}
extern mach_port_t bootstrap_port;
// An offscreen channel takes its frames by a clock (480 frames every 10 ms) unless it is opened with DHA_X_FAST: the tests below read by dha_read as fast as they ask, so they open
// with it by name (g_fast); the clocked cases (t_clocked) clear it.
static uint32_t g_fast = DHA_X_FAST;
static int32_t open_a(uint32_t ch, uint32_t fmt, uint32_t ring, uint32_t *h, dh_audio_desc *d) { *d = (dh_audio_desc){ .channels = ch, .format = fmt, .ring_frames = ring }; return dh_audio_open_ex(CONN, d, g_fast, h); }
static int32_t rd(uint32_t h, float *out, uint32_t n) { uint32_t got = 0; int32_t r = dh_audio_read_offscreen(CONN, h, out, n * 8, &got); return r ? r : got == n ? 0 : -99; } // stereo floats
static int32_t wr(uint32_t h, const void *p, uint32_t frames, uint32_t fb, uint32_t us, uint32_t *w) { return dh_audio_write(CONN, h, p, frames * fb, us, w); }

// A client process: writes the tone in blocks through a ring of 4096 frames and reads it back offscreen as the clock says it may, then writes the floats to FILE.
static atomic_uint kid_written;
static void *kid_writer(void *a)
{
	uint8_t buf[480 * 4];
	for (uint32_t n = 0; n < 48000; n += 480) {
		tone(DH_AFMT_S16LE, 2, n, 480, buf);
		for (uint32_t done = 0, w = 0; done < 480; done += w) { int32_t r = dh_audio_write(CONN, (uint32_t)(uintptr_t)a, buf + done * 4, (480 - done) * 4, 5000000, &w); if (r && r != DH_E_TIMEOUT) _exit(20); atomic_fetch_add(&kid_written, w); }
	}
	return 0;
}
// The hostile guest of hostile-guest/README.md (cache_mode.c, via its own mapping): it changes the cache mode of the memory object behind its ring, in the way
// that makes an unaligned access or an atomic read-modify-write of the provider end in SIGBUS (mode 2) or SIGILL (mode 4) there. The provider must go on.
static int hostile_change(uint32_t h, int mode) // 0, or 90 / 91: the guest could not do it
{
	dh_cchan *c = dh_cchan_enter(CONN, h, DH_CK_AUDIO); uint64_t a = 0;
	if (!c || dh_cchan_region(c, 1, &a)) return 90;
	memory_object_size_t sz = (16 << 10); mach_port_t e2 = MACH_PORT_NULL, y = MACH_PORT_NULL; mach_vm_address_t m = 0;
	int k = mach_make_memory_entry_64(mach_task_self(), &sz, a, 3, &e2, 0);
	if (!k) { memory_object_size_t sz2 = (16 << 10); k = mach_make_memory_entry_64(mach_task_self(), &sz2, 0, (mode << 24) | MAP_MEM_ONLY | 3, &y, e2); mach_vm_map(mach_task_self(), &m, (16 << 10), 0, 1, e2, 0, 0, 3, 3, 2); }
	dh_cchan_leave(c);
	return k ? 91 : 0;
}
static int hostile_cache_kid(uint32_t h, int mode, int running)
{
	static uint8_t z[100 * 4]; static float o[100 * 2]; uint32_t w, g;
	for (int round = 0; round < 40; round++) {
		if (round == (running ? 10 : 0)) {
			int k = hostile_change(h, mode);
			if (k) return k;
		}
		if (dh_audio_write(CONN, h, z, sizeof z, 0, &w)) return 12;
		if (dh_audio_read_offscreen(CONN, h, o, sizeof o, &g)) return 13;
		dh_audio_clock_t ck; if (dh_audio_clock(CONN, h, &ck)) return 14;
	}
	return dh_audio_close(CONN, h) ? 15 : 0;
}

// Odd sizes on a ring whose cache mode the guest changed: the provider reads and writes at every byte offset of it (mono S16LE: 2-byte frames, 3 and 7 frames at a time)
static int hostile_ring_kid(uint32_t h, int mode)
{
	static float o[64]; uint32_t g, head = 0;
	int k = hostile_change(h, mode);
	if (k) return k;
	dh_cchan *c = dh_cchan_enter(CONN, h, DH_CK_AUDIO); uint64_t a = 0;
	if (!c || dh_cchan_region(c, 1, &a)) return 92;
	// The guest's own accesses are aligned stores (a changed cache mode would fault anything else); the head is in frames, so the provider's reads start at odd byte offsets.
	for (int round = 0; round < 400; round++) {
		uint32_t n = round % 3 ? 7 : 3;
		for (uint32_t i = 0; i < 8; i++) ((volatile uint64_t *)(uintptr_t)(a + 128))[(head * 2 / 8 + i) % 512] = 0x5555555555555555ull;
		head += n; __atomic_store_n((volatile uint32_t *)(uintptr_t)a, head, __ATOMIC_RELEASE);
		if (dh_audio_read_offscreen(CONN, h, o, (n - 1 + round % 2) * 4, &g)) return 13;
	}
	dh_cchan_leave(c);
	return dh_audio_close(CONN, h) ? 15 : 0;
}

static int kid_main(const char *what, const char *arg)
{
	uint32_t v, md, h; dh_audio_desc d = { 2, DH_AFMT_S16LE, 0, 0, 4096 };
	resolve("org.darlinghq.host.test", "test");
	if (!strcmp(what, "startdie")) { // the launcher names this process the driver meanwhile: connect with DH_TEST, and die in the middle of a held start
		usleep(400 * 1000);
		if (dh_host_resolve() || dh_connect(DH_API_VERSION, DH_TEST, &CONN, &v, &md)) return 5;
		return dh_audio_open_ex(CONN, &d, DHA_X_SLOW_START, &h) ? 6 : 0; // the parent kills it inside the open
	}
	if (dh_host_resolve() || dh_connect(DH_API_VERSION, 0, &CONN, &v, &md)) return 5;
	if (dh_audio_open_ex(CONN, &d, g_fast, &h)) return 6;
	if (!strcmp(what, "ringodd")) { dh_audio_close(CONN, h); d = (dh_audio_desc){ 1, DH_AFMT_S16LE, 0, 0, 4096 }; if (dh_audio_open_ex(CONN, &d, g_fast, &h)) return 6; return hostile_ring_kid(h, (int)strtol(arg, 0, 10)); }
	if (!strcmp(what, "cache")) return hostile_cache_kid(h, (int)strtol(arg, 0, 10), strchr(arg, 'r') != NULL);
	if (!strcmp(what, "play")) { uint8_t buf[480 * 4]; memset(buf, 0, sizeof buf); for (;;) { uint32_t w; dh_audio_write(CONN, h, buf, sizeof buf, DH_WAIT_FOREVER, &w); } }
	static float out[48000 * 2]; uint32_t got = 0; pthread_t th; long end = now_ms() + 30000;
	pthread_create(&th, 0, kid_writer, (void *)(uintptr_t)h);
	while (got < 48000 && now_ms() < end) {
		dh_audio_clock_t c; if (dh_audio_clock(CONN, h, &c)) return 7;
		uint32_t avail = atomic_load(&kid_written) - c.consumed_lo, n = avail < 480 ? avail : 480, g = 0;
		if (!n) { usleep(200); continue; }
		if (dh_audio_read_offscreen(CONN, h, out + got * 2, n * 8, &g) || g != n) return 8;
		got += n;
	}
	pthread_join(th, 0);
	dh_audio_clock_t c; if (got != 48000 || dh_audio_clock(CONN, h, &c) || c.underruns) return 9;
	int fd = open(arg, O_WRONLY | O_CREAT | O_TRUNC, 0644); if (fd < 0 || write(fd, out, sizeof out) != sizeof out) return 10;
	close(fd); return dh_audio_close(CONN, h) ? 11 : 0;
}

static int stat1(const char *key) { return stats() ? val(key) : -1; }
static int wait_stat(const char *key, int want) { int v; long end = now_ms() + 15000; while ((v = stat1(key)) != want && now_ms() < end) pause_ms(10); return v; }
// The first channels make the provider's threads and dispatch queues: that is not the baseline.
static void warm(void)
{
	uint32_t h, w; dh_audio_desc d; static uint8_t z[480 * 4]; static float o[480 * 2];
	for (int i = 0; i < 5; i++) { open_a(2, DH_AFMT_S16LE, 512, &h, &d); wr(h, z, 480, 4, 0, &w); rd(h, o, 100); dh_audio_close(CONN, h); pause_ms(30); }
	uint32_t hs[32]; int n = 0; // as many channels at once as a connection may have: the first time costs the provider memory that then stays
	for (; n < 32 && !open_a(2, DH_AFMT_S16LE, 256, &hs[n], &d); n++) ;
	for (int i = 0; i < n; i++) dh_audio_close(CONN, hs[i]);
	wait_stat("chans", 0); pause_ms(300);
}
static void t_tone(void)
{
	char path[128]; static float got[48000 * 2]; snprintf(path, sizeof path, "%s.tone", logpath); unlink(path);
	if (spawn_kid("tone", path)) return;
	expect("a client in another process plays the A0 tone through a ring of 4096 frames and reads it back", end_kid(60000, 0), 0);
	int fd = open(path, O_RDONLY); long n = fd < 0 ? -1 : read(fd, got, sizeof got); if (fd >= 0) close(fd); unlink(path);
	expect("it returns every frame exactly", n == (long)sizeof got && tone_ok(got, 2, 0, 48000), 1);
	float mirror[48000 * 2]; for (int i = 0; i < 48000; i++) { mirror[i * 2] = got[i * 2 + 1]; mirror[i * 2 + 1] = got[i * 2]; }
	expect("a swap of the channels would be seen (positive control)", tone_ok(mirror, 2, 0, 48000), 0);
}

static void t_formats(void)
{
	static const uint32_t fm[4] = { DH_AFMT_S16LE, DH_AFMT_S16BE, DH_AFMT_F32LE, DH_AFMT_F32BE };
	static const char *nm[4] = { "S16LE", "S16BE", "F32LE", "F32BE" };
	static uint8_t buf[48000 * 8]; static float out[48000 * 2];
	for (int k = 0; k < 4; k++) {
		char n[100]; uint32_t h, w = 0, fb = dha_frame_bytes(2, fm[k]); dh_audio_desc d;
		int32_t r = open_a(2, fm[k], 65536, &h, &d); tone(fm[k], 2, 0, 48000, buf);
		r |= wr(h, buf, 48000, fb, 1000000, &w);
		snprintf(n, sizeof n, "%s stereo: 48000 frames written whole", nm[k]); expect(n, r ? r : (long)w, 48000);
		r = rd(h, out, 48000); snprintf(n, sizeof n, "%s stereo: every frame read back exactly", nm[k]); expect(n, r ? r : tone_ok(out, 2, 0, 48000), 1);
		dh_audio_close(CONN, h);
	}
	uint32_t h, w; dh_audio_desc d; float m[2000];
	int32_t r = open_a(1, DH_AFMT_S16LE, 4096, &h, &d); tone(DH_AFMT_S16LE, 1, 0, 1000, buf); r |= wr(h, buf, 1000, 2, 0, &w);
	uint32_t got = 0; r |= dh_audio_read_offscreen(CONN, h, m, 1000 * 4, &got);
	int ok = !r && got == 1000; for (int i = 0; ok && i < 1000; i++) ok = m[i] == golden(i, 0);
	expect("mono S16LE is read back as mono floats", ok, 1);
	dh_audio_close(CONN, h);
	open_a(2, DH_AFMT_F32LE, 256, &h, &d);
	float f[6] = { 2.0f, -2.0f, NAN, INFINITY, 0.5f, -0.5f }; float o[6];
	wr(h, f, 3, 8, 0, &w); dh_audio_read_offscreen(CONN, h, o, sizeof o, &got);
	expect("F32 samples: out of range is clamped, NaN and infinity play as given by the engine", o[0] == 1.0f && o[1] == -1.0f && o[2] == 0.0f && o[3] == 1.0f && o[4] == 0.5f, 1);
	dh_audio_close(CONN, h);
}

static void on_sig(int s) { (void)s; }
struct wt { uint32_t h, frames, us, w; int32_t r; long ms; };
static void *writer(void *a) { struct wt *t = a; static uint8_t z[4096 * 4]; long t0 = now_ms(); t->r = dh_audio_write(CONN, t->h, z, t->frames * 4, t->us, &t->w); t->ms = now_ms() - t0; return 0; }
static void *signaller(void *a) { pthread_t *t = a; for (int i = 0; i < 300; i++) { pthread_kill(*t, SIGUSR1); usleep(2000); } return 0; }

static void t_ring(void)
{
	uint32_t h, w = 0; dh_audio_desc d; static uint8_t z[4096 * 4]; static float out[4096 * 2];
	expect("open: ring 256 is granted as 256", open_a(2, DH_AFMT_S16LE, 256, &h, &d) ? -1 : d.ring_frames, 256);
	expect("open: rate, period and latency of the offscreen sink", d.rate_hz == 48000 && d.period_frames == 480 && d.latency_us == 0, 1);
	int32_t r = wr(h, z, 1000, 4, 0, &w);
	expect("a ring of 256 frames offered 1000: timeout 0 writes 256 and times out", r == DH_E_TIMEOUT && w == 256, 1);
	long t0 = now_ms(); r = wr(h, z, 1000, 4, 60000, &w); long dt = now_ms() - t0;
	expect("a full ring: the timeout is kept and nothing is written", r == DH_E_TIMEOUT && w == 0 && dt >= 58 && dt < 400, 1);
	expect("a buffer that is not a whole number of frames is DH_E_INVAL", dh_audio_write(CONN, h, z, 3, 0, &w), DH_E_INVAL);
	r = rd(h, out, 100) ? -1 : wr(h, z, 100, 4, 0, &w);
	expect("read 100 frames, and 100 fit again", r == DH_OK && w == 100, 1);
	r = dh_audio_write(CONN, h, 0, 0, 0, &w);
	expect("a write of 0 frames is fine", r == DH_OK && w == 0, 1);
	expect("a NULL buffer with bytes is DH_E_INVAL", dh_audio_write(CONN, h, 0, 4, 0, &w), DH_E_INVAL);
	expect("a NULL frames_written is DH_E_INVAL", dh_audio_write(CONN, h, z, 4, 0, 0), DH_E_INVAL);
	// a blocked write is released by reads of another thread, and ends whole
	struct wt t = { h, 1000, 5000000 }; pthread_t th; pthread_create(&th, 0, writer, &t); pause_ms(100);
	for (int i = 0; i < 8; i++) { rd(h, out, 256); pause_ms(20); }
	pthread_join(th, 0);
	expect("a write that waits for room goes on as the reader makes it", t.r == DH_OK && t.w == 1000, 1);
	// a signal never shortens the wait
	uint32_t got; dh_audio_read_offscreen(CONN, h, out, sizeof out, &got);
	wr(h, z, 256, 4, 0, &w);
	signal(SIGUSR1, on_sig); t = (struct wt){ h, 100, 400000 }; pthread_t sg, me = pthread_self(); pthread_create(&sg, 0, signaller, &me);
	writer(&t); pthread_join(sg, 0);
	expect("signals every 2 ms: a write of 400 ms times out after 400 ms", t.r == DH_E_TIMEOUT && t.ms >= 395 && t.ms < 700, 1);
	dh_audio_close(CONN, h);
}

struct rdr { uint32_t h; atomic_int done; };
static void *clock_reader(void *p) { struct rdr *x = p; float o[480 * 2]; for (int i = 0; i < 400; i++) { uint32_t g; dh_audio_read_offscreen(CONN, x->h, o, sizeof o, &g); } atomic_store(&x->done, 1); return 0; }
static void t_clock(void)
{
	uint32_t h, w; dh_audio_desc d; static uint8_t z[4096 * 4]; static float out[4096 * 2]; dh_audio_clock_t c;
	open_a(2, DH_AFMT_S16LE, 4096, &h, &d);
	expect("clock at open: all zero but the constants", dh_audio_clock(CONN, h, &c) ? -1 : (long)(c.frames_lo | c.frames_hi | c.consumed_lo | c.ticks_lo | c.underruns), 0);
	expect("clock: rate, period, timebase", c.rate_hz == 48000 && c.period_frames == 480 && c.timebase_numer == 1 && c.timebase_denom == 1 && c.latency_frames == 0, 1);
	wr(h, z, 1000, 4, 0, &w); rd(h, out, 600); dh_audio_clock(CONN, h, &c);
	expect("clock after 1000 written and 600 read: frames and consumed are 600", c.frames_lo == 600 && c.consumed_lo == 600 && !c.frames_hi, 1);
	expect("clock: ticks are the frames in ns", dh_u64(c.ticks_lo, c.ticks_hi), 600ull * 1000000000 / 48000);
	rd(h, out, 400); rd(h, out, 300); dh_audio_clock(CONN, h, &c);
	expect("clock: an underrun of 300 frames is silence: frames 1300, consumed 1000, underruns 1", c.frames_lo == 1300 && c.consumed_lo == 1000 && c.underruns == 1, 1);
	int z0 = 1; for (int i = 0; i < 600; i++) z0 &= out[i] == 0.0f; expect("the silence is zeros", z0, 1);
	expect("clock: NULL out is DH_E_INVAL", dh_audio_clock(CONN, h, 0), DH_E_INVAL);
	expect("clock: a handle of no channel is DH_E_HANDLE", dh_audio_clock(CONN, h + 1000, &c), DH_E_HANDLE);
	// a reader on another thread sees consistent pairs while the reads go on
	struct rdr x = { h }; int bad = 0; uint32_t last = 0; pthread_t th;
	pthread_create(&th, 0, clock_reader, &x);
	while (!atomic_load(&x.done)) {
		if (dh_audio_clock(CONN, h, &c)) { bad++; continue; }
		uint64_t f = dh_u64(c.frames_lo, c.frames_hi), k = dh_u64(c.consumed_lo, c.consumed_hi);
		bad += k > f || c.frames_lo < last || dh_u64(c.ticks_lo, c.ticks_hi) != f / 48000 * 1000000000ull + f % 48000 * 1000000000ull / 48000;
		last = c.frames_lo;
	}
	pthread_join(th, 0);
	expect("clock read while 400 reads go on: always consistent, frames never back", bad, 0);
	dh_audio_close(CONN, h);
}

static void t_offscreen_reads(void)
{
	uint32_t h, w, got = 77; dh_audio_desc d; static uint8_t z[8 * 1024 * 4]; static float out[20000 * 2];
	open_a(2, DH_AFMT_S16LE, 65536, &h, &d);
	static uint8_t big[30000 * 4]; tone(DH_AFMT_S16LE, 2, 0, 30000, big); wr(h, big, 30000, 4, 0, &w);
	expect("a read of 20000 frames is split in requests and whole", dh_audio_read_offscreen(CONN, h, out, 20000 * 8, &got) | (got != 20000), 0);
	expect("  its frames are the tone", tone_ok(out, 2, 0, 20000), 1);
	expect("a buffer of 7 bytes less than 3 frames gives 2 frames", dh_audio_read_offscreen(CONN, h, out, 3 * 8 - 7, &got) | (got != 2), 0);
	expect("a zero-byte read is fine", dh_audio_read_offscreen(CONN, h, 0, 0, &got) | got, 0);
	expect("NULL frames is DH_E_INVAL", dh_audio_read_offscreen(CONN, h, out, 8, 0), DH_E_INVAL);
	expect("NULL out with bytes is DH_E_INVAL", dh_audio_read_offscreen(CONN, h, 0, 8, &got), DH_E_INVAL);
	expect("*frames is 0 after an error", got, 0);
	dh_audio_close(CONN, h);
	expect("after close: write, clock, read, close are DH_E_HANDLE", (dh_audio_write(CONN, h, z, 4, 0, &w) == DH_E_HANDLE) + (dh_audio_clock(CONN, h, &(dh_audio_clock_t){ 0 }) == DH_E_HANDLE) +
	       (dh_audio_read_offscreen(CONN, h, out, 8, &got) == DH_E_HANDLE) + (dh_audio_close(CONN, h) == DH_E_HANDLE), 4);
	expect("after close: frames_written is 0", w, 0);
	expect("a stale connection is DH_E_HANDLE", dh_audio_write(CONN + 1000, h, z, 4, 0, &w), DH_E_HANDLE);
}

static void *closer(void *a) { struct wt *t = a; pause_ms(200); t->r = t->us ? dh_audio_close(CONN, t->h) : dh_disconnect(CONN); return 0; }
static void t_close_during_write(void)
{
	for (int way = 0; way < 2; way++) {
		uint32_t h, v, md; dh_audio_desc d; open_a(2, DH_AFMT_S16LE, 256, &h, &d);
		struct wt t = { h, 1000, DH_WAIT_FOREVER }, c = { h, 0, way == 0 }; pthread_t a, b; long t0 = now_ms(); // us: 1 closes the channel, 0 disconnects
		pthread_create(&a, 0, writer, &t); pthread_create(&b, 0, closer, &c); pthread_join(a, 0); pthread_join(b, 0);
		char n[100]; snprintf(n, sizeof n, "%s during a blocked write: DH_E_HANDLE, 256 frames written, at once", way ? "disconnect" : "close");
		expect(n, t.r == DH_E_HANDLE && t.w == 256 && now_ms() - t0 < 1500, 1);
		if (way) expect("connect again", dh_connect(DH_API_VERSION, 0, &CONN, &v, &md), 0);
	}
	uint32_t h; dh_audio_desc d; open_a(2, DH_AFMT_S16LE, 256, &h, &d);
	struct wt c1 = { h, 0, 1 }, c2 = { h, 0, 1 }; pthread_t a, b; pthread_create(&a, 0, closer, &c1); pthread_create(&b, 0, closer, &c2); pthread_join(a, 0); pthread_join(b, 0);
	expect("closed twice at once from two threads: one DH_OK and one DH_E_HANDLE", (c1.r == DH_OK && c2.r == DH_E_HANDLE) || (c2.r == DH_OK && c1.r == DH_E_HANDLE), 1);
	expect("provider: back to the baseline after closes during writes", back(1), 0);
}

// The client killed while it plays: the provider gives everything back.
static void t_kid_killed(void)
{
	if (spawn_kid("play", "")) return;
	expect("a client that plays has a channel", wait_stat("chans", 1), 1);
	pause_ms(300); end_kid(0, 1);
	expect("the client killed while it plays: back to the baseline", back(1), 0);
}

static int my_refs(void)
{
	mach_port_name_array_t n; mach_port_type_array_t t; mach_msg_type_number_t nn, nt; int k = 0; mach_port_urefs_t u;
	mach_port_names(T, &n, &nn, &t, &nt);
	for (unsigned i = 0; i < nn; i++) {
		natural_t ko = 0; mach_vm_address_t a;
		if (!(t[i] & MACH_PORT_TYPE_DEAD_NAME) && !mach_port_kobject(T, n[i], &ko, &a) && ko && ko != IPC_OTYPE_UNKNOWN) continue;
		for (mach_port_right_t r = MACH_PORT_RIGHT_SEND; r <= MACH_PORT_RIGHT_DEAD_NAME; r++) k += !mach_port_get_refs(T, n[i], r, &u) ? (int)u : 0;
	}
	vm_deallocate(T, (vm_address_t)n, nn * sizeof *n); vm_deallocate(T, (vm_address_t)t, nt * sizeof *t); return k;
}
static int my_threads(void) { thread_act_array_t th; mach_msg_type_number_t n = 0; if (task_threads(T, &th, &n)) return -1; for (unsigned i = 0; i < n; i++) mach_port_deallocate(T, th[i]); vm_deallocate(T, (vm_address_t)th, n * sizeof *th); return (int)n; }

static mach_port_t newport(void) { mach_port_t p = recv_right(); mach_port_insert_right(T, p, p, MACH_MSG_TYPE_MAKE_SEND); return p; }
static void freeport(mach_port_t p) { drop_recv(p); mach_port_deallocate(T, p); }



// Raw access, as a hostile client has it.
static int32_t raw(mach_port_t to, int32_t id, uint32_t size, int complex, mach_port_t rp)
{
	B.h.msgh_bits = (complex ? MACH_MSGH_BITS_COMPLEX : 0) | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, rp ? MACH_MSG_TYPE_MAKE_SEND_ONCE : 0);
	B.h.msgh_size = size; B.h.msgh_remote_port = to; B.h.msgh_local_port = rp; B.h.msgh_voucher_port = 0; B.h.msgh_id = id;
	if (mach_msg(&B.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, size, 0, 0, 20000, 0)) { mach_msg_destroy(&B.h); return 1000; }
	if (!rp) return 0;
	if (mach_msg(&B.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof B, rp, 3000, 0)) return 1000;
	return *(int32_t *)(B.b + 24 + ((B.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) ? 4 + 12 * B.orep.b.msgh_descriptor_count : 0));
}
static int32_t rpc(mach_port_t to, int32_t id, uint32_t size, int complex) { mach_port_t rp = recv_right(); int32_t st = raw(to, id, size, complex, rp); drop_recv(rp); return st; }
struct rawch { uint32_t h; uint8_t *rw; const uint8_t *ro; uint32_t rwb, rob; mach_port_t e1, e2; };
static mach_port_t raw_conn(uint32_t flags, mach_port_t *cp)
{
	mach_port_t rp = recv_right(), conn = 0; memset(&B, 0, sizeof B);
	*cp = newport();
	dh_msg_connect *q = (dh_msg_connect *)&B; q->b.msgh_descriptor_count = 1; q->body = (dh_connect_body){ DH_API_VERSION, flags };
	q->client = (mach_msg_port_descriptor_t){ .name = *cp, .disposition = MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	if (!raw(svc, DH_MSG_CONNECT, sizeof *q, 1, rp) && B.h.msgh_id == DH_MSG_CONNECT_REPLY) conn = ((dh_msg_connect_reply *)&B)->conn.name;
	drop_recv(rp); return conn;
}
static int32_t raw_open(mach_port_t conn, mach_port_t bell, dh_audio_desc d, uint32_t x, struct rawch *c)
{
	memset(&B, 0, sizeof B); B.o.b.msgh_descriptor_count = 1;
	B.o.bell = (mach_msg_port_descriptor_t){ .name = bell, .disposition = MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	B.o.body.d = d; B.o.body.xflags = x == DHA_X_QUERY ? x : x | g_fast;
	int32_t st = rpc(conn, DHA_OPEN, sizeof(dha_open), 1);
	memset(c, 0, sizeof *c);
	if (st == DH_OK) {
		c->h = B.orep.body.handle; c->rwb = B.orep.body.rw_bytes; c->rob = B.orep.body.ro_bytes; c->e1 = B.orep.d[0].name; c->e2 = B.orep.d[1].name;
		uint64_t a = 0;
		if (!dh_cregion_map(c->e1, c->rwb, DH_MAP_READ | DH_MAP_WRITE, &a)) c->rw = (uint8_t *)(uintptr_t)a;
		a = 0; if (!dh_cregion_map(c->e2, c->rob, DH_MAP_READ, &a)) c->ro = (const uint8_t *)(uintptr_t)a;
	} else if (st < 1000 && (B.h.msgh_bits & MACH_MSGH_BITS_COMPLEX)) mach_msg_destroy(&B.h);
	return st;
}
static void raw_drop(struct rawch *c) { if (c->rw) mach_vm_deallocate(T, (mach_vm_address_t)(uintptr_t)c->rw, c->rwb); if (c->ro) mach_vm_deallocate(T, (mach_vm_address_t)(uintptr_t)c->ro, c->rob); mach_port_deallocate(T, c->e1); mach_port_deallocate(T, c->e2); }
static int32_t raw_read(mach_port_t conn, uint32_t h, uint32_t frames) { memset(&B, 0, sizeof B); B.rd.body.handle = h; B.rd.body.frames = frames; return rpc(conn, DHA_READ, sizeof(dha_read), 0); }
static int32_t raw_destroy(mach_port_t conn, uint32_t h) { memset(&B, 0, sizeof B); B.ds.handle = h; return rpc(conn, DHA_DESTROY, sizeof(dha_destroy), 0); }
static void hangup(mach_port_t conn, mach_port_t cp) { memset(&B, 0, sizeof B); raw(conn, DH_MSG_DISCONNECT, 24, 0, 0); mach_port_deallocate(T, conn); freeport(cp); }

static void t_desc(void)
{
	mach_port_t cp, conn = raw_conn(0, &cp), bell = newport(); struct rawch c; dh_audio_desc ok = { 2, DH_AFMT_S16LE, 0, 0, 1000 }, d;
	struct { const char *n; dh_audio_desc d; uint32_t x; int32_t want; } k[] = {
		{ "channels 0", { 0, 1, 0, 0, 1000 }, 0, DH_E_INVAL }, { "channels 9", { 9, 1, 0, 0, 1000 }, 0, DH_E_INVAL }, { "channels 3", { 3, 1, 0, 0, 1000 }, 0, DH_E_UNSUPPORTED },
		{ "format 0", { 2, 0, 0, 0, 1000 }, 0, DH_E_UNSUPPORTED }, { "format 5", { 2, 5, 0, 0, 1000 }, 0, DH_E_UNSUPPORTED }, { "flags 1", { 2, 1, 1, 0, 1000 }, 0, DH_E_INVAL },
		{ "ring 255", { 2, 1, 0, 0, 255 }, 0, DH_E_INVAL }, { "ring 2^20 + 1", { 2, 1, 0, 0, (1u << 20) + 1 }, 0, DH_E_INVAL }, { "latency 2000001", { 2, 1, 0, 2000001, 1000 }, 0, DH_E_INVAL },
		{ "latency 100 ms in a ring of 256", { 2, 1, 0, 100000, 256 }, 0, DH_E_INVAL }, { "an unknown open flag", ok, 2, DH_E_INVAL },
		{ "the silent device on a connection without DH_TEST", ok, DHA_X_SILENT_DEVICE, DH_E_INVAL } };
	for (unsigned i = 0; i < sizeof k / sizeof *k; i++) { char n[120]; snprintf(n, sizeof n, "open with %s is refused by the provider", k[i].n); d = k[i].d; expect(n, raw_open(conn, bell, d, k[i].x, &c), k[i].want); }
	expect("open with a port the provider holds as the doorbell is DH_E_INVAL", raw_open(conn, conn, ok, 0, &c), DH_E_INVAL);
	expect("open with a plain valid request", raw_open(conn, bell, ok, 0, &c), DH_OK);
	expect("  its region: the sizes of the reply", c.rwb == dha_rw_bytes(1024, 4) && c.rob == dha_ro_bytes(1) && c.rw && c.ro, 1);
	uint64_t wa = 0; int32_t wr_ = dh_cregion_map(c.e2, c.rob, DH_MAP_READ | DH_MAP_WRITE, &wa);
	expect("  the read-only entry cannot be mapped writable", wr_, DH_E_PROVIDER);
	expect("a read of 0 frames is DH_E_INVAL", raw_read(conn, c.h, 0), DH_E_INVAL);
	expect("a read over the scratch area (8193 stereo frames) is DH_E_INVAL", raw_read(conn, c.h, 8193), DH_E_INVAL);
	expect("a read of 8192 frames is fine", raw_read(conn, c.h, 8192), DH_OK);
	expect("a read with a handle of no channel is DH_E_HANDLE", raw_read(conn, c.h + 9999, 10), DH_E_HANDLE);
	mach_port_t cp2, conn2 = raw_conn(0, &cp2);
	int32_t x1 = raw_read(conn2, c.h, 10), x2 = raw_destroy(conn2, c.h);
	expect("another connection's handle is DH_E_HANDLE, for read and destroy", x1 == DH_E_HANDLE && x2 == DH_E_HANDLE, 1);
	expect("destroy of the right handle", raw_destroy(conn, c.h), DH_OK);
	expect("destroy twice is DH_E_HANDLE", raw_destroy(conn, c.h), DH_E_HANDLE);
	raw_drop(&c); hangup(conn2, cp2); hangup(conn, cp); freeport(bell);
}

static void t_hostile(void)
{
	mach_port_t cp, conn = raw_conn(0, &cp), bell = newport(); struct rawch c; dh_audio_desc d = { 2, DH_AFMT_S16LE, 0, 0, 256 };
	raw_open(conn, bell, d, 0, &c);
	expect("hostile: a head word far ahead of the tail", (*(volatile uint32_t *)(c.rw + DHA_HEAD_OFF) = 0x80000000u, raw_read(conn, c.h, 100)), DH_E_DISCONNECTED);
	expect("  the clock page says so", *(volatile int32_t *)(c.ro + DHA_CLOCK_OFF + 4), DH_E_DISCONNECTED);
	expect("  and it stays so", raw_read(conn, c.h, 100), DH_E_DISCONNECTED);
	expect("  the channel can still be closed", raw_destroy(conn, c.h), DH_OK);
	raw_drop(&c);
	raw_open(conn, bell, d, 0, &c);
	*(volatile uint32_t *)(c.rw + DHA_HEAD_OFF) = 200; int32_t r1 = raw_read(conn, c.h, 150);
	*(volatile uint32_t *)(c.rw + DHA_HEAD_OFF) = 100; int32_t r2 = raw_read(conn, c.h, 10);
	expect("hostile: a head word that goes back", r1 == DH_OK && r2 == DH_E_DISCONNECTED, 1);
	raw_destroy(conn, c.h); raw_drop(&c);
	// the tail, the clock page and the scratch area are in an object of their own, of which the guest has a read-only entry only
	raw_open(conn, bell, d, 0, &c); uint64_t a = 0;
	expect("hostile: the ring's entry gives no way to the tail, the clock and the scratch (mapping beyond it is refused)", dh_cregion_map(c.e1, c.rwb + c.rob, DH_MAP_READ | DH_MAP_WRITE, &a) != DH_OK, 1);
	a = 0; expect("  the other entry can not be mapped writable", dh_cregion_map(c.e2, c.rob, DH_MAP_READ | DH_MAP_WRITE, &a) != DH_OK, 1);
	memory_object_size_t sz = c.rob; mach_port_t y = MACH_PORT_NULL;
	expect("  its cache mode can not be changed (read protection only: KERN_INVALID_RIGHT, 17)", mach_make_memory_entry_64(T, &sz, 0, (2 << 24) | MAP_MEM_ONLY | 1, &y, c.e2), 17);
	expect("  the provider serves", raw_read(conn, c.h, 100), DH_OK);
	raw_destroy(conn, c.h); raw_drop(&c);
	// a flood of requests whose reply nobody wants, then a polite client
	raw_open(conn, bell, d, 0, &c); int bad = 0;
	for (int i = 0; i < 2000; i++) { memset(&B, 0, sizeof B); B.rd.body.handle = c.h; B.rd.body.frames = 8000; raw(conn, DHA_READ, sizeof(dha_read), 0, 0); }
	long t0 = now_ms(); for (int i = 0; i < 20; i++) bad += raw_read(conn, c.h, 1) != DH_OK;
	expect("flood: 2000 reads with no reply right, then a polite client is served", bad, 0);
	expect("  in good time", now_ms() - t0 < 3000, 1);
	raw_destroy(conn, c.h); raw_drop(&c);
	expect("hostile: back to the baseline", (hangup(conn, cp), freeport(bell), back(1)), 0);
}

static void t_rounds(int n)
{
	int r0 = my_refs(), th0, bad = 0; uint32_t h; dh_audio_desc d; static uint8_t z[480 * 8]; static float o[480 * 2];
	for (int i = 0; i < 5; i++) { open_a(2, DH_AFMT_S16LE, 512, &h, &d); dh_audio_close(CONN, h); pause_ms(30); }
	r0 = my_refs(); th0 = my_threads(); rebase();
	for (int i = 0; i < n; i++) {
		int32_t r = open_a(2, i % 4 + 1, 512 << (i % 3), &h, &d), tries = 0;
		while (r == DH_E_LIMIT && tries++ < 200) { pause_ms(5); r = open_a(2, i % 4 + 1, 512 << (i % 3), &h, &d); }
		if (r) { bad++; continue; }
		uint32_t w; bad += wr(h, z, 480, dha_frame_bytes(2, i % 4 + 1), 0, &w) || rd(h, o, 200) != 0;
		bad += dh_audio_close(CONN, h) != DH_OK;
	}
	expect("rounds of open, write, read, close (300, 1200 under TSan): all fine (DH_E_LIMIT retried)", bad, 0);
	expect("  this process: the same ports", abs(my_refs() - r0) <= 2 + WOBBLE, 1);
	expect("  this process: the same threads", abs(my_threads() - th0) <= 2, 1);
	expect("  the provider: the same ports, threads, memory, nothing left", back(1), 0);
}

static void t_limits(void)
{
	uint32_t h[40], n = 0; dh_audio_desc d; int32_t r = 0, tries = 0;
	// the audio kind holds 16 channels a process (max_per_process): this test is one process, so it is the limit that acts before the 32 of a connection
	while (n < 16 && !(r = open_a(1, DH_AFMT_S16LE, 256, &h[n], &d))) n++;
	expect("16 channels in this process", n, 16);
	expect("the 17th is DH_E_LIMIT (16 a process)", open_a(1, DH_AFMT_S16LE, 256, &h[16], &d), DH_E_LIMIT);
	for (uint32_t i = 0; i < n; i++) dh_audio_close(CONN, h[i]);
	while ((r = open_a(1, DH_AFMT_S16LE, 256, &h[0], &d)) == DH_E_LIMIT && tries++ < 400) pause_ms(10);
	expect("after the closes a channel can be opened again", r, DH_OK);
	dh_audio_close(CONN, h[0]);
	expect("a channel of 3 and one of 9 channels: DH_E_UNSUPPORTED and DH_E_INVAL", (long)open_a(3, 1, 256, &h[0], &d) * 100 + open_a(9, 1, 256, &h[0], &d), DH_E_UNSUPPORTED * 100L + DH_E_INVAL);
	expect("limits: back to the baseline", back(1), 0);
}

static void t_mem(void)
{
	uint32_t h[4], n = 0; dh_audio_desc d; int32_t r = 0;
	for (; n < 4 && !(r = open_a(2, DH_AFMT_S16LE, 256, &h[n], &d)); n++) ;
	expect("a cap of 200000 bytes a connection: two minimal channels (96 KiB each) fit", n, 2);
	expect("the third is DH_E_LIMIT", r, DH_E_LIMIT);
	expect("a ring of 2^20 frames (8 MiB) is DH_E_LIMIT at once", open_a(2, DH_AFMT_F32LE, 1 << 20, &h[3], &d), DH_E_LIMIT);
	for (uint32_t i = 0; i < n; i++) dh_audio_close(CONN, h[i]);
	expect("closed: the bytes come back", wait_stat("bytes", 0), 0);
}

// One absolute deadline: a reader that makes room every 350 ms wakes the writer again and again, and the write still ends at its own timeout, not one timeout after the last wake.
struct slow { uint32_t h; _Atomic int go; };
static void *slow_reader(void *a) { struct slow *t = a; static float o[100 * 2]; uint32_t n; while (atomic_load(&t->go)) { pause_ms(350); dh_audio_read_offscreen(CONN, t->h, o, sizeof o, &n); } return 0; }
static void t_deadline(void)
{
	uint32_t h, w = 0; dh_audio_desc d; static uint8_t z[2000 * 4]; struct slow t; pthread_t th;
	open_a(2, DH_AFMT_S16LE, 256, &h, &d); t.h = h; atomic_store(&t.go, 1); pthread_create(&th, 0, slow_reader, &t);
	long t0 = now_ms(); int32_t r = dh_audio_write(CONN, h, z, sizeof z, 400000, &w); long ms = now_ms() - t0;
	atomic_store(&t.go, 0); pthread_join(th, 0);
	expect("a write with a 400 ms timeout while room comes every 350 ms: DH_E_TIMEOUT at 400 ms, not later", r == DH_E_TIMEOUT && ms >= 380 && ms < 600 && w >= 256 && w < 2000, 1);
	dh_audio_close(CONN, h);
}

extern void (*dha_test_after_wait)(void);
// The clock page is a seqlock: a publish in the middle of a read must make the client read again, not return half old and half new words.
extern void (*dha_test_mid_clock)(void);
static uint32_t mid_h;
static void mid_pull(void) { uint32_t n = 0; static float o[100 * 2]; dh_audio_read_offscreen(CONN, mid_h, o, sizeof o, &n); }
static void mid_close(void) { dh_audio_close(CONN, mid_h); }
static void t_seqlock(void)
{
	uint32_t h, w = 0; dh_audio_desc d; static uint8_t z[100 * 4]; dh_audio_clock_t c;
	open_a(2, DH_AFMT_S16LE, 256, &h, &d); mid_h = h; wr(h, z, 100, 4, 0, &w);
	dha_test_mid_clock = mid_pull; // the pull moves frames and consumed by 100 in the middle of the read
	int32_t r = dh_audio_clock(CONN, h, &c);
	expect("clock: a publish in the middle of the read is read again, not torn", r == DH_OK && c.consumed_lo == 100 && c.frames_lo == 100, 1);
	// a close in the middle of a read: the last call out frees the record, and the read must not look at it any more (under ASan a use after leave is a report)
	wr(h, z, 100, 4, 0, &w); dha_test_mid_clock = mid_close;
	r = dh_audio_clock(CONN, h, &c);
	expect("clock: a close by another thread in the middle of the read: the read ends with a result and the channel is gone", (r == DH_OK || r == DH_E_PROVIDER || r == DH_E_HANDLE) && dh_audio_clock(CONN, h, &c) == DH_E_HANDLE, 1);
	// the last look of a write: room that comes between the end of the wait and the decision to give up is used, not lost (without the last look this is TIMEOUT, 0 frames)
	open_a(2, DH_AFMT_S16LE, 256, &h, &d); mid_h = h; w = 0; uint32_t full = 0;
	wr(h, z, 100, 4, 0, &w); wr(h, z, 100, 4, 0, &w); wr(h, z, 100, 4, 0, &w); wr(h, z, 100, 4, 0, &full); // the ring is full or nearly so: fill it until nothing goes in
	for (int i = 0; i < 20 && full; i++) { wr(h, z, 100, 4, 0, &full); }
	dha_test_after_wait = mid_pull; w = 7; r = dh_audio_write(CONN, h, z, 100 * 4, 30000, &w); dha_test_after_wait = 0;
	expect("write: room that comes right after the wait ran out is taken by the last look: DH_OK and all 100 frames", r == DH_OK && w == 100, 1);
	dh_audio_close(CONN, h);
}

// The stream of a channel whose ring indices break the rules ends for good: the provider says so in the clock page, and the next write and clock read fail at once.
static void t_dead_stream(void)
{
	uint32_t h, w = 0, n = 0; dh_audio_desc d; static uint8_t z[100 * 4]; static float o[100 * 2]; dh_audio_clock_t c;
	open_a(2, DH_AFMT_S16LE, 256, &h, &d); wr(h, z, 100, 4, 0, &w);
	dh_cchan *cc = dh_cchan_enter(CONN, h, DH_CK_AUDIO); uint64_t a = 0;
	expect("  the ring region of the channel is there", cc && !dh_cchan_region(cc, 1, &a), 1);
	if (cc) { *(volatile uint32_t *)(uintptr_t)a = 0x7fffffffu; dh_cchan_leave(cc); } // the head word, far beyond the ring
	dh_audio_read_offscreen(CONN, h, o, sizeof o, &n); // the engine pulls, sees the index, ends the stream and publishes it
	uint32_t w2 = 77; int32_t r = dh_audio_write(CONN, h, z, sizeof z, 0, &w2);
	expect("  a write after the stream ended: DH_E_DISCONNECTED, nothing written", r == DH_E_DISCONNECTED && w2 == 0, 1);
	expect("  a clock read after the stream ended: DH_E_DISCONNECTED", dh_audio_clock(CONN, h, &c), DH_E_DISCONNECTED);
	dh_audio_close(CONN, h);
}

// The offscreen clock (provider/audio/dh_audio_channel.c, pace_tick): a channel opened without DHA_X_FAST takes 480 frames every 10 ms at 48000 Hz. The limit of the time case is
// named here, before the run: 2 seconds of frames take 1.95 s to 2.40 s from the open to the last frame taken out of the ring. The capture of the provider (DH_AUDIO_CAPTURE, set by
// main before it starts the provider) is limited to 24000 frames here: the file of the first channel must be exactly 24000 frames of 2 x 4 bytes, one line is logged (acapstops 1),
// and the stream plays on to its 96000 frames.
static char cap_base[400];
static uint64_t clk_consumed(const dh_audio_clock_t *c) { return ((uint64_t)c->consumed_hi << 32) | c->consumed_lo; }
static volatile uint32_t *hostile_head; // the head word of a ring, set by a helper thread: the stream is then ended by its next pull
static _Atomic long smash_at;
static _Atomic int stop_smash;
static void *head_smasher(void *a)
{
	(void)a; pause_ms(50); atomic_store(&smash_at, now_ms());
	while (!atomic_load(&stop_smash)) { __atomic_store_n(hostile_head, 0x7fffffffu, __ATOMIC_SEQ_CST); usleep(1000); }
	return 0;
}
static int cap_files(void)
{
	char dir[400], pre[100]; int n = 0; snprintf(dir, sizeof dir, "%s", cap_base); char *sl = strrchr(dir, '/'); if (!sl) return -1; *sl = 0;
	snprintf(pre, sizeof pre, "%s.", strrchr(cap_base, '/') + 1);
	DIR *d = opendir(dir); if (!d) return -1;
	for (struct dirent *e; (e = readdir(d));) n += !strncmp(e->d_name, pre, strlen(pre));
	closedir(d); return n;
}
static void t_clocked(void)
{
	uint32_t h, w = 0, hb; dh_audio_desc d; static uint8_t z[480 * 4]; static float o[64 * 2]; dh_audio_clock_t c; uint32_t got = 0;
	g_fast = 0; rebase();
	int over0 = stat1("aoverruns"); long t0 = now_ms();
	expect("  a clocked channel opens", open_a(2, DH_AFMT_S16LE, 4096, &h, &d), DH_OK);
	expect("  it has no dha_read: DH_E_UNSUPPORTED", dh_audio_read_offscreen(CONN, h, o, sizeof o, &got), DH_E_UNSUPPORTED);
	int werr = 0; for (int i = 0; i < 200; i++) werr += wr(h, z, 480, 4, 5000000, &w) != DH_OK || w != 480;
	expect("  200 writes of 480 frames are taken", werr, 0);
	uint64_t cons = 0; for (int i = 0; i < 1000 && cons < 96000; i++) { if (!dh_audio_clock(CONN, h, &c)) cons = clk_consumed(&c); if (cons < 96000) pause_ms(5); }
	long dt = now_ms() - t0;
	expect("  2 s of frames are all taken out of the ring", cons >= 96000, 1);
	expect("  and it took 1.95 s to 2.40 s by the clock (not faster: the clock paces it)", dt >= 1950 && dt <= 2400, 1);
	printf("  2 s of frames took %ld ms\n", dt);
	expect("  the clock's frames counter fits: at least the frames taken", (((uint64_t)c.frames_hi << 32) | c.frames_lo) >= 96000, 1);
	struct stat sb; char path[420]; snprintf(path, sizeof path, "%s.0", cap_base);
	expect("  the capture stopped at its limit once (acapstops 1)", wait_stat("acapstops", 1), 1);
	expect("  the capture file is exactly 24000 frames of 2 x 4 bytes", stat(path, &sb) == 0 && sb.st_size == 24000 * 8, 1);
	dh_audio_close(CONN, h);
	// a client that fills too late: silence and a counted underrun
	expect("  a second clocked channel opens", open_a(2, DH_AFMT_S16LE, 4096, &hb, &d), DH_OK);
	pause_ms(300);
	expect("  nothing written for 300 ms: underruns are counted (at least 25 of the 30 ticks)", !dh_audio_clock(CONN, hb, &c) && c.underruns >= 25, 1);
	// a provider that wakes late: ticks beyond the catch-up are overruns
	kill(prov, SIGSTOP); pause_ms(150); kill(prov, SIGCONT); pause_ms(100);
	expect("  a provider stopped for 150 ms: at least 5 overruns counted (two ticks are caught up)", stat1("aoverruns") - over0 >= 5, 1);
	dh_audio_close(CONN, hb);
	// a stream that ends (a broken head word) wakes a writer that waits: the tick rings when the status turns (else the writer learns it when its 3 s end)
	{ uint32_t hd, ww = 0; uint64_t ha = 0; static uint8_t fz[512 * 2]; pthread_t th;
	  expect("  a channel for the dead stream", open_a(1, DH_AFMT_S16LE, 256, &hd, &d), DH_OK);
	  dh_cchan *cc = dh_cchan_enter(CONN, hd, DH_CK_AUDIO);
	  atomic_store(&stop_smash, 0); atomic_store(&smash_at, 0);
	  if (cc && !dh_cchan_region(cc, 1, &ha)) { hostile_head = (volatile uint32_t *)(uintptr_t)ha; pthread_create(&th, 0, head_smasher, 0); }
	  long tw = now_ms(); int32_t rw = DH_OK; while (rw == DH_OK && now_ms() - tw < 5000) rw = wr(hd, fz, 200, 2, 3000000, &ww);
	  long tdone = now_ms(); atomic_store(&stop_smash, 1);
	  if (cc) { pthread_join(th, 0); dh_cchan_leave(cc); }
	  long sat = atomic_load(&smash_at), dw = sat ? tdone - sat : 99999;
	  expect("  a writer that waits learns at once that the stream ended: DH_E_DISCONNECTED in under 1 s", rw == DH_E_DISCONNECTED && dw < 1000, 1);
	  dh_audio_close(CONN, hd); }
	g_fast = DHA_X_FAST;
	expect("  back to the baseline", back(1), 0);
	// the number of capture files of a provider is limited (64): 100 clocked opens make 64 files in all
	g_fast = 0;
	{ uint32_t hh; for (int i = 0; i < 100; i++) if (!open_a(1, DH_AFMT_S16LE, 256, &hh, &d)) dh_audio_close(CONN, hh);
	  expect("  100 clocked opens: the capture files are 64, no more", cap_files(), 64); }
	g_fast = DHA_X_FAST;
	expect("  the 100 channels are closed again", wait_stat("chans", 0), 0); // after the baseline check: 100 timers leave worker threads and stack address space that no leak check should read
}

// A close while the provider hangs (SIGSTOP by its pid): the client marks the connection at the first request that runs into its limit, and every close after
// that returns DH_OK at once; the DESTROY lies in the provider's queue (or is kept by the client) and runs after SIGCONT: the 16 streams of this process are free again.
extern uint32_t dh_test_call_ms;
static void t_close_hang(void)
{
	uint32_t h[16], n = 0, got = 0; dh_audio_desc d; static float o[64 * 2]; int st = 0;
	rebase();
	while (n < 16 && !open_a(1, DH_AFMT_S16LE, 256, &h[n], &d)) n++;
	expect("  16 streams open", n, 16);
	dh_test_call_ms = 600; kill(prov, SIGSTOP); waitpid(prov, &st, WUNTRACED);
	expect("  a request to the stopped provider: DH_E_TIMEOUT, the connection is marked", dh_audio_read_offscreen(CONN, h[0], o, sizeof o, &got), DH_E_TIMEOUT);
	long t0 = now_ms(); int okn = 0; for (uint32_t i = 0; i < n; i++) okn += dh_audio_close(CONN, h[i]) == DH_OK; long dt = now_ms() - t0;
	expect("  16 closes while it hangs: all DH_OK", okn, 16);
	expect("  and at once (under 300 ms in all)", dt < 300, 1);
	kill(prov, SIGCONT);
	{ int left = -1; for (int i = 0; i < 200 && left; i++) { dh_conn_check(CONN, 1); left = stat1("chans"); if (left) pause_ms(50); } // a close the client kept (the queue holds 5) goes out at the next call
	  expect("  after SIGCONT the provider closes the 16 streams (the queued ones at once, the kept ones at the next call of the client)", left, 0); }
	int32_t r = DH_E_TIMEOUT; for (int i = 0; i < 100 && r; i++) { r = open_a(1, DH_AFMT_S16LE, 256, &h[0], &d); if (r) pause_ms(50); }
	expect("  a stream can be opened again (the count of 16 is free)", r, DH_OK);
	dh_test_call_ms = 10000; dh_audio_close(CONN, h[0]);
	expect("  back to the baseline", back(1), 0);
}

// The start of a device channel (DHA_X_SLOW_START makes every channel a pending one and the start wait 500 ms): the engine is made on the start queue, with the
// reply held, so the control queue answers other clients meanwhile.
static int start_send(mach_port_t conn, uint32_t h, mach_port_t rp)
{
	dha_start m; memset(&m, 0, sizeof m);
	m.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE); m.h.msgh_size = sizeof m; m.h.msgh_remote_port = conn; m.h.msgh_local_port = rp; m.h.msgh_id = DHA_START; m.handle = h;
	return mach_msg(&m.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof m, 0, 0, 20000, 0);
}
static int start_recv(mach_port_t rp, int ms, int32_t *st, uint32_t x[3]) // 0, or -1: nothing came in ms
{
	struct { dha_start_rep r; uint8_t pad[128]; } m; memset(&m, 0, sizeof m);
	if (mach_msg(&m.r.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof m, rp, ms, 0)) return -1;
	*st = m.r.body.status; x[0] = m.r.body.rate_hz; x[1] = m.r.body.period_frames; x[2] = m.r.body.latency_us; return 0;
}
static void t_start(void)
{
	dh_audio_desc d = { 2, DH_AFMT_S16LE, 0, 0, 256 }, dd; mach_port_t cp, conn = raw_conn(DH_TEST, &cp), bell = newport(), rp1 = recv_right(), rp2 = recv_right(); struct rawch c1, c2, c3;
	int32_t st = 0; uint32_t x[3] = { 0 }, ho;
	expect("a connection with DH_TEST", conn != 0, 1);
	expect("  open with a slow start: pending", raw_open(conn, bell, d, DHA_X_SLOW_START, &c1) == DH_OK && B.orep.body.pending == 1 && B.orep.body.rate_hz == 0, 1);
	long t0 = now_ms(); expect("  the start is held", start_send(conn, c1.h, rp1), 0);
	long t1 = now_ms(); int pg = dh_conn_check(CONN, 1); long ping_ms = now_ms() - t1;
	t1 = now_ms(); dd = d; int o = dh_audio_open(CONN, &dd, &ho); long open_ms = now_ms() - t1; if (!o) dh_audio_close(CONN, ho);
	printf("#   while a start is held: ping %ld ms, offscreen open %ld ms\n", ping_ms, open_ms);
	expect("  while the start is held a ping and an open of another client are answered within 50 ms", pg == 0 && o == 0 && ping_ms < 50 && open_ms < 50, 1);
	int g = start_recv(rp1, 3000, &st, x); printf("#   first start: got %d st %d x %u %u %u after %ld ms\n", g, st, x[0], x[1], x[2], now_ms() - t0);
	expect("  the start is answered after 500 ms with the granted values", g == 0 && st == DH_OK && x[0] == 48000 && x[1] == 480 && now_ms() - t0 >= 450, 1);
	expect("  a second start of the channel is refused", start_send(conn, c1.h, rp2) == 0 && start_recv(rp2, 2000, &st, x) == 0 && st == DH_E_INVAL, 1);
	expect("  an open without a slow start is not pending, and its start is refused", raw_open(conn, bell, d, 0, &c2) == DH_OK && B.orep.body.pending == 0 && start_send(conn, c2.h, rp2) == 0 && start_recv(rp2, 2000, &st, x) == 0 && st == DH_E_INVAL, 1);
	expect("  the channels close", raw_destroy(conn, c1.h) == DH_OK && raw_destroy(conn, c2.h) == DH_OK, 1);
	// a start that waits behind another is cancelled by its close before it begins: no second 500 ms
	raw_open(conn, bell, d, DHA_X_SLOW_START, &c1); raw_open(conn, bell, d, DHA_X_SLOW_START, &c2);
	t0 = now_ms(); start_send(conn, c1.h, rp1); start_send(conn, c2.h, rp2); pause_ms(50);
	expect("  the waiting channel closes at once", raw_destroy(conn, c2.h) == DH_OK && now_ms() - t0 < 200, 1);
	int g1 = start_recv(rp1, 3000, &st, x), s1 = st, g2 = start_recv(rp2, 3000, &st, x), s2 = st; long both = now_ms() - t0;
	expect("  the first start is answered, the cancelled one DH_E_DISCONNECTED, and the second 500 ms did not happen", g1 == 0 && s1 == DH_OK && g2 == 0 && s2 == DH_E_DISCONNECTED && both < 800, 1);
	raw_destroy(conn, c1.h);
	// close while the start runs
	raw_open(conn, bell, d, DHA_X_SLOW_START, &c1); start_send(conn, c1.h, rp1); pause_ms(100); t1 = now_ms();
	expect("  close while the start runs: at once, and the start is answered DH_E_DISCONNECTED", raw_destroy(conn, c1.h) == DH_OK && now_ms() - t1 < 100 && start_recv(rp1, 3000, &st, x) == 0 && st == DH_E_DISCONNECTED, 1);
	// disconnect while the start runs
	mach_port_t cp2, conn2 = raw_conn(DH_TEST, &cp2); raw_open(conn2, bell, d, DHA_X_SLOW_START, &c3); start_send(conn2, c3.h, rp2); pause_ms(100); hangup(conn2, cp2);
	expect("  disconnect while the start runs: the channel ends and no start is left", wait_stat("chans", 0) == 0 && wait_stat("astarts", 0) == 0, 1);
	// close in the window after the start has made its engine, before it answers (the start queue still uses the channel): the channel must not be freed until the start is out of it
	raw_open(conn, bell, d, DHA_X_SLOW_PUBLISH, &c1); start_send(conn, c1.h, rp1); pause_ms(100);
	int done0 = stat1("adone"); raw_destroy(conn, c1.h); pause_ms(150); int done_mid = stat1("adone");
	int rr = start_recv(rp1, 3000, &st, x), fin = wait_stat("adone", done0 + 1);
	expect("  close while the start is publishing: the channel is not freed under it, the start is still answered, and then the channel is freed", done_mid == done0 && rr == 0 && fin == done0 + 1, 1);
	// a failed start leaves nothing, and the library closes the channel
	dd = d; expect("  a failed start: the library call returns the error", dh_audio_open_ex(CONN, &dd, DHA_X_FAIL_START, &ho), DH_E_PROVIDER);
	expect("  nothing is left of it", wait_stat("chans", 0) == 0 && wait_stat("astarts", 0) == 0, 1);
	// the library opens through the start, and the channel works
	dd = d; t0 = now_ms(); int32_t r = dh_audio_open_ex(CONN, &dd, DHA_X_SLOW_START, &ho); long lib_ms = now_ms() - t0; uint32_t w = 0; static uint8_t z[100 * 4]; dh_audio_clock_t ck;
	expect("  dh_audio_open with a slow start returns after it, and the channel works", r == DH_OK && lib_ms >= 450 && dd.rate_hz == 48000 && dd.period_frames == 480 && wr(ho, z, 100, 4, 0, &w) == DH_OK && w == 100 && dh_audio_clock(CONN, ho, &ck) == DH_OK, 1);
	dh_audio_close(CONN, ho);
	hangup(conn, cp); freeport(bell); freeport(rp1); freeport(rp2);
	expect("  back to the start: no channel, no start", wait_stat("chans", 0) == 0 && wait_stat("astarts", 0) == 0, 1);
}

// A doorbell that is a kernel object (here a memory entry): ringing it kills the sender with EXC_GUARD, so the open must refuse it. The provider is the sender.
static void t_bell_kobject(void)
{
	mach_port_t cp, conn = raw_conn(0, &cp), ent = MACH_PORT_NULL; struct rawch c; dh_audio_desc d = { 2, DH_AFMT_S16LE, 0, 0, 256 };
	mach_vm_address_t a = 0; memory_object_size_t z = (16 << 10); mach_vm_allocate(T, &a, (16 << 10), 1); mach_make_memory_entry_64(T, &z, a, 3, &ent, 0);
	stats(); int refs0 = val("arefs"), recv0 = val("arecv");
	int32_t r = raw_open(conn, ent, d, 0, &c);
	if (r == DH_OK) { *(volatile uint32_t *)(c.rw + DHA_HEAD_OFF) = 100; raw_read(conn, c.h, 100); raw_drop(&c); } // without the check the first ring of the provider ends it
	expect("a memory entry as the doorbell: the open is refused, DH_E_INVAL", r, DH_E_INVAL);
	int ok = dh_conn_check(CONN, 1) == 0 && stats();
	expect("  the provider is alive, another client is served, and the rights are as before", ok && val("arefs") <= refs0 && val("arecv") <= recv0, 1);
	hangup(conn, cp); mach_port_deallocate(T, ent); mach_vm_deallocate(T, a, (16 << 10));
}

static void t_cache_mode(void)
{
	static const char *arg[] = { "2", "2r", "4", "4r" };
	for (int i = 0; i < 4; i++) {
		char n[160]; int rc = spawn_kid("cache", arg[i]) ? -9 : end_kid(20000, 0);
		uint32_t h, w = 0; dh_audio_desc d; static uint8_t z[100 * 4]; static float o[100 * 2]; uint32_t g = 0;
		int ok = open_a(2, DH_AFMT_S16LE, 256, &h, &d) == 0 && wr(h, z, 100, 4, 0, &w) == 0 && dh_audio_read_offscreen(CONN, h, o, sizeof o, &g) == 0 && g == 100;
		if (!ok) {} else dh_audio_close(CONN, h);
		snprintf(n, sizeof n, "a guest changes the cache mode of its ring (mode %c, %s the stream runs): the provider lives and another client is served", arg[i][0], arg[i][1] ? "while" : "before");
		expect(n, rc == 0 && ok && wait_stat("chans", 0) == 0, 1);
	}
}

static void t_ring_hostile(void)
{
	static const char *arg[] = { "2", "4" };
	for (int i = 0; i < 2; i++) {
		char n[200]; int rc = spawn_kid("ringodd", arg[i]) ? -9 : end_kid(30000, 0);
		snprintf(n, sizeof n, "a guest changes the cache mode (mode %s) and the ring is then read and written at odd byte offsets: the provider lives and the guest ends well", arg[i]);
		if (rc) printf("#   the guest ended with status %d (200 + signal: a fault of the guest itself)\n", rc);
		expect(n, rc == 0 && dh_conn_check(CONN, 1) == 0 && wait_stat("chans", 0) == 0, 1);
	}
}

// What the clock says when everything written has been played: a caller that waits for a drain must be able to know it. consumed == written means the last frame was
// handed to the device (it is heard latency_frames after the time stamp of that frame); it never passes what was written.
static void t_drain(void)
{
	static const uint32_t n[] = { 2048, 1, 511, 513, 512 }; static uint8_t z[2048 * 4]; char nm[160];
	for (int i = 0; i < 5; i++) {
		uint32_t h, w = 0; dh_audio_desc d = { 2, DH_AFMT_S16LE, 0, 0, 4096 }; dh_audio_clock_t c; int32_t r = dh_audio_open_ex(CONN, &d, DHA_X_SILENT_DEVICE, &h);
		if (r == DH_E_PROVIDER) { printf("SKIP the drain: no output device\n"); return; }
		int32_t wr_r = dh_audio_write(CONN, h, z, n[i] * 4, 0, &w), cl_r = 0;
		long t0 = now_ms(); int over = 0, reached = 0; uint64_t last = 0;
		while (now_ms() - t0 < 2500 && !reached) {
			if ((cl_r = dh_audio_clock(CONN, h, &c))) break;
			uint64_t cons = ((uint64_t)c.consumed_hi << 32) | c.consumed_lo, fr = ((uint64_t)c.frames_hi << 32) | c.frames_lo;
			over |= cons > w || cons > fr || cons < last; last = cons; reached = cons == w;
			if (!reached) pause_ms(5);
		}
		printf("#   drain of %u frames: consumed %llu of %u after %ld ms (period %u, write %d, clock %d)\n", n[i], (unsigned long long)last, w, now_ms() - t0, c.period_frames, wr_r, cl_r);
		snprintf(nm, sizeof nm, "after %u frames written and played, the clock's consumed reaches them (and never passes them or goes back)", n[i]);
		if (over || w != n[i]) expect(nm, 0, 1); else expect(nm, reached, 1); // the engine promises it (f43f8a78a9): within two periods after the ring ran empty
		dh_audio_close(CONN, h);
	}
}

// Small rings: the provider may give a larger ring than asked (a device with a long period needs one), and the client takes the size from the reply.
static void t_small_rings(int offscreen_flag)
{
	static const uint32_t ask[] = { 256, 512, 1000, 1024, 1025 }; char n[160]; static uint8_t z[100 * 4]; static float o[100 * 2];
	for (int i = 0; i < 5; i++) {
		uint32_t h = 0, w = 0, g = 0; dh_audio_desc d = { 2, DH_AFMT_S16LE, 0, 0, ask[i] };
		int32_t r = dh_audio_open_ex(CONN, &d, offscreen_flag ? (DHA_X_BIG_PERIOD | DHA_X_FAST) : DHA_X_SILENT_DEVICE, &h);
		int ok = r == DH_OK && d.ring_frames >= ask[i] && !(d.ring_frames & (d.ring_frames - 1)) && d.ring_frames <= (1u << 20);
		if (ok) ok = dh_audio_write(CONN, h, z, sizeof z, 0, &w) == 0 && w == 100 && (!offscreen_flag || (dh_audio_read_offscreen(CONN, h, o, sizeof o, &g) == 0 && g == 100));
		snprintf(n, sizeof n, "a ring of %u frames asked on %s: opens (granted %u), and a write goes through", ask[i], offscreen_flag ? "an offscreen channel that needs a larger ring" : "the muted device", d.ring_frames);
		expect(n, ok, 1);
		if (r == DH_OK) dh_audio_close(CONN, h);
	}
	wait_stat("chans", 0);
}

// One process holds at most 16 audio channels (max_per_process), so 16 starts are held at once by it and the 17th open is refused with DH_E_LIMIT before it has a start. The cap of 64
// held starts (START_CAP) is the total over processes: one process can no longer reach it, and this suite has no second process that holds a slow start (see known-issues.md).
static void t_startcap(void)
{
	mach_port_t cp[3], conn[3], bell = newport(), rp[16]; struct rawch c[17]; dh_audio_desc d = { 2, DH_AFMT_S16LE, 0, 0, 256 }; int ok = 1, held = 0, done = 0;
	for (int k = 0; k < 3; k++) conn[k] = raw_conn(DH_TEST, &cp[k]);
	for (int i = 0; i < 16; i++) { rp[i] = recv_right(); ok &= raw_open(conn[i / 6], bell, d, DHA_X_SLOW_START, &c[i]) == DH_OK; }
	int32_t seventeen = raw_open(conn[2], bell, d, DHA_X_SLOW_START, &c[16]);
	for (int i = 0; i < 16; i++) ok &= start_send(conn[i / 6], c[i].h, rp[i]) == 0;
	for (int i = 0; i < 16; i++) { int32_t st = 0; uint32_t x[3]; if (start_recv(rp[i], 6000, &st, x) == 0) { done++; if (st == DH_OK) held++; } }
	expect("16 starts at once on three connections of one process: all are held and answered, the 17th open is DH_E_LIMIT", ok && done == 16 && held == 16 && seventeen == DH_E_LIMIT, 1);
	for (int k = 0; k < 3; k++) hangup(conn[k], cp[k]);
	for (int i = 0; i < 16; i++) freeport(rp[i]);
	freeport(bell);
	expect("  and every channel and start is gone after the connections end", wait_stat("chans", 0) == 0 && wait_stat("astarts", 0) == 0, 1);
}

// The client process dies while its start is held. The kid is the test driver of this provider (named once, before any connect), so that it may ask for the slow start.
static void t_startdie(void)
{
	int held = wait_stat("astarts", 1) == 1; pause_ms(100); end_kid(0, 1);
	expect("a client process killed while its start is held: the start ends, no channel, no entry, every open done", held && wait_stat("astarts", 0) == 0 && wait_stat("chans", 0) == 0 && wait_stat("aentries", 0) == 0 && stat1("aopens") == stat1("adone"), 1);
	expect("  and the provider serves another client", dh_conn_check(CONN, 1) == 0, 1);
}

// dh_audio_get_device: the default output device, asked without a channel of the program (the library keeps one query channel per connection).
static int32_t raw_dev(mach_port_t conn, uint32_t h, uint32_t hook, uint32_t dev, uint32_t f, uint32_t r, uint32_t p, uint32_t l, uint32_t out[5]) // status; out: flags, rate, period, latency, generation
{
	dha_device m; memset(&m, 0, sizeof m); m.body.handle = h; m.body.hook = hook; m.body.device_id = dev; m.body.flags = f; m.body.rate_hz = r; m.body.period_frames = p; m.body.latency_frames = l;
	memset(&B, 0, sizeof B); memcpy(&B, &m, sizeof m);
	int32_t st = rpc(conn, DHA_DEVICE, sizeof m, 0);
	if (st == DH_OK) memcpy(out, B.b + 28, 5 * sizeof(uint32_t));
	return st;
}
static int raw_query_open(mach_port_t conn, mach_port_t bell, uint32_t *h)
{
	memset(&B, 0, sizeof B); B.o.b.msgh_descriptor_count = 1;
	B.o.bell = (mach_msg_port_descriptor_t){ .name = bell, .disposition = MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	B.o.body.xflags = DHA_X_QUERY;
	int32_t st = rpc(conn, DHA_OPEN, sizeof(dha_open), 1); *h = B.orep.body.handle;
	return st;
}
static void *ask_dev(void *a) { dh_audio_device_info *o = a; memset(o, 0xAA, sizeof *o); o->flags = (uint32_t)dh_audio_get_device(CONN, o) | 0x80000000u; return 0; }
static void t_devquery(void)
{
	mach_port_t cp, conn = raw_conn(DH_TEST, &cp), bell = newport(), rp1 = recv_right(), rp2 = recv_right(); uint32_t qh = 0;
	// the first question, on a cold cache: the reply is held while the start queue asks CoreAudio, and another client is answered meanwhile; a second one is refused
	expect("a query channel opens (no memory, no entries)", raw_query_open(conn, bell, &qh), DH_OK);
	// a channel that is closed while its question is held (the fill of this one is made slow by the hook): its reply is DH_E_DISCONNECTED, and the channel is not freed
	// before the start queue has left it. The cache stays cold for the case below, whose first question waits behind this slow fill.
	uint32_t qh3 = 0; mach_port_t bell3 = newport(), rp3 = recv_right(); int32_t sop = raw_query_open(conn, bell3, &qh3);
	dha_device k; memset(&k, 0, sizeof k); k.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE); k.h.msgh_size = sizeof k; k.h.msgh_remote_port = conn; k.h.msgh_local_port = rp3;
	k.h.msgh_id = DHA_DEVICE; k.body.handle = qh3; k.body.hook = 2; k.body.flags = 400;
	int ss = mach_msg(&k.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof k, 0, 0, 20000, 0); pause_ms(100);
	int done0 = stat1("adone"); int32_t dr = raw_destroy(conn, qh3); pause_ms(100); int done_mid = stat1("adone");
	dha_device m; memset(&m, 0, sizeof m); m.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE); m.h.msgh_size = sizeof m; m.h.msgh_remote_port = conn; m.h.msgh_local_port = rp1; m.h.msgh_id = DHA_DEVICE; m.body.handle = qh;
	long t0 = now_ms(); dha_device m2 = m; m2.h.msgh_local_port = rp2;
	int s1 = mach_msg(&m.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof m, 0, 0, 20000, 0), s2 = mach_msg(&m2.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof m2, 0, 0, 20000, 0);
	long t1 = now_ms(); int pg = dh_conn_check(CONN, 1); long ping_ms = now_ms() - t1;
	struct { dha_device_rep r; uint8_t pad[128]; } a, b; memset(&a, 0, sizeof a); memset(&b, 0, sizeof b);
	int g2 = mach_msg(&b.r.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof b, rp2, 3000, 0), g1 = mach_msg(&a.r.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof a, rp1, 5000, 0);
	printf("#   first question on a cold cache: %ld ms; a ping meanwhile: %ld ms (sends %d %d, ping %d, recv %d %d, st %d %d, flags %u)\n", now_ms() - t0, ping_ms, s1, s2, pg, g2, g1, b.r.body.status, a.r.body.status, a.r.body.flags);
	expect("  a first question is held, a second at the same time is refused (DH_E_TIMEOUT: one held per channel), and another client's ping is answered at once", s1 == 0 && s2 == 0 && pg == 0 && ping_ms < 50 && g2 == 0 && b.r.body.status == DH_E_TIMEOUT && g1 == 0 && a.r.body.status == DH_OK, 1);
	expect("  the answer: a device, its rate, period and latency, generation 1", a.r.body.flags == DH_AUDIO_DEVICE_PRESENT && a.r.body.rate_hz >= 8000 && a.r.body.period_frames > 0 && a.r.body.generation == 1, 1);
	{ struct { dha_device_rep r; uint8_t pad[128]; } q3; memset(&q3, 0, sizeof q3); int g3 = mach_msg(&q3.r.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof q3, rp3, 5000, 0);
	  expect("a query channel closed while its question is held: the reply says DH_E_DISCONNECTED, and the channel is freed only after the start queue left it", sop == DH_OK && ss == 0 && dr == DH_OK && g3 == 0 && q3.r.body.status == DH_E_DISCONNECTED && done_mid == done0 && wait_stat("adone", done0 + 1) == done0 + 1, 1);
	  freeport(bell3); freeport(rp3); }
	// the library: one query channel per connection, found again, and the same generation while nothing changes
	dh_audio_device_info di, dj; int32_t r1 = dh_audio_get_device(CONN, &di); t1 = now_ms(); int32_t r2 = dh_audio_get_device(CONN, &dj); long warm = now_ms() - t1;
	expect("  dh_audio_get_device: the same values, the same generation, and answered from the cache (under 20 ms)", r1 == DH_OK && r2 == DH_OK && !memcmp(&di, &dj, sizeof di) && di.flags == DH_AUDIO_DEVICE_PRESENT && di.rate_hz == a.r.body.rate_hz && di.generation == 1 && warm < 20, 1);
	int chans_now = stat1("chans"), creates = stat1("acreates");
	expect("  the library made one query channel (with the raw one: two channels), and no device was opened by the questions", chans_now == 2 && creates == 0, 1);
	// two threads that ask first together on a new connection make one channel
	mach_port_t cp2; uint32_t v, md; uint32_t conn_a = 0; dh_audio_device_info o1, o2; pthread_t t1h, t2h; (void)cp2;
	dh_connect(DH_API_VERSION, DH_TEST, &conn_a, &v, &md);
	{ uint32_t saved = CONN; CONN = conn_a; pthread_create(&t1h, 0, ask_dev, &o1); pthread_create(&t2h, 0, ask_dev, &o2); pthread_join(t1h, 0); pthread_join(t2h, 0); CONN = saved; }
	expect("  two threads that ask first together: both answered, one more channel only", o1.flags == (0x80000000u | DH_OK) && o2.flags == (0x80000000u | DH_OK) && stat1("chans") == chans_now + 1, 1);
	dh_disconnect(conn_a);
	expect("  the end of the connection takes its query channel with it", wait_stat("chans", chans_now) == chans_now, 1);
	// 200 questions: the provider's port references move by a few in BOTH directions (seen as 205 -> 202 -> 203 with 7 -> 6 threads, and 207 -> 207 -> 203 with 8 -> 7),
	// which is the one red this case had. Most likely these are CoreAudio's own threads, which come and go and each own ports; that is plausible, not shown (no run
	// matched the ports to the threads). The offscreen case in mode offscreen is exact, with the same 200 questions and a bound of 2, so the movement belongs to the device
	// path. A leak of one port in ten questions would be 20 more and one per question 200, so 8 is the bound; a leak of less than one in 25 questions is not seen by this case.
	for (int i = 0; i < 5; i++) dh_audio_get_device(CONN, &di);
	pause_ms(400); // the listeners and their queue thread settle after the first fill
	stats(); int refs0 = val("arefs"), thr0 = val("athreads");
	int bad = 0; for (int i = 0; i < 200; i++) bad += dh_audio_get_device(CONN, &di) != DH_OK;
	pause_ms(300); stats();
	if (val("arefs") > refs0 + 8) printf("#   refs %d -> %d, threads %d -> %d\n", refs0, val("arefs"), thr0, val("athreads"));
	expect("  200 questions: all answered, no new channel, at most 8 more port references (CoreAudio's threads move them), no more than 2 more threads, and no device opened", bad == 0 && val("chans") == chans_now && val("arefs") <= refs0 + 8 && val("athreads") <= thr0 + 2 && val("acreates") == 0, 1);
	// a query channel that is opened and closed 40 times leaves nothing in the provider (the doorbell of the request is released at open)
	{ stats(); int r0 = val("arefs"), n0 = val("chans"), e0 = val("aentries"); uint32_t hh; int okc = 0;
	  for (int i = 0; i < 40; i++) { mach_port_t b2 = newport(); okc += raw_query_open(conn, b2, &hh) == DH_OK && raw_destroy(conn, hh) == DH_OK; freeport(b2); }
	  pause_ms(200); stats();
	  expect("  40 query channels opened and closed: all ok, no port or channel left in the provider (2 is the allowance for CoreAudio; a leak per channel would be 40)", okc == 40 && val("chans") == n0 && val("arefs") <= r0 + 2 && val("aentries") <= e0 + 2, 1); }
	// changes, as a listener would report them (a test provider takes them from this driver)
	uint32_t g0 = di.generation, o[5];
	expect("  a changed rate is a new generation and shows", raw_dev(conn, qh, 1, 1, DH_AUDIO_DEVICE_PRESENT, 44100, di.period_frames, di.latency_frames, o) == DH_OK && o[1] == 44100 && o[4] == g0 + 1 && dh_audio_get_device(CONN, &dj) == DH_OK && dj.rate_hz == 44100 && dj.generation == g0 + 1, 1);
	expect("  the same values again are no new generation", raw_dev(conn, qh, 1, 1, DH_AUDIO_DEVICE_PRESENT, 44100, di.period_frames, di.latency_frames, o) == DH_OK && o[4] == g0 + 1, 1);
	expect("  another device (period and latency) is a new generation", raw_dev(conn, qh, 1, 1, DH_AUDIO_DEVICE_PRESENT, 44100, 256, 77, o) == DH_OK && o[2] == 256 && o[3] == 77 && o[4] == g0 + 2, 1);
	expect("  another default device with equal values is a new generation (the id is compared too)", raw_dev(conn, qh, 1, 2, DH_AUDIO_DEVICE_PRESENT, 44100, 256, 77, o) == DH_OK && o[4] == g0 + 3 && raw_dev(conn, qh, 1, 2, DH_AUDIO_DEVICE_PRESENT, 44100, 256, 77, o) == DH_OK && o[4] == g0 + 3, 1);
	expect("  no device: DH_OK with flags and values 0, a new generation", raw_dev(conn, qh, 1, 1, 0, 0, 0, 0, o) == DH_OK && !o[0] && !o[1] && !o[2] && !o[3] && o[4] == g0 + 4 && dh_audio_get_device(CONN, &dj) == DH_OK && !dj.flags && !dj.rate_hz, 1);
	// the device listener (not a stand-in): the buffer size of the default device is set in the provider's own process, which CoreAudio reports to the listener; the cache is
	// refilled by it with the real values (the stand-in values above are gone) and the generation goes up. Without the listener for the buffer size the cache stays as it was.
	{ uint32_t p0 = di.flags ? di.period_frames : 0, np = p0 > 256 ? p0 / 2 : p0 * 2; int32_t hs = p0 ? raw_dev(conn, qh, 3, 0, np, 0, 0, 0, o) : DH_E_UNSUPPORTED;
	  if (hs != DH_OK) printf("SKIP  the device listener: no output device or the buffer size is refused (status %d)\n", hs);
	  else {
		int seen = 0; for (int i = 0; i < 60 && !seen; i++) { pause_ms(50); seen = dh_audio_get_device(CONN, &dj) == DH_OK && dj.flags && dj.period_frames == np && dj.latency_frames != 77; }
		expect("  the device listener: a new buffer size set in the provider's process is in the cache within 3 s, with a new generation", seen && dj.generation > g0 + 4, 1);
		raw_dev(conn, qh, 3, 0, p0, 0, 0, 0, o); for (int i = 0; i < 60; i++) { pause_ms(50); if (dh_audio_get_device(CONN, &dj) == DH_OK && dj.period_frames == p0) break; } } }
	expect("  values that make no sense from the cache's owner are still answered as given, and an unknown hook is refused", raw_dev(conn, qh, 4, 0, 0, 0, 0, 0, o) == DH_E_INVAL, 1);
	raw_destroy(conn, qh); hangup(conn, cp); freeport(bell); freeport(rp1); freeport(rp2);
	expect("  the channels are gone at the end", wait_stat("chans", 1) == 1, 1);
}


// Entries go with their connection: a second connection that comes and goes does not cost the first one its channel (the old table of 16 slots evicted it).
static void t_devquery_reconnects(void)
{
	dh_audio_device_info di; uint32_t conn_a = 0, v, md; int bad = 0;
	dh_connect(DH_API_VERSION, DH_TEST, &conn_a, &v, &md);
	int first = dh_audio_get_device(conn_a, &di) == DH_OK; int chans1 = stat1("chans");
	for (int i = 0; i < 45; i++) { uint32_t c = 0; if (dh_connect(DH_API_VERSION, DH_TEST, &c, &v, &md)) { bad++; continue; } bad += dh_audio_get_device(c, &di) != DH_OK; dh_disconnect(c); }
	expect("45 connections that each ask once and leave: all answered", first && bad == 0, 1);
	expect("  the first connection still has its one channel and is answered, and nothing else is left", dh_audio_get_device(conn_a, &di) == DH_OK && wait_stat("chans", chans1) == chans1, 1);
	dh_disconnect(conn_a);
	expect("  it ends with the connection", wait_stat("chans", chans1 - 1) == chans1 - 1, 1);
}

// A sharer that wakes after its question ended and the entry went to ANOTHER connection must not return that connection's answer (the entry's generation names the use).
// The hooks make the order: the asker Q stops before it gives the entry back; a sharer S (this thread) takes note of the question and lets go of the lock; then the hook
// lets Q finish, ends S's connection and asks on new connections until one of them would take the same entry. The entry is not taken while S sleeps on it (the waiters
// are counted): S gets the shared answer of its own question, DH_OK, and none of the new connections has that entry.
extern void (*dha_test_mid_query)(void); extern void (*dha_test_mid_share)(void); extern const void *dha_test_entry_of(uint32_t conn);
static _Atomic int sq_in, sq_go; static uint32_t sq_a, sq_b[80]; static int sq_nb, sq_same; static pthread_t sq_q;
static void sq_mid_query(void) { atomic_store(&sq_in, 1); while (!atomic_load(&sq_go)) usleep(200); }
static void *sq_asker(void *a) { dh_audio_device_info x; (void)a; dh_audio_get_device(sq_a, &x); return 0; }
static void sq_mid_share(void)
{
	uint32_t v, md; dh_audio_device_info x; const void *ea = dha_test_entry_of(sq_a);
	atomic_store(&sq_go, 1); pthread_join(sq_q, 0); // the question is over and announced; the sharer has not looked yet
	dh_disconnect(sq_a); // the entry is free
	for (sq_nb = 0; sq_nb < 80 && !sq_same && ea; sq_nb++) { // the first free entry of the list is taken by each new connection: one of them gets this one
		if (dh_connect(DH_API_VERSION, DH_TEST, &sq_b[sq_nb], &v, &md)) break;
		dh_audio_get_device(sq_b[sq_nb], &x); sq_same = dha_test_entry_of(sq_b[sq_nb]) == ea;
	}
}
static void t_share_reuse(void)
{
	uint32_t v, md; dh_audio_device_info x; int32_t r = DH_E_INVAL;
	if (!dh_connect(DH_API_VERSION, DH_TEST, &sq_a, &v, &md)) {
		atomic_store(&sq_in, 0); atomic_store(&sq_go, 0); sq_same = 0; sq_nb = 0;
		dha_test_mid_query = sq_mid_query; pthread_create(&sq_q, 0, sq_asker, 0);
		while (!atomic_load(&sq_in)) usleep(200);
		dha_test_mid_share = sq_mid_share; r = dh_audio_get_device(sq_a, &x); dha_test_mid_share = 0;
		for (int i = 0; i < sq_nb; i++) dh_disconnect(sq_b[i]);
	}
	expect("a sharer whose connection ended while it slept keeps its entry: it gets the shared answer (DH_OK), and no new connection takes the entry meanwhile", r == DH_OK && !sq_same, 1);
}

// A fork while a question is on its way: the child has the parent's query entry, which names rights that are not its own, and the entry lock may be held by a thread that is not there.
// The hook the client registered (qreset) frees every entry in the child at its first call; the parent's entry is still there and its question is answered.
static int qf_fd[2]; static int qf_pid;
static void qf_mid_query(void)
{
	if (pipe(qf_fd)) return;
	qf_pid = fork();
	if (!qf_pid) {
		signal(SIGALRM, SIG_DFL); alarm(10); close(qf_fd[0]);
		dh_conn_check(CONN, 1); // the child's first call: the tables are reset and the hooks run
		char r = dha_test_entry_of(CONN) == NULL ? '1' : '0'; (void)!write(qf_fd[1], &r, 1); _exit(0);
	}
	close(qf_fd[1]);
}
static void t_qfork(void)
{
	uint32_t v, md, c; dh_audio_device_info x; int32_t r = DH_E_INVAL; char res = '0';
	if (!dh_connect(DH_API_VERSION, DH_TEST, &c, &v, &md)) {
		qf_pid = 0; dha_test_mid_query = qf_mid_query; r = dh_audio_get_device(c, &x); dha_test_mid_query = 0;
		if (qf_pid > 0) { int st = 0; (void)!read(qf_fd[0], &res, 1); close(qf_fd[0]); waitpid(qf_pid, &st, 0); }
		int same = dha_test_entry_of(c) != NULL;
		dh_disconnect(c);
		expect("  the parent's entry is still there after the fork and its question was answered", r == DH_OK && same, 1);
	}
	expect("a fork while a question is on its way: in the child the parent's query entry is free (no hang, no shared rights)", res, '1');
}

// 36 threads ask at the same moment on a cold cache of a new connection: one channel, every one answered, the same answer.
static _Atomic int thr_go; static dh_audio_device_info thr_res[36]; static int32_t thr_rc[36];
static void *ask_thr(void *a) { int i = (int)(uintptr_t)a; while (!atomic_load(&thr_go)) usleep(100); thr_rc[i] = dh_audio_get_device(CONN, &thr_res[i]); return 0; }
static void t_devthreads(void)
{
	pthread_t th[36]; int base = stat1("chans");
	for (int i = 0; i < 36; i++) pthread_create(&th[i], 0, ask_thr, (void *)(uintptr_t)i);
	pause_ms(50); atomic_store(&thr_go, 1); for (int i = 0; i < 36; i++) pthread_join(th[i], 0);
	int ok = 1; for (int i = 0; i < 36; i++) ok &= thr_rc[i] == DH_OK && !memcmp(&thr_res[i], &thr_res[0], sizeof thr_res[0]);
	expect("36 threads ask at the same time on a cold cache: every one is answered, with the same answer", ok, 1);
	expect("  and the connection has exactly one query channel", stat1("chans") - base, 1);
	expect("  no device was opened by the questions, and no held reply is left", stat1("acreates") == 0 && wait_stat("astarts", 0) == 0, 1);
}

// Offscreen: always a device, 48000 Hz, period 480, latency 0, generation 0.
static void t_devquery_offscreen(void)
{
	dh_audio_device_info di; int32_t r = dh_audio_get_device(CONN, &di);
	expect("dh_audio_get_device, offscreen: present, 48000 Hz, period 480, latency 0", r == DH_OK && di.flags == DH_AUDIO_DEVICE_PRESENT && di.rate_hz == 48000 && di.period_frames == 480 && !di.latency_frames, 1);
	expect("  a null out is DH_E_INVAL", dh_audio_get_device(CONN, NULL), DH_E_INVAL);
}

static void t_kill(void)
{
	uint32_t h, w = 0, v, md; dh_audio_desc d; static uint8_t z[256 * 4]; struct wt t = { 0, 1000, DH_WAIT_FOREVER }; pthread_t th;
	open_a(2, DH_AFMT_S16LE, 256, &h, &d); t.h = h; wr(h, z, 256, 4, 0, &w);
	pthread_create(&th, 0, writer, &t); pause_ms(200);
	long t0 = now_ms(); kill(prov, SIGKILL); int st; waitpid(prov, &st, 0); prov = 0; pthread_join(th, 0);
	printf("#   dead provider noticed after %ld ms (offscreen)\n", now_ms() - t0);
	expect("the provider killed during a blocked write: DH_E_PROVIDER_GONE within 400 ms", t.r == DH_E_PROVIDER_GONE && now_ms() - t0 < 400, 1);
	expect("  the frames written so far are reported", t.w, 0);
	int32_t k1 = wr(h, z, 1, 4, 0, &w), k2 = dh_audio_clock(CONN, h, &(dh_audio_clock_t){ 0 }), k3 = open_a(2, 1, 256, &h, &d);
	expect("a write, a clock read and an open on a dead provider: DH_E_PROVIDER_GONE", k1 == DH_E_PROVIDER_GONE && k2 == DH_E_PROVIDER_GONE && k3 == DH_E_PROVIDER_GONE, 1);
	int32_t cr = dh_audio_close(CONN, t.h);
	expect("close of a channel of a dead provider frees it", cr == DH_OK || cr == DH_E_PROVIDER_GONE, 1);
	(void)v; (void)md;
}

// A writer that plays on a muted device sink until a write fails: r is that error, ms the time it ended at.
struct dw { uint32_t h; _Atomic int r; _Atomic long end, frames; };
static int32_t dw_last;
static void *devwriter2(void *a) { struct dw *t = a; static float z[1024 * 2]; uint32_t w; int32_t r; while ((r = dh_audio_write(CONN, t->h, z, sizeof z, 2000000, &w)) == DH_OK) t->frames += w; dw_last = r; t->r = 1; t->end = now_ms(); return 0; }
static void t_devkill(void)
{
	uint32_t h; dh_audio_desc d = { 2, DH_AFMT_F32LE, 0, 50000, 4096 }; struct dw t = { 0 }; pthread_t th;
	int32_t r = dh_audio_open_ex(CONN, &d, DHA_X_SILENT_DEVICE, &h);
	if (r == DH_E_PROVIDER) { printf("SKIP the device kill: no output device\n"); return; }
	expect("  the muted device sink opens", r, DH_OK);
	t.h = h; pthread_create(&th, 0, devwriter2, &t); pause_ms(400);
	expect("  the device plays before the kill", t.frames > 4000 && !t.r, 1);
	long t0 = now_ms(); kill(prov, SIGKILL); int st; waitpid(prov, &st, 0); prov = 0; pthread_join(th, 0);
	printf("#   dead provider noticed after %ld ms (device)\n", t.end - t0);
	expect("  the provider killed while a device plays: the writer gets DH_E_PROVIDER_GONE within 400 ms", dw_last == DH_E_PROVIDER_GONE && t.end - t0 < 400, 1);
	int32_t cr = dh_audio_close(CONN, h);
	expect("  close of a device channel of a dead provider frees it", cr == DH_OK || cr == DH_E_PROVIDER_GONE, 1);
}

// The very first device open of a provider does not know the device's period: a small ring is refused by the start (with the size it needs) and the library opens again.
static void t_first_small(void)
{
	uint32_t h = 0, w = 0; dh_audio_desc d = { 2, DH_AFMT_S16LE, 0, 0, 256 }; static uint8_t z[100 * 4];
	int32_t r = dh_audio_open_ex(CONN, &d, DHA_X_SILENT_DEVICE, &h);
	if (r == DH_E_PROVIDER) { // no device, or the library could not open again: a plain open tells which
		uint32_t h2 = 0; dh_audio_desc d2 = { 2, DH_AFMT_S16LE, 0, 0, 4096 }; int32_t r2 = dh_audio_open_ex(CONN, &d2, DHA_X_SILENT_DEVICE, &h2);
		if (r2 == DH_OK) dh_audio_close(CONN, h2);
		if (r2 == DH_E_PROVIDER) { printf("SKIP the first small open: no output device\n"); return; }
	}
	expect("the first device open of a provider, ring 256: the start says what ring it needs, the library opens again, and the channel works", r == DH_OK && d.ring_frames >= 512 && dh_audio_write(CONN, h, z, sizeof z, 0, &w) == 0 && w == 100, 1);
	if (r == DH_OK) dh_audio_close(CONN, h);
	wait_stat("chans", 0);
}

static void t_device(void)
{
	uint32_t h; dh_audio_desc d = { 2, DH_AFMT_F32LE, 0, 50000, 4096 }; static float z[480 * 2];
	{ uint32_t hw; dh_audio_desc dw = d; long t0 = now_ms(); int32_t wr_ = dh_audio_open_ex(CONN, &dw, DHA_X_SILENT_DEVICE, &hw); printf("#   first open on the device: %ld ms\n", now_ms() - t0);
		if (wr_ == DH_OK) { pause_ms(300); dh_audio_close(CONN, hw); }
		for (int i = 0; i < 5 && wr_ == DH_OK; i++) { dw = d; t0 = now_ms(); { int32_t o_ = dh_audio_open_ex(CONN, &dw, DHA_X_SILENT_DEVICE, &hw); if (o_) { printf("#   open %d failed: %d\n", i, o_); break; } } printf("#   open on the device: %ld ms\n", now_ms() - t0); t0 = now_ms(); dh_audio_close(CONN, hw); printf("#   close: %ld ms\n", now_ms() - t0); pause_ms(200); } }
	wait_stat("chans", 0); pause_ms(500); rebase(); // CoreAudio makes its own ports and threads at the first open, and keeps them
	int32_t r = dh_audio_open_ex(CONN, &d, DHA_X_SILENT_DEVICE, &h);
	if (r == DH_E_PROVIDER) { printf("SKIP the device run: no output device (status %d)\n", r); return; }
	expect("the muted device sink opens", r, DH_OK);
	expect("  the device's rate and period", d.rate_hz >= 8000 && d.period_frames > 0, 1);
	for (int i = 0; i < 480 * 2; i++) z[i] = 0.9f * sinf(i * 0.05f); // loud content, played as digital silence
	uint32_t w = 0, tot = 0; long end = now_ms() + 1000; dh_audio_clock_t c0, c1;
	dh_audio_clock(CONN, h, &c0);
	while (now_ms() < end) { dh_audio_write(CONN, h, z, sizeof z, 100000, &w); tot += w; }
	pause_ms(200); dh_audio_clock(CONN, h, &c1);
	expect("  1 s of frames written, the device consumed them (the clock moves)", c1.consumed_lo > c0.consumed_lo && c1.frames_lo > 0 && tot > 20000, 1);
	expect("  clock: ticks are host time", c1.timebase_denom != 0 && dh_u64(c1.ticks_lo, c1.ticks_hi) > 0, 1);
	expect("  read_offscreen on a device channel is DH_E_UNSUPPORTED", dh_audio_read_offscreen(CONN, h, z, 64, &w), DH_E_UNSUPPORTED);
	expect("  closes", dh_audio_close(CONN, h), DH_OK);
	{ uint32_t hc; dh_audio_desc dc = d; struct dw t = { 0 }; pthread_t th; dh_audio_open_ex(CONN, &dc, DHA_X_SILENT_DEVICE, &hc); t.h = hc; pthread_create(&th, 0, devwriter2, &t); pause_ms(300);
		long t0 = now_ms(); int32_t cr = dh_audio_close(CONN, hc); pthread_join(th, 0);
		expect("  close while the device plays: DH_OK, the writer gets DH_E_HANDLE at once", cr == DH_OK && dw_last == DH_E_HANDLE && t.end - t0 < 500 && t.frames > 2000, 1); }
	{ // growth: the provider's ports, entries, threads and memory do not grow per round (a baseline after the first open would hide a slow leak)
		int refs5 = 0, ent5 = 0, thr5 = 0, virt5 = 0, ok = 1; static float zg[480 * 2];
		for (int i = 0; i < 35; i++) {
			uint32_t hg, wg = 0; dh_audio_desc dg = d;
			if (dh_audio_open_ex(CONN, &dg, DHA_X_SILENT_DEVICE, &hg)) { ok = 0; break; }
			long e = now_ms() + 50; while (now_ms() < e) dh_audio_write(CONN, hg, zg, sizeof zg, 100000, &wg);
			if (dh_audio_close(CONN, hg)) ok = 0;
			wait_stat("chans", 0);
			if (i == 4) { pause_ms(300); stats(); refs5 = val("arefs"); ent5 = val("aentries"); thr5 = val("athreads"); virt5 = val("avirt"); }
		}
		pause_ms(300); stats();
		printf("#   growth over 30 rounds: refs %d -> %d, entries %d -> %d, threads %d -> %d, virt %d -> %d\n", refs5, val("arefs"), ent5, val("aentries"), thr5, val("athreads"), virt5, val("avirt"));
		expect("  30 rounds of open, play 50 ms, close: no growth of ports (8 is CoreAudio's own wobble, a leak per round is 30), entries, threads or memory", ok && val("arefs") <= refs5 + 8 && val("aentries") <= ent5 && val("athreads") <= thr5 + 2 && val("avirt") <= virt5 + 64, 1); }
	for (int mi = 0; mi < 2; mi++) { // a guest changes the cache mode of its ring while the muted device plays (SIGBUS / SIGILL in a provider that copies or adds there)
		uint32_t hc, wc = 0; dh_audio_desc dc = d; dh_audio_clock_t c0, c1; static float zc[480 * 2];
		int32_t oc = dh_audio_open_ex(CONN, &dc, DHA_X_SILENT_DEVICE, &hc); long e = now_ms() + 100;
		while (now_ms() < e) dh_audio_write(CONN, hc, zc, sizeof zc, 100000, &wc);
		int hk = hostile_change(hc, mi ? 4 : 2); dh_audio_clock(CONN, hc, &c0); e = now_ms() + 300;
		while (now_ms() < e) dh_audio_write(CONN, hc, zc, sizeof zc, 100000, &wc);
		int32_t rc = dh_audio_clock(CONN, hc, &c1);
		char n[140]; snprintf(n, sizeof n, "  a guest changes the cache mode of its ring (mode %d) while the device plays: it plays on and the provider serves another client", mi ? 4 : 2);
		expect(n, oc == 0 && hk == 0 && rc == 0 && c1.consumed_lo > c0.consumed_lo && dh_conn_check(CONN, 1) == 0, 1);
		dh_audio_close(CONN, hc);
	}
	// a doorbell that is never drained: its queue is full, the provider's worker must not stall
	mach_port_t bell = newport(), cp, conn = raw_conn(DH_TEST, &cp); struct rawch c; dh_audio_desc rd_ = { 2, DH_AFMT_S16LE, 0, 0, 4096 };
	for (int i = 0; i < 20; i++) dh_bell_ring(bell);
	expect("  a client that never drains its doorbell: open", raw_open(conn, bell, rd_, DHA_X_SILENT_DEVICE, &c), DH_OK);
	{ mach_port_t srp = recv_right(); int32_t sst = -1; uint32_t sx[3]; int pend = B.orep.body.pending; start_send(conn, c.h, srp); expect("  its start is answered", pend == 1 && start_recv(srp, 5000, &sst, sx) == 0 && sst == DH_OK, 1); freeport(srp); }
	volatile uint32_t *head = (volatile uint32_t *)(c.rw + DHA_HEAD_OFF); const volatile uint32_t *frames = (const volatile uint32_t *)(c.ro + DHA_CLOCK_OFF + 16);
	for (int i = 0; i < 20; i++) { *head += 400; pause_ms(50); }
	expect("  the provider plays on (the clock moves) and closes it", *frames > 5000 && raw_destroy(conn, c.h) == DH_OK, 1);
	raw_drop(&c); hangup(conn, cp); freeport(bell);
	expect("  back to the baseline", back(1), 0);
}

int main(int argc, char **argv)
{
	if (argc == 4 && !strcmp(argv[1], "--kid")) return kid_main(argv[2], argv[3]);
	if (argc < 4) return 2;
	const char *mode = argv[3]; self_path = argv[0]; logpath = argv[2];
	int sigs[] = { SIGALRM, SIGTERM, SIGINT, SIGHUP, SIGABRT, SIGSEGV, SIGBUS, SIGPIPE }; for (unsigned i = 0; i < sizeof sigs / sizeof *sigs; i++) signal(sigs[i], on_kill);
	int fd = open(logpath, O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0644); dup2(fd, 2); close(fd); setvbuf(stdout, 0, _IONBF, 0);
	int off = !strcmp(mode, "offscreen");
	const char *name = off ? "org.darlinghq.host" : "org.darlinghq.host.test";
	if (machsrv_init(&S) || machsrv_declare(&S, name) == MACH_PORT_NULL) return 2;
	char *plain[] = { argv[1], "--test", NULL }, *mem[] = { argv[1], "--test", "--test-conn-mem-cap", "200000", NULL }, *offs[] = { argv[1], "--offscreen", NULL };
	// As dh-run does (dh_test_spawn.h): the Mac's own bootstrap port, which CoreAudio needs, machsrv's port only as the registered triple.
	// DHA_CAP_DIR is the run folder of audio_channel.sh: the capture files stay there, nothing is left in TMPDIR
	if (!strcmp(mode, "clocked")) { snprintf(cap_base, sizeof cap_base, "%s/dhcap-%d", getenv("DHA_CAP_DIR") ? getenv("DHA_CAP_DIR") : getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp", (int)getpid()); setenv("DH_AUDIO_CAPTURE", cap_base, 1); setenv("DH_AUDIO_CAPTURE_FRAMES", "24000", 1); }
	int sp = dh_test_spawn_provider(&S, !strcmp(mode, "mem") ? mem : off ? offs : plain, &prov);
	if (sp || prov <= 0) { prov = 0; return 3; }
	for (int i = 0; i < 1100 && S.table[0].kind != MS_CHECKED_IN; i++) machsrv_step(&S, 10);
	svc = S.table[0].port;
	uint32_t pv = 0; { // the provider's pidversion, from the audit trailer of a ping reply
		mach_port_t rp = recv_right(); memset(&B, 0, sizeof B);
		B.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE); B.h.msgh_size = 24; B.h.msgh_remote_port = svc; B.h.msgh_local_port = rp; B.h.msgh_id = DH_MSG_PING;
		if (!mach_msg(&B.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, 24, 0, 0, 20000, 0) && !mach_msg(&B.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT), 0, sizeof B, rp, 20000, 0))
			pv = ((const mach_msg_audit_trailer_t *)(B.b + B.h.msgh_size))->msgh_audit.val[7];
		drop_recv(rp); }
	expect("the test provider is up", pv != 0 && stats(), 1);
	if (!pv) on_kill(0);
	char e[16]; snprintf(e, sizeof e, "%u", pv); setenv("DH_PROVIDER_PIDVERSION", e, 1);
	resolve(name, off ? NULL : "test");
	int dev = !strcmp(mode, "device") || !strcmp(mode, "devkill") || !strcmp(mode, "start") || !strcmp(mode, "devquery") || !strcmp(mode, "devthreads");
	if (dev) { memset(&B, 0, sizeof B); *(uint32_t *)(B.b + 24) = (uint32_t)getpid(); raw(svc, DH_MSG_TEST_DRIVER, sizeof(dh_msg_test_driver), 0, 0); pause_ms(200); } // the launcher names this process the driver
	pthread_t pt; pthread_create(&pt, 0, pump, 0);
	if (!strcmp(mode, "startdie") && !spawn_kid("startdie", "")) { memset(&B, 0, sizeof B); *(uint32_t *)(B.b + 24) = (uint32_t)kid; raw(svc, DH_MSG_TEST_DRIVER, sizeof(dh_msg_test_driver), 0, 0); pause_ms(200); }
	uint32_t v, md;
	int r = dh_host_resolve() || dh_connect(DH_API_VERSION, off ? DH_OFFSCREEN : dev ? DH_TEST : 0, &CONN, &v, &md);
	expect("resolve and connect", r, 0);
	if (!strcmp(mode, "main")) {
		warm(); rebase(); t_tone(); t_formats(); t_ring(); t_deadline(); t_clock(); t_offscreen_reads(); t_desc(); t_close_during_write(); t_kid_killed(); t_limits(); t_hostile(); t_bell_kobject(); t_cache_mode(); t_rounds(ROUNDS); t_devquery_offscreen();
	} else if (!strcmp(mode, "mem")) t_mem();
	else if (!strcmp(mode, "device")) { t_first_small(); t_device(); t_small_rings(0); t_drain(); }
	else if (!strcmp(mode, "offscreen")) {
		uint32_t h; dh_audio_desc d = { 2, 1, 0, 0, 256 };
		expect("an --offscreen provider: a channel opens, offscreen", dh_audio_open(CONN, &d, &h) | (d.rate_hz != 48000), 0);
		expect("  the silent device is refused (not a --test provider)", dh_audio_open_ex(CONN, &d, DHA_X_SILENT_DEVICE, &(uint32_t){ 0 }), DH_E_INVAL);
		expect("  the fast mode is refused without its name (DHA_X_FAST on a provider that is not --test): DH_E_INVAL", dh_audio_open_ex(CONN, &d, DHA_X_FAST, &(uint32_t){ 0 }), DH_E_INVAL);
		{ float o[8]; uint32_t got = 0; expect("  an offscreen channel is clocked by default: dha_read is DH_E_UNSUPPORTED", dh_audio_read_offscreen(CONN, h, o, sizeof o, &got), DH_E_UNSUPPORTED); }
		dh_audio_close(CONN, h);
		{ dh_audio_device_info di; for (int i = 0; i < 5; i++) dh_audio_get_device(CONN, &di); pause_ms(200); stats(); int refs0 = val("arefs"), recv0 = val("arecv"), ent0 = val("aentries"), thr0 = val("athreads"), bad = 0;
		  for (int i = 0; i < 200; i++) bad += dh_audio_get_device(CONN, &di) != DH_OK; pause_ms(200); stats();
		  expect("  200 questions offscreen: all answered, and the provider's references are exact (at most 2 more, no more receive rights, entries and threads)", bad == 0 && val("arefs") <= refs0 + 2 && val("arecv") <= recv0 && val("aentries") <= ent0 && val("athreads") <= thr0, 1); }
	} else if (!strcmp(mode, "devkill")) t_devkill();
	else if (!strcmp(mode, "clocked")) t_clocked();
	else if (!strcmp(mode, "seqlock")) { t_seqlock(); t_dead_stream(); t_close_hang(); }
	else if (!strcmp(mode, "devquery")) t_devquery();
	else if (!strcmp(mode, "devthreads")) { t_devthreads(); t_devquery_reconnects(); t_share_reuse(); t_qfork(); }
	else if (!strcmp(mode, "ringhostile")) t_ring_hostile();
	else if (!strcmp(mode, "start")) { t_start(); t_small_rings(1); t_startcap(); }
	else if (!strcmp(mode, "startdie")) t_startdie();
	else if (!strcmp(mode, "kill")) t_kill();
	stop = 1; pthread_join(pt, 0);
	if (strcmp(mode, "kill") && strcmp(mode, "devkill") && prov > 0) { int st = 0, alive = waitpid(prov, &st, WNOHANG) == 0; if (alive) { kill(prov, SIGKILL); waitpid(prov, &st, 0); } prov = 0; expect("the provider lived through everything", alive, 1); }
	printf("CASES %d fails=%d\n", ncases, fails);
	return fails != 0;
}
