/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Standard File Package of the classic layer (classic_stdfile.c) over a mock of Navigation Services and of the file calls it makes: the
   records the package fills in (Inside Macintosh volume I and Files, "Standard File Package": SFReply, StandardFileReply), the file filter
   and the type list (numTypes), the dialog hook's first and last call, and a cancel. The layout of the records is the book's; the mock
   dialog "chooses" the file the test names. */
#include <stdint.h>
#include <stdio.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "classic_be.h"
#include "classic_stdfile.h"
#include "classic_test.h"
#include "classic_toolbox.h"

#define TYPE_FSS 0x66737320u
#define NFILES 3

/* The mock dialog: three files in the directory 100 of volume -100 */
static const struct { const char *name; uint32_t type; uint32_t size; } files[NFILES] = {
	{ "alpha", 0x54455854u, 5 }, { "hide", 0x54455854u, 9 }, { "beta", 0x50494354u, 7 } };
static int choose = -1;                 /* the file the user picks, -1 for Cancel */
static int offered[NFILES], nfilter;    /* what the object filter said of each file, and how often it ran */
static uint32_t seen_type_count;
static uint32_t seen_types[4];
static int seen_list, seen_put, seen_location;
static uint8_t message[64], saved_name[64];
static uint8_t chosen_spec[70];

static void make_spec(uint8_t spec[70], const char *name)
{
	memset(spec, 0, 70);
	classic_put16(spec, (uint16_t)-100);
	classic_put32(spec + 2, 100);
	spec[6] = (uint8_t)strlen(name);
	memcpy(spec + 7, name, strlen(name));
}

static int16_t mock_defaults(void *options)
{
	memset(options, 0, 1570);
	return 0;
}

static int16_t run_mock(const void *location, uint8_t *reply, const uint8_t *options, void *filter, void **types, void *ud, int put)
{
	int i;

	seen_put = put;
	seen_location = location != NULL;
	memcpy(message, options + 1290, 64);
	memcpy(saved_name, options + 1034, 64);
	seen_list = types != NULL && *types != NULL;
	seen_type_count = 0;
	if (seen_list) {
		const uint8_t *list = (const uint8_t *)*types;

		seen_type_count = classic_get16(list + 6);
		for (i = 0; i < (int)seen_type_count && i < 4; i++)
			seen_types[i] = classic_get32(list + 8 + 4 * i);
	}
	for (i = 0; i < NFILES; i++) {
		uint8_t spec[70], info[48];

		offered[i] = -1;
		if (filter == NULL)
			continue;
		memset(info, 0, sizeof info);
		make_spec(spec, files[i].name);
		classic_put32(info + 4, 3000000000u);
		classic_put32(info + 8, 3000000001u);
		classic_put32(info + 16, files[i].size);
		classic_put32(info + 24, files[i].type);
		classic_put32(info + 28, 0x74747874u);
		classic_put16(info + 32, 0x0100);
		offered[i] = ((uint8_t (*)(void *, void *, void *, int16_t))filter)(spec, info, ud, 0);
		nfilter++;
	}
	if (choose < 0)
		return -128;
	make_spec(chosen_spec, put ? "second" : files[choose].name);
	reply[2] = 1;
	reply[3] = put && choose == 1;
	return 0;
}

static int16_t mock_get(const void *location, void *reply, const void *options, void *event, void *preview, void *filter, void *types, void *ud)
{
	(void)event;
	(void)preview;
	return run_mock(location, reply, options, filter, types, ud, 0);
}

static int16_t mock_put(const void *location, void *reply, const void *options, void *event, uint32_t type, uint32_t creator, void *ud)
{
	(void)event;
	(void)type;
	(void)creator;
	return run_mock(location, reply, options, NULL, NULL, ud, 1);
}

static int16_t mock_dispose(void *reply) { (void)reply; return 0; }
static int16_t mock_nth(const void *list, int32_t index, uint32_t desired, uint32_t *keyword, uint32_t *type, void *ptr, int32_t max, int32_t *actual)
{
	(void)list; (void)index; (void)keyword; (void)max;
	*type = desired;
	memcpy(ptr, chosen_spec, 70);
	*actual = 70;
	return 0;
}
static int16_t mock_data(const void *desc, void *ptr, int32_t max) { memcpy(ptr, desc, (size_t)max < 70 ? (size_t)max : 70); return 0; }
static int16_t mock_create(uint32_t type, const void *data, int32_t size, void *desc) { (void)type; (void)data; (void)size; memset(desc, 0, 8); return 0; }
static int16_t mock_free(void *desc) { (void)desc; return 0; }
static int16_t mock_finfo(const void *spec, void *info)
{
	(void)spec;
	memset(info, 0, 16);
	classic_put32(info, 0x54455854u);
	classic_put32((uint8_t *)info + 4, 0x74747874u);
	classic_put16((uint8_t *)info + 8, 0x0100);
	return 0;
}
static int16_t mock_getvol(void *name, int16_t *vol, int32_t *dir) { (void)name; *vol = -100; *dir = 100; return 0; }
static int16_t mock_makespec2(int16_t vol, int32_t dir, const void *name, void *spec);

/* The Dialog Manager, QuickDraw and File Manager mocks of the dialog tests (below) */
static int dialog_manager;      /* the mock Dialog Manager is there: the dialog tests set it, the Navigation Services tests do not */
static void (*dialog_mock(const char *name))(void);

static void *mock_port;
static void mock_getport(void **port) { *port = mock_port; }
static void mock_setport(void *port) { mock_port = port; }
static void mock_setportdialogport(void *dialog) { mock_port = dialog; }
/* a dialog hook that draws in the dialog: it makes the dialog the current port */
static int16_t drawing_hook(int16_t item, void *dialog) { mock_port = dialog; return item; }

void (*classic_glue_import(const char *name))(void)
{
	if (!strcmp(name, "GetPort"))
		return (void (*)(void))mock_getport;
	if (!strcmp(name, "SetPort"))
		return (void (*)(void))mock_setport;
	if (dialog_manager && dialog_mock(name) != NULL)
		return dialog_mock(name);
	static const struct { const char *n; void (*f)(void); } t[] = {
		{ "NavGetFile", (void (*)(void))mock_get }, { "NavPutFile", (void (*)(void))mock_put }, { "NavDisposeReply", (void (*)(void))mock_dispose },
		{ "NavGetDefaultDialogOptions", (void (*)(void))mock_defaults }, { "AEGetNthPtr", (void (*)(void))mock_nth },
		{ "AEGetDescData", (void (*)(void))mock_data }, { "AECreateDesc", (void (*)(void))mock_create }, { "AEDisposeDesc", (void (*)(void))mock_free },
		{ "FSpGetFInfo", (void (*)(void))mock_finfo }, { "HGetVol", (void (*)(void))mock_getvol }, { "FSMakeFSSpec", (void (*)(void))mock_makespec2 } };
	size_t i;

	for (i = 0; i < sizeof t / sizeof t[0]; i++)
		if (!strcmp(t[i].n, name))
			return t[i].f;
	return NULL;
}


/* ---- The mock Dialog Manager: a dialog of the items the package asks for, driven by a script of what the user does ---- */
enum { MAXI = 16, STEPS = 16 };
struct mitem {
	int16_t hilite; uint8_t text[256]; int16_t type; uint8_t box[8]; void *proc; };
struct mdialog { int count; struct mitem item[MAXI]; int visible, disposed; };
static struct mdialog dlgs[4];
static int ndlg;
static int volumes_in_mock = 1;

static void *mock_newhandle(int32_t size) { uint8_t **h = calloc(1, sizeof *h); *h = calloc(1, (size_t)size); return h; }
static void mock_disposehandle(void *h) { (void)h; }

static void load_ditl(struct mdialog *d, const uint8_t *raw)
{
	int i, n = (int16_t)classic_get16(raw) + 1;

	d->count = n;
	raw += 2;
	for (i = 0; i < n; i++) {
		int len = raw[13];

		d->item[i].type = raw[12];
		memcpy(d->item[i].box, raw + 4, 8);
		/* the length byte counts the text only; an odd text is followed by a pad byte that is not part of it */
		d->item[i].text[0] = (uint8_t)len;
		memcpy(d->item[i].text + 1, raw + 14, (size_t)len);
		raw += 14 + ((len + 1) & ~1);
	}
}

static void *mock_newdialog(void *storage, const void *bounds, const uint8_t *title, uint8_t visible, int16_t proc, void *behind, uint8_t go,
	int32_t ref, void *items)
{
	struct mdialog *d = &dlgs[ndlg++];

	(void)storage; (void)bounds; (void)title; (void)proc; (void)behind; (void)go; (void)ref;
	memset(d, 0, sizeof *d);
	d->visible = visible;
	load_ditl(d, *(uint8_t **)items);
	return d;
}

static struct mdialog app_dialog_template;
static int app_dialog_id;
static int window_moves, window_centers;
static void mock_movewindow(void) { window_moves++; }
static int16_t mock_repositionwindow(void) { window_centers++; return 0; }

static void *mock_getnewdialog(int16_t id, void *storage, void *behind)
{
	struct mdialog *d;

	(void)storage; (void)behind;
	if (id != app_dialog_id)
		return NULL;
	d = &dlgs[ndlg++];
	*d = app_dialog_template;
	return d;
}
static void mock_disposedialog(void *d) { ((struct mdialog *)d)->disposed = 1; }

enum { S_ITEM, S_TYPE, S_CLICK, S_KEY, S_NULL };
struct step { int kind; int item; const char *text; int v, h; uint32_t when; };
static struct step script[STEPS];
static int nsteps, at_step;
static int mock_modal_calls;

static void mock_modaldialog(void *filter, int16_t *item)
{
	struct step *st;
	struct mdialog *d = &dlgs[ndlg - 1];
	uint8_t (*f)(void *, void *, int16_t *) = (uint8_t (*)(void *, void *, int16_t *))filter;
	uint8_t ev[16];

	while (d > dlgs && d->disposed)
		d--;
	mock_modal_calls++;
	*item = 0;
	/* A dialog that has used up the steps of the script would be given the last step again for ever (a dialog loop that
	   waits for an item the script never gives spins at full CPU): the user cancels instead, and the run fails. */
	if (at_step >= nsteps) {
		CHECK("the dialog asked for no more input than the script has steps (it is cancelled)", 0);
		*item = 2;
		return;
	}
	st = &script[at_step++];
	memset(ev, 0, sizeof ev);
	if (st->kind == S_ITEM) {
		*item = (int16_t)st->item;
	} else if (st->kind == S_TYPE) {
		struct mitem *it = &d->item[st->item - 1];

		it->text[0] = (uint8_t)strlen(st->text);
		memcpy(it->text + 1, st->text, it->text[0]);
		*item = (int16_t)st->item;
	} else if (f != NULL) {
		if (st->kind == S_CLICK) {
			scroll_part = (int16_t)st->item;  /* the part of the scroll bar the click is in, when it is in it */
			classic_put16(ev, 1);
			classic_put16(ev + 10, (uint16_t)st->v);
			classic_put16(ev + 12, (uint16_t)st->h);
			classic_put32(ev + 6, st->when);
		} else if (st->kind == S_KEY) {
			classic_put16(ev, 3);
			classic_put32(ev + 2, (uint32_t)st->item);
			classic_put32(ev + 6, st->when);
			classic_put16(ev + 14, (uint16_t)st->h);  /* the modifier keys */
		}
		if (!f(d, ev, item))
			*item = 0;
	}
}

static void mock_getdialogitem(void *dialog, int16_t n, int16_t *type, void **handle, void *box)
{
	struct mdialog *d = dialog;
	struct mitem *it = &d->item[n - 1];

	*type = it->type;
	*handle = (it->type & 0x7F) == 0 ? it->proc : (void *)it;
	memcpy(box, it->box, 8);
}
static void mock_hilitecontrol(void *control, int16_t state) { ((struct mitem *)control)->hilite = state; }
static int16_t mock_getcontrolhilite(void *control) { return ((struct mitem *)control)->hilite; }
static void mock_setdialogitem(void *dialog, int16_t n, int16_t type, void *handle, const void *box)
{
	struct mdialog *d = dialog;

	d->item[n - 1].type = type;
	d->item[n - 1].proc = handle;
	(void)box;
}
/* The scroll bar of the list, a control over its user item; the part a click is in is chosen by the script (scroll_part) */
static struct mscroll { int16_t value, max; int made, drawn; uint8_t box[8]; } scroll_bar;
static int16_t scroll_part;
struct mpoint { int16_t v, h; };
static void *mock_newcontrol(void *window, const void *bounds, const uint8_t *title, uint8_t visible, int16_t value, int16_t min, int16_t max,
	int16_t definition, int32_t refcon)
{
	(void)window; (void)title; (void)visible; (void)min; (void)refcon;
	memset(&scroll_bar, 0, sizeof scroll_bar);
	memcpy(scroll_bar.box, bounds, 8);
	scroll_bar.value = value;
	scroll_bar.max = max;
	scroll_bar.made = definition == 16;
	return &scroll_bar;
}
static void mock_setcontrolmaximum(void *control, int16_t max) { ((struct mscroll *)control)->max = max; }
static void mock_setcontrolvalue(void *control, int16_t value) { ((struct mscroll *)control)->value = value; }
static int16_t mock_getcontrolvalue(void *control) { return ((struct mscroll *)control)->value; }
static void mock_draw1control(void *control) { ((struct mscroll *)control)->drawn++; }
static int16_t mock_testcontrol(void *control, struct mpoint where) { (void)control; (void)where; return scroll_part; }
static int16_t mock_trackcontrol(void *control, struct mpoint where, void *action)
{
	(void)where; (void)action;
	if (scroll_part == 129)
		((struct mscroll *)control)->value = 2;  /* the scroll box is dragged there */
	return scroll_part;
}
static int unmounts, unmounted_volume;
static int16_t mock_unmountvol(const uint8_t *name, int16_t volume) { (void)name; unmounts++; unmounted_volume = volume; return 0; }

static void mock_getitemtext(void *handle, uint8_t *text) { memcpy(text, ((struct mitem *)handle)->text, ((struct mitem *)handle)->text[0] + 1u); }
static void mock_setitemtext(void *handle, const uint8_t *text) { memcpy(((struct mitem *)handle)->text, text, text[0] + 1u); }
static void mock_nop(void) {}
static int clip_gets, clip_sets;  /* the port's clip region: copies taken and put back */
static void *mock_newrgn(void) { static int region; return &region; }
static void mock_getclip(void *r) { (void)r; clip_gets++; }
static void mock_setclip(const void *r) { (void)r; clip_sets++; }
static int32_t mock_ok(void) { return 0; }
static void mock_selecttext(void *d, int16_t i, int16_t s, int16_t e) { (void)d; (void)i; (void)s; (void)e; }
static int drawn_count;
static char drawn[16][64];
static void mock_drawstring(const uint8_t *text)
{
	if (drawn_count < 16) {
		memcpy(drawn[drawn_count], text + 1, text[0]);
		drawn[drawn_count][text[0]] = 0;
		drawn_count++;
	}
}
static int16_t truncate_width, truncate_where;
static int16_t mock_truncstring(int16_t width, uint8_t *string, int16_t where)
{
	(void)string;
	truncate_width = width; truncate_where = where;
	return 0;
}
static void mock_drawdialog(void *dialog)
{
	struct mdialog *d = dialog;
	int i;

	drawn_count = 0;
	for (i = 0; i < d->count; i++)
		if ((d->item[i].type & 0x7F) == 0 && d->item[i].proc != NULL)
			((void (*)(void *, int16_t))d->item[i].proc)(d, (int16_t)(i + 1));
}
static void mock_globaltolocal(void *point) { (void)point; }

/* The folder: volume -100, directory 100: alpha (TEXT, 5 bytes), hide (TEXT, 9), beta (PICT), the folder sub (directory 200) */
static const struct { const char *name; uint32_t type; uint8_t dir; int32_t id; uint32_t size; } cat[] = {
	{ "alpha", 0x54455854u, 0, 0, 5 }, { "hide", 0x54455854u, 0, 0, 9 }, { "beta", 0x50494354u, 0, 0, 7 }, { "sub", 0, 1, 200, 0 } };
static int cat_dir_seen[64], cat_dirs_seen;
static int16_t last_cat_vol;
static int cat_many;  /* that many files in the folder, in place of the four above */
static int16_t mock_getcatinfo(void *block)
{
	uint8_t *pb = block;
	int16_t index = (int16_t)classic_get16(pb + 28);
	int32_t dir = (int32_t)classic_get32(pb + 48);
	uint8_t *name = pb + 108;      /* the package puts the name buffer right after the record, in one block (the address in the record is 32-bit) */

	last_cat_vol = (int16_t)classic_get16(pb + 22);
	if (cat_dirs_seen < 64)
		cat_dir_seen[cat_dirs_seen++] = dir;
	if (index == -1) {
		const char *own = dir == 200 ? "sub" : "folder";

		name[0] = (uint8_t)strlen(own);
		memcpy(name + 1, own, name[0]);
		classic_put32(pb + 100, dir == 200 ? 100 : 2);
		return 0;
	}
	if (dir != 100 && dir != 2 && dir != 200)
		return -43;
	if (dir == 200) {
		if (index != 1)
			return -43;
		name[0] = 3;
		memcpy(name + 1, "inn", 3);
		pb[30] = 0;
		classic_put32(pb + 32, 0x54455854u);
		return 0;
	}
	if (cat_many != 0) {
		if (index < 1 || index > cat_many)
			return -43;
		name[0] = 3;
		name[1] = 'f';
		name[2] = (uint8_t)('0' + (index - 1) / 10);
		name[3] = (uint8_t)('0' + (index - 1) % 10);
		pb[30] = 0;
		classic_put32(pb + 32, 0x54455854u);
		return 0;
	}
	if (index < 1 || index > 4)
		return -43;
	name[0] = (uint8_t)strlen(cat[index - 1].name);
	memcpy(name + 1, cat[index - 1].name, name[0]);
	pb[30] = cat[index - 1].dir ? 0x10 : 0;
	classic_put32(pb + 32, cat[index - 1].type);
	classic_put32(pb + 48, (uint32_t)cat[index - 1].id);
	classic_put32(pb + 54, cat[index - 1].size);
	return 0;
}
static int16_t mock_volinfo(int16_t vol, uint32_t index, int16_t *actual, uint32_t which, void *info, void *name, void *root)
{
	(void)vol; (void)which; (void)info; (void)name; (void)root;
	if (index > (uint32_t)volumes_in_mock)
		return -35;
	*actual = (int16_t)(-100 - (int)index + 1);
	return 0;
}
static int16_t last_spec_vol; static int32_t last_spec_dir; static char last_spec_name[64];
static const char *existing = "alpha";
static int16_t mock_makespec2(int16_t vol, int32_t dir, const void *name, void *spec)
{
	const uint8_t *n = name;

	last_spec_vol = vol; last_spec_dir = dir;
	memset(spec, 0, 70);
	classic_put16(spec, (uint16_t)vol);
	classic_put32((uint8_t *)spec + 2, (uint32_t)dir);
	if (n != NULL) {
		memcpy((uint8_t *)spec + 6, n, n[0] + 1u);
		memcpy(last_spec_name, n + 1, n[0]);
		last_spec_name[n[0]] = 0;
	}
	return n != NULL && n[0] == strlen(existing) && !memcmp(n + 1, existing, n[0]) ? 0 : (n != NULL && n[0] != 0 ? -43 : 0);
}

/* The type-select object of the Unicode Utilities and the strings it takes, for ASCII: the characters since the last flush, and the first
   item not before them, else the last */
static int16_t key_thresh = 30;
static int strings_alive, selectors_alive;
static char typed[64];
static int16_t mock_keythresh(void) { return key_thresh; }
static void *mock_cfstring(const void *allocator, const uint8_t *text, uint32_t encoding)
{
	char *out = calloc(1, 256);

	(void)allocator; (void)encoding;
	memcpy(out, text + 1, text[0]);
	strings_alive++;
	return out;
}
static void mock_cfrelease(const void *object) { strings_alive--; free((void *)object); }
static int32_t mock_tscreate(void *locale, int32_t variant, uint32_t options, void **selector)
{
	(void)locale; (void)variant; (void)options;
	*selector = typed;
	typed[0] = 0;
	selectors_alive++;
	return 0;
}
static int32_t mock_tsflush(void *selector) { ((char *)selector)[0] = 0; return 0; }
static int32_t mock_tsadd(void *selector, const void *text, double time, uint8_t *update)
{
	(void)time;
	strncat(selector, text, sizeof typed - strlen(selector) - 1);
	*update = 1;
	return 0;
}
static int32_t mock_tsfind(void *selector, uint32_t count, void *list, void *refcon, void *item_string, uint32_t *closest)
{
	uint8_t (*get)(uint32_t, void *, void *, void **, uint16_t *) = (uint8_t (*)(uint32_t, void *, void *, void **, uint16_t *))item_string;
	char best[256] = "";
	uint32_t i, found = count;

	for (i = 0; i < count; i++) {
		void *string = NULL;
		uint16_t options = 0;

		if (!get(i, list, refcon, &string, &options))
			break;
		if (strcasecmp(string, selector) >= 0 && (found == count || strcasecmp(string, best) < 0)) {
			found = i;
			strcpy(best, string);
		}
		if (options & 1)
			mock_cfrelease(string);
	}
	*closest = found < count ? found : count - 1;
	return 0;
}
static int32_t mock_tsrelease(void **selector) { *selector = NULL; selectors_alive--; return 0; }
static int frames;
static void mock_framerect(void) { frames++; }

static void (*dialog_mock(const char *name))(void)
{
	static const struct { const char *n; void (*f)(void); } t[] = {
		{ "NewHandle", (void (*)(void))mock_newhandle }, { "DisposeHandle", (void (*)(void))mock_disposehandle },
		{ "NewDialog", (void (*)(void))mock_newdialog }, { "GetNewDialog", (void (*)(void))mock_getnewdialog },
		{ "DisposeDialog", (void (*)(void))mock_disposedialog }, { "ModalDialog", (void (*)(void))mock_modaldialog },
		{ "GetDialogItem", (void (*)(void))mock_getdialogitem }, { "SetDialogItem", (void (*)(void))mock_setdialogitem },
		{ "GetDialogItemText", (void (*)(void))mock_getitemtext }, { "SetDialogItemText", (void (*)(void))mock_setitemtext },
		{ "SelectDialogItemText", (void (*)(void))mock_selecttext }, { "DrawDialog", (void (*)(void))mock_drawdialog },
		{ "NewControl", (void (*)(void))mock_newcontrol }, { "SetControlMaximum", (void (*)(void))mock_setcontrolmaximum },
		{ "SetControlValue", (void (*)(void))mock_setcontrolvalue }, { "GetControlValue", (void (*)(void))mock_getcontrolvalue },
		{ "Draw1Control", (void (*)(void))mock_draw1control }, { "TestControl", (void (*)(void))mock_testcontrol },
		{ "TrackControl", (void (*)(void))mock_trackcontrol }, { "UnmountVol", (void (*)(void))mock_unmountvol },
		{ "HiliteControl", (void (*)(void))mock_hilitecontrol }, { "GetControlHilite", (void (*)(void))mock_getcontrolhilite },
		{ "SetDialogDefaultItem", (void (*)(void))mock_ok }, { "SetDialogCancelItem", (void (*)(void))mock_ok },
		{ "GetDialogWindow", (void (*)(void))mock_ok }, { "ShowWindow", mock_nop }, { "SelectWindow", mock_nop }, { "MoveWindow", mock_movewindow },
		{ "RepositionWindow", (void (*)(void))mock_repositionwindow }, { "SetPortDialogPort", (void (*)(void))mock_setportdialogport }, { "GlobalToLocal", (void (*)(void))mock_globaltolocal },
		{ "TextFont", mock_nop }, { "TextSize", mock_nop }, { "EraseRect", mock_nop }, { "FrameRect", mock_framerect }, { "InvertRect", mock_nop },
		{ "PaintRect", mock_nop }, { "ClipRect", mock_nop }, { "NewRgn", (void (*)(void))mock_newrgn }, { "GetClip", (void (*)(void))mock_getclip },
		{ "SetClip", (void (*)(void))mock_setclip }, { "DisposeRgn", mock_nop }, { "MoveTo", mock_nop }, { "DrawString", (void (*)(void))mock_drawstring },
		{ "TruncString", (void (*)(void))mock_truncstring },
		{ "PBGetCatInfoSync", (void (*)(void))mock_getcatinfo }, { "FSGetVolumeInfo", (void (*)(void))mock_volinfo },
		{ "FSMakeFSSpec", (void (*)(void))mock_makespec2 }, { "LMGetKeyThresh", (void (*)(void))mock_keythresh },
		{ "CFStringCreateWithPascalString", (void (*)(void))mock_cfstring }, { "CFRelease", (void (*)(void))mock_cfrelease },
		{ "UCTypeSelectCreateSelector", (void (*)(void))mock_tscreate }, { "UCTypeSelectFlushSelectorData", (void (*)(void))mock_tsflush },
		{ "UCTypeSelectAddKeyToSelector", (void (*)(void))mock_tsadd }, { "UCTypeSelectFindItem", (void (*)(void))mock_tsfind },
		{ "UCTypeSelectReleaseSelector", (void (*)(void))mock_tsrelease } };
	size_t i;

	for (i = 0; i < sizeof t / sizeof t[0]; i++)
		if (!strcmp(t[i].n, name))
			return t[i].f;
	return NULL;
}

void *classic_glue_import_data(const char *name) { return (void *)(uintptr_t)classic_glue_import(name); }

static int hooks[4], nhooks;
static int16_t hook(int16_t item, void *dialog) { (void)dialog; if (nhooks < 4) hooks[nhooks++] = item; return item; }
static int scrolled[8], nscrolled;  /* the scroll bar's value after each click in it */
static int16_t scroll_hook(int16_t item, void *dialog)
{
	(void)dialog;
	if (item == 8 && nscrolled < 8)
		scrolled[nscrolled++] = scroll_bar.value;
	return item;
}
static int16_t hook_yd(int16_t item, void *dialog, void *yd) { (void)dialog; if (nhooks < 4) hooks[nhooks++] = item + (*(int *)yd); return item; }

static int filter_calls;
static uint8_t hide_hide(void *pb)
{
	filter_calls++;
	return classic_get32((uint8_t *)pb + 54) == 9;   /* ioFlLgLen: hides the file of 9 bytes ("hide") */
}
static uint8_t hide_all_yd(void *pb, void *yd) { (void)pb; return (uint8_t)(*(int *)yd != 0); }


/* ---- The Dialog Manager dialog (a hook, a modal filter or a dialog ID is given) ---- */
static int hook_items[16], nhook;
static uint8_t hook_name[256], hook_name_first[256];
static void *hook_dialog;
static int hook_cancel_on_save;
static int name_item = 7;

static void read_item_text(void *dialog, int item, uint8_t out[256])
{
	int16_t type;
	void *h;
	uint8_t box[8];

	mock_getdialogitem(dialog, (int16_t)item, &type, &h, box);
	mock_getitemtext(h, out);
}

static int16_t dhook(int16_t item, void *dialog)
{
	if (nhook < 16)
		hook_items[nhook++] = item;
	hook_dialog = dialog;
	if (dialog != NULL && item == -1)
		read_item_text(dialog, name_item, hook_name_first);
	if (dialog != NULL && item == 1)
		read_item_text(dialog, name_item, hook_name);
	if (item == 1 && hook_cancel_on_save)
		return 2;
	return item;
}

static int16_t dhook_yd(int16_t item, void *dialog, void *yd)
{
	if (nhook < 16)
		hook_items[nhook++] = item + *(int *)yd;
	(void)dialog;
	return item;
}

/* A hook that asks for the list to be rebuilt (sfHookRebuildList, 101) at its first null event */
static int rebuilds;
static int16_t rebuild_hook(int16_t item, void *dialog)
{
	(void)dialog;
	if (item == 100 && rebuilds == 1) {
		rebuilds = 0;
		return 101;
	}
	return item;
}

/* A hook that reads the reply record the Custom call was given (it is the data pointer): what it describes at each call */
static struct { uint8_t is_folder; uint8_t name[16]; uint32_t parent; int16_t vol; uint32_t type; } reply_seen[16];
static int nreply_seen;
static int16_t dhook_reply(int16_t item, void *dialog, void *yd)
{
	const uint8_t *r = yd;

	(void)dialog;
	if (nreply_seen < 16) {
		reply_seen[nreply_seen].is_folder = r[80];
		memcpy(reply_seen[nreply_seen].name, r + 12, 1u + (r[12] < 15 ? r[12] : 15u));
		reply_seen[nreply_seen].parent = classic_get32(r + 8);
		reply_seen[nreply_seen].vol = (int16_t)classic_get16(r + 6);
		reply_seen[nreply_seen].type = classic_get32(r + 2);
		nreply_seen++;
	}
	return item;
}

static int app_filter_calls, app_filter_what;
static void *app_filter_dialog;
static uint8_t app_modal_filter(void *dialog, void *event, int16_t *item)
{
	app_filter_calls++;
	app_filter_dialog = dialog;
	app_filter_what = (int16_t)classic_get16(event);
	if (app_filter_what == 3) {
		*item = 1;
		return 1;
	}
	return 0;
}

static void begin(const struct step *steps, int n)
{
	memcpy(script, steps, sizeof(struct step) * (size_t)n);
	nsteps = n;
	at_step = 0;
	ndlg = 0;
	nhook = 0;
	cat_dirs_seen = 0;
	drawn_count = 0;
	clip_gets = clip_sets = 0;
	hook_cancel_on_save = 0;
}

static int drawn_has(const char *name)
{
	int i;

	for (i = 0; i < drawn_count; i++)
		if (!strcmp(drawn[i], name))
			return 1;
	return 0;
}

static void dialog_tests(void)
{
	uint8_t sf[74], std[88], types[16], prompt[8] = { 7, 'S', 'a', 'v', 'e', ' ', 'a', 's' }, orig[5] = { 4, 'o', 'r', 'i', 'g' };
	struct step put_hook[] = { { S_NULL }, { S_TYPE, 7, "draft2" }, { S_ITEM, 1 } };

	dialog_manager = 1;
	memset(types, 0, sizeof types);
	classic_put32(types, 0x54455854u);

	/* SFPutFile with a dialog hook: a Dialog Manager dialog whose items are the book's; the hook sees the item hit and reads the name item */
	begin(put_hook, 3);
	memset(sf, 0xEE, sizeof sf);
	classic_sf_SFPutFile(0, prompt, orig, (void *)dhook, sf);
	CHECK("a hook gets a Dialog Manager dialog: the dialog pointer is not NIL", hook_dialog != NULL && ndlg == 1);
	CHECK("the hook is called with the first call, a null event, the name item, the save button and the last call",
		nhook == 5 && hook_items[0] == -1 && hook_items[1] == 100 && hook_items[2] == 7 && hook_items[3] == 1 && hook_items[4] == -2);
	CHECK("the name item (7) of SFPutFile holds the original name at the first call", hook_name_first[0] == 4 && !memcmp(hook_name_first + 1, "orig", 4));
	CHECK("the hook reads what the user typed in the name item when the save button (1) is hit", hook_name[0] == 6 && !memcmp(hook_name + 1, "draft2", 6));
	CHECK("SFPutFile replies good with the typed name", sf[0] == 1 && sf[10] == 6 && !memcmp(sf + 11, "draft2", 6));
	CHECK("the dialog is shown after the first call and disposed of at the end", dlgs[0].visible == 0 && dlgs[0].disposed);
	CHECK("the dialog has the standard items: a save button 1, a cancel button 2, a name field 7", dlgs[0].count >= 9 && (dlgs[0].item[0].type & 0x7F) == 4
		&& (dlgs[0].item[1].type & 0x7F) == 4 && (dlgs[0].item[6].type & 0x7F) == 16);

	/* a proposed name of odd length, which the item list pads: the name item holds the name and nothing else */
	{
		struct step cancel[] = { { S_ITEM, 2 } };
		uint8_t odd[4] = { 3, 'o', 'd', 'd' };

		begin(cancel, 1);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFPutFile(0, prompt, odd, (void *)dhook, sf);
		CHECK("a proposed name of odd length is not followed by the pad byte", hook_name_first[0] == 3 && !memcmp(hook_name_first + 1, "odd", 3));
	}

	/* Cancel (item 2) and a hook that turns Save into Cancel */
	{
		struct step cancel[] = { { S_ITEM, 2 } };

		begin(cancel, 1);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFPutFile(0, prompt, orig, (void *)dhook, sf);
		CHECK("the cancel button zeroes the reply; the hook still has its last call", !memcmp(sf, (uint8_t[74]){ 0 }, 74) && nhook == 3 && hook_items[2] == -2);
		begin((struct step[]){ { S_ITEM, 1 } }, 1);
		hook_cancel_on_save = 1;
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFPutFile(0, prompt, orig, (void *)dhook, sf);
		CHECK("the item the hook returns is the item the package acts on: Save turned into Cancel cancels", !memcmp(sf, (uint8_t[74]){ 0 }, 74));
	}

	/* A name that is taken: the package asks, the user declines, then saves under a new name; then accepts a replacement */
	{
		struct step taken[] = { { S_TYPE, 7, "alpha" }, { S_ITEM, 1 }, { S_ITEM, 2 }, { S_TYPE, 7, "fresh" }, { S_ITEM, 1 } };
		struct step replace[] = { { S_TYPE, 10, "alpha" }, { S_ITEM, 1 }, { S_ITEM, 1 } };
		int yd = 0;

		begin(taken, 5);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFPutFile(0, prompt, orig, (void *)dhook, sf);
		CHECK("a name that exists asks to replace it (a second dialog) and cancelling it keeps the dialog", ndlg == 2 && sf[0] == 1 && sf[10] == 5
			&& !memcmp(sf + 11, "fresh", 5));
		CHECK("the replace question is whole", dlgs[1].item[2].text[0] == 48
			&& !memcmp(dlgs[1].item[2].text + 1, "A file named \"alpha\" already exists. Replace it?", 48));
		begin(replace, 3);
		memset(std, 0xEE, sizeof std);
		classic_sf_CustomPutFile(prompt, orig, std, 0, 0, (void *)dhook_yd, NULL, NULL, NULL, &yd);
		CHECK("CustomPutFile: the System 7 name item (10); replacing an existing file sets sfReplacing", std[0] == 1 && std[1] == 1 && std[12] == 5
			&& !memcmp(std + 13, "alpha", 5));
		CHECK("CustomPutFile's dialog has twelve items, the name field is 10", dlgs[0].count == 12 && (dlgs[0].item[9].type & 0x7F) == 16);
	}

	/* SFGetFile: the list shows the folders and the files that pass the type list and the filter; a click selects, a double click opens */
	{
		struct step pick[] = { { S_KEY, 0x1F }, { S_CLICK, 0, NULL, 56, 20, 500 }, { S_ITEM, 1 } };
		struct step dbl[] = { { S_CLICK, 0, NULL, 56, 20, 100 }, { S_CLICK, 0, NULL, 56, 20, 110 } };
		struct step into[] = { { S_CLICK, 0, NULL, 70, 20, 100 }, { S_CLICK, 0, NULL, 70, 20, 105 }, { S_CLICK, 0, NULL, 40, 20, 900 }, { S_ITEM, 1 } };

		name_item = 7;
		begin(pick, 3);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFGetFile(0, NULL, (void *)hide_hide, -1, types, (void *)dhook, sf);
		CHECK("the open dialog's list item is a user item and its draw procedure ran: files shown, the file the filter hides is not",
			drawn_has("alpha") && drawn_has("beta") && drawn_has("sub") && !drawn_has("hide"));
		CHECK("the folder name is shortened in its middle to fit its box", truncate_where == 0x4000 && truncate_width > 0);
		CHECK("the file list draws with the clip region of its box and gives the port's clip region back", clip_gets > 0 && clip_gets == clip_sets);
			CHECK("the down arrow moves the selection, a click selects; Open (1) answers the selected file",
			sf[0] == 1 && sf[10] == 4 && !memcmp(sf + 11, "beta", 4));
		CHECK("the hook saw the first call, the clicks on the list (7), the open item and the last call",
			nhook == 5 && hook_items[0] == -1 && hook_items[1] == 7 && hook_items[2] == 7 && hook_items[3] == 1 && hook_items[4] == -2);
		begin(dbl, 2);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFGetFile(0, NULL, NULL, -1, types, (void *)dhook, sf);
		CHECK("a double click on a file is the Open button", sf[0] == 1 && sf[10] == 4 && !memcmp(sf + 11, "beta", 4));
		begin(into, 4);
		memset(std, 0xEE, sizeof std);
		classic_sf_CustomGetFile(NULL, 1, types, std, 0, 0, (void *)dhook_yd, NULL, NULL, NULL, (int[]){ 0 });
		{
			int k, saw = 0;

			for (k = 0; k < cat_dirs_seen; k++)
				saw |= cat_dir_seen[k] == 200;
			CHECK("a double click on a folder reads that folder (directory 200)", saw);
		}
		CHECK("the file in the folder is chosen: the specification has directory 200 and the name", std[0] == 1 && last_spec_dir == 200 && std[12] == 3
			&& !memcmp(std + 13, "inn", 3));
	/* With nothing selected (a folder without a file of the type) the Open button is dimmed: the Return key does nothing, and the hook does not hear of it */
	{
		uint8_t none[4] = { 'z', 'z', 'z', 'z' };
		struct step empty[] = { { S_CLICK, 0, NULL, 40, 20, 100 }, { S_CLICK, 0, NULL, 40, 20, 105 }, { S_ITEM, 1 }, { S_ITEM, 3 } };

		begin(empty, 4);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFGetFile(0, NULL, NULL, 1, none, (void *)dhook, sf);
		CHECK("Open with nothing selected does nothing: the dialog goes on until it is cancelled", sf[0] == 0 && dlgs[0].item[0].hilite == 255);
		CHECK("the hook is not given the item of the dimmed button", nhook > 2 && hook_items[nhook - 1] == -2 && hook_items[nhook - 2] == 3 && hook_items[nhook - 3] != 1);
	}
	/* A click in the folder's name and Command-Up Arrow show the folder that has the folder shown */
	{
		struct step up[] = { { S_CLICK, 0, NULL, 70, 20, 100 }, { S_CLICK, 0, NULL, 70, 20, 105 }, { S_CLICK, 0, NULL, 16, 20, 300 },
			{ S_CLICK, 0, NULL, 70, 20, 900 }, { S_CLICK, 0, NULL, 70, 20, 905 }, { S_KEY, 0x1E, NULL, 0, 0x100, 0 }, { S_ITEM, 3 } };
		static const int dirs[] = { 100, 200, 100, 200, 100 };
		int shown[64], n = 0, k;

		begin(up, 7);
		classic_sf_SFGetFile(0, NULL, NULL, 1, types, (void *)dhook, sf);
		for (k = 0; k < cat_dirs_seen; k++)
			if (n == 0 || shown[n - 1] != cat_dir_seen[k])
				shown[n++] = cat_dir_seen[k];
		CHECK("a click in the folder's name goes to its parent, and so does Command-Up Arrow", n == 5 && !memcmp(shown, dirs, sizeof dirs));
	}
	/* a hook that answers sfHookRebuildList has the folder shown read again */
	{
		struct step idle[] = { { S_NULL }, { S_ITEM, 3 } };
		int reads_without;

		rebuilds = 0;
		begin(idle, 2);
		classic_sf_SFGetFile(0, NULL, NULL, 1, types, (void *)rebuild_hook, sf);
		reads_without = cat_dirs_seen;
		rebuilds = 1;
		begin(idle, 2);
		classic_sf_SFGetFile(0, NULL, NULL, 1, types, (void *)rebuild_hook, sf);
		CHECK("the hook item sfHookRebuildList reads the folder again, and the dialog stays", rebuilds == 0 && cat_dirs_seen > reads_without && sf[0] == 0);
	}
	/* the reply of a Custom call describes the selection while its hook runs (sfFile, sfIsFolder), and (-1,-1) centers the dialog */
	{
		struct step look[] = { { S_CLICK, 0, NULL, 70, 20, 100 }, { S_CLICK, 0, NULL, 56, 20, 500 }, { S_ITEM, 2 } };

		nreply_seen = 0;
		window_moves = window_centers = 0;
		begin(look, 3);
		memset(std, 0xEE, sizeof std);
		classic_sf_CustomGetFile(NULL, 1, types, std, 128, 0xFFFFFFFFu, (void *)dhook_reply, NULL, NULL, NULL, std);
		CHECK("the hook is called with the first call, two clicks, the cancel button and the last call", nreply_seen == 5);
		CHECK("as the dialog comes up its first item is selected: sfFile is that file",
			reply_seen[0].is_folder == 0 && reply_seen[0].name[0] == 5 && !memcmp(reply_seen[0].name + 1, "alpha", 5) && reply_seen[0].parent == 100);
		CHECK("a folder selected: sfIsFolder is TRUE and sfFile is the folder (named, its parent the folder shown)",
			reply_seen[1].is_folder == 1 && reply_seen[1].name[0] == 3 && !memcmp(reply_seen[1].name + 1, "sub", 3) && reply_seen[1].parent == 100);
		CHECK("a file selected: sfIsFolder is FALSE, sfFile is the file and sfType its Finder type",
			reply_seen[2].is_folder == 0 && reply_seen[2].name[0] == 4 && !memcmp(reply_seen[2].name + 1, "hide", 4) && reply_seen[2].type == 0x54455854u);
		CHECK("the point (-1,-1) centers the dialog on the screen: it is repositioned, not moved to a place", window_centers == 1 && window_moves == 0);
	}
		begin((struct step[]){ { S_KEY, 0x1F }, { S_ITEM, 3 } }, 2);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFGetFile(0, NULL, NULL, 1, types, (void *)dhook, sf);
		CHECK("a type list limits the files: with numTypes 1 and TEXT, the PICT file is not offered but the TEXT files and the folder are",
			drawn_has("alpha") && drawn_has("hide") && drawn_has("sub") && !drawn_has("beta"));
	}

	/* Typing selects in the list: the name that starts with the characters typed, or follows them */
	{
		struct step h[] = { { S_KEY, 'h', NULL, 0, 0, 100 }, { S_ITEM, 1 } };
		struct step follow[] = { { S_KEY, 'c', NULL, 0, 0, 100 }, { S_ITEM, 1 } };
		struct step joined[] = { { S_KEY, 'b', NULL, 0, 0, 100 }, { S_KEY, 'a', NULL, 0, 0, 159 }, { S_ITEM, 1 } };
		struct step apart[] = { { S_KEY, 'b', NULL, 0, 0, 100 }, { S_KEY, 'a', NULL, 0, 0, 160 }, { S_ITEM, 1 } };
		struct step longer[] = { { S_KEY, 'b', NULL, 0, 0, 100 }, { S_KEY, 'a', NULL, 0, 0, 219 }, { S_ITEM, 1 } };
		struct step command[] = { { S_KEY, 'h', NULL, 0, 0x100, 100 }, { S_ITEM, 1 } };

		begin(h, 2);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFGetFile(0, NULL, NULL, -1, types, (void *)dhook, sf);
		CHECK("a letter typed in the open dialog selects the first name that starts with it", sf[0] == 1 && sf[10] == 4 && !memcmp(sf + 11, "hide", 4));
		CHECK("the hook is given the character as sfHookCharOffset plus its code", nhook > 1 && hook_items[1] == 0x1000 + 'h');
		begin(follow, 2);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFGetFile(0, NULL, NULL, -1, types, NULL, sf);
		CHECK("with no name that starts with it, the one that follows alphabetically", sf[0] == 1 && sf[10] == 4 && !memcmp(sf + 11, "hide", 4));
		begin(joined, 3);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFGetFile(0, NULL, NULL, -1, types, NULL, sf);
		CHECK("characters in quick succession make one string: \"ba\" is followed by beta", sf[0] == 1 && !memcmp(sf + 11, "beta", 4));
		begin(apart, 3);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFGetFile(0, NULL, NULL, -1, types, NULL, sf);
		CHECK("after twice KeyThresh the next character starts anew", sf[0] == 1 && sf[10] == 5 && !memcmp(sf + 11, "alpha", 5));
		key_thresh = 90;
		begin(longer, 3);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFGetFile(0, NULL, NULL, -1, types, NULL, sf);
		CHECK("a long KeyThresh keeps the string for 119 ticks", sf[0] == 1 && !memcmp(sf + 11, "beta", 4));
		longer[1].when = 220;
		begin(longer, 3);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFGetFile(0, NULL, NULL, -1, types, NULL, sf);
		CHECK("but not for 120", sf[0] == 1 && sf[10] == 5 && !memcmp(sf + 11, "alpha", 5));
		key_thresh = 30;
		begin(command, 2);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFGetFile(0, NULL, NULL, -1, types, NULL, sf);
		CHECK("a character with the Command key is not typed for the list", sf[0] == 1 && !memcmp(sf + 11, "alpha", 5));
		CHECK("the strings and the type-select objects are released", strings_alive == 0 && selectors_alive == 0);
	}

	/* In a save dialog the name field has the keyboard until Tab or a click gives it to the list */
	{
		struct step field[] = { { S_KEY, 'h', NULL, 0, 0, 100 }, { S_ITEM, 1 } };
		struct step list[] = { { S_KEY, 0x09, NULL, 0, 0, 100 }, { S_KEY, 'h', NULL, 0, 0, 200 }, { S_ITEM, 1 } };
		struct step back[] = { { S_KEY, 0x09, NULL, 0, 0, 100 }, { S_KEY, 0x09, NULL, 0, 0, 200 }, { S_KEY, 'h', NULL, 0, 0, 300 }, { S_ITEM, 1 } };
		struct step arrows[] = { { S_KEY, 0x09, NULL, 0, 0, 100 }, { S_KEY, 0x1F, NULL, 0, 0, 200 }, { S_KEY, 0x1F, NULL, 0, 0, 300 },
			{ S_ITEM, 1 } };
		int plain;

		begin(field, 2);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFPutFile(0, prompt, orig, NULL, sf);
		CHECK("a character typed while the name field has the keyboard does not select in the list", sf[0] == 1 && !memcmp(sf + 11, "orig", 4));
		frames = 0;
		begin(field, 2);
		classic_sf_SFPutFile(0, prompt, orig, NULL, sf);
		plain = frames;
		frames = 0;
		begin(list, 3);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFPutFile(0, prompt, orig, NULL, sf);
		CHECK("after Tab it does, and the file selected is the name to save under", sf[0] == 1 && sf[10] == 4 && !memcmp(sf + 11, "hide", 4));
		CHECK("the list that has the keyboard has a second frame", frames > plain);
		begin(back, 4);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFPutFile(0, prompt, orig, NULL, sf);
		CHECK("a second Tab gives the keyboard back to the name field", sf[0] == 1 && !memcmp(sf + 11, "orig", 4));
		begin(arrows, 4);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFPutFile(0, prompt, orig, NULL, sf);
		CHECK("the arrow keys move in the list of a save dialog that has the keyboard", sf[0] == 1 && sf[10] == 4 && !memcmp(sf + 11, "beta", 4));
	}

	/* The calls of the Dialog Manager's package have its dialog without a hook, a modal filter or a dialog ID: the keyboard of the open dialog (Return,
	   which ModalDialog turns into the default item, Open, chooses the first file, selected when the dialog comes up) */
	{
		struct step keys[] = { { S_ITEM, 1 } };
		int items_before;

		begin(keys, 1);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFGetFile(0, NULL, NULL, 1, types, NULL, sf);
		CHECK("SFGetFile without a hook has the Dialog Manager's dialog, not Navigation Services' panel", ndlg == 1 && mock_modal_calls > 0);
		CHECK("Open (what Return gives) as the dialog comes up chooses the first file of the list", sf[0] == 1 && sf[10] == 5 && !memcmp(sf + 11, "alpha", 5));
		{
			static int program_port;

			begin((struct step[]){ { S_ITEM, 3 } }, 1);
			mock_port = &program_port;
			classic_sf_SFGetFile(0, NULL, NULL, 1, types, (void *)drawing_hook, sf);
			CHECK("the port the program had current before SFGetFile is current again after it, not the dialog a hook made current (GUESS SF3)",
				mock_port == &program_port);
			begin((struct step[]){ { S_ITEM, 2 } }, 1);
			classic_sf_SFPutFile(0, prompt, orig, (void *)drawing_hook, sf);
			CHECK("and after SFPutFile", mock_port == &program_port);
			mock_port = NULL;
		}
		begin((struct step[]){ { S_ITEM, 1 } }, 1);
		memset(std, 0xEE, sizeof std);
		classic_sf_CustomGetFile(NULL, 1, types, std, 0, 0, NULL, NULL, NULL, NULL, NULL);
		CHECK("CustomGetFile without a hook has it too", ndlg == 1 && std[0] == 1 && std[12] == 5 && !memcmp(std + 13, "alpha", 5));
		begin((struct step[]){ { S_ITEM, 2 } }, 1);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFPutFile(0, prompt, orig, NULL, sf);
		CHECK("so has SFPutFile: its Cancel item (2) cancels", ndlg == 1 && !memcmp(sf, (uint8_t[74]){ 0 }, 74));
		begin((struct step[]){ { S_ITEM, 1 } }, 1);
		memset(std, 0xEE, sizeof std);
		classic_sf_StandardGetFile(NULL, 1, types, std);
		items_before = ndlg;
		CHECK("StandardGetFile keeps Navigation Services' panel (no dialog of the Dialog Manager)", items_before == 0);
	}

	/* The Drive button steps to the next volume */
	{
		struct step drive[] = { { S_ITEM, 6 }, { S_ITEM, 3 } };

		volumes_in_mock = 2;
		begin(drive, 2);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFGetFile(0, NULL, NULL, -1, types, (void *)dhook, sf);
		CHECK("the Drive button (6) lists the next volume's root; Cancel (3) of the open dialog ends", last_cat_vol == -101 && !memcmp(sf, (uint8_t[74]){ 0 }, 74));
		volumes_in_mock = 1;
	}

	/* The Eject button (5) is dimmed on the startup volume and ejects any other volume, after which the startup volume is shown */
	{
		struct step eject[] = { { S_ITEM, 5 }, { S_ITEM, 6 }, { S_ITEM, 3 } };

		volumes_in_mock = 2;
		unmounts = 0;
		begin((struct step[]){ { S_ITEM, 3 } }, 1);
		classic_sf_SFGetFile(0, NULL, NULL, -1, types, (void *)dhook, sf);
		CHECK("eject: dimmed while the startup volume is shown", dlgs[0].item[4].hilite == 255);
		begin((struct step[]){ { S_ITEM, 6 }, { S_ITEM, 3 } }, 2);
		classic_sf_SFGetFile(0, NULL, NULL, -1, types, (void *)dhook, sf);
		CHECK("eject: enabled for another volume", dlgs[0].item[4].hilite == 0);
		begin(eject, 3);
		classic_sf_SFGetFile(0, NULL, NULL, -1, types, (void *)dhook, sf);
		CHECK("eject: the button on the startup volume does nothing", unmounts == 0);
		begin((struct step[]){ { S_ITEM, 6 }, { S_ITEM, 5 }, { S_ITEM, 3 } }, 3);
		classic_sf_SFGetFile(0, NULL, NULL, -1, types, (void *)dhook, sf);
		CHECK("eject: the volume shown is unmounted and the startup volume is shown, with the button dimmed again",
			unmounts == 1 && unmounted_volume == -101 && last_cat_vol == -100 && dlgs[0].item[4].hilite == 255);
		volumes_in_mock = 1;
	}

	/* The scroll bar of the list is a control: inactive while the whole list is shown; an arrow moves the list by a row, the gray area by a page
	   (8 rows), and the scroll box moves it where it is dragged */
	{
		int v, h;

		begin((struct step[]){ { S_ITEM, 3 } }, 1);
		classic_sf_SFGetFile(0, NULL, NULL, -1, types, (void *)dhook, sf);
		CHECK("scroll bar: a control over item 8 of the open dialog, inactive for a short list", scroll_bar.made && scroll_bar.max == 0
			&& scroll_bar.drawn > 0 && !memcmp(scroll_bar.box, dlgs[0].item[7].box, 8));
		v = (int16_t)classic_get16(dlgs[0].item[7].box) + 5;
		h = (int16_t)classic_get16(dlgs[0].item[7].box + 2) + 5;
		cat_many = 20;
		nscrolled = 0;
		begin((struct step[]){ { S_CLICK, 21, NULL, v, h, 100 }, { S_CLICK, 21, NULL, v, h, 200 }, { S_CLICK, 20, NULL, v, h, 300 },
			{ S_CLICK, 23, NULL, v, h, 400 }, { S_CLICK, 22, NULL, v, h, 500 }, { S_CLICK, 129, NULL, v, h, 600 }, { S_ITEM, 3 } }, 7);
		classic_sf_SFGetFile(0, NULL, NULL, -1, types, (void *)scroll_hook, sf);
		CHECK("scroll bar: its range is the rows that do not fit", scroll_bar.max == 12);
		CHECK("scroll bar: down, down, up, page down, page up, drag", nscrolled == 6 && scrolled[0] == 1 && scrolled[1] == 2 && scrolled[2] == 1
			&& scrolled[3] == 9 && scrolled[4] == 1 && scrolled[5] == 2);
		cat_many = 0;
	}

	/* A modal filter procedure is called with the dialog and every event; the item it sets is acted on */
	{
		struct step key[] = { { S_KEY, 'x' } };

		begin(key, 1);
		app_filter_calls = 0;
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFPPutFile(0, prompt, orig, NULL, sf, 0, (void *)app_modal_filter);
		CHECK("SFPPutFile's modal filter gets the dialog and the key event, and its item 1 saves under the original name",
			app_filter_calls == 1 && app_filter_dialog == &dlgs[0] && app_filter_what == 3 && sf[0] == 1 && sf[10] == 4 && !memcmp(sf + 11, "orig", 4));
	}

	/* A dialog ID the program has a resource for is the dialog: the package finds the standard items in it */
	{
		struct step ok[] = { { S_ITEM, 1 } };
		int i;

		memset(&app_dialog_template, 0, sizeof app_dialog_template);
		app_dialog_template.count = 9;
		for (i = 0; i < 9; i++)
			app_dialog_template.item[i].type = 128;
		app_dialog_template.item[0].type = 4;
		app_dialog_template.item[1].type = 4;
		app_dialog_template.item[2].type = 8;  /* the prompt: static text */
		app_dialog_template.item[6].type = 16;
		app_dialog_template.item[6].text[0] = 4;
		memcpy(app_dialog_template.item[6].text + 1, "tmpl", 4);
		app_dialog_id = 128;
		begin(ok, 1);
		name_item = 7;
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFPPutFile(0, prompt, NULL, (void *)dhook, sf, 128, NULL);
		CHECK("SFPPutFile with a dialog ID uses the program's dialog (its name item holds 'tmpl') and installs the file list's draw procedure",
			sf[0] == 1 && sf[10] == 4 && !memcmp(sf + 11, "tmpl", 4) && dlgs[0].item[7].proc != NULL && hook_dialog == &dlgs[0]);
		begin(ok, 1);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFPPutFile(0, prompt, orig, (void *)dhook, sf, 128, NULL);
		CHECK("the prompt and file name of the caller go into the items of a dialog given by ID", sf[0] == 1 && sf[10] == 4 && !memcmp(sf + 11, "orig", 4)
			&& !memcmp(dlgs[0].item[2].text, prompt, prompt[0] + 1u));
		app_dialog_id = 0;
		begin(ok, 1);
		memset(sf, 0xEE, sizeof sf);
		classic_sf_SFPPutFile(0, prompt, orig, (void *)dhook, sf, 129, NULL);
		CHECK("a dialog ID without a resource has the built-in dialog", sf[0] == 1 && !memcmp(sf + 11, "orig", 4));
	}
	dialog_manager = 0;
}

/* A run that does not end by itself is a failure: the watchdog stops it. */
static void watchdog(int sig)
{
	static const char msg[] = "FAIL: the test did not finish in time (a dialog loop that never ends?)\n";

	(void)sig;
	if (write(2, msg, sizeof msg - 1) < 0)
		_exit(3);
	_exit(3);
}

int main(void)
{
	uint8_t std[88], sf[74], types[16], put_prompt[9] = { 8, 'S', 'a', 'v', 'e', ' ', 'a', 's', ':' }, put_name[6] = { 5, 'd', 'r', 'a', 'f', 't' };
	struct classic_tb *tb = classic_tb_process();
	int16_t wd1, wd2;

	signal(SIGALRM, watchdog);
	alarm(60);
	memset(types, 0, sizeof types);
	classic_put32(types, 0x54455854u);

	/* StandardGetFile: the file the user chose fills the StandardFileReply of the book */
	memset(std, 0xEE, sizeof std);
	choose = 0;
	classic_sf_StandardGetFile((void *)hide_hide, 1, types, std);
	CHECK("sfGood is TRUE and sfReplacing FALSE for a file that is chosen to be opened", std[0] == 1 && std[1] == 0);
	CHECK("sfType is the Finder type of the file", classic_get32(std + 2) == 0x54455854u);
	CHECK("sfFile is the file specification of the choice: volume, parent directory, name (offset 6, 70 bytes)",
		classic_get16(std + 6) == (uint16_t)-100 && classic_get32(std + 8) == 100 && std[12] == 5 && !memcmp(std + 13, "alpha", 5));
	CHECK("sfScript is the system script, sfFlags the Finder flags, sfIsFolder and sfIsVolume FALSE", classic_get16(std + 76) == 0
		&& classic_get16(std + 78) == 0x0100 && std[80] == 0 && std[81] == 0);
	CHECK("the type list went to Navigation Services as a list of the first numTypes types", seen_list && seen_type_count == 1 && seen_types[0] == 0x54455854u
		&& !seen_put);
	CHECK("the dialog starts in a directory (the default directory)", seen_location);
	CHECK("the file filter was called for each file, with the CInfoPBRec of the file: the file that it answers TRUE for is not offered",
		filter_calls == NFILES && offered[0] == 1 && offered[1] == 0 && offered[2] == 1);

	/* numTypes of -1: every type; of 0: none */
	choose = 1;
	memset(std, 0xEE, sizeof std);
	classic_sf_StandardGetFile(NULL, -1, types, std);
	CHECK("numTypes -1 passes no type list and no filter", !seen_list && offered[0] == -1 && std[0] == 1 && std[13] == 'h');
	classic_sf_StandardGetFile(NULL, 0, types, std);
	CHECK("numTypes 0 offers no file: the object filter says FALSE for each file", offered[0] == 0 && offered[1] == 0 && offered[2] == 0);

	/* Cancel: good is FALSE and the rest of the record zero */
	choose = -1;
	memset(std, 0xEE, sizeof std);
	classic_sf_StandardGetFile(NULL, -1, types, std);
	CHECK("a cancel is sfGood FALSE and zeroes all 88 bytes", !memcmp(std, (uint8_t[88]){ 0 }, 88));

	/* StandardPutFile: prompt and default name, and a replacing flag */
	choose = 1;
	memset(std, 0xEE, sizeof std);
	classic_sf_StandardPutFile(put_prompt, put_name, std);
	CHECK("the prompt is the message and the default name the name of the dialog", seen_put && message[0] == 8 && !memcmp(message + 1, "Save as:", 8)
		&& saved_name[0] == 5 && !memcmp(saved_name + 1, "draft", 5));
	CHECK("sfGood TRUE, sfReplacing as the dialog said, sfType 0, the name of the choice", std[0] == 1 && std[1] == 1 && classic_get32(std + 2) == 0
		&& std[12] == 6 && !memcmp(std + 13, "second", 6));

	/* SFGetFile and SFPutFile: the 74 bytes of the SFReply with a working directory reference number */
	choose = 0;
	memset(sf, 0xEE, sizeof sf);
	nhooks = 0;
	classic_sf_SFGetFile(0x00500060, put_prompt, NULL, -1, types, (void *)hook, sf);
	CHECK("SFReply: good TRUE, copy FALSE, fType the type of the file, version 0, fName the name", sf[0] == 1 && sf[1] == 0 && classic_get32(sf + 2) == 0x54455854u
		&& classic_get16(sf + 8) == 0 && sf[10] == 5 && !memcmp(sf + 11, "alpha", 5));
	wd1 = (int16_t)classic_get16(sf + 6);
	CHECK("vRefNum is a working directory reference number of the classic layer's table, for the directory of the file", wd1 >= CLASSIC_TB_WD_FIRST
		&& wd1 < 0 && wd1 == classic_tb_wd_ref(tb, -100, 100, 0));
	CHECK("the dialog hook is called with sfHookFirstCall (-1) before the dialog and sfHookLastCall (-2) after it", nhooks == 2 && hooks[0] == -1 && hooks[1] == -2);
	choose = 1;
	memset(sf, 0xEE, sizeof sf);
	classic_sf_SFPutFile(0, put_prompt, put_name, NULL, sf);
	wd2 = (int16_t)classic_get16(sf + 6);
	CHECK("SFPutFile: good TRUE, fType 0 and the name", sf[0] == 1 && classic_get32(sf + 2) == 0 && sf[10] == 6 && !memcmp(sf + 11, "second", 6) && wd2 == wd1);
	choose = -1;
	memset(sf, 0xEE, sizeof sf);
	classic_sf_SFPutFile(0, put_prompt, put_name, NULL, sf);
	CHECK("a cancel zeroes all 74 bytes of the SFReply", !memcmp(sf, (uint8_t[74]){ 0 }, 74));

	/* the Custom calls: the file filter and hook take the program's data pointer */
	{
		int yd = 0;

		choose = 0;
		nhooks = 0;
		memset(std, 0xEE, sizeof std);
		classic_sf_CustomGetFile((void *)hide_all_yd, 1, types, std, 0, 0, (void *)hook_yd, NULL, NULL, NULL, &yd);
		CHECK("CustomGetFile fills the StandardFileReply and calls the hook first and last", std[0] == 1 && std[13] == 'a' && nhooks == 2 && hooks[0] == -1
			&& hooks[1] == -2);
		CHECK("the filter of CustomGetFile is given the data pointer: with 0 it hides nothing", offered[0] == 1 && offered[1] == 1 && offered[2] == 1);
		yd = 1;
		classic_sf_CustomGetFile((void *)hide_all_yd, 1, types, std, 0, 0, (void *)hook_yd, NULL, NULL, NULL, &yd);
		CHECK("with 1 the data pointer's filter hides every file", offered[0] == 0 && offered[1] == 0 && offered[2] == 0);
		yd = 10;
		nhooks = 0;
		classic_sf_CustomPutFile(put_prompt, put_name, std, 0, 0, (void *)hook_yd, NULL, NULL, NULL, &yd);
		CHECK("CustomPutFile fills the reply and passes the data pointer to the hook", std[0] == 1 && nhooks == 2 && hooks[0] == -1 + 10 && hooks[1] == -2 + 10);
	}
	dialog_tests();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
