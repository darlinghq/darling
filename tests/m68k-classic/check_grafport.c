/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test for shadow GrafPort and CGrafPort (plan task T1a): caller-supplied and framework-allocated storage,
   GrafPort vs CGrafPort discrimination (portVersion 0xC000 vs portBits.rowBytes), two-way sync around QD traps
   (SetPort/PortSize/MovePortTo/SetOrigin -> shadow portRect/bounds; 68k writes to txFont/txSize/txFace/pnLoc/pnSize
   honoured by DrawString), and clean rejection of NULL, closed, mismatched, and invalid port handles. */
#include "classic_grafport.h"
#include "classic_mirror.h"
#include "glue_test.h"

#define PARTITION 0x10000u
#define APPL_LIMIT0 0x6E000u
#define HEAP_AT 0x90000u
#define MY_PORT 0x30000u
#define MY_CPORT 0x31000u
#define THE_PORT_SLOT 0x32000u
#define STR_AT 0x33000u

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

static struct {
	struct mock_port ports[16];
	struct mock_port *cur;
	unsigned live_count, new_calls, dispose_calls, ptr_disposes;
	size_t heap_used;
	int16_t seen_font, seen_size;
	uint8_t seen_face;
	struct classic_qd_point seen_pen_loc, seen_pen_size;
	struct classic_qd_rgb seen_fg;
	void (*during_draw)(void);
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
static void m_set_size(void *ctx, void *h, int32_t n) { (void)ctx; (void)h; (void)n; }
static int32_t m_hsize(void *ctx, void *h) { (void)ctx; (void)h; return 0; }
static void m_rel_res(void *ctx, void *h) { (void)ctx; (void)h; }

static const struct classic_carbon mock_carbon = {
	NULL, m_err0, m_set_err0, m_err0, m_set_err0, m_cur_res, m_use_res, NULL, m_set_load,
	m_new_ptr, m_new_ptr, m_dispose_ptr, m_dispose_ptr, m_set_size, m_hsize, m_rel_res,
};

static struct mock_port *alloc_mock_port(struct classic_qd_rect r)
{
	size_t i;
	for (i = 0; i < 16; i++) {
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

static void *q_new_port(void *ctx, struct classic_qd_rect *b) { (void)ctx; qd_state.new_calls++; return alloc_mock_port(*b); }
static void q_dispose_port(void *ctx, void *p)
{
	struct mock_port *mp = p;
	(void)ctx;
	if (mp && mp->live) { mp->live = 0; qd_state.live_count--; qd_state.dispose_calls++; }
}
static void q_set_port(void *ctx, void *p) { (void)ctx; qd_state.cur = p; }
static void *q_get_port(void *ctx) { (void)ctx; return qd_state.cur; }
static int q_is_valid(void *ctx, void *p) { (void)ctx; return p && ((struct mock_port *)p)->live; }
static void q_get_bounds(void *ctx, void *p, struct classic_qd_rect *o) { (void)ctx; *o = ((struct mock_port *)p)->port_rect; }
static void q_set_bounds(void *ctx, void *p, const struct classic_qd_rect *r) { (void)ctx; ((struct mock_port *)p)->port_rect = *r; }
static void q_get_pix_bounds(void *ctx, void *p, struct classic_qd_rect *o) { (void)ctx; *o = ((struct mock_port *)p)->pix_bounds; }
static void q_get_pen_loc(void *ctx, void *p, struct classic_qd_point *o) { (void)ctx; *o = ((struct mock_port *)p)->pen_loc; }
static void q_set_pen_loc(void *ctx, void *p, struct classic_qd_point pt) { (void)ctx; ((struct mock_port *)p)->pen_loc = pt; }
static void q_get_pen_size(void *ctx, void *p, struct classic_qd_point *o) { (void)ctx; *o = ((struct mock_port *)p)->pen_size; }
static void q_set_pen_size(void *ctx, void *p, struct classic_qd_point pt) { (void)ctx; ((struct mock_port *)p)->pen_size = pt; }
static int16_t q_get_pen_mode(void *ctx, void *p) { (void)ctx; return ((struct mock_port *)p)->pen_mode; }
static void q_set_pen_mode(void *ctx, void *p, int16_t m) { (void)ctx; ((struct mock_port *)p)->pen_mode = m; }
static int16_t q_get_pen_vis(void *ctx, void *p) { (void)ctx; return ((struct mock_port *)p)->pen_vis; }
static void q_set_pen_vis(void *ctx, void *p, int16_t v) { (void)ctx; ((struct mock_port *)p)->pen_vis = v; }
static int16_t q_get_font(void *ctx, void *p) { (void)ctx; return ((struct mock_port *)p)->text_font; }
static void q_set_font(void *ctx, void *p, int16_t f) { (void)ctx; ((struct mock_port *)p)->text_font = f; }
static uint8_t q_get_face(void *ctx, void *p) { (void)ctx; return ((struct mock_port *)p)->text_face; }
static void q_set_face(void *ctx, void *p, uint8_t f) { (void)ctx; ((struct mock_port *)p)->text_face = f; }
static int16_t q_get_tmode(void *ctx, void *p) { (void)ctx; return ((struct mock_port *)p)->text_mode; }
static void q_set_tmode(void *ctx, void *p, int16_t m) { (void)ctx; ((struct mock_port *)p)->text_mode = m; }
static int16_t q_get_tsize(void *ctx, void *p) { (void)ctx; return ((struct mock_port *)p)->text_size; }
static void q_set_tsize(void *ctx, void *p, int16_t s) { (void)ctx; ((struct mock_port *)p)->text_size = s; }
static void q_get_fg(void *ctx, void *p, struct classic_qd_rgb *o) { (void)ctx; *o = ((struct mock_port *)p)->fg_rgb; }
static void q_set_fg(void *ctx, void *p, const struct classic_qd_rgb *c) { (void)ctx; ((struct mock_port *)p)->fg_rgb = *c; }
static void q_get_bg(void *ctx, void *p, struct classic_qd_rgb *o) { (void)ctx; *o = ((struct mock_port *)p)->bk_rgb; }
static void q_set_bg(void *ctx, void *p, const struct classic_qd_rgb *c) { (void)ctx; ((struct mock_port *)p)->bk_rgb = *c; }
static void q_set_fgi(void *ctx, void *p, int32_t c) { (void)ctx; ((struct mock_port *)p)->fg_index = c; }
static void q_set_bgi(void *ctx, void *p, int32_t c) { (void)ctx; ((struct mock_port *)p)->bk_index = c; }
static int16_t q_get_frac(void *ctx, void *p) { (void)ctx; return ((struct mock_port *)p)->frac_hpen; }
static void q_set_frac(void *ctx, void *p, int16_t f) { (void)ctx; ((struct mock_port *)p)->frac_hpen = f; }
static int16_t q_get_chex(void *ctx, void *p) { (void)ctx; return ((struct mock_port *)p)->ch_extra; }
static uint32_t q_get_procs(void *ctx, void *p) { (void)ctx; return ((struct mock_port *)p)->graf_procs; }
static void q_set_procs(void *ctx, void *p, uint32_t g) { (void)ctx; ((struct mock_port *)p)->graf_procs = g; }

static const struct classic_qd_host mock_qd = {
	NULL, q_new_port, q_dispose_port, q_set_port, q_get_port, q_is_valid,
	q_get_bounds, q_set_bounds, q_get_pix_bounds,
	q_get_pen_loc, q_set_pen_loc, q_get_pen_size, q_set_pen_size,
	q_get_pen_mode, q_set_pen_mode, q_get_pen_vis, q_set_pen_vis,
	q_get_font, q_set_font, q_get_face, q_set_face, q_get_tmode, q_set_tmode, q_get_tsize, q_set_tsize,
	q_get_fg, q_set_fg, q_get_bg, q_set_bg, q_set_fgi, q_set_bgi, q_get_frac, q_set_frac, q_get_chex,
	q_get_procs, q_set_procs,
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
uint32_t TickCount(void) { return 0; }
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
	uint32_t out, vis, pm, pm_data, gw_shadow;
	struct mock_port *raw;

	setup();
	/* 1. OpenPort uses caller storage and initializes big-endian GrafPort fields. */
	memset(gm(MY_PORT), 0xAA, CLASSIC_GRAFPORT_SIZE);
	call_ptr(0xA86F, MY_PORT);  /* OpenPort(&myPort) */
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
	{
		uint32_t vis_data = (vis >= HEAP_AT && vis < HEAP_AT + 0x10000u) ? classic_get32(gm(vis)) : 0;
		CHECK("visRgn handle is valid with rgnSize 10",
			vis_data >= HEAP_AT && vis_data < HEAP_AT + 0x10000u && classic_get16(gm(vis_data)) == 10);
	}

	/* 2. OpenCPort uses caller storage and sets portVersion 0xC000 + portPixMap. */
	call_ptr(0xAA00, MY_CPORT);  /* OpenCPort(&myCPort) */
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
	call_ptr(0xA87D, MY_CPORT);  /* ClosePort on CGrafPort: rejected */
	call_ptr(0xAA02, MY_PORT);   /* CloseCPort on GrafPort: rejected */
	CHECK("mismatched ClosePort/CloseCPort leaves both ports live", qd_state.live_count == 2);
	out = qd_state.ptr_disposes;
	call_ptr(0xA87D, MY_PORT);   /* ClosePort(&myPort) */
	CHECK("ClosePort frees aux block, disposes Carbon port, clears thePort",
		qd_state.live_count == 1 && qd_state.ptr_disposes == out + 1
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
	call_ptr(0xAA02, MY_CPORT);  /* CloseCPort(&myCPort) */
	CHECK("CloseCPort closes CGrafPort", qd_state.live_count == 0);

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
	call_ptr(0xA873, 0);

	classic_grafport_free(&gp);
	classic_mem_free(&mem);
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
