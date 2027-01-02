/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Printing Manager of the classic layer (classic_print.c) over a mock of PrintCore, Core Graphics and the classic QuickDraw's port calls:
   the TPrint record that PrintDefault and PrValidate write (Inside Macintosh volume II, "The Printing Manager": TPrint, TPrInfo, TPrStl,
   TPrJob), the two dialogs, PrGeneral, the driver calls, the TPrDlg of PrStlInit and PrJobInit (over a mock of the Dialog Manager),
   a document of pages and what reaches the document, and the calls made out of order (PrError). The mock's papers
   are US Letter and A4 with a quarter inch of unprintable area on three sides and 40 points at the bottom, as PrintCore's generic printer has. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../ppc-cfm/cfm_low_probe.h"
#include "classic_be.h"
#include "classic_mem.h"
#include "classic_print.h"
#include "classic_test.h"

struct pm_rect { double top, left, bottom, right; };
struct pm_margins { double top, left, bottom, right; };
struct paper { double w, h; };
struct format { struct paper *paper; uint16_t orientation; double scale; };
struct settings { uint32_t copies, first, last, type; char url[200]; };

static struct paper letter = { 612, 792 }, a4 = { 595, 842 }, custom_papers[4];
static struct paper *papers[2] = { &letter, &a4 };
static int ncustom;
static int page_setup_accepts = 1, print_accepts = 1;
static int begin_calls, end_calls, page_begins, page_ends, document_open, begin_fails;
static struct settings begun;
static struct format begun_format;
static int ctx;
static unsigned image_w, image_h;
static uint8_t image_first_black, image_last_black, image_pixels_black;
static double dest_x, dest_y, dest_w, dest_h;
static int interpolation_none, draws;
static int port_opened, port_closed, bits_set;
static void *port_seen, *bitmap_seen;

int32_t PMCreateSession(void **s) { static int session; *s = &session; return 0; }
int32_t PMRelease(void *o) { (void)o; return 0; }
int32_t PMCreatePageFormat(void **f) { static struct format pool[64]; static int n; *f = &pool[n++ % 64]; memset(*f, 0, sizeof(struct format)); return 0; }
int32_t PMSessionDefaultPageFormat(void *s, void *f) { struct format *p = f; (void)s; p->paper = &letter; p->orientation = 1; p->scale = 100; return 0; }
int32_t PMSessionValidatePageFormat(void *s, void *f, uint8_t *c) { (void)s; (void)f; if (c) *c = 0; return 0; }
int32_t PMSessionGetCurrentPrinter(void *s, void **p) { static int printer; (void)s; *p = &printer; return 0; }
int32_t PMPrinterGetPaperList(void *p, void **l) { static int list; (void)p; *l = &list; return 0; }
long CFArrayGetCount(void *a) { (void)a; return 2; }
void *CFArrayGetValueAtIndex(void *a, long i) { (void)a; return papers[i]; }
int32_t PMPaperGetWidth(void *p, double *w) { *w = ((struct paper *)p)->w; return 0; }
int32_t PMPaperGetHeight(void *p, double *h) { *h = ((struct paper *)p)->h; return 0; }
int32_t PMPaperCreateCustom(void *pr, void *id, void *n, double w, double h, const struct pm_margins *m, void **out)
{
	(void)pr; (void)id; (void)n; (void)m;
	custom_papers[ncustom].w = w;
	custom_papers[ncustom].h = h;
	*out = &custom_papers[ncustom++ % 4];
	return 0;
}
int32_t PMCreatePageFormatWithPMPaper(void **f, void *p) { PMCreatePageFormat(f); ((struct format *)*f)->paper = p; ((struct format *)*f)->orientation = 1; ((struct format *)*f)->scale = 100; return 0; }
int32_t PMGetPageFormatPaper(void *f, void **p) { *p = ((struct format *)f)->paper; return 0; }
int32_t PMGetOrientation(void *f, uint16_t *o) { *o = ((struct format *)f)->orientation; return 0; }
int32_t PMSetOrientation(void *f, uint16_t o, uint8_t l) { (void)l; ((struct format *)f)->orientation = o; return 0; }
int32_t PMGetScale(void *f, double *s) { *s = ((struct format *)f)->scale; return 0; }
int32_t PMSetScale(void *f, double s) { ((struct format *)f)->scale = s; return 0; }
/* the margins of PrintCore's generic papers: 18 points on three sides and a bottom of 40 (A4: 41), turned with the orientation */
static void margins_of(const struct format *f, double *top, double *left, double *bottom, double *right, double *w, double *h)
{
	double bot = f->paper == &a4 ? 41 : f->paper == &letter ? 40 : 18;

	if (f->orientation == 2) {
		*left = 18; *top = 18; *right = bot; *bottom = 18; *w = f->paper->h; *h = f->paper->w;
	} else {
		*top = 18; *left = 18; *bottom = bot; *right = 18; *w = f->paper->w; *h = f->paper->h;
	}
}
int32_t PMGetAdjustedPageRect(void *f, struct pm_rect *r)
{
	double t, l, b, rt, w, h, k = 100 / ((struct format *)f)->scale;

	margins_of(f, &t, &l, &b, &rt, &w, &h);
	r->top = r->left = 0;
	r->bottom = (h - t - b) * k;
	r->right = (w - l - rt) * k;
	return 0;
}
int32_t PMGetAdjustedPaperRect(void *f, struct pm_rect *r)
{
	double t, l, b, rt, w, h, k = 100 / ((struct format *)f)->scale;

	margins_of(f, &t, &l, &b, &rt, &w, &h);
	r->top = -t * k;
	r->left = -l * k;
	r->bottom = (h - t) * k;
	r->right = (w - l) * k;
	return 0;
}
int32_t PMCreatePrintSettings(void **s) { static struct settings pool[16]; static int n; *s = &pool[n++ % 16]; memset(*s, 0, sizeof(struct settings)); return 0; }
int32_t PMCopyPrintSettings(void *a, void *b) { *(struct settings *)b = *(struct settings *)a; return 0; }
int32_t PMSessionDefaultPrintSettings(void *s, void *p) { struct settings *x = p; (void)s; memset(x, 0, sizeof *x); x->copies = 1; x->first = 1; x->last = 0x7FFFFFFF; x->type = 1; return 0; }
int32_t PMSessionValidatePrintSettings(void *s, void *p, uint8_t *c) { (void)s; (void)p; if (c) *c = 0; return 0; }
int32_t PMGetCopies(void *p, uint32_t *v) { *v = ((struct settings *)p)->copies; return 0; }
int32_t PMSetCopies(void *p, uint32_t v, uint8_t l) { (void)l; ((struct settings *)p)->copies = v; return 0; }
int32_t PMGetFirstPage(void *p, uint32_t *v) { *v = ((struct settings *)p)->first; return 0; }
int32_t PMSetFirstPage(void *p, uint32_t v, uint8_t l) { (void)l; ((struct settings *)p)->first = v; return 0; }
int32_t PMGetLastPage(void *p, uint32_t *v) { *v = ((struct settings *)p)->last; return 0; }
int32_t PMSetLastPage(void *p, uint32_t v, uint8_t l) { (void)l; ((struct settings *)p)->last = v; return 0; }
int32_t PMSessionGetDestinationType(void *s, void *p, uint16_t *t) { (void)s; *t = (uint16_t)((struct settings *)p)->type; return 0; }
int32_t PMSessionSetDestination(void *s, void *p, uint16_t t, void *fmt, void *url)
{
	struct settings *x = p;

	(void)s; (void)fmt;
	x->type = t;
	snprintf(x->url, sizeof x->url, "%s", (const char *)url);
	return 0;
}
static int dialog_copies = 3, dialog_first = 2, dialog_last = 5;
int32_t PMSessionPageSetupDialog(void *s, void *f, uint8_t *a)
{
	struct format *x = f;

	(void)s;
	*a = (uint8_t)page_setup_accepts;
	if (*a) {
		x->paper = &a4;
		x->orientation = 2;
	}
	return 0;
}
int32_t PMSessionPrintDialog(void *s, void *p, void *f, uint8_t *a)
{
	struct settings *x = p;

	(void)s; (void)f;
	*a = (uint8_t)print_accepts;
	if (*a) {
		x->copies = (uint32_t)dialog_copies;
		x->first = (uint32_t)dialog_first;
		x->last = (uint32_t)dialog_last;
		x->type = 2;
		snprintf(x->url, sizeof x->url, "%s", "from-dialog.pdf");
	}
	return 0;
}
int32_t PMSessionBeginCGDocumentNoDialog(void *s, void *p, void *f)
{
	(void)s;
	begin_calls++;
	if (begin_fails)
		return -9500;
	begun = *(struct settings *)p;
	begun_format = *(struct format *)f;
	document_open = 1;
	return 0;
}
int32_t PMSessionEndDocumentNoDialog(void *s) { (void)s; end_calls++; document_open = 0; return 0; }
int32_t PMSessionBeginPageNoDialog(void *s, void *f, const struct pm_rect *r) { (void)s; (void)f; (void)r; page_begins++; return 0; }
int32_t PMSessionEndPageNoDialog(void *s) { (void)s; page_ends++; return 0; }
int32_t PMSessionGetCGGraphicsContext(void *s, void **c) { (void)s; *c = &ctx; return 0; }
void *CFStringCreateWithCString(void *a, const char *s, uint32_t e) { (void)a; (void)e; return (void *)s; }
void *CFURLCreateFromFileSystemRepresentation(void *a, const uint8_t *p, long l, uint8_t d)
{
	static char url[200];

	(void)a; (void)d;
	memcpy(url, p, (size_t)l);
	url[l] = 0;
	return url;
}
void CFRelease(void *o) { (void)o; }

struct provider { const void *data; unsigned long size; void (*release)(void *, const void *, unsigned long); };
struct image { unsigned w, h; struct provider *provider; };
void *CGColorSpaceCreateDeviceGray(void) { static int space; return &space; }
void CGColorSpaceRelease(void *s) { (void)s; }
void *CGDataProviderCreateWithData(void *i, const void *d, unsigned long n, void (*r)(void *, const void *, unsigned long))
{
	static struct provider p;

	(void)i;
	p.data = d; p.size = n; p.release = r;
	return &p;
}
void CGDataProviderRelease(void *p) { (void)p; }
void *CGImageCreate(unsigned long w, unsigned long h, unsigned long bpc, unsigned long bpp, unsigned long bpr, void *space, uint32_t info, void *provider,
	const double *decode, uint8_t interpolate, int32_t intent)
{
	static struct image img;
	const uint8_t *g;
	unsigned long i;

	(void)space; (void)info; (void)decode; (void)interpolate; (void)intent;
	if (bpc != 8 || bpp != 8 || bpr != w)
		return NULL;
	img.w = (unsigned)w; img.h = (unsigned)h; img.provider = provider;
	g = img.provider->data;
	image_first_black = g[0] == 0;
	image_last_black = g[w * h - 1] == 0;
	image_pixels_black = 0;
	for (i = 0; i < w * h; i++)
		image_pixels_black += g[i] == 0;
	return &img;
}
void CGImageRelease(void *i) { struct image *x = i; x->provider->release(NULL, x->provider->data, x->provider->size); }
void CGContextSaveGState(void *c) { (void)c; }
void CGContextRestoreGState(void *c) { (void)c; }
void CGContextSetInterpolationQuality(void *c, int32_t q) { (void)c; interpolation_none = q == 1; }
struct cg_rect_d { double x, y, w, h; };
void CGContextDrawImage(void *c, struct cg_rect_d r, void *i)
{
	(void)c;
	image_w = ((struct image *)i)->w; image_h = ((struct image *)i)->h;
	dest_x = r.x; dest_y = r.y; dest_w = r.w; dest_h = r.h;
	draws++;
}

void classic_OpenPort(void *p) { port_opened++; port_seen = p; }
void classic_SetPort(void *p) { (void)p; }
void classic_SetPortBits(void *b) { bits_set++; bitmap_seen = b; }
static int16_t port_w, port_h;
void PortSize(int16_t w, int16_t h) { port_w = w; port_h = h; }
static int vis_set, clip_set; static int16_t vis_rect[4], clip_rect[4], rgn_rect[4];
void GetPort(void **p) { static int port; *p = &port; }
void *NewRgn(void) { static int rgn; return &rgn; }
void RectRgn(void *r, const int16_t *rect) { (void)r; memcpy(rgn_rect, rect, sizeof rgn_rect); }
void SetPortVisibleRegion(void *p, void *r) { (void)p; (void)r; vis_set++; memcpy(vis_rect, rgn_rect, sizeof vis_rect); }
void DisposeRgn(void *r) { (void)r; }
void ClipRect(const int16_t *rect) { clip_set++; memcpy(clip_rect, rect, sizeof clip_rect); }
void classic_ClosePort(void *p) { (void)p; port_closed++; }

/* the Dialog Manager: one window at a time, whose edit texts and radio values are kept by item number */
static uint8_t dlg_window[256], ditl[512], *ditl_master = ditl;
static char dlg_text[16][32];
static int16_t dlg_value[16];
static int dialogs_made, dialogs_disposed, dialog_visible;
void *NewHandle(int32_t size) { return size <= (int32_t)sizeof ditl ? &ditl_master : NULL; }
void DisposeHandle(void *h) { (void)h; }
/* The list of items has the layout of a 'DITL' resource: an item's length byte counts its text only, and an odd text is followed by a pad
   byte that is not part of it (Inside Macintosh: Macintosh Toolbox Essentials, "The Item List Resource"). */
static void check_item_texts(void)
{
	int i, p = 2, count = classic_get16(ditl) + 1;

	for (i = 0; i < count; i++) {
		int n = ditl[p + 13];

		CHECK("an item's text does not include the pad byte", n == 0 || ditl[p + 14 + n - 1] != 0);
		p += 14 + ((n + 1) & ~1);
	}
}

void *NewDialog(void *s, const void *b, const uint8_t *t, uint8_t visible, int16_t proc, void *behind, uint8_t go_away, int32_t ref_con, void *items)
{
	(void)s; (void)b; (void)t; (void)proc; (void)behind; (void)go_away; (void)ref_con; (void)items;
	check_item_texts();
	dialogs_made++;
	dialog_visible = visible;
	memset(dlg_text, 0, sizeof dlg_text);
	memset(dlg_value, 0, sizeof dlg_value);
	return dlg_window;
}
void DisposeDialog(void *d) { (void)d; dialogs_disposed++; }
void ModalDialog(void *f, int16_t *item) { (void)f; *item = 1; }
void GetDialogItem(void *d, int16_t item, int16_t *type, void **handle, void *box)
{
	(void)d;
	*type = 0;
	*handle = (void *)(uintptr_t)item;
	memset(box, 0, 8);
}
void GetDialogItemText(void *h, uint8_t *text) { const char *s = dlg_text[(uintptr_t)h]; text[0] = (uint8_t)strlen(s); memcpy(text + 1, s, text[0]); }
void SetDialogItemText(void *h, const uint8_t *text) { memcpy(dlg_text[(uintptr_t)h], text + 1, text[0]); dlg_text[(uintptr_t)h][text[0]] = 0; }
int16_t GetControlValue(void *c) { return dlg_value[(uintptr_t)c]; }
void SetControlValue(void *c, int16_t v) { dlg_value[(uintptr_t)c] = v; }
int32_t SetDialogDefaultItem(void *d, int16_t i) { (void)d; (void)i; return 0; }
int32_t SetDialogCancelItem(void *d, int16_t i) { (void)d; (void)i; return 0; }
void *GetDialogWindow(void *d) { return d; }
void ShowWindow(void *w) { (void)w; }
void SelectWindow(void *w) { (void)w; }

/* the record the program has: a handle to 120 bytes, in a low-memory block big enough for PrintErr */
static uint8_t lowmem[0x10000];
enum { RECORD_SIZE = 120 };
static uint8_t *record;
static void *hprint;

static uint16_t w16(int off) { return classic_get16(record + off); }
static int16_t s16(int off) { return (int16_t)classic_get16(record + off); }

/* Guest memory: a page at LOW_AT. In a window the Printing Manager finds the program's memory through the heap (classic_mem.h): blocks of the
   page, one after the other. Without one there is no heap, and a guest address is a host address. */
enum { LOW_AT = 0x30000000, LOW_SIZE = 0x200000 };

static struct classic_glue_env env;
static uint8_t *low;
static uint32_t low_used = 256;

static void *heap_new_ptr(void *c, int32_t size, int clear)
{
	uint8_t *p = low + low_used;

	(void)c; (void)clear;
	if ((uint32_t)size > LOW_SIZE - low_used)
		return NULL;
	low_used += ((uint32_t)size + 15) & ~15u;
	return memset(p, 0, (size_t)size);
}

static void heap_dispose_ptr(void *c, void *p) { (void)c; (void)p; }

int main(void)
{
	uint16_t row_bytes;
	int16_t rect[4];
	uint8_t *bits;
	void *port;
	static struct cfm_posix posix_state;
	static const struct classic_carbon carbon = { .new_ptr = heap_new_ptr, .dispose_ptr = heap_dispose_ptr };
	static struct classic_mem heap = { .carbon = &carbon, .env = &env };
	struct cfm_host host;
	uint8_t *pname;
	const int refused = cfm_test_guest_memory(&posix_state, &host, LOW_AT, LOW_SIZE, &low, &env.base);

	if (refused)
		return refused;
	pname = low;  /* the job's file name is a guest address */
	hprint = low + 128;
	*(uint8_t **)hprint = record = low + 136;
	if (env.base != NULL)
		classic_mem_install(&heap);
	memcpy(pname, "\007prt.pdf", 8);
	classic_print_bind(lowmem);

	/* PrOpen with a print session, and PrError */
	classic_pr_Open();
	CHECK("PrOpen leaves PrError noErr", classic_pr_Error() == 0);
	classic_pr_SetError(-5);
	CHECK("PrSetError sets what PrError returns", classic_pr_Error() == -5);
	classic_pr_DrvrOpen();
	classic_pr_DrvrClose();
	CHECK("PrDrvrOpen and PrDrvrClose end with noErr", classic_pr_Error() == 0);

	/* PrintDefault: the default paper (US Letter) at 72 dpi, the books' fields */
	memset(record, 0xEE, RECORD_SIZE);
	classic_pr_PrintDefault(hprint);
	CHECK("PrintDefault leaves noErr", classic_pr_Error() == 0);
	CHECK("iPrVersion is 7", w16(0) == 7);
	CHECK("the device word is the LaserWriter's number in the high byte", (w16(24) >> 8) == 3 && w16(2) == w16(24));
	CHECK("the paper is 1320 by 1020 120ths of an inch (iPageV, iPageH)", w16(26) == 1320 && w16(28) == 1020);
	CHECK("the resolution is 72 dpi both ways", w16(4) == 72 && w16(6) == 72);
	CHECK("rPage is the printable area from (0,0): 576 wide, 734 high", s16(8) == 0 && s16(10) == 0 && s16(12) == 734 && s16(14) == 576);
	CHECK("rPaper encloses it: the unprintable area is negative above and left", s16(16) == -18 && s16(18) == -18 && s16(20) == 774 && s16(22) == 594);
	CHECK("prInfoPT is prInfo", !memcmp(record + 32, record + 2, 14));
	CHECK("the job is one copy of every page in a draft loop, not from the user", s16(62) == 1 && s16(64) == 9999 && s16(66) == 1 && record[68] == 0 && record[69] == 0);
	CHECK("the unused fields of the job and prXInfo are zero", !memcmp(record + 70, (uint8_t[12]){ 0 }, 12) && !memcmp(record + 46, (uint8_t[16]){ 0 }, 16));
	CHECK("the orientation is portrait and the scale 100 percent", w16(82) == 0 && w16(84) == 100);

	/* PrValidate: a valid record is left alone, a bad one is put right */
	CHECK("a valid record is not changed (FALSE)", classic_pr_Validate(hprint) == 0);
	classic_put16(record + 66, 0);
	classic_put16(record + 62, 0);
	classic_put16(record + 64, 0);
	CHECK("a record with no copies and no page range is changed (TRUE)", classic_pr_Validate(hprint) == 1);
	CHECK("copies is 1 and the range every page", s16(62) == 1 && s16(64) == 9999 && s16(66) == 1);
	classic_put16(record + 82, 1);
	CHECK("a landscape record is changed (rectangles turned)", classic_pr_Validate(hprint) == 1 || s16(14) == 734);
	CHECK("landscape: the page is 734 wide and 576 high, the orientation kept", s16(12) == 576 && s16(14) == 734 && w16(82) == 1);
	CHECK("a validated record is stable", classic_pr_Validate(hprint) == 0);
	classic_put16(record + 82, 0);
	classic_put16(record + 84, 50);
	classic_pr_Validate(hprint);
	CHECK("a scale of 50 percent doubles the page rectangle: 1152 by 1468", s16(12) == 1468 && s16(14) == 1152 && w16(84) == 50);

	/* a record that the driver did not write (another version, the rest whatever the memory held) gets the defaults */
	for (int i = 0; i < 120; i++)
		record[i] = (uint8_t)(0xE5 + 7 * i);
	CHECK("an invalid record is changed (TRUE)", classic_pr_Validate(hprint) == 1);
	CHECK("it has the version of the driver and the default job", w16(0) == 7 && s16(62) == 1 && s16(64) == 9999 && s16(66) == 1 && record[68] == 0);
	CHECK("and the default page and orientation", s16(12) == 734 && s16(14) == 576 && w16(82) == 0 && w16(84) == 100);
	CHECK("after which it is valid", classic_pr_Validate(hprint) == 0);
	classic_put16(record + 84, 0);
	classic_pr_Validate(hprint);
	CHECK("a scale of 0 is 100 percent", w16(84) == 100 && s16(12) == 734);

	/* paper sizes: a paper of the printer is found by its size, another size is a custom paper */
	classic_put16(record + 26, 1403);
	classic_put16(record + 28, 992);
	classic_pr_Validate(hprint);
	CHECK("A4 (1403 by 992) is the printer's A4: the page is 559 by 783 points", s16(12) == 783 && s16(14) == 559 && w16(26) == 1403 && ncustom == 0);
	classic_put16(record + 26, 1200);
	classic_put16(record + 28, 900);
	classic_pr_Validate(hprint);
	CHECK("a paper no printer has is a custom paper of that size (720 by 540 points)", ncustom == 1 && custom_papers[0].w == 540 && custom_papers[0].h == 720
		&& s16(12) == 684 && s16(14) == 504 && w16(26) == 1200 && w16(28) == 900);
	classic_pr_PrintDefault(hprint);

	/* a document: pages are drawn in the port's bitmap and reach the document */
	classic_pr_PrintDefault(hprint);
	classic_put32(record + 74, cg_guest(&env, pname));
	record[68] = 1;
	CHECK("the printing port is not made before PrOpenDoc", port_opened == 0);
	port = classic_pr_OpenDoc(hprint, NULL, NULL);
	CHECK("PrOpenDoc returns a port and leaves noErr", port != NULL && classic_pr_Error() == 0);
	CHECK("the port was opened, made current and given the page image as portBits", port_opened == 1 && port_seen == port && bits_set == 1 && bitmap_seen != NULL);
	CHECK("the document of a spool loop goes to the file the job names", begin_calls == 1 && document_open && begun.type == 2 && !strcmp(begun.url, "prt.pdf"));
	CHECK("the document has the page format of the record (letter)", begun_format.paper == &letter);
	CHECK("the port rectangle is the page rectangle: PortSize 576 by 734", port_w == 576 && port_h == 734);
	CHECK("the visible and clip regions are the page rectangle (0,0,734,576)", vis_set == 1 && clip_set == 1 && vis_rect[2] == 734 && vis_rect[3] == 576 && clip_rect[2] == 734 && clip_rect[3] == 576);
	CHECK("fOurPtr and fOurBits are set for a port the Printing Manager made", ((uint8_t *)port)[176] == 1 && ((uint8_t *)port)[177] == 1);
	CHECK("a second PrOpenDoc fails with PrError set", classic_pr_OpenDoc(hprint, NULL, NULL) == NULL && classic_pr_Error() != 0);
	classic_pr_SetError(0);
	bits = classic_pr_page_image(port, &row_bytes, rect);
	CHECK("the page image covers rPage: 576 by 734 pixels, 72 bytes a row", bits != NULL && rect[0] == 0 && rect[1] == 0 && rect[2] == 734 && rect[3] == 576 && row_bytes == 72);
	classic_pr_ClosePage(port);
	CHECK("PrClosePage before PrOpenPage is an error", classic_pr_Error() != 0 && page_ends == 0);
	classic_pr_SetError(0);
	classic_pr_OpenPage(port, NULL);
	CHECK("PrOpenPage begins a page", page_begins == 1 && classic_pr_Error() == 0);
	bits[0] = 0x80;
	bits[(size_t)row_bytes * 733 + 71] = 0x01;
	bits[(size_t)row_bytes * 100 + 10] = 0xFF;
	classic_pr_ClosePage(port);
	CHECK("PrClosePage ends the page and draws its image", page_ends == 1 && draws == 1 && classic_pr_Error() == 0);
	CHECK("the image is the page rectangle: 576 by 734, black where the bits are set (first and last pixel, ten more)", image_w == 576 && image_h == 734
		&& image_first_black && image_last_black && image_pixels_black == 10);
	CHECK("it is drawn at the page's place on the paper, 576 by 734 points, from the left margin and above the bottom margin of 40", dest_x == 18 && dest_y == 40
		&& dest_w == 576 && dest_h == 734);
	CHECK("without smoothing", interpolation_none);
	classic_pr_OpenPage(port, NULL);
	classic_pr_OpenPage(port, NULL);
	CHECK("PrOpenPage in a page is an error", classic_pr_Error() != 0);
	classic_pr_SetError(0);
	CHECK("a new page starts white", bits[0] == 0 && bits[(size_t)row_bytes * 100 + 10] == 0);
	classic_pr_ClosePage(port);
	classic_pr_CloseDoc(port);
	CHECK("PrCloseDoc ends the document, closes the port and noErr", end_calls == 1 && !document_open && port_closed == 1 && classic_pr_Error() == 0);
	CHECK("the pages of the document: two", page_begins == 2 && page_ends == 2);
	classic_pr_CloseDoc(port);
	CHECK("PrCloseDoc with no document is an error", classic_pr_Error() != 0);
	classic_pr_SetError(0);
	classic_pr_PicFile(hprint, NULL, NULL, NULL, NULL);
	CHECK("PrPicFile has nothing to print and is noErr", classic_pr_Error() == 0);

	/* PrStlDialog: Cancel leaves the record, OK writes the new page setup */
	page_setup_accepts = 0;
	{
		uint8_t before[120];

		memcpy(before, record, sizeof before);
		CHECK("Page Setup cancelled answers FALSE", classic_pr_StlDialog(hprint) == 0);
		CHECK("a cancelled Page Setup leaves the record as it was", !memcmp(before, record, sizeof before));
	}
	page_setup_accepts = 1;
	CHECK("Page Setup accepted answers TRUE", classic_pr_StlDialog(hprint) == 1);
	CHECK("the record has the new paper (A4) and orientation (landscape): the page is 783 by 559", w16(26) == 1403 && w16(82) == 1 && s16(12) == 559 && s16(14) == 783);
	classic_pr_PrintDefault(hprint);

	/* PrJobDialog */
	print_accepts = 0;
	CHECK("Print cancelled answers FALSE and leaves one copy", classic_pr_JobDialog(hprint) == 0 && s16(66) == 1 && s16(62) == 1);
	print_accepts = 1;
	CHECK("Print accepted answers TRUE", classic_pr_JobDialog(hprint) == 1);
	CHECK("the job has the dialog's copies and its page range, from the user", s16(66) == 3 && s16(62) == 2 && s16(64) == 5 && record[69] == 1);
	dialog_first = 1;
	dialog_last = 0x7FFFFFFF;
	CHECK("a dialog with every page gives 1 to 9999 and not from the user", classic_pr_JobDialog(hprint) == 1 && s16(62) == 1 && s16(64) == 9999 && record[69] == 0);

	/* PrJobMerge */
	{
		uint8_t other[120], *master2 = other;
		void *h2 = &master2;

		memset(other, 0, sizeof other);
		classic_pr_JobMerge(hprint, h2);
		CHECK("PrJobMerge copies the job (copies and page range) and nothing of the page setup", classic_get16(other + 66) == 3 && classic_get16(other + 24 + 2) == 0);
	}

	/* the Job dialog's destination is the document's when the job names no file; a scale shows in the size of the page's image */
	classic_put32(record + 74, 0);
	record[68] = 0;
	classic_put16(record + 84, 50);
	classic_pr_Validate(hprint);
	port = classic_pr_OpenDoc(hprint, NULL, NULL);
	CHECK("the document goes where the Job dialog said (a file)", port != NULL && begun.type == 2 && !strcmp(begun.url, "from-dialog.pdf"));
	bits = classic_pr_page_image(port, &row_bytes, rect);
	classic_pr_OpenPage(port, NULL);
	classic_pr_ClosePage(port);
	CHECK("at 50 percent the page rectangle is 1152 by 1468 pixels and covers the same area on the paper (576 by 734 points)", image_w == 1152 && image_h == 1468
		&& dest_w == 576 && dest_h == 734 && dest_x == 18 && dest_y == 40);
	classic_pr_CloseDoc(port);

	/* a document that cannot be started */
	begin_fails = 1;
	CHECK("PrOpenDoc fails with a NIL port and PrError when the document cannot be begun", classic_pr_OpenDoc(hprint, NULL, NULL) == NULL && classic_pr_Error() == -36);
	begin_fails = 0;

	/* NIL and wild records */
	classic_pr_SetError(0);
	CHECK("PrValidate of a NIL handle is FALSE and sets memFullErr", classic_pr_Validate(NULL) == 0 && classic_pr_Error() == -108);
	classic_pr_PrintDefault(NULL);
	CHECK("PrintDefault of a NIL handle sets memFullErr", classic_pr_Error() == -108);
	CHECK("PrStlDialog and PrJobDialog of a NIL handle are FALSE", classic_pr_StlDialog(NULL) == 0 && classic_pr_JobDialog(NULL) == 0);
	CHECK("PrOpenDoc of a NIL handle is NIL", classic_pr_OpenDoc(NULL, NULL, NULL) == NULL);
	CHECK("PrValidate of a handle in low memory is FALSE", classic_pr_Validate(cg_host(&env, 0x100)) == 0);
	{
		uint8_t **wild = (uint8_t **)(low + 64);

		*wild = cg_host(&env, 0x100);
		CHECK("so is one of a handle whose block is there", classic_pr_Validate(wild) == 0);
	}

	/* PrGeneral: its records hold the print handle as a 4-byte address, so the handle is in the low page */
	{
		uint8_t data[128];
		uint8_t **low_master = (uint8_t **)(pname + 64);

		*low_master = record;
		classic_pr_SetError(0);
		classic_pr_PrintDefault(hprint);

		memset(data, 0xEE, sizeof data);
		classic_put16(data, 4);  /* getRslDataOp */
		classic_pr_General(data);
		CHECK("getRslDataOp: noErr, one 72 by 72 resolution and no range", classic_pr_Error() == 0 && classic_get16(data + 2) == 0 && classic_get16(data + 18) == 1
			&& classic_get16(data + 20) == 72 && classic_get16(data + 22) == 72 && classic_get32(data + 10) == 0 && classic_get32(data + 14) == 0);
		memset(data, 0, sizeof data);
		classic_put16(data, 99);
		classic_pr_General(data);
		CHECK("an unknown opcode gives opNotImpl in iError", classic_get16(data + 2) == 2 && classic_pr_Error() == 0);
		classic_put16(data, 5);  /* setRslOp */
		classic_put32(data + 8, cg_guest(&env, low_master));
		classic_put16(data + 12, 300);
		classic_put16(data + 14, 300);
		classic_pr_General(data);
		CHECK("setRslOp of a resolution there is not gives noSuchRsl", classic_get16(data + 2) == 1);
		classic_put16(data + 12, 72);
		classic_put16(data + 14, 72);
		classic_pr_General(data);
		CHECK("setRslOp of 72 by 72 is accepted", classic_get16(data + 2) == 0);
		classic_put16(data, 8);  /* getRotnOp */
		classic_put16(record + 82, 1);
		classic_pr_General(data);
		CHECK("getRotnOp says the record is landscape", classic_get16(data + 2) == 0 && data[12] == 1);
		classic_put16(record + 82, 0);
	}

	/* the driver calls */
	CHECK("PrDrvrVers is the version of the records", classic_pr_DrvrVers() == 7);
	CHECK("PrDrvrDCE is NIL", classic_pr_DrvrDCE() == NULL);
	classic_pr_CtlCall(7, 0x10000, 0, 0);
	CHECK("PrCtlCall accepts a reset", classic_pr_Error() == 0);
	classic_pr_CtlCall(5, 0, 0, 0);
	CHECK("PrCtlCall refuses output", classic_pr_Error() == -17);

	/* PrJobInit and PrStlInit: a TPrDlg */
	{
		uint8_t *dlg;

		classic_pr_PrintDefault(hprint);
		classic_put16(record + 66, 2);
		dlg = classic_pr_JobInit(hprint);
		CHECK("PrJobInit returns a TPrDlg of a hidden dialog with noErr", dlg != NULL && classic_pr_Error() == 0 && dialogs_made == 1 && !dialog_visible);
		CHECK("its default item is 1 and fDoIt and fDone are clear", classic_get16(dlg + 168) == 1 && dlg[182] == 0 && dlg[183] == 0);
		CHECK("pItemProc, pFltrProc and hPrintUsr are set", classic_get32(dlg + 174) != 0 && classic_get32(dlg + 170) != 0
			&& classic_get32(dlg + 174) != classic_get32(dlg + 170) && classic_get32(dlg + 178) == cg_guest(&env, hprint));
		CHECK("iNumFst and iNumLst are the record's page range", classic_get16(dlg + 200) == 1 && classic_get16(dlg + 202) == 9999);
		CHECK("the copies are in the dialog", !strcmp(dlg_text[4], "2") && dlg_text[6][0] == 0);
		classic_put16(record + 82, 1);
		dlg = classic_pr_StlInit(hprint);
		CHECK("PrStlInit returns a TPrDlg with the orientation and scale shown", dlg != NULL && dialogs_made == 2 && dlg_value[5] == 1 && dlg_value[4] == 0
			&& !strcmp(dlg_text[7], "100"));
		CHECK("a second PrStlInit disposes of the first dialog", classic_pr_StlInit(hprint) != NULL && dialogs_disposed == 1);
		CHECK("PrJobInit of a NIL handle is NIL with memFullErr", classic_pr_JobInit(NULL) == NULL && classic_pr_Error() == -108);
		CHECK("PrDlgMain with no 68k engine to run the initialization is FALSE", classic_pr_DlgMain(hprint, 1) == 0 && classic_pr_Error() != 0);
	}

	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
