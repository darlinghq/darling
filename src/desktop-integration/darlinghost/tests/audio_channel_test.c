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
#include <spawn.h>
#include "dh_regport.h"
#include <fcntl.h>
#include <mach/mach_vm.h>
#include <math.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define T mach_task_self()
#ifdef __x86_64__
#define WOBBLE 6 // Rosetta frees the ports of dead threads late (known-issues.md)
#else
#define WOBBLE 0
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
		      (abs(val("arefs") - b_refs) > 2 + WOBBLE) + (abs(val("arecv") - b_recv) > 1) + (val("aentries") > b_ent) + (val("athreads") > b_thr + 3) + (val("avirt") > b_virt + 4);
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
static int32_t open_a(uint32_t ch, uint32_t fmt, uint32_t ring, uint32_t *h, dh_audio_desc *d) { *d = (dh_audio_desc){ .channels = ch, .format = fmt, .ring_frames = ring }; return dh_audio_open(CONN, d, h); }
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
static int kid_main(const char *what, const char *arg)
{
	uint32_t v, md, h; dh_audio_desc d = { 2, DH_AFMT_S16LE, 0, 0, 4096 };
	resolve("org.darlinghq.host.test", "test");
	if (dh_host_resolve() || dh_connect(DH_API_VERSION, 0, &CONN, &v, &md)) return 5;
	if (dh_audio_open(CONN, &d, &h)) return 6;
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
	open_a(2, DH_AFMT_S16LE, 65536, &h, &d); tone(DH_AFMT_S16LE, 2, 0, 30000, z);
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
	if (dh_regport_triple(S.service)) return 3; // the provider checks in on the registered port (dh_regport.h)
	// As dh-run does: the provider keeps this process's own (the Mac's) bootstrap port, which CoreAudio needs, and a clean environment.
	char *penv[] = { "PATH=/usr/bin:/bin", NULL };
	int sp = posix_spawn(&prov, argv[1], NULL, NULL, !strcmp(mode, "mem") ? mem : off ? offs : plain, penv);
	dh_regport_clear();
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
	pthread_t pt; pthread_create(&pt, 0, pump, 0);
	uint32_t v, md;
	int r = dh_host_resolve() || dh_connect(DH_API_VERSION, off ? DH_OFFSCREEN : 0, &CONN, &v, &md);
	expect("resolve and connect", r, 0);
	if (!strcmp(mode, "main")) {
		rebase(); t_tone(); t_formats(); t_ring(); t_clock(); t_offscreen_reads();
		expect("provider: back to the baseline", back(1), 0);
	}
	stop = 1; pthread_join(pt, 0);
	if (strcmp(mode, "kill") && prov > 0) { int st = 0, alive = waitpid(prov, &st, WNOHANG) == 0; if (alive) { kill(prov, SIGKILL); waitpid(prov, &st, 0); } prov = 0; expect("the provider lived through everything", alive, 1); }
	printf("CASES %d fails=%d\n", ncases, fails);
	return fails != 0;
}
