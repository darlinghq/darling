// SPDX-License-Identifier: GPL-3.0-only
// dmac-bridge: host side of the dmfb protocol, public AppKit/QuartzCore/CoreGraphics/ImageIO API only.
// The guest is untrusted: every frame is re-validated (dmfb.h) before any pixel is read.
#import <AppKit/AppKit.h>
#import <ImageIO/ImageIO.h>
#import <QuartzCore/QuartzCore.h>
#include <fcntl.h>
#include <setjmp.h>
#include <signal.h>
#include <spawn.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "dmfb.h"
#include "dmfb_host_input.h"

extern char **environ;

typedef struct {
	dmfb_header *h;
	dmfb_cfg cfg;
	uint8_t *buf; /* private tight copy of the current frame, width*4 per row */
	uint32_t w, h_px;
	uint64_t seen, last_ok;
	int broken, fd, ring_dead;
	dmfb_ring_tx tx;
	dev_t dev;
	ino_t ino;
	unsigned accepted, rejected;
} bridge_t;

static void reject(bridge_t *b, const char *why) {
	b->rejected++;
	if (b->rejected <= 8 || b->rejected % 100 == 0) fprintf(stderr, "REJECT: %s\n", why);
	__atomic_store_n(&b->h->rejects, b->rejected, __ATOMIC_RELEASE);
}

// Polls the guest's sequence counter; returns 1 when a new frame was accepted and copied into b->buf.
static int consume(bridge_t *b) {
	dmfb_header *h = b->h;
	uint64_t seq = __atomic_load_n(&h->seq_ready, __ATOMIC_ACQUIRE);
	dmfb_snap s;
	const char *why;
	if (seq == b->seen) return 0;
	b->seen = seq;
	if (seq < b->last_ok) {
		char msg[96];
		snprintf(msg, sizeof msg, "sequence went backwards: %llu after %llu", seq, b->last_ok);
		reject(b, msg);
		return 0;
	}
	if (!dmfb_check(h, &b->cfg, &s, &why)) {
		reject(b, why);
		return 0;
	}
	const uint8_t *fb = (const uint8_t *)h + b->cfg.fb_offset;
	if (s.dirty_count == 0 || s.width != b->w || s.height != b->h_px) {
		for (uint32_t y = 0; y < s.height; y++) memcpy(b->buf + (size_t)y * s.width * 4, fb + (size_t)y * s.stride, (size_t)s.width * 4);
	} else {
		for (uint32_t i = 0; i < s.dirty_count; i++)
			for (uint32_t y = s.dirty[i].y; y < s.dirty[i].y + s.dirty[i].h; y++)
				memcpy(b->buf + ((size_t)y * s.width + s.dirty[i].x) * 4, fb + (size_t)y * s.stride + (size_t)s.dirty[i].x * 4,
				       (size_t)s.dirty[i].w * 4);
	}
	b->w = s.width;
	b->h_px = s.height;
	b->last_ok = seq;
	b->accepted++;
	__atomic_store_n(&h->seq_ack, seq, __ATOMIC_RELEASE);
	return 1;
}

static sigjmp_buf guard_jb;
static volatile sig_atomic_t guarded;
static uintptr_t map_lo, map_hi;
// Only a fault inside our own mapping is recoverable; any other SIGBUS gets the default action and kills us.
static void on_fault(int sig, siginfo_t *si, void *ctx) {
	(void)ctx;
	if (guarded && (uintptr_t)si->si_addr >= map_lo && (uintptr_t)si->si_addr < map_hi) siglongjmp(guard_jb, 1);
	signal(sig, SIG_DFL);
}

// A guest that truncates the shm file makes mapping reads raise SIGBUS: treat that as a rejection and stop polling.
static int guarded_run(bridge_t *b, int (*fn)(bridge_t *, void *), void *arg) {
	int r;
	if (b->broken) return 0;
	guarded = 1;
	if (sigsetjmp(guard_jb, 1) != 0) {
		guarded = 0;
		b->broken = 1;
		b->rejected++;
		fprintf(stderr, "REJECT: shared memory truncated by the guest (SIGBUS)\n");
		return 0;
	}
	r = fn(b, arg);
	guarded = 0;
	return r;
}

static int consume_fn(bridge_t *b, void *arg) { (void)arg; return consume(b); }
static int consume_safe(bridge_t *b) { return guarded_run(b, consume_fn, NULL); }

static uint64_t now_ns(void) {
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}

// Input side. The guest's tail is validated before every push; an invalid tail stops delivery for good.
static int push_fn(bridge_t *b, void *arg) {
	dmfb_event *e = arg;
	e->time_ns = now_ns();
	int r = dmfb_ring_push(b->h, &b->tx, e);
	if (r < 0) {
		b->ring_dead = 1;
		reject(b, "ring tail invalid");
	}
	return r;
}
static int push_event(bridge_t *b, dmfb_event *e) { return b->ring_dead ? 0 : guarded_run(b, push_fn, e); }

// 1 when the guest has read every pushed event, 0 while events are unread, -1 when its tail is impossible.
static int tail_fn(bridge_t *b, void *arg) {
	(void)arg;
	uint32_t gap = b->tx.head - __atomic_load_n(&b->h->ring_tail, __ATOMIC_ACQUIRE);
	return gap == 0 ? 1 : gap <= DMFB_RING_CAPACITY ? 0 : -1;
}

// A copy per frame (not a direct provider over the mapping): the guest can keep writing while we render.
static CGImageRef make_image(const bridge_t *b, CGColorSpaceRef cs) {
	CFDataRef d = CFDataCreate(NULL, b->buf, (CFIndex)b->w * b->h_px * 4);
	CGDataProviderRef p = CGDataProviderCreateWithCFData(d);
	CGImageRef img = CGImageCreate(b->w, b->h_px, 8, 32, (size_t)b->w * 4, cs, kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst, p, NULL, false,
				       kCGRenderingIntentDefault);
	CGDataProviderRelease(p);
	CFRelease(d);
	return img;
}

// Offscreen: the same layer contents the window view uses, drawn into a bitmap context; no window is created.
static int render_png(const bridge_t *b, const char *path) {
	CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	CGImageRef img = make_image(b, cs);
	CALayer *layer = [CALayer layer];
	layer.frame = CGRectMake(0, 0, b->w, b->h_px);
	layer.contentsScale = 1;
	layer.magnificationFilter = kCAFilterNearest;
	layer.contents = (__bridge id)img;
	CGContextRef ctx = CGBitmapContextCreate(NULL, b->w, b->h_px, 8, (size_t)b->w * 4, cs, kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
	[layer renderInContext:ctx];
	CGImageRef out = CGBitmapContextCreateImage(ctx);
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)path, (CFIndex)strlen(path), false);
	CGImageDestinationRef dst = CGImageDestinationCreateWithURL(url, CFSTR("public.png"), 1, NULL);
	int ok = 0;
	if (dst) {
		CGImageDestinationAddImage(dst, out, NULL);
		ok = CGImageDestinationFinalize(dst);
		CFRelease(dst);
	}
	CFRelease(url);
	CGImageRelease(out);
	CGContextRelease(ctx);
	CGImageRelease(img);
	CGColorSpaceRelease(cs);
	return ok;
}

static bridge_t *g_b; /* the window path reaches the bridge through this; set only under --show */

// Window events go through the same translation and push as the scripted path.
static void view_push(NSView *v, NSEvent *e) {
	dmfb_event o, t[8];
	if (!g_b || !g_b->w) return;
	if (dmhost_translate(e, [v convertPoint:e.locationInWindow fromView:nil], v.bounds.size, g_b->w, g_b->h_px, &o)) push_event(g_b, &o);
	int n = dmhost_text(e, t, 8);
	for (int i = 0; i < n; i++) push_event(g_b, &t[i]);
}

@interface FrameView : NSView
@end
@implementation FrameView
#define FWD(sel) - (void)sel:(NSEvent *)e { view_push(self, e); }
FWD(mouseMoved) FWD(mouseDown) FWD(mouseUp) FWD(mouseDragged) FWD(rightMouseDown) FWD(rightMouseUp) FWD(rightMouseDragged)
FWD(otherMouseDown) FWD(otherMouseUp) FWD(otherMouseDragged) FWD(scrollWheel) FWD(keyDown) FWD(keyUp)
- (BOOL)acceptsFirstResponder { return YES; }
- (void)updateTrackingAreas {
	[super updateTrackingAreas];
	for (NSTrackingArea *a in self.trackingAreas) [self removeTrackingArea:a];
	[self addTrackingArea:[[NSTrackingArea alloc] initWithRect:self.bounds options:NSTrackingMouseMoved | NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect owner:self userInfo:nil]];
}
- (instancetype)initWithFrame:(NSRect)f {
	if ((self = [super initWithFrame:f])) {
		self.wantsLayer = YES;
		self.layer.magnificationFilter = kCAFilterNearest;
	}
	return self;
}
- (void)present:(CGImageRef)img {
	self.layer.contents = (__bridge id)img;
}
@end

@interface WinDelegate : NSObject <NSWindowDelegate>
@end
@implementation WinDelegate
- (void)focus:(uint32_t)gained {
	dmfb_event o;
	dmhost_simple(DMFB_EV_FOCUS, gained, &o);
	if (g_b) push_event(g_b, &o);
}
- (void)windowDidBecomeKey:(NSNotification *)n { [self focus:1]; }
- (void)windowDidResignKey:(NSNotification *)n { [self focus:0]; }
@end

static double now_s(void) { return (double)now_ns() / 1e9; }

// --events: one event per line, frame pixels (clamped), BTN a button number, MODS DMFB_MOD bits; lockstep, burst sends at once:
//   move X Y | down|up|drag BTN X Y | scroll DX DY | key down|up CODE MODS | text CHARS | focus 0|1 | burst N | close
typedef struct { dmfb_event e; int nowait; } sev_t;
typedef struct { sev_t *ev; size_t n, cap, next; unsigned target; uint32_t fw, fh; } script_t;

static void sev_add(script_t *sc, uint32_t type, int32_t x, int32_t y, uint32_t code, uint32_t mods, int nowait) {
	if (sc->n == sc->cap) sc->ev = realloc(sc->ev, (sc->cap = sc->cap ? sc->cap * 2 : 64) * sizeof *sc->ev);
	if (type >= DMFB_EV_MOUSE_MOVE && type <= DMFB_EV_MOUSE_DRAG) {
		x = x < 0 ? 0 : x >= (int32_t)sc->fw ? (int32_t)sc->fw - 1 : x;
		y = y < 0 ? 0 : y >= (int32_t)sc->fh ? (int32_t)sc->fh - 1 : y;
	}
	sc->ev[sc->n++] = (sev_t){{type, (type >= DMFB_EV_MOUSE_MOVE && type <= DMFB_EV_MOUSE_DRAG) ? DMFB_EVF_INSIDE : 0, x, y, code, mods, 0}, nowait};
}

static int load_script(const char *path, script_t *sc) {
	FILE *f = fopen(path, "r");
	char line[256], w1[16], w2[16], txt[200];
	int ln = 0;
	unsigned a, c, d;
	int x, y;
	if (!f) { perror(path); return 0; }
	sc->target = 1;
	while (fgets(line, sizeof line, f)) {
		ln++;
		if (line[0] == '#' || line[0] == '\n') continue;
		if (sscanf(line, "move %d %d", &x, &y) == 2) sev_add(sc, DMFB_EV_MOUSE_MOVE, x, y, 0, 0, 0);
		else if (sscanf(line, "%15s %u %d %d", w1, &a, &x, &y) == 4 && (!strcmp(w1, "down") || !strcmp(w1, "up") || !strcmp(w1, "drag")))
			sev_add(sc, !strcmp(w1, "down") ? DMFB_EV_MOUSE_DOWN : !strcmp(w1, "up") ? DMFB_EV_MOUSE_UP : DMFB_EV_MOUSE_DRAG, x, y, a, 0, 0);
		else if (sscanf(line, "scroll %d %d", &x, &y) == 2) sev_add(sc, DMFB_EV_SCROLL, x, y, 0, 0, 0);
		else if (sscanf(line, "key %15s %u %u", w2, &c, &d) == 3 && (!strcmp(w2, "down") || !strcmp(w2, "up")))
			sev_add(sc, !strcmp(w2, "down") ? DMFB_EV_KEY_DOWN : DMFB_EV_KEY_UP, 0, 0, c, d, 0);
		else if (sscanf(line, "text %199s", txt) == 1) { for (char *t = txt; *t; t++) sev_add(sc, DMFB_EV_TEXT, 0, 0, (uint8_t)*t, 0, 0); }
		else if (sscanf(line, "focus %u", &a) == 1) sev_add(sc, DMFB_EV_FOCUS, 0, 0, a, 0, 0);
		else if (sscanf(line, "burst %u", &a) == 1 && a <= 4096) { for (unsigned i = 0; i < a; i++) sev_add(sc, DMFB_EV_MOUSE_MOVE, (int32_t)i, 0, 0, 0, 1); }
		else if (!strncmp(line, "close", 5)) sev_add(sc, DMFB_EV_CLOSE, 0, 0, 0, 0, 0);
		else { fprintf(stderr, "dmac-bridge: %s:%d: bad event line\n", path, ln); fclose(f); return 0; }
	}
	fclose(f);
	return 1;
}

static int tail_state(bridge_t *b) { return guarded_run(b, tail_fn, NULL); }

// Pushes the next scripted event when the guest has accepted a frame since the last one.
static void drive(bridge_t *b, script_t *sc) {
	if (sc->next >= sc->n || b->ring_dead || b->broken || b->accepted < sc->target) return;
	sev_t *s = &sc->ev[sc->next];
	if (!s->nowait && tail_state(b) == 0) return; /* an invalid tail (-1) falls through to the push, which refuses it */
	int r;
	do r = push_event(b, &sc->ev[sc->next++].e); while (s->nowait && sc->next < sc->n && sc->ev[sc->next].nowait); /* a burst goes out in one go */
	if (!s->nowait && r == 1) sc->target = b->accepted + 1;
}

static bridge_t *create_shm(const char *path, uint32_t w, uint32_t hgt) {
	uint64_t fb = (uint64_t)w * hgt * 4;
	uint64_t map = ((DMFB_HEADER_BYTES + fb) + 16383) & ~(uint64_t)16383;
	int fd = open(path, O_RDWR | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
	if (fd < 0) { perror("create shm"); exit(2); }
	if (ftruncate(fd, (off_t)map) != 0) { perror("size shm"); unlink(path); exit(2); }
	// Reserve one extra inaccessible page range after the file so any overrun faults instead of reading neighbours.
	uint8_t *res = mmap(NULL, map + 16384, PROT_NONE, MAP_ANON | MAP_PRIVATE, -1, 0);
	if (res == MAP_FAILED || mmap(res, map, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, fd, 0) == MAP_FAILED) { perror("mmap"); unlink(path); exit(2); }
	map_lo = (uintptr_t)res;
	map_hi = (uintptr_t)res + map;
	bridge_t *b = calloc(1, sizeof *b);
	struct stat st;
	if (fstat(fd, &st) != 0) { perror("fstat shm"); unlink(path); exit(2); }
	b->fd = fd;
	b->dev = st.st_dev;
	b->ino = st.st_ino;
	b->h = (dmfb_header *)res;
	b->cfg = (dmfb_cfg){DMFB_MAGIC, DMFB_VERSION, DMFB_HEADER_BYTES, DMFB_FORMAT_BGRA8_PREMUL, w, hgt, DMFB_HEADER_BYTES, offsetof(dmfb_header, ring_head),
			    DMFB_RING_CAPACITY, sizeof(dmfb_event), map};
	dmfb_header *h = b->h;
	h->magic = b->cfg.magic; h->version = b->cfg.version; h->header_bytes = b->cfg.header_bytes; h->format = b->cfg.format;
	h->max_width = w; h->max_height = hgt; h->fb_offset = b->cfg.fb_offset; h->ring_offset = b->cfg.ring_offset;
	h->map_bytes = map; h->ring_capacity = b->cfg.ring_capacity; h->ring_entry_bytes = b->cfg.ring_entry_bytes;
	b->buf = calloc(1, fb);
	return b;
}

static const char usage[] =
	"usage: dmac-bridge --shm PATH [--size WxH] [--render-to OUT.png] [--dump-bgra OUT] [--show]\n"
	"                   [--timeout S] [--min-frames N] [--events FILE] -- CMD ARGS...   ({shm} in ARGS becomes PATH)\n";

int main(int argc, char **argv) {
	const char *shm = NULL, *png = NULL, *raw = NULL, *events = NULL;
	uint32_t w = 256, hgt = 192;
	unsigned min_frames = 1;
	double timeout = 15;
	int show = 0, cmd = 0;
	script_t sc = {0};
	for (int i = 1; i < argc && !cmd; i++) {
		const char *a = argv[i];
		if (!strcmp(a, "--shm") && i + 1 < argc) shm = argv[++i];
		else if (!strcmp(a, "--render-to") && i + 1 < argc) png = argv[++i];
		else if (!strcmp(a, "--dump-bgra") && i + 1 < argc) raw = argv[++i];
		else if (!strcmp(a, "--size") && i + 1 < argc) { if (sscanf(argv[++i], "%ux%u", &w, &hgt) != 2) w = 0; }
		else if (!strcmp(a, "--timeout") && i + 1 < argc) timeout = atof(argv[++i]);
		else if (!strcmp(a, "--min-frames") && i + 1 < argc) min_frames = (unsigned)atoi(argv[++i]);
		else if (!strcmp(a, "--events") && i + 1 < argc) events = argv[++i];
		else if (!strcmp(a, "--show")) show = 1;
		else if (!strcmp(a, "--help")) { fputs(usage, stdout); return 0; }
		else if (!strcmp(a, "--")) cmd = i + 1;
		else { fprintf(stderr, "dmac-bridge: bad argument %s\n", a); return 2; }
	}
	if (!shm || !cmd || cmd >= argc || w < 1 || hgt < 1 || w > DMFB_MAX_DIM || hgt > DMFB_MAX_DIM || (uint64_t)w * hgt * 4 > DMFB_MAX_FB_BYTES) {
		fprintf(stderr, "dmac-bridge: size must be within %u x %u and %u bytes\n%s", DMFB_MAX_DIM, DMFB_MAX_DIM, DMFB_MAX_FB_BYTES, usage);
		return 2;
	}
	if (!png && !raw && !show) { fprintf(stderr, "dmac-bridge: need --render-to, --dump-bgra or --show\n"); return 2; }
	sc.fw = w;
	sc.fh = hgt;
	if (events && !load_script(events, &sc)) return 2;
	bridge_t *b = create_shm(shm, w, hgt);
	if (show) g_b = b;
	struct sigaction sa = {.sa_sigaction = on_fault, .sa_flags = SA_SIGINFO};
	sigemptyset(&sa.sa_mask);
	sigaction(SIGBUS, &sa, NULL);
	char **cargv = calloc((size_t)(argc - cmd) + 1, sizeof *cargv);
	for (int i = cmd; i < argc; i++) cargv[i - cmd] = !strcmp(argv[i], "{shm}") ? (char *)shm : argv[i];
	pid_t pid;
	posix_spawnattr_t at;
	posix_spawn_file_actions_t fa;
	posix_spawnattr_init(&at);
	posix_spawnattr_setflags(&at, POSIX_SPAWN_CLOEXEC_DEFAULT); /* the guest keeps only stdio, not our fds */
	posix_spawn_file_actions_init(&fa);
	for (int i = 0; i < 3; i++) posix_spawn_file_actions_addinherit_np(&fa, i);
	int rc = posix_spawnp(&pid, cargv[0], &fa, &at, cargv, environ);
	if (rc != 0) { fprintf(stderr, "dmac-bridge: spawn %s: %s\n", cargv[0], strerror(rc)); unlink(shm); return 2; }

	int status = 0, done = 0, exit_code = 0;
	double t0 = now_s();
	FrameView *view = nil;
	NSWindow *win = nil;
	WinDelegate *wd = nil; /* NSWindow keeps only a weak reference */
	if (show) { // visible demo only; never run by run.sh
		[NSApplication sharedApplication];
		[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
		view = [[FrameView alloc] initWithFrame:NSMakeRect(0, 0, w, hgt)];
		win = [[NSWindow alloc] initWithContentRect:view.frame styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
		win.title = @"dmac-bridge";
		win.contentView = view;
		win.delegate = wd = [WinDelegate new];
		win.acceptsMouseMovedEvents = YES;
		[win makeKeyAndOrderFront:nil];
		[NSApp activateIgnoringOtherApps:YES];
	}
	while (!done || show) {
		if (consume_safe(b) && show) {
			CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
			CGImageRef img = make_image(b, cs);
			[view present:img];
			CGImageRelease(img);
			CGColorSpaceRelease(cs);
		}
		drive(b, &sc);
		if (show) {
			NSEvent *e;
			while ((e = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:nil inMode:NSDefaultRunLoopMode dequeue:YES])) [NSApp sendEvent:e];
			if (!win.visible) { /* closed: tell the guest, give it 2 s to exit, then stop it */
				dmfb_event ce;
				dmhost_simple(DMFB_EV_CLOSE, 0, &ce);
				push_event(b, &ce);
				for (double tc = now_s(); !done && now_s() - tc < 2;) {
					consume_safe(b);
					if (waitpid(pid, &status, WNOHANG) == pid) done = 1;
					else { struct timespec ts = {0, 2000000}; nanosleep(&ts, NULL); }
				}
				if (!done) { kill(pid, SIGKILL); waitpid(pid, &status, 0); status = 0; done = 1; }
				break;
			}
		}
		if (!done && waitpid(pid, &status, WNOHANG) == pid) { done = 1; consume_safe(b); }
		else if (!done && now_s() - t0 > timeout) { kill(pid, SIGKILL); waitpid(pid, &status, 0); fprintf(stderr, "dmac-bridge: timeout, writer killed\n"); exit_code = 5; done = 1; if (!show) break; }
		if (!done || show) { struct timespec ts = {0, 2000000}; nanosleep(&ts, NULL); }
	}
	if (exit_code == 0 && done && (WIFSIGNALED(status) || WEXITSTATUS(status) != 0)) { fprintf(stderr, "dmac-bridge: writer failed (status 0x%x)\n", status); exit_code = 4; }
	if (exit_code == 0 && b->rejected) exit_code = 3;
	if (exit_code == 0 && b->accepted < min_frames) { fprintf(stderr, "dmac-bridge: %u frames accepted, %u required\n", b->accepted, min_frames); exit_code = 4; }
	if (b->accepted && (exit_code == 0 || exit_code == 3)) {
		if (png && !render_png(b, png)) { fprintf(stderr, "dmac-bridge: PNG write failed\n"); exit_code = 2; }
		if (raw) {
			FILE *f = fopen(raw, "wb");
			if (!f || fwrite(b->buf, 4, (size_t)b->w * b->h_px, f) != (size_t)b->w * b->h_px) { fprintf(stderr, "dmac-bridge: raw write failed\n"); exit_code = 2; }
			if (f) fclose(f);
		}
	}
	fprintf(stderr, "dmac-bridge: %u accepted, %u rejected\n", b->accepted, b->rejected);
	if (events || b->tx.delivered || b->tx.dropped) fprintf(stderr, "dmac-bridge: events: %u delivered, %u dropped\n", b->tx.delivered, b->tx.dropped);
	struct stat now;
	if (stat(shm, &now) == 0 && now.st_ino == b->ino && now.st_dev == b->dev) unlink(shm);
	close(b->fd);
	return exit_code;
}
