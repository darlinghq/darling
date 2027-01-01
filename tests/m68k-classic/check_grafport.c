/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test for shadow GrafPort and CGrafPort (plan task T1a): caller-supplied and framework-allocated storage,
   GrafPort vs CGrafPort discrimination (portVersion 0xC000 vs portBits.rowBytes), two-way sync around QD traps
   (SetPort/PortSize/MovePortTo/SetOrigin -> shadow portRect/bounds; 68k writes to txFont/txSize/txFace/pnLoc/pnSize
   honoured by DrawString), and clean rejection of NULL, closed, mismatched, and invalid port handles. */
#include "classic_grafport.h"
#include "classic_mirror.h"
#include "events_mock.h"
#include "glue_test.h"

#define PARTITION 0x10000u
#define APPL_LIMIT0 0x6E000u
#define HEAP_AT 0x90000u
#define MY_PORT 0x30000u
#define MY_CPORT 0x31000u
#define THE_PORT_SLOT 0x32000u
#define STR_AT 0x33000u
#define BITMAP_AT 0x34100u
#define IMAGE_AT 0x60000u

struct mock_port {
	int live;
	struct classic_qd_rect port_rect, pix_bounds;
	struct classic_qd_point pen_loc, pen_size;
	int16_t pen_mode, pen_vis, text_font, text_mode, text_size, frac_hpen, ch_extra;
	uint8_t text_face;
	struct classic_qd_rgb fg_rgb, bk_rgb;
	int32_t fg_index, bk_index;
	uint32_t graf_procs;
};

#define MOCK_PORT_CAP 32

static struct {
	struct mock_port ports[MOCK_PORT_CAP];
	struct mock_port *cur;
	unsigned live_count, new_calls, dispose_calls, ptr_disposes, handle_disposes, bad_access;
	int fail_new_port;
	size_t heap_used;
	int16_t seen_font, seen_size;
	uint8_t seen_face;
	struct classic_qd_point seen_pen_loc, seen_pen_size;
	struct classic_qd_rgb seen_fg;
	void (*during_draw)(void);
	unsigned pixels_calls, pixels_disposed;
	void *pixels_port, *pixels_base;
	uint16_t pixels_row_bytes;
	struct classic_qd_rect pixels_bounds;
} qd_state;

static int16_t m_err0(void *ctx) { (void)ctx; return 0; }
static void m_set_err0(void *ctx, int16_t e) { (void)ctx; (void)e; }
static int16_t m_cur_res(void *ctx) { (void)ctx; return 1; }
static void m_use_res(void *ctx, int16_t r) { (void)ctx; (void)r; }
static void m_set_load(void *ctx, int l) { (void)ctx; (void)l; }
static void *m_new_ptr(void *ctx, int32_t n, int clear)
{
	uint8_t *p = gm(HEAP_AT + (uint32_t)qd_state.heap_used);
	(void)ctx;
	if (clear && n > 0) memset(p, 0, (size_t)n);
	qd_state.heap_used += ((size_t)n + 15u) & ~(size_t)15u;
	return p;
}
static void m_dispose_ptr(void *ctx, void *p)
{
	(void)ctx;
	if (p) qd_state.ptr_disposes++;
}
/* a handle: a master pointer and the block behind it, which this heap has room for as large as any region here gets */
static void *m_new_handle(void *ctx, int32_t n, int clear)
{
	uint8_t *h = m_new_ptr(ctx, 4 + (n > 64 ? n : 64), clear);

	classic_put32(h, (uint32_t)(h - gm(0)) + 4u);
	return h;
}
static void m_dispose_handle(void *ctx, void *h)
{
	(void)ctx;
	if (h) qd_state.handle_disposes++;
}
static void m_set_size(void *ctx, void *h, int32_t n) { (void)ctx; (void)h; (void)n; }
static int32_t m_hsize(void *ctx, void *h) { (void)ctx; (void)h; return 0; }
static void m_rel_res(void *ctx, void *h) { (void)ctx; (void)h; }

static const struct classic_carbon mock_carbon = {
	NULL, m_err0, m_set_err0, m_err0, m_set_err0, m_cur_res, m_use_res, NULL, m_set_load,
	m_new_handle, m_new_ptr, m_dispose_handle, m_dispose_ptr, m_set_size, m_hsize, m_rel_res,
};

static struct mock_port *alloc_mock_port(struct classic_qd_rect r)
{
	size_t i;
	for (i = 0; i < MOCK_PORT_CAP; i++) {
		if (!qd_state.ports[i].live) {
			qd_state.ports[i] = (struct mock_port){
				.live = 1, .port_rect = r, .pix_bounds = r, .pen_size = { 1, 1 },
				.pen_mode = 8, .text_mode = 1, .frac_hpen = (int16_t)0x8000,
				.bk_rgb = { 0xFFFFu, 0xFFFFu, 0xFFFFu }, .fg_index = 33, .bk_index = 30,
			};
			qd_state.live_count++;
			return &qd_state.ports[i];
		}
	}
	return NULL;
}

static struct mock_port *chk_live(void *p)
{
	struct mock_port *mp = p;
	if (!mp || !mp->live) {
		qd_state.bad_access++;
		return NULL;
	}
	return mp;
}

static int last_new_port_color = -1;
static void *q_new_port(void *ctx, struct classic_qd_rect *b, int is_color)
{
	(void)ctx;
	qd_state.new_calls++;
	last_new_port_color = is_color;
	return qd_state.fail_new_port ? NULL : alloc_mock_port(*b);
}
static void q_dispose_port(void *ctx, void *p)
{
	struct mock_port *mp = p;
	(void)ctx;
	if (mp && mp->live) { mp->live = 0; qd_state.live_count--; qd_state.dispose_calls++; }
	else qd_state.bad_access++;
}
static void q_set_port(void *ctx, void *p) { (void)ctx; qd_state.cur = p; }
static void *q_get_port(void *ctx) { (void)ctx; return qd_state.cur; }
static int q_is_valid(void *ctx, void *p) { (void)ctx; return p && ((struct mock_port *)p)->live; }
static void q_get_bounds(void *ctx, void *p, struct classic_qd_rect *o)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) *o = mp->port_rect;
}
static void q_set_bounds(void *ctx, void *p, const struct classic_qd_rect *r)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) mp->port_rect = *r;
}
static void q_get_pix_bounds(void *ctx, void *p, struct classic_qd_rect *o)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) *o = mp->pix_bounds;
}
static void q_get_pen_loc(void *ctx, void *p, struct classic_qd_point *o)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) *o = mp->pen_loc;
}
static void q_set_pen_loc(void *ctx, void *p, struct classic_qd_point pt)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) mp->pen_loc = pt;
}
static void q_get_pen_size(void *ctx, void *p, struct classic_qd_point *o)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) *o = mp->pen_size;
}
static void q_set_pen_size(void *ctx, void *p, struct classic_qd_point pt)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) mp->pen_size = pt;
}
static int16_t q_get_pen_mode(void *ctx, void *p)
{
	struct mock_port *mp = chk_live(p); (void)ctx; return mp ? mp->pen_mode : 0;
}
static void q_set_pen_mode(void *ctx, void *p, int16_t m)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) mp->pen_mode = m;
}
static int16_t q_get_pen_vis(void *ctx, void *p)
{
	struct mock_port *mp = chk_live(p); (void)ctx; return mp ? mp->pen_vis : 0;
}
static void q_set_pen_vis(void *ctx, void *p, int16_t v)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) mp->pen_vis = v;
}
static int16_t q_get_font(void *ctx, void *p)
{
	struct mock_port *mp = chk_live(p); (void)ctx; return mp ? mp->text_font : 0;
}
static void q_set_font(void *ctx, void *p, int16_t f)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) mp->text_font = f;
}
static uint8_t q_get_face(void *ctx, void *p)
{
	struct mock_port *mp = chk_live(p); (void)ctx; return mp ? mp->text_face : 0;
}
static void q_set_face(void *ctx, void *p, uint8_t f)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) mp->text_face = f;
}
static int16_t q_get_tmode(void *ctx, void *p)
{
	struct mock_port *mp = chk_live(p); (void)ctx; return mp ? mp->text_mode : 0;
}
static void q_set_tmode(void *ctx, void *p, int16_t m)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) mp->text_mode = m;
}
static int16_t q_get_tsize(void *ctx, void *p)
{
	struct mock_port *mp = chk_live(p); (void)ctx; return mp ? mp->text_size : 0;
}
static void q_set_tsize(void *ctx, void *p, int16_t s)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) mp->text_size = s;
}
static void q_get_fg(void *ctx, void *p, struct classic_qd_rgb *o)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) *o = mp->fg_rgb;
}
static void q_set_fg(void *ctx, void *p, const struct classic_qd_rgb *c)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) mp->fg_rgb = *c;
}
static void q_get_bg(void *ctx, void *p, struct classic_qd_rgb *o)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) *o = mp->bk_rgb;
}
static void q_set_bg(void *ctx, void *p, const struct classic_qd_rgb *c)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) mp->bk_rgb = *c;
}
static void q_set_fgi(void *ctx, void *p, int32_t c)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) mp->fg_index = c;
}
static void q_set_bgi(void *ctx, void *p, int32_t c)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) mp->bk_index = c;
}
static int16_t q_get_frac(void *ctx, void *p)
{
	struct mock_port *mp = chk_live(p); (void)ctx; return mp ? mp->frac_hpen : 0;
}
static void q_set_frac(void *ctx, void *p, int16_t f)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) mp->frac_hpen = f;
}
static int16_t q_get_chex(void *ctx, void *p)
{
	struct mock_port *mp = chk_live(p); (void)ctx; return mp ? mp->ch_extra : 0;
}
static uint32_t q_get_procs(void *ctx, void *p)
{
	struct mock_port *mp = chk_live(p); (void)ctx; return mp ? mp->graf_procs : 0;
}
static void q_set_procs(void *ctx, void *p, uint32_t g)
{
	struct mock_port *mp = chk_live(p); (void)ctx; if (mp) mp->graf_procs = g;
}

/* the seam of SetPortBits: records what it was given, and keeps a cookie that dispose_pixels sees */
static int q_set_pixels(void *ctx, void *port, void **cookie, void *base, uint16_t row_bytes, const struct classic_qd_rect *bounds)
{
	static int cookie_object;

	(void)ctx;
	qd_state.pixels_calls++;
	qd_state.pixels_port = port;
	qd_state.pixels_base = base;
	qd_state.pixels_row_bytes = row_bytes;
	qd_state.pixels_bounds = *bounds;
	((struct mock_port *)port)->pix_bounds = *bounds;  /* the port's pixel map has these bounds now */
	*cookie = &cookie_object;
	return 1;
}
/* the address the program knows a port by, as the seam was told last */
static struct { void *port, *address; unsigned set, cleared; } prog;
static void q_set_program_address(void *ctx, void *port, void *address)
{
	(void)ctx;
	prog.port = port;
	prog.address = address;
	if (address) prog.set++; else prog.cleared++;
}

static void q_dispose_pixels(void *ctx, void *cookie) { (void)ctx; if (cookie) qd_state.pixels_disposed++; }

static const struct classic_qd_host mock_qd = {
	NULL, q_new_port, q_dispose_port, q_set_port, q_get_port, q_is_valid,
	q_get_bounds, q_set_bounds, q_get_pix_bounds,
	q_get_pen_loc, q_set_pen_loc, q_get_pen_size, q_set_pen_size,
	q_get_pen_mode, q_set_pen_mode, q_get_pen_vis, q_set_pen_vis,
	q_get_font, q_set_font, q_get_face, q_set_face, q_get_tmode, q_set_tmode, q_get_tsize, q_set_tsize,
	q_get_fg, q_set_fg, q_get_bg, q_set_bg, q_set_fgi, q_set_bgi, q_get_frac, q_set_frac, q_get_chex,
	q_get_procs, q_set_procs, NULL, NULL, NULL,
	.set_program_address = q_set_program_address,
	.set_port_pixels = q_set_pixels, .dispose_pixels = q_dispose_pixels,
};

/* Darling functions called by generated glue. */
int16_t MemError(void) { return 0; }
int16_t ResError(void) { return 0; }
void *GetResource(int32_t t, int16_t id) { (void)t; (void)id; return NULL; }
void *Get1Resource(int32_t t, int16_t id) { (void)t; (void)id; return NULL; }
int32_t GetHandleSize(void *h) { (void)h; return 0; }
void HLock(void *h) { (void)h; }
void HUnlock(void *h) { (void)h; }
void BlockMove(void *s, void *d, int32_t n) { memmove(d, s, (size_t)n); }
void BlockMoveData(void *s, void *d, int32_t n) { memmove(d, s, (size_t)n); }
void SysBeep(int16_t n) { (void)n; }
int16_t Gestalt(int32_t s, void *o) { (void)s; (void)o; return 0; }
int16_t PBHOpenSync(void *p) { (void)p; return 0; }
int16_t PBHCreateSync(void *p) { (void)p; return 0; }
int16_t PBWriteSync(void *p) { (void)p; return 0; }
int16_t PBCloseSync(void *p) { (void)p; return 0; }

void PortSize(int16_t w, int16_t h)
{
	if (!qd_state.cur) return;
	qd_state.cur->port_rect.right = (int16_t)(qd_state.cur->port_rect.left + w);
	qd_state.cur->port_rect.bottom = (int16_t)(qd_state.cur->port_rect.top + h);
}

void MovePortTo(int16_t lg, int16_t tg)
{
	if (!qd_state.cur) return;
	int16_t w = (int16_t)(qd_state.cur->pix_bounds.right - qd_state.cur->pix_bounds.left);
	int16_t h = (int16_t)(qd_state.cur->pix_bounds.bottom - qd_state.cur->pix_bounds.top);
	qd_state.cur->pix_bounds.left = (int16_t)(qd_state.cur->port_rect.left - lg);
	qd_state.cur->pix_bounds.top = (int16_t)(qd_state.cur->port_rect.top - tg);
	qd_state.cur->pix_bounds.right = (int16_t)(qd_state.cur->pix_bounds.left + w);
	qd_state.cur->pix_bounds.bottom = (int16_t)(qd_state.cur->pix_bounds.top + h);
}

void SetOrigin(int16_t h, int16_t v)
{
	if (!qd_state.cur) return;
	int16_t dh = (int16_t)(h - qd_state.cur->port_rect.left), dv = (int16_t)(v - qd_state.cur->port_rect.top);
	qd_state.cur->port_rect.left = (int16_t)(qd_state.cur->port_rect.left + dh);
	qd_state.cur->port_rect.right = (int16_t)(qd_state.cur->port_rect.right + dh);
	qd_state.cur->port_rect.top = (int16_t)(qd_state.cur->port_rect.top + dv);
	qd_state.cur->port_rect.bottom = (int16_t)(qd_state.cur->port_rect.bottom + dv);
	qd_state.cur->pix_bounds.left = (int16_t)(qd_state.cur->pix_bounds.left + dh);
	qd_state.cur->pix_bounds.right = (int16_t)(qd_state.cur->pix_bounds.right + dh);
	qd_state.cur->pix_bounds.top = (int16_t)(qd_state.cur->pix_bounds.top + dv);
	qd_state.cur->pix_bounds.bottom = (int16_t)(qd_state.cur->pix_bounds.bottom + dv);
}

void DrawString(void *s)
{
	const uint8_t *ps = s;
	if (!qd_state.cur) return;
	qd_state.seen_font = qd_state.cur->text_font;
	qd_state.seen_size = qd_state.cur->text_size;
	qd_state.seen_face = qd_state.cur->text_face;
	qd_state.seen_pen_loc = qd_state.cur->pen_loc;
	qd_state.seen_pen_size = qd_state.cur->pen_size;
	qd_state.seen_fg = qd_state.cur->fg_rgb;
	if (ps) qd_state.cur->pen_loc.h = (int16_t)(qd_state.cur->pen_loc.h + ps[0] * 8);
	if (qd_state.during_draw) qd_state.during_draw();
}

static struct classic_lm lm;
static struct classic_mem mem;
static struct classic_mirror mir;
static struct classic_grafport gp;

static void call_ptr(uint16_t word, uint32_t arg)
{
	struct thread t;
	thread_init(&t);
	push32(&t, arg);
	thread_call(&t);
	CHECK("QD trap has glue", classic_mirror_call(&mir, &env, word, &t.r) != NULL);
}

static void call_i16_i16(uint16_t word, int16_t a, int16_t b)
{
	struct thread t;
	thread_init(&t);
	push16(&t, (uint16_t)a);
	push16(&t, (uint16_t)b);
	thread_call(&t);
	CHECK("QD trap has glue", classic_mirror_call(&mir, &env, word, &t.r) != NULL);
}

static uint32_t call_get_port(void)
{
	uint32_t out_at = 0x34000u;
	classic_put32(gm(out_at), 0xDEADBEEFu);
	call_ptr(0xA874, out_at);
	return classic_get32(gm(out_at));
}

static int rect_is(uint32_t addr, int16_t t, int16_t l, int16_t b, int16_t r)
{
	const uint8_t *p = gm(addr);
	return (int16_t)classic_get16(p) == t && (int16_t)classic_get16(p + 2) == l
		&& (int16_t)classic_get16(p + 4) == b && (int16_t)classic_get16(p + 6) == r;
}

/* qd.randSeed: Carbon's Random owns the seed, the A5 world's global is kept equal around a trap */
#define RAND_SEED_SLOT 0x32100u
static int32_t carbon_seed = 1;
static int32_t q_get_seed(void *ctx) { (void)ctx; return carbon_seed; }
static void q_set_seed(void *ctx, int32_t v) { (void)ctx; carbon_seed = v; }
static struct classic_qd_host seed_qd;

/* A record that the program no longer keeps (a stack frame that has returned): its portPixMap leads to memory that is not mapped, which a
   seam that can ask (read_guest) reports; the map there must not be taken over, nor read */
#define HOLE_AT 0x37000u
#define HOLE_END 0x38000u
#define STALE_HANDLE 0x36F00u
static unsigned stale_pm_calls;
#define LOW_HANDLE 0x0A00u  /* a master pointer and a pixel map in the low-memory block, which is not at guest address 0 here */
#define LOW_MAP 0x0B00u

/* read_guest as the run loop's: low memory is the block */
static int low_read_guest(void *ctx, uint32_t address, unsigned size, uint32_t *value)
{
	const uint8_t *p;

	(void)ctx;
	if (address + size > ARENA_SIZE)
		return 0;
	p = address < CLASSIC_GLUE_LOWMEM_SIZE ? lowmem(address) : gm(address);
	*value = size == 1 ? p[0] : size == 2 ? classic_get16(p) : classic_get32(p);
	return 1;
}

static int hole_read_guest(void *ctx, uint32_t address, unsigned size, uint32_t *value)
{
	(void)ctx;
	if (address + size > ARENA_SIZE || (address < HOLE_END && address + size > HOLE_AT))
		return 0;
	*value = size == 1 ? gm(address)[0] : size == 2 ? classic_get16(gm(address)) : classic_get32(gm(address));
	return 1;
}
static void q_stale_port_pixmap(void *ctx, void *port, void *pm) { (void)ctx; (void)port; (void)pm; stale_pm_calls++; }
static struct classic_qd_host stale_qd;
static struct classic_glue_env stale_env;
/* The current graphics device when it is one the program made (InitCPort: the new color port's pixel map is a copy of the current device's,
   its color table handle included), and the pixel map the Carbon port was given */
#define DEVICE_PM_AT 0x35000u
#define DEVICE_PIXELS_AT 0x36000u
#define DEVICE_CTAB 0x35100u
#define OWN_PM_AT 0x35200u          /* a pixel map of the program and its handle */
#define OWN_PM_HANDLE 0x35300u
#define PM_PMTABLE 42u
static int device_set;
static uint32_t given_pm_guest;
static unsigned given_pm_calls;
static const uint8_t *q_device_pixmap(void *ctx) { (void)ctx; return device_set ? gm(DEVICE_PM_AT) : NULL; }
static void q_set_port_pixmap(void *ctx, void *port, void *pm)
{
	(void)ctx; (void)port;
	given_pm_calls++;
	given_pm_guest = classic_get32(pm);
}
static struct classic_qd_host device_qd;

static void callback_sets_txsize(void)
{
	classic_put16(gm(MY_PORT + CLASSIC_GP_TXSIZE), 18);
}

static void setup(void)
{
	struct classic_error err;
	memset(&qd_state, 0, sizeof qd_state);
	memset(arena, 0, sizeof arena);
	classic_grafport_free(&gp);
	classic_mem_free(&mem);
	CHECK("lm bind", classic_lm_bind(&lm, arena + LOWMEM_AT, &err) == CLASSIC_OK);
	classic_LMSetApplLimit(&lm, APPL_LIMIT0);
	CHECK("mem init", classic_mem_init(&mem, &mock_carbon, &env, &lm, PARTITION, &err) == CLASSIC_OK);
	classic_mem_install(&mem);
	CHECK("gp init", classic_grafport_init(&gp, &mock_qd, &mock_carbon, &env, &err) == CLASSIC_OK);
	classic_grafport_install(&gp);
	classic_grafport_set_the_port_slot(&gp, gm(THE_PORT_SLOT));
	classic_mirror_init(&mir, &mock_carbon, &lm, &mem);
	classic_mirror_attach_qd(&mir, &gp);
}

int main(void)
{
	uint32_t out, out2, vis, pm, pm_data, gw_shadow;
	struct mock_port *raw;

	setup();
	/* 1. OpenPort uses caller storage and initializes big-endian GrafPort fields. */
	memset(gm(MY_PORT), 0xAA, CLASSIC_GRAFPORT_SIZE);
	call_ptr(0xA86F, MY_PORT);  /* OpenPort(&myPort) */
	CHECK("OpenPort asks the seam for a 1-bit port (a classic GrafPort is 1-bit)", last_new_port_color == 0);
	CHECK("OpenPort tells QuickDraw the address of the program's record", prog.set == 1 && prog.address == gm(MY_PORT));
	CHECK("OpenPort sets current port to &myPort", call_get_port() == MY_PORT && classic_get32(gm(THE_PORT_SLOT)) == MY_PORT);
	CHECK("GrafPort is discriminated from CGrafPort (bit 15 clear)", !classic_grafport_is_color_bits(gm(MY_PORT))
		&& (classic_get16(gm(MY_PORT + CLASSIC_GP_PORTBITS_ROWBYTES)) & 0x8000u) == 0);
	CHECK("OpenPort initializes portRect and portBits.bounds", rect_is(MY_PORT + CLASSIC_GP_PORTRECT, 0, 0, 480, 640)
		&& rect_is(MY_PORT + CLASSIC_GP_PORTBITS_BOUNDS, 0, 0, 480, 640));
	CHECK("OpenPort initializes pnSize, pnMode, txMode, fgColor, bkColor",
		classic_get16(gm(MY_PORT + CLASSIC_GP_PNSIZE)) == 1 && classic_get16(gm(MY_PORT + CLASSIC_GP_PNSIZE + 2)) == 1
		&& classic_get16(gm(MY_PORT + CLASSIC_GP_PNMODE)) == 8 && classic_get16(gm(MY_PORT + CLASSIC_GP_TXMODE)) == 1
		&& classic_get32(gm(MY_PORT + CLASSIC_GP_FGCOLOR)) == 33 && classic_get32(gm(MY_PORT + CLASSIC_GP_BKCOLOR)) == 30);
	vis = classic_get32(gm(MY_PORT + CLASSIC_GP_VISRGN));
	CHECK("OpenPort's visRgn and clipRgn are two region handles of their own",
		classic_get32(gm(MY_PORT + CLASSIC_GP_CLIPRGN)) != vis && classic_get32(gm(classic_get32(gm(MY_PORT + CLASSIC_GP_CLIPRGN)))) != classic_get32(gm(vis)));
	{
		uint32_t vis_data = (vis >= HEAP_AT && vis < HEAP_AT + 0x10000u) ? classic_get32(gm(vis)) : 0;
		CHECK("visRgn handle is valid with rgnSize 10",
			vis_data >= HEAP_AT && vis_data < HEAP_AT + 0x10000u && classic_get16(gm(vis_data)) == 10);
	}

	/* 2. OpenCPort uses caller storage and sets portVersion 0xC000 + portPixMap. */
	call_ptr(0xAA00, MY_CPORT);  /* OpenCPort(&myCPort) */
	CHECK("OpenCPort asks the seam for a port of the screen's depth (colour)", last_new_port_color == 1);
	CHECK("OpenCPort sets current port to &myCPort", call_get_port() == MY_CPORT);
	CHECK("CGrafPort has portVersion 0xC000", classic_grafport_is_color_bits(gm(MY_CPORT))
		&& classic_get16(gm(MY_CPORT + CLASSIC_CGP_PORTVERSION)) == 0xC000u);
	pm = classic_get32(gm(MY_CPORT + CLASSIC_CGP_PORTPIXMAP));
	pm_data = (pm >= HEAP_AT && pm < HEAP_AT + 0x10000u) ? classic_get32(gm(pm)) : 0;
	CHECK("portPixMap handle points to PixMap", pm_data >= HEAP_AT && pm_data < HEAP_AT + 0x10000u
		&& (classic_get16(gm(pm_data + CLASSIC_PM_ROWBYTES)) & 0x8000u) != 0
		&& classic_get16(gm(pm_data + CLASSIC_PM_PIXELSIZE)) == 32);

	/* 3. SetPort / PortSize / SetOrigin / MovePortTo -> host->shadow portRect and bounds sync. */
	call_ptr(0xA873, MY_PORT);  /* SetPort(&myPort) */
	CHECK("SetPort switches back to &myPort", call_get_port() == MY_PORT && classic_get32(gm(THE_PORT_SLOT)) == MY_PORT);
	call_i16_i16(0xA876, 200, 120);  /* PortSize(200, 120) */
	CHECK("thePort->portRect updates after PortSize", rect_is(MY_PORT + CLASSIC_GP_PORTRECT, 0, 0, 120, 200));
	call_i16_i16(0xA878, 10, 20);    /* SetOrigin(10, 20) */
	{
		uint32_t vis_data = (vis >= HEAP_AT && vis < HEAP_AT + 0x10000u) ? classic_get32(gm(vis)) : 0;
		CHECK("SetOrigin shifts portRect, portBits.bounds and visRgn",
			rect_is(MY_PORT + CLASSIC_GP_PORTRECT, 20, 10, 140, 210)
			&& rect_is(MY_PORT + CLASSIC_GP_PORTBITS_BOUNDS, 20, 10, 500, 650)
			&& vis_data >= HEAP_AT && vis_data < HEAP_AT + 0x10000u
			&& rect_is(vis_data + 2u, 20, 10, 500, 650));
	}
	call_i16_i16(0xA877, 50, 60);    /* MovePortTo(50, 60) */
	CHECK("MovePortTo updates portBits.bounds", rect_is(MY_PORT + CLASSIC_GP_PORTBITS_BOUNDS, -40, -40, 440, 600));

	/* 3b. SetPortBits(bm): the GrafPort draws into the application's BitMap (Imaging With QuickDraw, SetPortBits). */
	classic_put32(gm(BITMAP_AT), IMAGE_AT);
	classic_put16(gm(BITMAP_AT + 4), 8);
	classic_put16(gm(BITMAP_AT + 6), 0);
	classic_put16(gm(BITMAP_AT + 8), 0);
	classic_put16(gm(BITMAP_AT + 10), 32);
	classic_put16(gm(BITMAP_AT + 12), 64);
	call_ptr(0xA875, BITMAP_AT);
	CHECK("SetPortBits gives the current Carbon port the image, its row size and its bounds",
		qd_state.pixels_calls == 1 && qd_state.pixels_port == qd_state.cur && qd_state.pixels_base == gm(IMAGE_AT)
		&& qd_state.pixels_row_bytes == 8 && qd_state.pixels_bounds.bottom == 32 && qd_state.pixels_bounds.right == 64);
	CHECK("SetPortBits sets portBits of the GrafPort record to the BitMap",
		classic_get32(gm(MY_PORT + CLASSIC_GP_PORTBITS)) == IMAGE_AT
		&& classic_get16(gm(MY_PORT + CLASSIC_GP_PORTBITS_ROWBYTES)) == 8
		&& rect_is(MY_PORT + CLASSIC_GP_PORTBITS_BOUNDS, 0, 0, 32, 64));
	/* a BitMap whose base address is still NIL goes into the record, where the program stores the address later, and gives the port nothing
	   new to draw into; one with the rowBytes of a PixMap (the high bit) is not a BitMap of this trap: nothing changes */
	classic_put32(gm(BITMAP_AT), 0);
	call_ptr(0xA875, BITMAP_AT);
	CHECK("SetPortBits records a BitMap with no base address without redirecting the drawing",
		qd_state.pixels_calls == 1 && classic_get32(gm(MY_PORT + CLASSIC_GP_PORTBITS)) == 0);
	classic_put32(gm(BITMAP_AT), IMAGE_AT + 16);
	classic_put16(gm(BITMAP_AT + 4), 0x8008);
	call_ptr(0xA875, BITMAP_AT);
	CHECK("SetPortBits ignores a BitMap with the PixMap flag",
		qd_state.pixels_calls == 1 && classic_get32(gm(MY_PORT + CLASSIC_GP_PORTBITS)) == 0);
	classic_put32(gm(MY_PORT + CLASSIC_GP_PORTBITS), IMAGE_AT);
	/* a CGrafPort keeps its own pixels (Darling's QuickDraw does the same for every window and world) */
	classic_put16(gm(BITMAP_AT + 4), 8);
	call_ptr(0xA873, MY_CPORT);
	call_ptr(0xA875, BITMAP_AT);
	CHECK("SetPortBits leaves a CGrafPort alone", qd_state.pixels_calls == 1);
	call_ptr(0xA873, MY_PORT);

	/* 4. Direct 68k writes to shadow fields -> pre-trap sync honoured by DrawString + post-trap penLoc. */
	call_ptr(0xA873, MY_CPORT);  /* SetPort(&myCPort) */
	call_i16_i16(0xA876, 320, 240);
	CHECK("CGrafPort portRect updates after PortSize", rect_is(MY_CPORT + CLASSIC_GP_PORTRECT, 0, 0, 240, 320));
	classic_put16(gm(MY_CPORT + CLASSIC_GP_TXFONT), 4);
	classic_put16(gm(MY_CPORT + CLASSIC_GP_TXSIZE), 14);
	*gm(MY_CPORT + CLASSIC_GP_TXFACE) = 3;
	classic_put16(gm(MY_CPORT + CLASSIC_GP_PNLOC), 40);
	classic_put16(gm(MY_CPORT + CLASSIC_GP_PNLOC + 2u), 12);
	classic_put16(gm(MY_CPORT + CLASSIC_GP_PNSIZE), 3);
	classic_put16(gm(MY_CPORT + CLASSIC_GP_PNSIZE + 2u), 2);
	classic_put16(gm(MY_CPORT + CLASSIC_CGP_RGBFGCOLOR), 0x1111u);
	classic_put16(gm(MY_CPORT + CLASSIC_CGP_RGBFGCOLOR + 2u), 0x2222u);
	classic_put16(gm(MY_CPORT + CLASSIC_CGP_RGBFGCOLOR + 4u), 0x3333u);
	*gm(STR_AT) = 2; memcpy(gm(STR_AT) + 1, "Hi", 2);
	call_ptr(0xA884, STR_AT);  /* DrawString */
	CHECK("DrawString honours 68k txFont/txSize/txFace/pnLoc/pnSize/rgbFgColor",
		qd_state.seen_font == 4 && qd_state.seen_size == 14 && qd_state.seen_face == 3
		&& qd_state.seen_pen_loc.v == 40 && qd_state.seen_pen_loc.h == 12
		&& qd_state.seen_pen_size.v == 3 && qd_state.seen_pen_size.h == 2
		&& qd_state.seen_fg.red == 0x1111u && qd_state.seen_fg.green == 0x2222u && qd_state.seen_fg.blue == 0x3333u);
	CHECK("DrawString pen advance syncs back to shadow pnLoc",
		classic_get16(gm(MY_CPORT + CLASSIC_GP_PNLOC)) == 40
		&& classic_get16(gm(MY_CPORT + CLASSIC_GP_PNLOC + 2u)) == 28);

	/* 5. Inactive port write + callback write both preserved. */
	classic_put16(gm(MY_PORT + CLASSIC_GP_TXFONT), 22);
	call_ptr(0xA873, MY_PORT);
	qd_state.during_draw = callback_sets_txsize;
	call_ptr(0xA884, STR_AT);
	qd_state.during_draw = NULL;
	CHECK("inactive port txFont write honoured by DrawString", qd_state.seen_font == 22);
	CHECK("callback write to txSize stands and reaches Carbon",
		classic_get16(gm(MY_PORT + CLASSIC_GP_TXSIZE)) == 18 && qd_state.cur->text_size == 18);

	/* 6. InitPort resets fields without allocating another port; ClosePort/CloseCPort discrimination & safety. */
	call_ptr(0xA86D, MY_PORT);  /* InitPort */
	CHECK("InitPort resets txFont and keeps same Carbon port count",
		classic_get16(gm(MY_PORT + CLASSIC_GP_TXFONT)) == 0 && qd_state.live_count == 2);
	out = qd_state.handle_disposes;
	call_ptr(0xA87D, MY_PORT);   /* ClosePort(&myPort) */
	CHECK("ClosePort takes the address away before the Carbon port goes", prog.cleared == 1 && prog.address == NULL);
	CHECK("ClosePort disposes visRgn, clipRgn and the Carbon port, clears thePort",
		qd_state.live_count == 1 && qd_state.handle_disposes == out + 2
		&& call_get_port() == 0 && classic_get32(gm(THE_PORT_SLOT)) == 0);
	/* Closed / bogus / NULL handles fail cleanly without UAF/OOB. */
	call_ptr(0xA87D, MY_PORT);      /* double ClosePort */
	call_ptr(0xA873, MY_PORT);      /* SetPort on closed port */
	call_ptr(0xA873, 0xDEADBEEFu);  /* SetPort on bogus addr */
	call_ptr(0xA86D, 0xDEADBEEFu);  /* InitPort on bogus addr */
	call_ptr(0xA86F, 0);            /* OpenPort(NULL) */
	call_ptr(0xAA00, 0);            /* OpenCPort(NULL) */
	call_ptr(0xA874, 0);            /* GetPort(NULL) */
	CHECK("invalid/closed/null port calls leave current port 0 and myCPort intact",
		call_get_port() == 0 && qd_state.live_count == 1);
	/* CloseCPort has the trap word of _ClosePort (Inside Macintosh volume V, Appendix C, V-603): ClosePort on a
	   color port closes it as CloseCPort does (V-68: regions, pixel map and the rest of the record's blocks). */
	out = qd_state.handle_disposes;
	out2 = qd_state.ptr_disposes;
	call_ptr(0xA87D, MY_CPORT);  /* ClosePort(&myCPort) */
	CHECK("ClosePort closes a CGrafPort with its regions and color blocks",
		qd_state.live_count == 0 && qd_state.handle_disposes == out + 2 && qd_state.ptr_disposes == out2 + 1);
	call_ptr(0xA87D, MY_CPORT);  /* closed already: nothing left to release */
	CHECK("ClosePort of a closed CGrafPort releases nothing more",
		qd_state.handle_disposes == out + 2 && qd_state.ptr_disposes == out2 + 1);

	/* 7. Framework-allocated shadow for Carbon-created port. */
	raw = alloc_mock_port((struct classic_qd_rect){ 10, 20, 110, 220 });
	q_set_port(NULL, raw);
	gw_shadow = call_get_port();
	CHECK("GetPort wraps Carbon port in framework-allocated shadow", gw_shadow != 0 && gw_shadow >= HEAP_AT
		&& classic_grafport_is_color_bits(gm(gw_shadow)) && rect_is(gw_shadow + CLASSIC_GP_PORTRECT, 10, 20, 110, 220));
	call_i16_i16(0xA876, 150, 90);
	CHECK("framework shadow portRect updates after PortSize", rect_is(gw_shadow + CLASSIC_GP_PORTRECT, 10, 20, 100, 170));
	out = qd_state.ptr_disposes;
	classic_grafport_unwrap(&gp, gw_shadow);
	CHECK("unwrap frees framework shadow and aux without disposing Carbon port",
		qd_state.ptr_disposes == out + 2 && raw->live && call_get_port() == 0);
	q_dispose_port(NULL, raw);
	call_ptr(0xA873, 0);

	/* 8. Regressions: PortSize -> InitPort preserves even rowBytes/bounds; OOM OpenPort keeps existing port. */
	call_ptr(0xA86F, MY_PORT);
	call_i16_i16(0xA876, 200, 120);
	call_ptr(0xA86D, MY_PORT);  /* InitPort after PortSize(200, 120) */
	CHECK("InitPort after PortSize keeps bitmap rowBytes 80 (even) and resets portRect",
		classic_get16(gm(MY_PORT + CLASSIC_GP_PORTBITS_ROWBYTES)) == 80u
		&& rect_is(MY_PORT + CLASSIC_GP_PORTBITS_BOUNDS, 0, 0, 480, 640)
		&& rect_is(MY_PORT + CLASSIC_GP_PORTRECT, 0, 0, 480, 640));
	raw = alloc_mock_port((struct classic_qd_rect){ 0, 0, 100, 200 });
	gw_shadow = classic_grafport_wrap(&gp, raw, NULL, 0, 0);
	CHECK("1-bit wrap rounds odd byte width 25 up to even rowBytes 26",
		gw_shadow != 0 && (classic_get16(gm(gw_shadow + CLASSIC_GP_PORTBITS_ROWBYTES)) & 0x3FFFu) == 26u);
	classic_grafport_unwrap(&gp, gw_shadow);
	q_dispose_port(NULL, raw);

	classic_put16(gm(MY_PORT + CLASSIC_GP_TXFONT), 55);
	out = qd_state.dispose_calls;
	qd_state.fail_new_port = 1;
	call_ptr(0xA86F, MY_PORT);  /* OpenPort OOM on existing storage */
	qd_state.fail_new_port = 0;
	CHECK("OpenPort OOM leaves existing open port and current port intact",
		qd_state.dispose_calls == out && call_get_port() == MY_PORT
		&& classic_get16(gm(MY_PORT + CLASSIC_GP_TXFONT)) == 55);

	/* 9. Active-port dirty fields preserved across SetPort switches and SetPort(NULL); extended field sync. */
	call_ptr(0xAA00, MY_CPORT);
	call_ptr(0xA873, MY_PORT);
	classic_put16(gm(MY_PORT + CLASSIC_GP_TXFONT), 77);
	classic_put16(gm(MY_PORT + CLASSIC_GP_PNMODE), 10);
	classic_put16(gm(MY_PORT + CLASSIC_GP_PNVIS), (uint16_t)-2);
	classic_put16(gm(MY_PORT + CLASSIC_GP_TXMODE), 3);
	classic_put32(gm(MY_PORT + CLASSIC_GP_FGCOLOR), 409);
	classic_put32(gm(MY_PORT + CLASSIC_GP_BKCOLOR), 273);
	classic_put32(gm(MY_PORT + CLASSIC_GP_GRAFPROCS), 0x00040080u);
	raw = classic_grafport_to_carbon(&gp, gm(MY_PORT));
	call_ptr(0xA873, MY_CPORT);  /* SetPort(&myCPort) without DrawString */
	CHECK("active port dirty fields sync to Carbon on SetPort switch",
		raw && raw->text_font == 77 && raw->pen_mode == 10 && raw->pen_vis == -2
		&& raw->text_mode == 3 && raw->fg_index == 409 && raw->bk_index == 273
		&& raw->graf_procs == 0x00040080u);
	classic_put16(gm(MY_CPORT + CLASSIC_CGP_PNLOCHFRAC), 0x4000u);
	classic_put16(gm(MY_CPORT + CLASSIC_CGP_RGBBKCOLOR), 0xAAAAu);
	classic_put16(gm(MY_CPORT + CLASSIC_CGP_RGBBKCOLOR + 2u), 0xBBBBu);
	classic_put16(gm(MY_CPORT + CLASSIC_CGP_RGBBKCOLOR + 4u), 0xCCCCu);
	call_ptr(0xA873, 0);         /* SetPort(NULL) syncs active CGrafPort */
	raw = classic_grafport_to_carbon(&gp, gm(MY_CPORT));
	CHECK("CGrafPort pnLocHFrac and rgbBkColor sync on SetPort(NULL)",
		raw && raw->frac_hpen == 0x4000 && raw->bk_rgb.red == 0xAAAAu
		&& raw->bk_rgb.green == 0xBBBBu && raw->bk_rgb.blue == 0xCCCCu);
	call_ptr(0xA873, MY_PORT);
	*gm(STR_AT) = 1; *gm(STR_AT + 1) = 'A';
	call_ptr(0xA884, STR_AT);
	CHECK("switching back to MY_PORT preserves dirty txFont 77 across DrawString",
		qd_state.seen_font == 77 && classic_get16(gm(MY_PORT + CLASSIC_GP_TXFONT)) == 77);
	classic_put16(gm(MY_PORT + CLASSIC_GP_TXFONT), 78);
	classic_SetPort(gm(MY_CPORT));
	raw = classic_grafport_to_carbon(&gp, gm(MY_PORT));
	CHECK("direct classic_SetPort flushes active dirty txFont to Carbon", raw && raw->text_font == 78);
	classic_SetPort(gm(MY_PORT));
	classic_put16(gm(MY_PORT + CLASSIC_GP_TXFONT), 77);
	classic_SetPort(gm(MY_CPORT));
	classic_SetPort(gm(MY_PORT));

	/* 10. Stale wrapped Carbon port safety in SetPort, InitPort, and before-trap qd.thePort update. */
	raw = alloc_mock_port((struct classic_qd_rect){ 0, 0, 80, 120 });
	q_set_port(NULL, raw);
	gw_shadow = call_get_port();
	raw->live = 0; qd_state.live_count--;  /* Externally disposed without unwrapping */
	classic_grafport_before(&gp);
	CHECK("classic_grafport_before clears stale current wrapped port and qd.thePort",
		classic_get32(gm(THE_PORT_SLOT)) == 0 && classic_grafport_current(&gp) == 0 && qd_state.bad_access == 0);

	raw = alloc_mock_port((struct classic_qd_rect){ 0, 0, 80, 120 });
	q_set_port(NULL, raw);
	gw_shadow = call_get_port();
	raw->live = 0; qd_state.live_count--;
	call_ptr(0xA873, 0);  /* SetPort(NULL) with stale current wrapped port */
	CHECK("SetPort(NULL) removes stale current wrapped port cleanly",
		classic_get32(gm(THE_PORT_SLOT)) == 0 && qd_state.bad_access == 0);

	raw = alloc_mock_port((struct classic_qd_rect){ 0, 0, 80, 120 });
	q_set_port(NULL, raw);
	gw_shadow = call_get_port();
	raw->live = 0; qd_state.live_count--;
	call_ptr(0xAA01, gw_shadow);  /* InitCPort on stale current wrapped port */
	call_ptr(0xA873, MY_PORT);    /* SetPort(&myPort) with stale current */
	CHECK("InitCPort/SetPort reject stale current wrapped port and clear slot",
		classic_get32(gm(THE_PORT_SLOT)) == MY_PORT && call_get_port() == MY_PORT && qd_state.bad_access == 0);

	raw = alloc_mock_port((struct classic_qd_rect){ 0, 0, 80, 120 });
	gw_shadow = classic_grafport_wrap(&gp, raw, NULL, 1, 0);
	raw->live = 0; qd_state.live_count--;
	call_ptr(0xA873, gw_shadow);  /* SetPort to stale non-current wrapped target */
	call_ptr(0xAA01, gw_shadow);  /* InitCPort on stale non-current wrapped target */
	CHECK("SetPort/InitCPort reject stale non-current wrapped target without UAF and keep MY_PORT",
		call_get_port() == MY_PORT && qd_state.bad_access == 0);

	/* 11. Kind mismatch InitPort/InitCPort, double CloseCPort, re-open, negative SetOrigin, >16 ports. */
	call_ptr(0xA86D, MY_CPORT);  /* InitPort on CGrafPort */
	call_ptr(0xAA01, MY_PORT);   /* InitCPort on GrafPort */
	CHECK("mismatched InitPort/InitCPort keep txFont/pnLocHFrac intact",
		classic_get16(gm(MY_PORT + CLASSIC_GP_TXFONT)) == 77
		&& classic_get16(gm(MY_CPORT + CLASSIC_CGP_PNLOCHFRAC)) == 0x4000u);
	call_i16_i16(0xA878, -30, -40);  /* SetOrigin(-30, -40) */
	CHECK("negative SetOrigin updates portRect and portBits.bounds",
		rect_is(MY_PORT + CLASSIC_GP_PORTRECT, -40, -30, 440, 610)
		&& rect_is(MY_PORT + CLASSIC_GP_PORTBITS_BOUNDS, -40, -30, 440, 610));
	out = qd_state.live_count;
	call_ptr(0xA86F, MY_PORT);   /* re-open already-open MY_PORT */
	CHECK("re-opening already-open MY_PORT replaces backing port cleanly",
		qd_state.live_count == out && call_get_port() == MY_PORT);
	call_ptr(0xA87D, MY_PORT);   /* ClosePort */
	call_ptr(0xA86F, MY_PORT);   /* re-open closed MY_PORT */
	CHECK("re-opening closed MY_PORT succeeds", call_get_port() == MY_PORT && qd_state.live_count == out);
	call_ptr(0xAA02, MY_PORT);   /* the CloseCPort trap of the generated list closes a GrafPort too */
	call_ptr(0xAA02, MY_CPORT);
	call_ptr(0xAA02, MY_CPORT);  /* double CloseCPort */
	CHECK("CloseCPort closes either kind; double CloseCPort leaves 0 live ports", qd_state.live_count == 0 && call_get_port() == 0);

	{
		uint32_t multi[20];
		size_t i;
		for (i = 0; i < 20; i++) {
			multi[i] = 0x40000u + (uint32_t)i * CLASSIC_GRAFPORT_SIZE;
			call_ptr(0xA86F, multi[i]);
		}
		CHECK(">16 simultaneous OpenPort calls grow port map", qd_state.live_count == 20 && call_get_port() == multi[19]);
		call_ptr(0xA87D, multi[3]);  /* non-LIFO swap-remove */
		call_ptr(0xA873, multi[19]);
		CHECK("non-LIFO ClosePort preserves lookup of swapped-down last port",
			qd_state.live_count == 19 && call_get_port() == multi[19]);
		for (i = 0; i < 20; i++)
			if (i != 3) call_ptr(0xA87D, multi[i]);
		CHECK("closing all multi-ports leaves 0 live and 0 bad accesses",
			qd_state.live_count == 0 && qd_state.bad_access == 0);
	}

	/* randSeed. Random is a Darling function that advances Carbon's seed (the stand-in below does the same arithmetic as QDUtils.c's
	   generator: seed * 16807 mod 2^31 - 1); a program that stores qd.randSeed first must see its seed used, and one that reads the
	   global afterwards must see the advanced one. */
	{
		struct classic_error err;

		seed_qd = mock_qd;
		seed_qd.get_rand_seed = q_get_seed;
		seed_qd.set_rand_seed = q_set_seed;
		classic_grafport_free(&gp);
		CHECK("gp init with a seed", classic_grafport_init(&gp, &seed_qd, &mock_carbon, &env, &err) == CLASSIC_OK);
		carbon_seed = 1;
		classic_grafport_set_rand_seed_slot(&gp, gm(RAND_SEED_SLOT));
		CHECK("the slot starts as Carbon's seed", classic_get32(gm(RAND_SEED_SLOT)) == 1);
		classic_grafport_before(&gp);
		CHECK("before a trap, a slot equal to Carbon's seed changes nothing", carbon_seed == 1);
		carbon_seed = (int32_t)(((uint64_t)carbon_seed * 16807u) % 2147483647u);  /* Random runs inside the trap */
		classic_grafport_after(&gp);
		CHECK("after Random the global is the advanced seed", classic_get32(gm(RAND_SEED_SLOT)) == 16807u);
		classic_put32(gm(RAND_SEED_SLOT), 12345u);  /* randSeed := 12345 */
		classic_grafport_before(&gp);
		CHECK("a seed the 68k stored reaches Carbon before the trap", carbon_seed == 12345);
		carbon_seed = (int32_t)(((uint64_t)carbon_seed * 16807u) % 2147483647u);
		classic_grafport_after(&gp);
		CHECK("and Random continues from it", classic_get32(gm(RAND_SEED_SLOT)) == (uint32_t)(((uint64_t)12345 * 16807u) % 2147483647u));
		classic_put32(gm(RAND_SEED_SLOT), 0x80000000u);
		classic_grafport_before(&gp);
		CHECK("a seed above 2^31 is kept as the 32-bit value it is", (uint32_t)carbon_seed == 0x80000000u);
		classic_grafport_set_rand_seed_slot(&gp, NULL);
		classic_put32(gm(RAND_SEED_SLOT), 7);
		carbon_seed = 99;
		classic_grafport_before(&gp);
		classic_grafport_after(&gp);
		CHECK("without a slot nothing is synchronised", carbon_seed == 99 && classic_get32(gm(RAND_SEED_SLOT)) == 7);
	}

	/* 13. OpenCPort while the current device is one the program made: the port draws into a copy of that device's pixel map, with the
	   device's color table (Inside Macintosh: Imaging With QuickDraw, "InitCPort"); with the main screen current nothing changes. */
	{
		struct classic_error err;
		uint8_t *dpm = gm(DEVICE_PM_AT);
		const uint8_t *given;

		device_qd = mock_qd;
		device_qd.device_pixmap = q_device_pixmap;
		device_qd.set_port_pixmap = q_set_port_pixmap;
		classic_grafport_free(&gp);
		CHECK("gp init with a device", classic_grafport_init(&gp, &device_qd, &mock_carbon, &env, &err) == CLASSIC_OK);
		classic_grafport_install(&gp);
		classic_mirror_attach_qd(&mir, &gp);
		memset(dpm, 0, CLASSIC_PIXMAP_SIZE);
		classic_put32(dpm, DEVICE_PIXELS_AT);
		classic_put16(dpm + CLASSIC_PM_ROWBYTES, 0x8000u | 152u);
		classic_put16(dpm + CLASSIC_PM_BOUNDS + 4, 150u);
		classic_put16(dpm + CLASSIC_PM_BOUNDS + 6, 150u);
		classic_put16(dpm + CLASSIC_PM_PIXELSIZE, 8u);
		classic_put16(dpm + CLASSIC_PM_CMPCOUNT, 1u);
		classic_put16(dpm + CLASSIC_PM_CMPSIZE, 8u);
		classic_put32(dpm + PM_PMTABLE, DEVICE_CTAB);
		device_set = 0;
		given_pm_calls = 0;
		call_ptr(0xAA00, MY_CPORT);  /* OpenCPort(&myCPort), the main screen current */
		CHECK("with the main screen current, OpenCPort gives the port no pixel map of a device", given_pm_calls == 0);
		call_ptr(0xAA01, MY_CPORT);  /* CloseCPort */
		device_set = 1;
		call_ptr(0xAA00, MY_CPORT);  /* OpenCPort(&myCPort), the program's device current */
		given = given_pm_calls ? gm(given_pm_guest) : NULL;
		CHECK("OpenCPort gives the port a copy of the current device's pixel map", given != NULL && given != dpm
			&& classic_get32(given) == DEVICE_PIXELS_AT && classic_get16(given + CLASSIC_PM_PIXELSIZE) == 8
			&& (classic_get16(given + CLASSIC_PM_ROWBYTES) & 0x3FFFu) == 152);
		CHECK("the copy has the handle of the device's color table", given != NULL && classic_get32(given + PM_PMTABLE) == DEVICE_CTAB);
		pm = classic_get32(gm(MY_CPORT + CLASSIC_CGP_PORTPIXMAP));
		pm_data = pm ? classic_get32(gm(pm)) : 0;
		CHECK("the record's portPixMap shows the device's map", pm_data != 0 && classic_get16(gm(pm_data + CLASSIC_PM_PIXELSIZE)) == 8
			&& classic_get32(gm(pm_data + PM_PMTABLE)) == DEVICE_CTAB);
		/* SetPortPix (Imaging With QuickDraw): the handle goes into portPixMap, and the port draws into its map */
		memcpy(gm(OWN_PM_AT), dpm, CLASSIC_PIXMAP_SIZE);
		classic_put32(gm(OWN_PM_AT), DEVICE_PIXELS_AT + 0x100u);
		classic_put32(gm(OWN_PM_HANDLE), OWN_PM_AT);
		given_pm_calls = 0;
		call_ptr(0xAA06, OWN_PM_HANDLE);  /* SetPortPix */
		CHECK("SetPortPix puts the handle into the portPixMap of the current CGrafPort",
			classic_get32(gm(MY_CPORT + CLASSIC_CGP_PORTPIXMAP)) == OWN_PM_HANDLE);
		CHECK("SetPortPix gives the port the pixel map", given_pm_calls == 1 && classic_get32(gm(given_pm_guest)) == DEVICE_PIXELS_AT + 0x100u);
		classic_put32(gm(OWN_PM_AT), 0);
		classic_put32(gm(OWN_PM_HANDLE + 4u), OWN_PM_AT);
		call_ptr(0xAA06, OWN_PM_HANDLE + 4u);  /* a map without pixels yet, as NewPixMap makes it */
		CHECK("a map without a base address goes into the record and changes no drawing", given_pm_calls == 1
			&& classic_get32(gm(MY_CPORT + CLASSIC_CGP_PORTPIXMAP)) == OWN_PM_HANDLE + 4u);
		call_ptr(0xAA06, 0);
		CHECK("SetPortPix(NULL) changes nothing", classic_get32(gm(MY_CPORT + CLASSIC_CGP_PORTPIXMAP)) == OWN_PM_HANDLE + 4u);
		call_ptr(0xAA01, MY_CPORT);  /* CloseCPort */
		call_ptr(0xA86F, MY_PORT);  /* OpenPort */
		out = classic_get32(gm(MY_PORT + 2u));
		classic_put32(gm(OWN_PM_AT), DEVICE_PIXELS_AT);
		call_ptr(0xAA06, OWN_PM_HANDLE);
		CHECK("SetPortPix leaves a GrafPort alone", given_pm_calls == 1 && classic_get32(gm(MY_PORT + 2u)) == out);
		call_ptr(0xA87D, MY_PORT);  /* ClosePort */
		device_set = 0;
	}

	/* 14. A color port whose record now holds a portPixMap handle into memory that is not mapped: the port does not take that map over. */
	{
		struct classic_error err;
		uint8_t *map = gm(HOLE_AT + 0x10u);

		stale_qd = mock_qd;
		stale_qd.set_port_pixmap = q_stale_port_pixmap;
		stale_env = env;
		stale_env.read_guest = hole_read_guest;
		classic_grafport_free(&gp);
		CHECK("gp init with a seam that reads guest memory", classic_grafport_init(&gp, &stale_qd, &mock_carbon, &stale_env, &err) == CLASSIC_OK);
		classic_grafport_install(&gp);
		classic_mirror_attach_qd(&mir, &gp);
		call_ptr(0xAA00, MY_CPORT);  /* OpenCPort(&myCPort) */
		stale_pm_calls = 0;
		/* a map that would be taken if it could be read: 8 bits, rows that hold its bounds */
		memset(map, 0, CLASSIC_PIXMAP_SIZE);
		classic_put32(map, IMAGE_AT);
		classic_put16(map + CLASSIC_PM_ROWBYTES, 0x8000u | 16u);
		classic_put16(map + CLASSIC_PM_BOUNDS + 4, 8u);
		classic_put16(map + CLASSIC_PM_BOUNDS + 6, 8u);
		classic_put16(map + CLASSIC_PM_PIXELSIZE, 8u);
		classic_put32(gm(STALE_HANDLE), HOLE_AT + 0x10u);
		classic_put32(gm(MY_CPORT + CLASSIC_CGP_PORTPIXMAP), STALE_HANDLE);
		classic_grafport_before(&gp);
		classic_grafport_after(&gp);
		CHECK("a pixel map in memory that is not mapped is not taken over", stale_pm_calls == 0);
		classic_put32(gm(MY_CPORT + CLASSIC_CGP_PORTPIXMAP), HOLE_AT + 0x40u);
		classic_grafport_before(&gp);
		classic_grafport_after(&gp);
		CHECK("nor is a handle that is in memory that is not mapped", stale_pm_calls == 0);
		/* the same map in mapped memory is taken */
		memcpy(gm(HOLE_END + 0x10u), map, CLASSIC_PIXMAP_SIZE);
		classic_put32(gm(STALE_HANDLE), HOLE_END + 0x10u);
		classic_put32(gm(MY_CPORT + CLASSIC_CGP_PORTPIXMAP), STALE_HANDLE);
		classic_grafport_before(&gp);
		classic_grafport_after(&gp);
		CHECK("the same map in mapped memory is taken over", stale_pm_calls == 1);
		call_ptr(0xAA01, MY_CPORT);  /* CloseCPort */
	}

	/* 15. A color port whose portPixMap handle and master pointer are in low memory: the 68k reads them from the low-memory block, and so does
	   the port; the host's own page zero is never read (a program's half-made port held such a handle) */
	{
		struct classic_error err;
		uint8_t *map = lowmem(LOW_MAP);

		stale_qd = mock_qd;
		stale_qd.set_port_pixmap = q_stale_port_pixmap;
		stale_env = env;
		stale_env.read_guest = low_read_guest;
		classic_grafport_free(&gp);
		CHECK("gp init with a seam that reads low memory", classic_grafport_init(&gp, &stale_qd, &mock_carbon, &stale_env, &err) == CLASSIC_OK);
		classic_grafport_install(&gp);
		classic_mirror_attach_qd(&mir, &gp);
		call_ptr(0xAA00, MY_CPORT);  /* OpenCPort(&myCPort) */
		stale_pm_calls = 0;
		memset(map, 0, CLASSIC_PIXMAP_SIZE);
		classic_put32(map, IMAGE_AT);
		classic_put16(map + CLASSIC_PM_ROWBYTES, 0x8000u | 16u);
		classic_put16(map + CLASSIC_PM_BOUNDS + 4, 8u);
		classic_put16(map + CLASSIC_PM_BOUNDS + 6, 8u);
		classic_put16(map + CLASSIC_PM_PIXELSIZE, 8u);
		memset(gm(LOW_MAP), 0, CLASSIC_PIXMAP_SIZE);  /* what a read that missed the block would find: no base address, not taken */
		classic_put32(lowmem(LOW_HANDLE), LOW_MAP);
		classic_put32(gm(LOW_HANDLE), 0);
		classic_put32(gm(MY_CPORT + CLASSIC_CGP_PORTPIXMAP), LOW_HANDLE);
		classic_grafport_before(&gp);
		classic_grafport_after(&gp);
		CHECK("a pixel map whose handle and master pointer are in low memory is read from the low-memory block", stale_pm_calls == 1);
		call_ptr(0xAA01, MY_CPORT);  /* CloseCPort */
	}

	classic_grafport_free(&gp);
	classic_mem_free(&mem);
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
