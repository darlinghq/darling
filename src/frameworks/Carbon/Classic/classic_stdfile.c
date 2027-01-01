/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Sources: Inside Macintosh volume I, "The Standard File Package" (SFReply, SFGetFile, SFPutFile, the file filter and dialog hook),
   volume IV and VI (SFPGetFile, SFPPutFile, StandardGetFile, StandardPutFile, CustomGetFile, CustomPutFile, StandardFileReply,
   the hook's first and last call); Inside Macintosh: Files, "Standard File Package"; Navigation Services Reference (NavGetFile,
   NavPutFile, the object filter and type list); Multiversal StdFilePkg.yaml and FileMgr.yaml (MIT) for the selectors, record layouts
   and CInfoPBRec. See classic_stdfile.h. */
#include "classic_stdfile.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "classic_be.h"
#include "classic_internal.h"
#include "classic_late.h"
#include "classic_mem.h"
#include "classic_nav.h"
#include "classic_toolbox.h"

#define TYPE_FSS 0x66737320u        /* 'fss ' */
#define TYPE_NONE 0x6E756C6Cu       /* 'null' */
#define TYPE_ANY 0x3F3F3F3Fu        /* '????' */
#define USER_CANCELED (-128)

/* The 68K records, in guest byte order (Multiversal StdFilePkg.yaml, FileMgr.yaml; 2-byte packing) */
enum {
	SFREPLY_SIZE = 74, SFR_GOOD = 0, SFR_COPY = 1, SFR_TYPE = 2, SFR_VREF = 6, SFR_VERSION = 8, SFR_NAME = 10, SFR_NAME_MAX = 63,
	STD_SIZE = 88, STD_GOOD = 0, STD_REPLACING = 1, STD_TYPE = 2, STD_FILE = 6, STD_SCRIPT = 76, STD_FLAGS = 78, STD_ISFOLDER = 80,
	STD_ISVOLUME = 81,
	FSSPEC_SIZE = 70, FSS_VREF = 0, FSS_PARID = 2, FSS_NAME = 6,
	CINFO_SIZE = 108, CI_NAMEPTR = 18, CI_VREF = 22, CI_ATTRIB = 30, CI_FNDRINFO = 32, CI_DIRID = 48, CI_LGLEN = 54, CI_PYLEN = 58,
	CI_CRDAT = 72, CI_MDDAT = 76, CI_PARID = 100,
	ROOT_DIR = 2, NUM_TYPES_MAX = 4, FNF_ERR = -43,
	HOOK_FIRST_CALL = -1, HOOK_LAST_CALL = -2,
};

typedef uint8_t (*sf_filter_fn)(void *pb);
typedef uint8_t (*sf_filter_yd_fn)(void *pb, void *your_data);
typedef int16_t (*sf_hook_fn)(int16_t item, void *dialog);
typedef int16_t (*sf_hook_yd_fn)(int16_t item, void *dialog, void *your_data);
typedef uint8_t (*sf_modal_fn)(void *dialog, void *event, int16_t *item);

#ifdef CLASSIC_LATE_BIND
CLASSIC_LATE(int16_t, AEGetNthPtr, (const void *list, int32_t index, uint32_t desired, uint32_t *keyword, uint32_t *type, void *ptr,
	int32_t maximum, int32_t *actual), (list, index, desired, keyword, type, ptr, maximum, actual))
CLASSIC_LATE(int16_t, AEGetDescData, (const void *desc, void *ptr, int32_t maximum), (desc, ptr, maximum))
CLASSIC_LATE(int16_t, AECreateDesc, (uint32_t type, const void *data, int32_t size, void *desc), (type, data, size, desc))
CLASSIC_LATE(int16_t, AEDisposeDesc, (void *desc), (desc))
CLASSIC_LATE(int16_t, FSpGetFInfo, (const void *spec, void *info), (spec, info))
CLASSIC_LATE(int16_t, HGetVol, (void *name, int16_t *volume, int32_t *dir), (name, volume, dir))
CLASSIC_LATE(int16_t, FSMakeFSSpec, (int16_t volume, int32_t dir, const void *name, void *spec), (volume, dir, name, spec))

struct request {
	int put;
	uint8_t *prompt, *name;        /* Pascal strings, or NULL */
	int16_t num_types;             /* -1: every type */
	const uint8_t *types;          /* the first num_types of the SFTypeList: OSTypes in guest byte order */
	sf_filter_fn filter;
	sf_filter_yd_fn filter_yd;
	sf_hook_fn hook;
	sf_hook_yd_fn hook_yd;
	sf_modal_fn modal_filter;      /* the program's modal filter procedure (SFPGetFile, SFPPutFile, CustomGetFile, CustomPutFile) */
	int16_t dialog_id;             /* the program's dialog (DLOG and DITL), 0 for the built-in one */
	uint32_t where;                /* the top left of the dialog, a Point; 0 for the default place */
	int custom;                    /* a Custom call: the item numbers of the System 7 dialog */
	int package;                   /* a call of the Dialog Manager's package (SF*GetFile, SF*PutFile, Custom*): always its dialog */
	void *your_data;
	uint8_t *pb, *pb_name;         /* the CInfoPBRec and the name it points at, in memory the 68K can reach */
	uint8_t *live_reply;           /* the program's StandardFileReply, which describes the selection while its dialog hook runs */
	const struct classic_glue_env *env;
};

/* A block that a 68K routine can reach (a 24-bit program reaches only the memory below 16 MiB: the classic heap's), else plain memory */
static void *guest_block(uint32_t size)
{
	struct classic_mem *m = classic_mem_peek();
	struct classic_carbon seam;

	if (m == NULL)
		return calloc(1, size);
	classic_mem_seam(m, &seam);
	return seam.new_ptr(seam.ctx, (int32_t)size, 1);
}

static void guest_free(void *p)
{
	struct classic_mem *m = classic_mem_peek();
	struct classic_carbon seam;

	if (p == NULL)
		return;
	if (m == NULL) {
		free(p);
		return;
	}
	classic_mem_seam(m, &seam);
	seam.dispose_ptr(seam.ctx, p);
}

static uint32_t guest_address(const struct request *rq, const void *p)
{
	return rq->env != NULL ? cg_guest(rq->env, p) : (uint32_t)(uintptr_t)p;
}

/* The object filter of Navigation Services: called for each file or folder the dialog may offer. A folder is always offered
   (Standard File shows folders to open); a file is offered unless the program's file filter says TRUE, which hides it. */
static uint8_t object_filter(void *item, void *info_p, void *user_data, int16_t mode)
{
	struct request *rq = user_data;
	const uint8_t *info = info_p;
	uint8_t spec[FSSPEC_SIZE];
	uint8_t *pb = rq->pb;
	uint32_t length;
	uint8_t hide;

	(void)mode;
	if (info == NULL || info[NAVINFO_ISFOLDER])
		return 1;
	if (!rq->put && rq->num_types == 0)  /* a list of no types offers no file */
		return 0;
	if ((rq->filter == NULL && rq->filter_yd == NULL) || rq->pb == NULL || rq->pb_name == NULL || AEGetDescData(item, spec, FSSPEC_SIZE) != 0)
		return 1;
	memset(pb, 0, CINFO_SIZE);
	memset(rq->pb_name, 0, 64);
	memcpy(rq->pb_name, spec + FSS_NAME, spec[FSS_NAME] <= 63u ? spec[FSS_NAME] + 1u : 1u);
	classic_put32(pb + CI_NAMEPTR, guest_address(rq, rq->pb_name));
	memcpy(pb + CI_VREF, spec + FSS_VREF, 2);
	memcpy(pb + CI_FNDRINFO, info + NAVINFO_TYPE, 4);       /* fdType, fdCreator, fdFlags */
	memcpy(pb + CI_FNDRINFO + 4, info + NAVINFO_CREATOR, 4);
	memcpy(pb + CI_FNDRINFO + 8, info + NAVINFO_FLAGS, 2);
	memcpy(pb + CI_PARID, spec + FSS_PARID, 4);
	length = classic_get32(info + NAVINFO_DATASIZE);
	classic_put32(pb + CI_LGLEN, length);
	classic_put32(pb + CI_PYLEN, length);
	classic_put32(pb + CI_CRDAT, classic_get32(info + NAVINFO_CREATED));
	classic_put32(pb + CI_MDDAT, classic_get32(info + NAVINFO_MODIFIED));
	hide = rq->filter_yd != NULL ? rq->filter_yd(pb, rq->your_data) : rq->filter(pb);
	return !hide;
}

static void call_hook(const struct request *rq, int16_t item)
{
	if (rq->hook_yd != NULL)
		rq->hook_yd(item, NULL, rq->your_data);
	else if (rq->hook != NULL)
		rq->hook(item, NULL);
}

/* SFSaveDisk and CurDirStore, in the low-memory block of the process: the 68K launch's, else the classic Toolbox state's (a PowerPC program). The
   block is NULL where there is none (a test host). */
static uint8_t *sf_globals(uint32_t *disk_at, uint32_t *dir_at)
{
	struct classic_mem *m = classic_mem_peek();
	struct classic_error err;
	uint8_t *block = m != NULL && m->lm != NULL ? m->lm->block : classic_tb_process()->lowmem;

	if (block == NULL || classic_lowmem_address("SFSaveDisk", 2, disk_at, &err) != CLASSIC_OK
		|| classic_lowmem_address("CurDirStore", 4, dir_at, &err) != CLASSIC_OK)
		return NULL;
	return block;
}

/* Leaves SFSaveDisk (the negated volume reference number) and CurDirStore on the directory the package last showed (Inside Macintosh
   volume IV, Standard File Package) */
static void set_sf_directory(int16_t vol, int32_t dir)
{
	uint32_t disk_at, dir_at;
	uint8_t *block = sf_globals(&disk_at, &dir_at);

	if (block == NULL)
		return;
	classic_put16(block + disk_at, (uint16_t)-vol);
	classic_put32(block + dir_at, (uint32_t)dir);
}

/* The directory the dialog starts in as a file specification descriptor in desc (8 bytes): the one SFSaveDisk and CurDirStore name, which is
   the folder that the program was launched from until a dialog has left another there. Returns 1 when desc holds a descriptor (to be disposed). */
static int start_location(uint8_t desc[8])
{
	uint32_t disk_at, dir_at;
	uint8_t *block = sf_globals(&disk_at, &dir_at);
	int16_t vol = block != NULL ? (int16_t)-classic_get16(block + disk_at) : 0;
	int32_t dir = block != NULL ? (int32_t)classic_get32(block + dir_at) : 0;
	uint8_t spec[FSSPEC_SIZE], empty[2] = { 0, 0 };

	if (vol == 0 || dir == 0) {
		if (!classic_tb_launch_directory(&vol, &dir) && HGetVol(NULL, &vol, &dir) != 0)
			return 0;
		set_sf_directory(vol, dir);
	}
	if (FSMakeFSSpec(vol, dir, empty, spec) != 0)
		return 0;
	return AECreateDesc(TYPE_FSS, spec, FSSPEC_SIZE, desc) == 0;
}

/* ---- The Dialog Manager's Standard File dialog (a hook, a modal filter or a dialog ID was given) ---- */

CLASSIC_LATE(void *, NewHandle, (int32_t size), (size))
CLASSIC_LATE_VOID(DisposeHandle, (void *handle), (handle))
CLASSIC_LATE(void *, NewDialog, (void *storage, const void *bounds, const uint8_t *title, uint8_t visible, int16_t proc, void *behind,
	uint8_t go_away, int32_t ref_con, void *items), (storage, bounds, title, visible, proc, behind, go_away, ref_con, items))
CLASSIC_LATE(void *, GetNewDialog, (int16_t id, void *storage, void *behind), (id, storage, behind))
CLASSIC_LATE_VOID(DisposeDialog, (void *dialog), (dialog))
CLASSIC_LATE_VOID(ModalDialog, (void *filter, int16_t *item), (filter, item))
CLASSIC_LATE_VOID(GetDialogItem, (void *dialog, int16_t item, int16_t *type, void **handle, void *box), (dialog, item, type, handle, box))
CLASSIC_LATE_VOID(SetDialogItem, (void *dialog, int16_t item, int16_t type, void *handle, const void *box), (dialog, item, type, handle, box))
CLASSIC_LATE_VOID(GetDialogItemText, (void *handle, uint8_t *text), (handle, text))
CLASSIC_LATE_VOID(SetDialogItemText, (void *handle, const uint8_t *text), (handle, text))
CLASSIC_LATE_VOID(SelectDialogItemText, (void *dialog, int16_t item, int16_t start, int16_t end), (dialog, item, start, end))
CLASSIC_LATE_VOID(DrawDialog, (void *dialog), (dialog))
CLASSIC_LATE_VOID(HiliteControl, (void *control, int16_t state), (control, state))
CLASSIC_LATE(int16_t, GetControlHilite, (void *control), (control))
/* the scroll bar of the file list is a control of the Control Manager, which draws it and tells the part a click is in */
struct sf_point { int16_t v, h; };
CLASSIC_LATE(void *, NewControl, (void *window, const void *bounds, const uint8_t *title, uint8_t visible, int16_t value, int16_t min, int16_t max,
	int16_t definition, int32_t refcon), (window, bounds, title, visible, value, min, max, definition, refcon))
CLASSIC_LATE_VOID(SetControlMaximum, (void *control, int16_t max), (control, max))
CLASSIC_LATE_VOID(SetControlValue, (void *control, int16_t value), (control, value))
CLASSIC_LATE(int16_t, GetControlValue, (void *control), (control))
CLASSIC_LATE_VOID(Draw1Control, (void *control), (control))
CLASSIC_LATE(int16_t, TestControl, (void *control, struct sf_point where), (control, where))
CLASSIC_LATE(int16_t, TrackControl, (void *control, struct sf_point where, void *action), (control, where, action))
CLASSIC_LATE(int16_t, UnmountVol, (const uint8_t *name, int16_t volume), (name, volume))
CLASSIC_LATE(int16_t, TruncString, (int16_t width, uint8_t *string, int16_t where), (width, string, where))
CLASSIC_LATE(int32_t, SetDialogDefaultItem, (void *dialog, int16_t item), (dialog, item))
CLASSIC_LATE(int32_t, SetDialogCancelItem, (void *dialog, int16_t item), (dialog, item))
CLASSIC_LATE(void *, GetDialogWindow, (void *dialog), (dialog))
CLASSIC_LATE_VOID(ShowWindow, (void *window), (window))
CLASSIC_LATE_VOID(SelectWindow, (void *window), (window))
CLASSIC_LATE_VOID(MoveWindow, (void *window, int16_t h, int16_t v, uint8_t front), (window, h, v, front))
CLASSIC_LATE(int32_t, RepositionWindow, (void *window, void *parent, uint32_t method), (window, parent, method))
CLASSIC_LATE_VOID(SetPortDialogPort, (void *dialog), (dialog))
CLASSIC_LATE_VOID(GlobalToLocal, (void *point), (point))
CLASSIC_LATE_VOID(TextFont, (int16_t font), (font))
CLASSIC_LATE_VOID(TextSize, (int16_t size), (size))
CLASSIC_LATE_VOID(EraseRect, (const void *rect), (rect))
CLASSIC_LATE_VOID(FrameRect, (const void *rect), (rect))
CLASSIC_LATE_VOID(InvertRect, (const void *rect), (rect))
CLASSIC_LATE_VOID(PaintRect, (const void *rect), (rect))
CLASSIC_LATE_VOID(ClipRect, (const void *rect), (rect))
CLASSIC_LATE(void *, NewRgn, (void), ())
CLASSIC_LATE_VOID(GetClip, (void *region), (region))
CLASSIC_LATE_VOID(SetClip, (const void *region), (region))
CLASSIC_LATE_VOID(DisposeRgn, (void *region), (region))
CLASSIC_LATE_VOID(MoveTo, (int16_t h, int16_t v), (h, v))
CLASSIC_LATE_VOID(DrawString, (const uint8_t *text), (text))
CLASSIC_LATE(int16_t, PBGetCatInfoSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, FSGetVolumeInfo, (int16_t volume, uint32_t index, int16_t *actual, uint32_t which, void *info, void *name, void *root),
	(volume, index, actual, which, info, name, root))
/* Type selection: the Unicode Utilities' type-select object (CarbonCore) and what it takes */
CLASSIC_LATE(int16_t, LMGetKeyThresh, (void), ())
CLASSIC_LATE(void *, CFStringCreateWithPascalString, (const void *allocator, const uint8_t *string, uint32_t encoding),
	(allocator, string, encoding))
CLASSIC_LATE_VOID(CFRelease, (const void *object), (object))
CLASSIC_LATE(int32_t, UCTypeSelectCreateSelector, (void *locale, int32_t variant, uint32_t options, void **selector),
	(locale, variant, options, selector))
CLASSIC_LATE(int32_t, UCTypeSelectFlushSelectorData, (void *selector), (selector))
CLASSIC_LATE(int32_t, UCTypeSelectAddKeyToSelector, (void *selector, const void *text, double time, uint8_t *update),
	(selector, text, time, update))
CLASSIC_LATE(int32_t, UCTypeSelectFindItem, (void *selector, uint32_t count, void *list, void *refcon, void *item_string, uint32_t *closest),
	(selector, count, list, refcon, item_string, closest))
CLASSIC_LATE(int32_t, UCTypeSelectReleaseSelector, (void **selector), (selector))

/* The items of a dialog item list, a dialog's records and the geometry of the dialog (Inside Macintosh volume I, "The Dialog Manager" and
   "The Standard File Package"; the item numbers are the book's: SFGetFile's open 1, cancel 3, eject 5, drive 6, file list 7, scroll bar 8;
   SFPutFile's save 1, cancel 2, eject 5, drive 6, name 7; the System 7 dialog of CustomGetFile and CustomPutFile has sfItemOpenButton 1,
   sfItemCancelButton 2, sfItemEjectButton 5, sfItemDesktopButton 6, sfItemFileListUser 7, sfItemPopUpMenuUser 8, sfItemFileNameTextEdit 10
   and sfItemPromptStaticText 11) */
enum {
	DIMMED = 255,  /* the hilite state of an inactive control */
	DT_USER = 0, DT_BUTTON = 4, DT_STATIC = 8, DT_EDIT = 16, DT_DISABLED = 128,
	EV_NULL = 0, EV_MOUSE_DOWN = 1, EV_KEY_DOWN = 3, EV_AUTO_KEY = 5, EV_MESSAGE = 2, EV_WHEN = 6, EV_WHERE = 10, EV_MODIFIERS = 14, CMD_KEY = 0x100,
	HOOK_NULL_EVENT = 100, HOOK_REBUILD_LIST = 101,
	HOOK_CHAR_OFFSET = 0x1000,  /* sfHookCharOffset: the item of a character typed for the list is this plus the character */
	KEY_TAB = 0x09, KEY_RETURN = 0x0D, KEY_ENTER = 0x03, KEY_ESCAPE = 0x1B, KEY_DELETE = 0x7F,
	KEY_UP = 0x1E, KEY_DOWN = 0x1F,
	TYPE_SELECT_MAX_TICKS = 120, MAC_ROMAN = 0, RELEASE_STRING = 1,
	ROW_H = 14, DLG_W = 348, DLG_H_GET = 162, DLG_H_PUT = 176, BTN_LEFT = 248, BTN_RIGHT = 340,
	MAX_ITEMS = 12, CI_INDEX = 28, DOUBLE_CLICK_TICKS = 30, MAX_ENTRIES = 4096,
	WIN_CENTER_ON_MAIN_SCREEN = 1,
	SCROLL_BAR_DEFINITION = 16,  /* scrollBarProc */
	PART_UP_BUTTON = 20, PART_DOWN_BUTTON = 21, PART_PAGE_UP = 22, PART_PAGE_DOWN = 23, PART_THUMB = 129,
};

struct entry {
	uint8_t name[64];     /* Pascal string */
	uint8_t is_dir;
	uint32_t type;        /* the Finder type of a file */
	int32_t dir_id;       /* the directory ID of a folder */
};

struct dlgitem {
	uint8_t type;
	uint8_t box[8];       /* top, left, bottom, right (big-endian) */
	char text[120];       /* room for the replace question with a name of 63 characters */
};

struct sfdlg {
	struct request *rq;
	void *dialog;
	int custom;                         /* the numbering of the System 7 dialog (Custom calls), else the original one */
	int it_open, it_cancel, it_eject, it_drive, it_list, it_scroll, it_dir, it_name, it_prompt;
	int16_t vol;
	void *scroll_bar;                   /* the control of the list's scroll bar, NULL when the dialog has none of ours */
	int32_t dir, parent;
	uint8_t dir_name[64];
	struct entry *entries;
	int count, top, sel;
	uint32_t click_when;
	int click_row;
	int enter;                          /* the click was a double click on a folder: open it */
	int list_keys;                      /* a save dialog: the keyboard is the list's, not the name field's */
	void *selector;                     /* the type-select object, made at the first character typed */
	uint32_t key_clock, key_when;       /* the time of the character being served and of the one before */
	int good;                           /* the user accepted */
	uint8_t chosen[64];                 /* the name of the choice, a Pascal string */
	uint32_t chosen_type;
};

static struct sfdlg *current_dialog;     /* the dialog the filter and the item procedures serve (one runs at a time) */

static void rect_set(uint8_t *r, int top, int left, int bottom, int right)
{
	classic_put16(r, (uint16_t)top);
	classic_put16(r + 2, (uint16_t)left);
	classic_put16(r + 4, (uint16_t)bottom);
	classic_put16(r + 6, (uint16_t)right);
}

static int rect_at(const uint8_t *r, int index)
{
	return (int16_t)classic_get16(r + 2 * index);
}

static int rect_has(const uint8_t *r, int v, int h)
{
	return v >= rect_at(r, 0) && v < rect_at(r, 2) && h >= rect_at(r, 1) && h < rect_at(r, 3);
}

static void item_set(struct dlgitem *items, int number, int type, int top, int left, int bottom, int right, const char *text)
{
	struct dlgitem *it = &items[number - 1];

	it->type = (uint8_t)type;
	rect_set(it->box, top, left, bottom, right);
	snprintf(it->text, sizeof it->text, "%s", text != NULL ? text : "");
}

/* Where each standard item is in the dialog, as the numbering the dialog kind has it */
static void number_items(struct sfdlg *s)
{
	const struct request *rq = s->rq;

	s->it_open = 1;
	s->it_eject = 5;
	s->it_drive = 6;
	s->it_list = 7;
	if (s->custom) {
		s->it_cancel = 2;
		s->it_dir = 8;
		s->it_scroll = 0;
		s->it_name = rq->put ? 10 : 0;
		s->it_prompt = rq->put ? 11 : 0;
	} else if (rq->put) {
		s->it_cancel = 2;
		s->it_prompt = 3;
		s->it_dir = 4;
		s->it_name = 7;
		s->it_list = 8;
		s->it_scroll = 9;
	} else {
		s->it_cancel = 3;
		s->it_dir = 4;
		s->it_scroll = 8;
		s->it_name = s->it_prompt = 0;
	}
}

/* The built-in dialog's item list, as a handle (the dialog owns it); *height is the dialog's height */
static void *make_items(struct sfdlg *s, int *height)
{
	struct dlgitem items[MAX_ITEMS];
	const struct request *rq = s->rq;
	int n = s->custom ? (rq->put ? 12 : 8) : (rq->put ? 9 : 8);
	int h = rq->put ? DLG_H_PUT : DLG_H_GET, rows = rq->put ? 6 : 8, list_bottom = 34 + rows * ROW_H + 2;
	int i, size = 2, scroll_w = s->it_scroll != 0 ? 16 : 0;
	uint8_t *raw, **handle;
	char prompt[64] = "", name[64] = "";

	memset(items, 0, sizeof items);
	for (i = 1; i <= n; i++)
		item_set(items, i, DT_USER | DT_DISABLED, 0, 0, 0, 0, NULL);
	if (rq->prompt != NULL && rq->prompt[0] != 0)
		snprintf(prompt, sizeof prompt, "%.*s", rq->prompt[0] <= 62 ? rq->prompt[0] : 62, (const char *)rq->prompt + 1);
	if (rq->name != NULL && rq->name[0] != 0)
		snprintf(name, sizeof name, "%.*s", rq->name[0] <= 62 ? rq->name[0] : 62, (const char *)rq->name + 1);
	item_set(items, s->it_open, DT_BUTTON, h - 62, BTN_LEFT, h - 42, BTN_RIGHT, rq->put ? "Save" : "Open");
	item_set(items, s->it_cancel, DT_BUTTON, h - 32, BTN_LEFT, h - 12, BTN_RIGHT, "Cancel");
	item_set(items, s->it_eject, DT_BUTTON, 34, BTN_LEFT, 54, BTN_RIGHT, "Eject");
	item_set(items, s->it_drive, DT_BUTTON, 62, BTN_LEFT, 82, BTN_RIGHT, s->custom ? "Desktop" : "Drive");
	item_set(items, s->it_dir, DT_USER, 6, 8, 26, 232, NULL);
	item_set(items, s->it_list, DT_USER, 34, 8, list_bottom, 232 - scroll_w, NULL);
	if (s->it_scroll != 0)
		item_set(items, s->it_scroll, DT_USER, 34, 232 - scroll_w, list_bottom, 232, NULL);
	if (rq->put) {
		item_set(items, s->it_prompt, DT_STATIC, list_bottom + 6, 8, list_bottom + 22, 232, prompt);
		item_set(items, s->it_name, DT_EDIT, list_bottom + 26, 10, list_bottom + 44, 230, name);
	}
	for (i = 0; i < n; i++)
		size += 4 + 8 + 2 + (((int)strlen(items[i].text) + 1) & ~1);
	handle = NewHandle(size);
	if (handle == NULL || *handle == NULL)
		return NULL;
	raw = (uint8_t *)*handle;
	classic_put16(raw, (uint16_t)(n - 1));
	raw += 2;
	for (i = 0; i < n; i++) {
		int len = (int)strlen(items[i].text), padded = (len + 1) & ~1;

		memset(raw, 0, 4);
		memcpy(raw + 4, items[i].box, 8);
		raw[12] = items[i].type;
		raw[13] = (uint8_t)len;  /* the text's own length; the pad byte is not part of it */
		memset(raw + 14, 0, (size_t)padded);
		memcpy(raw + 14, items[i].text, (size_t)len);
		raw += 14 + padded;
	}
	*height = h;
	return handle;
}

static void set_text(struct sfdlg *s, int item, const uint8_t *pascal)
{
	int16_t type;
	void *handle = NULL;
	uint8_t box[8];

	if (item == 0)
		return;
	GetDialogItem(s->dialog, (int16_t)item, &type, &handle, box);
	if (handle != NULL)
		SetDialogItemText(handle, pascal);
}

static int get_text(struct sfdlg *s, int item, uint8_t text[256])
{
	int16_t type;
	void *handle = NULL;
	uint8_t box[8];

	text[0] = 0;
	if (item == 0)
		return 0;
	GetDialogItem(s->dialog, (int16_t)item, &type, &handle, box);
	if (handle == NULL)
		return 0;
	GetDialogItemText(handle, text);
	return 1;
}

static int visible_rows(struct sfdlg *s)
{
	int16_t type;
	void *handle;
	uint8_t box[8];

	GetDialogItem(s->dialog, (int16_t)s->it_list, &type, &handle, box);
	return (rect_at(box, 2) - rect_at(box, 0) - 2) / ROW_H;
}

static void clamp_scroll(struct sfdlg *s)
{
	int rows = visible_rows(s);

	if (s->top > s->count - rows)
		s->top = s->count - rows;
	if (s->top < 0)
		s->top = 0;
}

static int compare_entries(const void *a, const void *b)
{
	const uint8_t *x = ((const struct entry *)a)->name, *y = ((const struct entry *)b)->name;
	int i, n = x[0] < y[0] ? x[0] : y[0];

	for (i = 1; i <= n; i++) {
		int cx = x[i], cy = y[i];

		if (cx >= 'A' && cx <= 'Z')
			cx += 'a' - 'A';
		if (cy >= 'A' && cy <= 'Z')
			cy += 'a' - 'A';
		if (cx != cy)
			return cx - cy;
	}
	return (int)x[0] - (int)y[0];
}

/* A file the type list leaves out (numTypes -1: no list, 0 or more: the first numTypes types) */
static int type_listed(const struct request *rq, uint32_t type)
{
	int i, count = rq->num_types > NUM_TYPES_MAX ? NUM_TYPES_MAX : rq->num_types;

	if (rq->num_types < 0)
		return 1;
	for (i = 0; i < count; i++)
		if (classic_get32(rq->types + 4 * i) == type)
			return 1;
	return 0;
}

/* The next character typed starts a new string */
static void reset_type_select(struct sfdlg *s)
{
	if (s->selector != NULL)
		UCTypeSelectFlushSelectorData(s->selector);
}

/* Reads the folder the dialog shows: its name and parent, then each folder and (for an open dialog) each file the type list and the
   program's file filter leave in, sorted by name */
static void read_directory(struct sfdlg *s)
{
	struct request *rq = s->rq;
	uint8_t *pb = rq->pb;
	int16_t index;

	free(s->entries);
	s->entries = NULL;
	s->count = s->top = 0;
	s->sel = -1;
	s->dir_name[0] = 0;
	if (pb == NULL || rq->pb_name == NULL)
		return;
	memset(pb, 0, CINFO_SIZE);
	memset(rq->pb_name, 0, 256);
	classic_put32(pb + CI_NAMEPTR, guest_address(rq, rq->pb_name));
	classic_put16(pb + CI_VREF, (uint16_t)s->vol);
	classic_put16(pb + CI_INDEX, (uint16_t)-1);
	classic_put32(pb + CI_DIRID, (uint32_t)s->dir);
	if (PBGetCatInfoSync(pb) == 0) {
		memcpy(s->dir_name, rq->pb_name, rq->pb_name[0] <= 63u ? rq->pb_name[0] + 1u : 1u);
		s->parent = (int32_t)classic_get32(pb + CI_PARID);
	}
	s->entries = calloc(MAX_ENTRIES, sizeof *s->entries);
	if (s->entries == NULL)
		return;
	for (index = 1; s->count < MAX_ENTRIES; index++) {
		struct entry *e = &s->entries[s->count];
		int is_dir;

		memset(pb, 0, CINFO_SIZE);
		memset(rq->pb_name, 0, 256);
		classic_put32(pb + CI_NAMEPTR, guest_address(rq, rq->pb_name));
		classic_put16(pb + CI_VREF, (uint16_t)s->vol);
		classic_put16(pb + CI_INDEX, (uint16_t)index);
		classic_put32(pb + CI_DIRID, (uint32_t)s->dir);
		if (PBGetCatInfoSync(pb) != 0)
			break;
		is_dir = (pb[CI_ATTRIB] & 0x10) != 0;
		if (!is_dir) {
			if (!rq->put && (!type_listed(rq, classic_get32(pb + CI_FNDRINFO))
				|| (rq->filter != NULL && rq->filter(pb)) || (rq->filter_yd != NULL && rq->filter_yd(pb, rq->your_data))))
				continue;
		}
		memcpy(e->name, rq->pb_name, rq->pb_name[0] <= 63u ? rq->pb_name[0] + 1u : 1u);
		e->is_dir = (uint8_t)is_dir;
		e->type = classic_get32(pb + CI_FNDRINFO);
		e->dir_id = (int32_t)classic_get32(pb + CI_DIRID);
		s->count++;
	}
	qsort(s->entries, (size_t)s->count, sizeof *s->entries, compare_entries);
	/* The open dialog comes up with the first item of its list selected, so Return and Open take it (Inside Macintosh: Files, Standard
	   File Package, figures 3-1, 3-7 and 3-8); the list of a save dialog is not a selection of what to save. */
	if (!rq->put && s->count > 0)
		s->sel = 0;
}

/* The control of the Open button of a dialog that gets a file, NULL when the dialog has none */
static void *open_button(const struct sfdlg *s)
{
	uint8_t box[8];
	int16_t type = 0;
	void *handle = NULL;

	if (s->rq->put || s->dialog == NULL)
		return NULL;
	GetDialogItem(s->dialog, (int16_t)s->it_open, &type, &handle, box);
	return (type & 0x7C) == DT_BUTTON ? handle : NULL;
}

/* The Open button is dimmed while nothing is selected (Inside Macintosh: Files, Standard File Package, "Selecting Volumes and Directories") */
static void update_open_button(const struct sfdlg *s)
{
	void *button = open_button(s);

	if (button != NULL)
		HiliteControl(button, s->sel < 0 ? DIMMED : 0);
}

/* The volume reference number of the startup volume: the first volume of the File Manager */
static int16_t startup_volume(void)
{
	int16_t found = 0;

	return FSGetVolumeInfo(0, 1, &found, 0, NULL, NULL, NULL) == 0 ? found : 0;
}

/* Whether the volume shown can be ejected: every volume but the startup volume, which the system runs from, can (a disk in a floppy drive
   among them). The folder shown gives the volume, as s->vol may be a working directory reference number. */
static int can_eject(const struct sfdlg *s)
{
	uint8_t spec[FSSPEC_SIZE];
	int16_t startup = startup_volume();

	if (startup == 0 || FSMakeFSSpec(s->vol, s->dir, NULL, spec) != 0)
		return 0;
	return (int16_t)classic_get16(spec + FSS_VREF) != startup;
}

/* The Eject button is dimmed while the volume shown cannot be ejected (Inside Macintosh volume I, "The Standard File Package").
   Tests: tests/m68k-classic/check_stdfile.c (eject), tests/m68k-classic/sfeject1 */
static void update_eject_button(const struct sfdlg *s)
{
	uint8_t box[8];
	int16_t type = 0;
	void *handle = NULL;

	if (s->dialog == NULL)
		return;
	GetDialogItem(s->dialog, (int16_t)s->it_eject, &type, &handle, box);
	if ((type & 0x7C) == DT_BUTTON && handle != NULL)
		HiliteControl(handle, can_eject(s) ? 0 : DIMMED);
}

static void show_directory(struct sfdlg *s)
{
	read_directory(s);
	reset_type_select(s);
	update_open_button(s);
	update_eject_button(s);
	set_sf_directory(s->vol, s->dir);
	DrawDialog(s->dialog);
}

/* The user item procedures: the folder name, the file list and its scroll bar, drawn with QuickDraw in the dialog's port */
static void draw_directory(const uint8_t *box, const struct sfdlg *s)
{
	uint8_t name[sizeof s->dir_name];

	memcpy(name, s->dir_name, sizeof name);
	EraseRect(box);
	TextFont(0);
	TextSize(12);
	MoveTo((int16_t)(rect_at(box, 1) + 4), (int16_t)(rect_at(box, 2) - 6));
	/* GUESS C172: a name wider than the box is shortened in its middle (truncMiddle, 0x4000) */
	TruncString((int16_t)(rect_at(box, 3) - rect_at(box, 1) - 6), name, 0x4000);
	DrawString(name);
	FrameRect(box);
}

static void draw_list(const uint8_t *box, const struct sfdlg *s)
{
	int row, rows = (rect_at(box, 2) - rect_at(box, 0) - 2) / ROW_H;
	void *clip = NewRgn();  /* the port keeps its clip region after the call: the box clips only the list's own drawing */

	if (clip != NULL)
		GetClip(clip);
	ClipRect(box);
	EraseRect(box);
	FrameRect(box);
	/* GUESS SF4: in a save dialog the list that has the keyboard has a second frame */
	if (s->rq->put && s->list_keys) {
		uint8_t inner[8];

		rect_set(inner, rect_at(box, 0) + 1, rect_at(box, 1) + 1, rect_at(box, 2) - 1, rect_at(box, 3) - 1);
		FrameRect(inner);
	}
	TextFont(0);
	TextSize(12);
	for (row = 0; row < rows && s->top + row < s->count; row++) {
		const struct entry *e = &s->entries[s->top + row];
		uint8_t line[8];
		int top = rect_at(box, 0) + 1 + row * ROW_H;

		MoveTo((int16_t)(rect_at(box, 1) + 5), (int16_t)(top + ROW_H - 3));
		DrawString(e->name);
		if (e->is_dir) {
			MoveTo((int16_t)(rect_at(box, 3) - 12), (int16_t)(top + ROW_H - 3));
			DrawString((const uint8_t *)"\1>");
		}
		if (s->top + row == s->sel) {
			rect_set(line, top, rect_at(box, 1) + 1, top + ROW_H, rect_at(box, 3) - 1);
			InvertRect(line);
		}
	}
	if (clip != NULL) {
		SetClip(clip);
		DisposeRgn(clip);
	}
}

static void draw_item(void *dialog, int16_t item);

static void update_scroll_bar(struct sfdlg *s)
{
	int max;

	if (s->scroll_bar == NULL)
		return;
	max = s->count - visible_rows(s);
	SetControlMaximum(s->scroll_bar, (int16_t)(max > 0 ? max : 0));
	SetControlValue(s->scroll_bar, (int16_t)s->top);
}

/* The scroll bar of the list, a control over its user item: inactive while the whole list is shown */
static void draw_scroll(struct sfdlg *s)
{
	if (s->scroll_bar == NULL)
		return;
	update_scroll_bar(s);
	Draw1Control(s->scroll_bar);
}

/* Makes the scroll bar where the dialog has a user item for it that has no procedure of the program */
static void make_scroll_bar(struct sfdlg *s)
{
	static const uint8_t title[1] = { 0 };
	uint8_t box[8];
	int16_t type = 0;
	void *handle = NULL;

	if (s->it_scroll == 0)
		return;
	GetDialogItem(s->dialog, (int16_t)s->it_scroll, &type, &handle, box);
	if ((type & 0x7F) != DT_USER || (handle != NULL && handle != (void *)(uintptr_t)draw_item))
		return;
	s->scroll_bar = NewControl(GetDialogWindow(s->dialog), box, title, 1, 0, 0, 0, SCROLL_BAR_DEFINITION, 0);
}

/* A click at (v, h) in the scroll bar: an arrow moves the list by a row, the gray area by a page, and the scroll box moves it where it is
   dragged to. Returns 1 when the list moved. */
static int click_scroll(struct sfdlg *s, int v, int h)
{
	struct sf_point where = { (int16_t)v, (int16_t)h };
	int16_t part;
	int rows = visible_rows(s), top = s->top;

	if (s->scroll_bar == NULL)
		return 0;
	update_scroll_bar(s);
	part = TestControl(s->scroll_bar, where);
	if (part == 0 || TrackControl(s->scroll_bar, where, NULL) == 0)
		return 0;
	if (part == PART_UP_BUTTON)
		s->top--;
	else if (part == PART_DOWN_BUTTON)
		s->top++;
	else if (part == PART_PAGE_UP)
		s->top -= rows;
	else if (part == PART_PAGE_DOWN)
		s->top += rows;
	else if (part == PART_THUMB)
		s->top = GetControlValue(s->scroll_bar);
	clamp_scroll(s);
	return s->top != top;
}

static void draw_item(void *dialog, int16_t item)
{
	struct sfdlg *s = current_dialog;
	int16_t type;
	void *handle;
	uint8_t box[8];

	if (s == NULL)
		return;
	GetDialogItem(dialog, item, &type, &handle, box);
	if (item == s->it_list)
		draw_list(box, s);
	else if (item == s->it_scroll)
		draw_scroll(box, s);
	else if (item == s->it_dir)
		draw_directory(box, s);
}

static void select_entry(struct sfdlg *s, int index)
{
	int rows = visible_rows(s);

	if (index < 0 || index >= s->count)
		return;
	s->sel = index;
	if (index < s->top)
		s->top = index;
	else if (index >= s->top + rows)
		s->top = index - rows + 1;
	clamp_scroll(s);
	if (s->rq->put && !s->entries[index].is_dir)
		set_text(s, s->it_name, s->entries[index].name);
	update_open_button(s);
	DrawDialog(s->dialog);
}

/* The name of a list entry for UCTypeSelectFindItem, which releases it */
static uint8_t entry_string(uint32_t index, void *list, void *refcon, void **string, uint16_t *options)
{
	const struct sfdlg *s = list;

	(void)refcon;
	if (index >= (uint32_t)s->count)
		return 0;
	*string = CFStringCreateWithPascalString(NULL, s->entries[index].name, MAC_ROMAN);
	*options = RELEASE_STRING;
	return *string != NULL;
}

/* A character typed for the list: it selects the first item whose name starts with the characters typed so far, or else the one that follows
   them alphabetically (Inside Macintosh: Files, Standard File Package, "Opening Files"), or the last item when none does. The string starts
   anew after twice the key repeat threshold (KeyThresh), at most 120 ticks, as for any list (More Macintosh Toolbox, List Manager,
   "Supporting Type Selection of List Items") */
static void type_select(struct sfdlg *s, uint8_t character)
{
	uint8_t text[2] = { 1, character }, update = 0;
	uint32_t threshold = 2u * (uint16_t)LMGetKeyThresh(), found = 0;
	void *string;

	if (s->selector == NULL && UCTypeSelectCreateSelector(NULL, 0, 0, &s->selector) != 0)
		return;
	if (threshold > TYPE_SELECT_MAX_TICKS)
		threshold = TYPE_SELECT_MAX_TICKS;
	if (s->key_clock - s->key_when >= threshold)
		reset_type_select(s);
	s->key_when = s->key_clock;
	string = CFStringCreateWithPascalString(NULL, text, MAC_ROMAN);
	if (string == NULL)
		return;
	/* the pause is judged above, in ticks, so the object is given one time for every key */
	if (UCTypeSelectAddKeyToSelector(s->selector, string, 1.0, &update) == 0 && update && s->count > 0
		&& UCTypeSelectFindItem(s->selector, (uint32_t)s->count, s, NULL, (void *)entry_string, &found) == 0)
		select_entry(s, (int)found);
	CFRelease(string);
}

/* The keyboard of a save dialog goes from the name field to the list and back */
static void give_keys_to_list(struct sfdlg *s, int list)
{
	if (!s->rq->put || s->list_keys == list)
		return;
	s->list_keys = list;
	reset_type_select(s);
	DrawDialog(s->dialog);
}

/* A key in a Standard File dialog. Returns 1 when the package takes it, with the item it stands for; else ModalDialog has it */
static uint8_t sf_key(struct sfdlg *s, const uint8_t *ev, int what, int16_t *item)
{
	int key = (int)(classic_get32(ev + EV_MESSAGE) & 0xFF);
	int command = (classic_get16(ev + EV_MODIFIERS) & CMD_KEY) != 0;

	/* Tab moves the keyboard to the next target (Inside Macintosh: Files, Standard File Package, the keyboard equivalents) */
	if (key == KEY_TAB && s->rq->put && s->it_name != 0) {
		give_keys_to_list(s, !s->list_keys);
		if (!s->list_keys)
			SelectDialogItemText(s->dialog, (int16_t)s->it_name, 0, 255);
		*item = HOOK_NULL_EVENT;
		return 1;
	}
	if (s->rq->put && !s->list_keys)
		return 0;
	/* Command-Up Arrow shows the folder that has the folder shown */
	if (key == KEY_UP && s->it_dir != 0 && command) {
		*item = (int16_t)s->it_dir;
		return 1;
	}
	if (key == KEY_UP || key == KEY_DOWN) {
		reset_type_select(s);
		select_entry(s, s->sel < 0 ? 0 : s->sel + (key == KEY_DOWN ? 1 : -1));
		*item = (int16_t)s->it_list;
		return 1;
	}
	if (command || key == KEY_RETURN || key == KEY_ENTER || key == KEY_ESCAPE)
		return 0;
	/* a character selects in the list; the hook has it first, as the item sfHookCharOffset plus the character */
	if (what == EV_KEY_DOWN && key >= ' ' && key != KEY_DELETE) {
		s->key_clock = classic_get32(ev + EV_WHEN);
		*item = (int16_t)(HOOK_CHAR_OFFSET + key);
		return 1;
	}
	if (!s->rq->put)
		return 0;
	/* the keys that edit are not the name field's while the list has the keyboard */
	*item = HOOK_NULL_EVENT;
	return 1;
}

/* The modal filter: the program's modal filter first, then the clicks in the list and its scroll bar, the keys, and null events for the hook
   (sfHookNullEvent) */
static uint8_t sf_modal_filter(void *dialog, void *event, int16_t *item)
{
	struct sfdlg *s = current_dialog;
	uint8_t *ev = event;
	int what;

	if (s == NULL || ev == NULL)
		return 0;
	if (s->rq->modal_filter != NULL && s->rq->modal_filter(dialog, event, item))
		return 1;
	what = (int16_t)classic_get16(ev);
	if (what == EV_NULL) {
		if (s->rq->hook == NULL && s->rq->hook_yd == NULL)
			return 0;
		*item = HOOK_NULL_EVENT;
		return 1;
	}
	if (what == EV_MOUSE_DOWN) {
		uint8_t point[4], box[8];
		int16_t type;
		void *handle;
		int v, h;

		memcpy(point, ev + EV_WHERE, 4);
		SetPortDialogPort(dialog);
		GlobalToLocal(point);
		v = (int16_t)classic_get16(point);
		h = (int16_t)classic_get16(point + 2);
		GetDialogItem(dialog, (int16_t)s->it_list, &type, &handle, box);
		if (rect_has(box, v, h)) {
			int row = s->top + (v - rect_at(box, 0) - 1) / ROW_H;
			uint32_t when = classic_get32(ev + EV_WHEN);

			/* a click in the list gives it the keyboard */
			give_keys_to_list(s, 1);
			reset_type_select(s);
			if (row < 0 || row >= s->count)
				return 0;
			if (row == s->click_row && when - s->click_when <= DOUBLE_CLICK_TICKS) {
				select_entry(s, row);
				s->click_row = -1;
				s->enter = s->entries[row].is_dir;
				*item = s->enter || s->rq->put ? (int16_t)s->it_list : (int16_t)s->it_open;
				return 1;
			}
			s->click_row = row;
			s->click_when = when;
			select_entry(s, row);
			*item = (int16_t)s->it_list;
			return 1;
		}
		if (s->it_name != 0) {
			memset(box, 0, sizeof box);
			GetDialogItem(dialog, (int16_t)s->it_name, &type, &handle, box);
			if (rect_has(box, v, h))
				give_keys_to_list(s, 0);
		}
		if (s->it_dir != 0) {
			/* a program's own dialog may have the item disabled, and ModalDialog does not answer a click in it then */
			memset(box, 0, sizeof box);
			GetDialogItem(dialog, (int16_t)s->it_dir, &type, &handle, box);
			if (rect_has(box, v, h)) {
				*item = (int16_t)s->it_dir;
				return 1;
			}
		}
		if (s->it_scroll != 0) {
			GetDialogItem(dialog, (int16_t)s->it_scroll, &type, &handle, box);
			if (rect_has(box, v, h)) {
				if (click_scroll(s, v, h))
					DrawDialog(dialog);
				*item = (int16_t)s->it_scroll;
				return 1;
			}
		}
		return 0;
	}
	if (what == EV_KEY_DOWN || what == EV_AUTO_KEY)
		return sf_key(s, ev, what, item);
	return 0;
}

/* The volumes the File Manager has, to step through with the Drive button */
static void next_volume(struct sfdlg *s)
{
	int16_t actual[64], found;
	int count = 0, i, at = 0;
	uint32_t index;

	for (index = 1; index <= 64 && FSGetVolumeInfo(0, index, &found, 0, NULL, NULL, NULL) == 0; index++)
		actual[count++] = found;
	for (i = 0; i < count; i++)
		if (actual[i] == s->vol)
			at = i;
	if (count < 2)
		return;
	s->vol = actual[(at + 1) % count];
	s->dir = ROOT_DIR;
	show_directory(s);
}

/* Does a file by this name exist in the folder? */
static int name_exists(struct sfdlg *s, const uint8_t *name)
{
	uint8_t spec[FSSPEC_SIZE];

	return FSMakeFSSpec(s->vol, s->dir, name, spec) == 0;
}

/* The "replace" question of the Save button when the name is taken (Inside Macintosh volume I: the package asks) */
static int confirm_replace(struct sfdlg *s, const uint8_t *name)
{
	struct dlgitem items[3];
	char text[120];
	uint8_t bounds[8], title[1] = { 0 };
	void **handle, *dialog;
	int16_t item = 0;
	int size = 2, i, n = 3;

	memset(items, 0, sizeof items);
	snprintf(text, sizeof text, "A file named \"%.*s\" already exists. Replace it?", name[0] <= 63 ? name[0] : 63, (const char *)name + 1);
	item_set(items, 1, DT_BUTTON, 78, 150, 98, 230, "Replace");
	item_set(items, 2, DT_BUTTON, 78, 60, 98, 140, "Cancel");
	item_set(items, 3, DT_STATIC, 12, 12, 70, 288, text);
	for (i = 0; i < n; i++)
		size += 4 + 8 + 2 + (((int)strlen(items[i].text) + 1) & ~1);
	handle = NewHandle(size);
	if (handle == NULL || *handle == NULL)
		return 0;
	{
		uint8_t *raw = (uint8_t *)*handle;

		classic_put16(raw, (uint16_t)(n - 1));
		raw += 2;
		for (i = 0; i < n; i++) {
			int len = (int)strlen(items[i].text), padded = (len + 1) & ~1;

			memset(raw, 0, 4);
			memcpy(raw + 4, items[i].box, 8);
			raw[12] = items[i].type;
			raw[13] = (uint8_t)len;
			memset(raw + 14, 0, (size_t)padded);
			memcpy(raw + 14, items[i].text, (size_t)len);
			raw += 14 + padded;
		}
	}
	rect_set(bounds, 90, 100, 200, 400);
	dialog = NewDialog(NULL, bounds, title, 0, 1, (void *)(intptr_t)-1, 0, 0, handle);
	if (dialog == NULL) {
		DisposeHandle(handle);
		return 0;
	}
	SetDialogDefaultItem(dialog, 1);
	SetDialogCancelItem(dialog, 2);
	RepositionWindow(GetDialogWindow(dialog), s->dialog != NULL ? GetDialogWindow(s->dialog) : NULL, WIN_CENTER_ON_MAIN_SCREEN);
	ShowWindow(GetDialogWindow(dialog));
	SelectWindow(GetDialogWindow(dialog));
	while (item != 1 && item != 2)
		ModalDialog(NULL, &item);
	DisposeDialog(dialog);
	return item == 1;
}

/* Acts on the item the hook returned. Returns 1 when the dialog is done. */
static int process_item(struct sfdlg *s, int item)
{
	struct request *rq = s->rq;

	if (item == s->it_cancel) {
		s->good = 0;
		return 1;
	}
	if (item >= HOOK_CHAR_OFFSET && item <= HOOK_CHAR_OFFSET + 0xFF) {
		type_select(s, (uint8_t)(item - HOOK_CHAR_OFFSET));
		return 0;
	}
	/* a dialog hook returns this pseudo item to have the folder read again, as after it made a folder or a file there */
	if (item == HOOK_REBUILD_LIST) {
		show_directory(s);
		return 0;
	}
	if (item == s->it_list && s->enter && s->sel >= 0 && s->sel < s->count && s->entries[s->sel].is_dir) {
		s->dir = s->entries[s->sel].dir_id;
		show_directory(s);
		return 0;
	}
	if (item == s->it_drive) {
		next_volume(s);
		return 0;
	}
	if (item == s->it_eject) {
		/* the volume goes and the startup volume is shown; one that is in use stays */
		if (can_eject(s) && UnmountVol(NULL, s->vol) == 0) {
			s->vol = startup_volume();
			s->dir = ROOT_DIR;
			show_directory(s);
		}
		return 0;
	}
	if (item == s->it_dir) {
		if (s->dir != ROOT_DIR && s->parent != 0) {
			s->dir = s->parent;
			show_directory(s);
		}
		return 0;
	}
	if (item != s->it_open)
		return 0;
	if (rq->put) {
		uint8_t text[256];
		if (!get_text(s, s->it_name, text) || text[0] == 0)
			return 0;
		if (text[0] > 63)
			text[0] = 63;
		if (name_exists(s, text) && !confirm_replace(s, text))
			return 0;
		memcpy(s->chosen, text, text[0] + 1u);
		s->chosen_type = 0;
		s->good = 1;
		return 1;
	}
	if (s->sel < 0 || s->sel >= s->count) {
		/* Open with nothing selected. The dialog has the button dimmed then (Inside Macintosh: Files, Standard File Package, "Selecting
		   Volumes and Directories": a dialog that lets the user choose the folder shown has the hook enable it), so the item comes here only
		   when a dialog hook enabled the button. The hook was passed the item, as for any item ModalDialog returns ("Writing a Dialog Hook
		   Function"), and answered it as the Open item: the dialog is done, and its choice is the folder shown, with no name. */
		if (rq->hook == NULL && rq->hook_yd == NULL)
			return 0;
		s->chosen[0] = 0;
		s->chosen_type = 0;
		s->good = 1;
		return 1;
	}
	if (s->entries[s->sel].is_dir) {
		s->dir = s->entries[s->sel].dir_id;
		show_directory(s);
		return 0;
	}
	memcpy(s->chosen, s->entries[s->sel].name, s->entries[s->sel].name[0] + 1u);
	s->chosen_type = s->entries[s->sel].type;
	s->good = 1;
	return 1;
}

static int16_t call_hook_dialog(const struct request *rq, int16_t item, void *dialog)
{
	if (rq->hook_yd != NULL)
		return rq->hook_yd(item, dialog, rq->your_data);
	if (rq->hook != NULL)
		return rq->hook(item, dialog);
	return item;
}

/* The dialog: the program's own (a dialog ID that has a resource) or the built-in one */
static void *make_dialog(struct sfdlg *s)
{
	struct request *rq = s->rq;
	/* where is the upper-left corner of the dialog: the point (-1,-1) of CustomGetFile and CustomPutFile centers it on the screen (Inside Macintosh: Files,
	   Standard File Package), and so does 0 here (the calls that take no place) */
	int centered = rq->where == 0 || (rq->custom && rq->where == 0xFFFFFFFFu);
	void *dialog = NULL;
	uint8_t bounds[8], title[1] = { 0 };
	int height = 0, top = rq->where >> 16 & 0xFFFF, left = rq->where & 0xFFFF;
	void **items;

	if (rq->dialog_id != 0)
		dialog = GetNewDialog(rq->dialog_id, NULL, (void *)(intptr_t)-1);
	if (dialog != NULL && rq->put) {
		/* the package puts the caller's prompt and file name into the items of its dialog, whoever made the dialog (IM volume I,
		   "The Standard File Package") */
		s->dialog = dialog;
		if (rq->prompt != NULL)
			set_text(s, s->it_prompt, rq->prompt);
		if (rq->name != NULL)
			set_text(s, s->it_name, rq->name);
	}
	if (dialog == NULL) {
		items = make_items(s, &height);
		if (items == NULL)
			return NULL;
		if (centered) {
			top = 60;
			left = 40;
		}
		rect_set(bounds, top, left, top + height, left + DLG_W);
		dialog = NewDialog(NULL, bounds, title, 0, 1, (void *)(intptr_t)-1, 0, 0, items);
		if (dialog == NULL) {
			DisposeHandle(items);
			return NULL;
		}
	}
	if (centered)
		RepositionWindow(GetDialogWindow(dialog), NULL, WIN_CENTER_ON_MAIN_SCREEN);
	else if (rq->dialog_id != 0)
		MoveWindow(GetDialogWindow(dialog), (int16_t)left, (int16_t)top, 0);
	return dialog;
}

/* While the dialog hook of an enhanced call (StandardGetFile, CustomGetFile and the put calls) runs, the reply record describes the selection:
   sfFile is the selected item (its parent is the folder shown) with sfIsFolder or sfIsVolume set, and with nothing selected it has the folder shown
   as its parent and an empty name (Inside Macintosh: Files, Standard File Package: sfIsFolder and sfIsVolume are meaningful only during a dialog
   hook, and the directory selection hook takes the folder shown from sfFile.parID). The hook reaches it through the data pointer of the Custom calls. */
static void sync_live_reply(const struct sfdlg *s)
{
	uint8_t *reply = s->rq->live_reply;
	const struct entry *e = s->sel >= 0 && s->sel < s->count ? &s->entries[s->sel] : NULL;
	uint8_t *file;

	if (reply == NULL)
		return;
	file = reply + STD_FILE;
	memset(file, 0, FSSPEC_SIZE);
	classic_put32(reply + STD_TYPE, 0);
	classic_put16(file + FSS_VREF, (uint16_t)s->vol);
	classic_put32(file + FSS_PARID, (uint32_t)s->dir);
	if (e != NULL) {
		memcpy(file + FSS_NAME, e->name, e->name[0] + 1u);
		if (!s->rq->put && !e->is_dir)
			classic_put32(reply + STD_TYPE, e->type);
	}
	reply[STD_ISFOLDER] = e != NULL && e->is_dir;
	reply[STD_ISVOLUME] = 0;
}

static int16_t call_hook_synced(const struct sfdlg *s, int16_t item)
{
	sync_live_reply(s);
	return call_hook_dialog(s->rq, item, s->dialog);
}

/* Runs the Standard File dialog of the Dialog Manager (a hook, a modal filter or a dialog ID was given); returns 1 with the choice in spec */
static int run_dialog_manager(struct request *rq, uint8_t spec[FSSPEC_SIZE], uint32_t *type, uint16_t *flags, int *replacing)
{
	struct sfdlg s;
	uint32_t disk_at, dir_at;
	uint8_t *block = sf_globals(&disk_at, &dir_at), finfo[16] = { 0 };
	int16_t item, kind;
	int16_t made;
	int ok = 0, i;

	memset(&s, 0, sizeof s);
	s.rq = rq;
	s.custom = rq->custom;
	s.sel = -1;
	s.click_row = -1;
	number_items(&s);
	s.vol = block != NULL ? (int16_t)-classic_get16(block + disk_at) : 0;
	s.dir = block != NULL ? (int32_t)classic_get32(block + dir_at) : 0;
	if (s.vol == 0 || s.dir == 0) {
		if (!classic_tb_launch_directory(&s.vol, &s.dir) && HGetVol(NULL, &s.vol, &s.dir) != 0)
			return 0;
	}
	rq->pb = guest_block(CINFO_SIZE + 256);  /* the record and the name it points at (a Str255) */
	rq->pb_name = rq->pb != NULL ? rq->pb + CINFO_SIZE : NULL;
	rq->env = classic_mem_peek() != NULL ? classic_mem_peek()->env : NULL;
	s.dialog = make_dialog(&s);
	if (s.dialog == NULL)
		goto out;
	current_dialog = &s;
	for (i = 1; i <= MAX_ITEMS; i++) {
		uint8_t box[8];
		void *h = NULL;

		if (i != s.it_list && i != s.it_scroll && i != s.it_dir)
			continue;
		GetDialogItem(s.dialog, (int16_t)i, &kind, &h, box);
		if (h == NULL && (kind & 0x7F) == DT_USER)
			SetDialogItem(s.dialog, (int16_t)i, kind, (void *)(uintptr_t)draw_item, box);
	}
	SetDialogDefaultItem(s.dialog, (int16_t)s.it_open);
	SetDialogCancelItem(s.dialog, (int16_t)s.it_cancel);
	make_scroll_bar(&s);
	read_directory(&s);
	update_open_button(&s);
	update_eject_button(&s);
	set_sf_directory(s.vol, s.dir);
	if (s.it_name != 0) {
		uint8_t text[256];

		if (get_text(&s, s.it_name, text) && text[0] != 0)
			SelectDialogItemText(s.dialog, (int16_t)s.it_name, 0, 255);
	}
	call_hook_synced(&s, HOOK_FIRST_CALL);
	ShowWindow(GetDialogWindow(s.dialog));
	SelectWindow(GetDialogWindow(s.dialog));
	for (;;) {
		item = 0;
		ModalDialog((void *)(uintptr_t)sf_modal_filter, &item);
		if (item == s.it_open && open_button(&s) != NULL && GetControlHilite(open_button(&s)) == DIMMED)
			continue;  /* the Return key does nothing either while the button is dimmed */
		item = call_hook_synced(&s, item);
		if (process_item(&s, item))
			break;
		s.enter = 0;
	}
	call_hook_synced(&s, HOOK_LAST_CALL);
	current_dialog = NULL;
	DisposeDialog(s.dialog);
	if (s.good && s.chosen[0] == 0) {
		/* the folder shown, as a specification with no name (an item of that folder with the empty name) */
		memset(spec, 0, FSSPEC_SIZE);
		classic_put16(spec + FSS_VREF, (uint16_t)s.vol);
		classic_put32(spec + FSS_PARID, (uint32_t)s.dir);
		ok = 1;
		*replacing = 0;
		*type = 0;
		made = 0;
	} else {
		made = s.good ? FSMakeFSSpec(s.vol, s.dir, s.chosen, spec) : -1;
	}
	if (!ok && s.good && (made == 0 || made == FNF_ERR) && spec[FSS_NAME] != 0) {
		ok = 1;
		*replacing = rq->put && name_exists(&s, s.chosen);
		*type = s.chosen_type;
		if (FSpGetFInfo(spec, finfo) == 0) {
			*type = classic_get32(finfo);
			*flags = classic_get16(finfo + 8);
		}
	}
out:
	current_dialog = NULL;
	if (s.selector != NULL)
		UCTypeSelectReleaseSelector(&s.selector);
	free(s.entries);
	guest_free(rq->pb);
	return ok;
}

/* The calls of the Standard File Package that Inside Macintosh describes as a dialog of the Dialog Manager (SFGetFile, SFPutFile, SFPGetFile, SFPPutFile and
   the Custom calls) have that dialog whether or not the program gave a hook, a modal filter or a dialog ID: its list and its buttons answer the keyboard
   (the arrow keys, Return and Enter) as that dialog's items do. StandardGetFile and StandardPutFile, and a host without a Dialog Manager (GUESS SF1), have
   Navigation Services' panel. */
static int wants_dialog_manager(const struct request *rq)
{
	return (rq->package || rq->hook != NULL || rq->hook_yd != NULL || rq->modal_filter != NULL || rq->dialog_id != 0)
		&& classic_glue_import("NewDialog") != NULL && classic_glue_import("ModalDialog") != NULL;
}

/* Runs the dialog; returns 1 with the FSSpec of the choice in spec (70 bytes), the Finder type and flags of the file, and whether
   an existing file would be replaced; 0 when the user cancelled or the dialog could not be shown */
static int run_dialog(struct request *rq, uint8_t spec[FSSPEC_SIZE], uint32_t *type, uint16_t *flags, int *replacing)
{
	uint8_t *buffer = calloc(1, NAVOPT_BUFFER + NAVREPLY_BUFFER + 64);
	uint8_t *options = buffer, *reply = buffer + NAVOPT_BUFFER, finfo[16] = { 0 };
	uint8_t **type_list = NULL, *type_data = NULL, location[8] = { 0 };
	int have_location;
	uint32_t keyword, found;
	int32_t actual = 0;
	int ok = 0;
	int16_t err = USER_CANCELED;

	if (buffer == NULL)
		return 0;
	if (wants_dialog_manager(rq)) {
		free(buffer);
		return run_dialog_manager(rq, spec, type, flags, replacing);
	}
	if (classic_glue_import_data("NavGetFile") == NULL || classic_glue_import_data("NavPutFile") == NULL) {
		free(buffer);  /* no Navigation Services in this environment: the user cannot be asked */
		return 0;
	}
	rq->pb = guest_block(CINFO_SIZE + 256);  /* the record and the name it points at (a Str255) */
	rq->pb_name = rq->pb != NULL ? rq->pb + CINFO_SIZE : NULL;
	rq->env = classic_mem_peek() != NULL ? classic_mem_peek()->env : NULL;
	NavGetDefaultDialogOptions(options);
	if (rq->put && rq->prompt != NULL && rq->prompt[0] != 0)
		memcpy(options + NAVOPT_MESSAGE, rq->prompt, rq->prompt[0] + 1u);
	if (rq->put && rq->name != NULL && rq->name[0] != 0)
		memcpy(options + NAVOPT_SAVEDNAME, rq->name, rq->name[0] + 1u);
	have_location = start_location(location);
	call_hook(rq, HOOK_FIRST_CALL);
	if (rq->put) {
		err = NavPutFile(have_location ? location : NULL, reply, options, NULL, TYPE_ANY, TYPE_ANY, NULL);
	} else {
		/* a handle to a NavTypeList of the types: the list is read through the handle by Navigation Services */
		int count = rq->num_types > NUM_TYPES_MAX ? NUM_TYPES_MAX : rq->num_types;
		int i;

		if (count > 0) {
			type_data = calloc(1, NAVTYPELIST_TYPES + 4u * (unsigned)count);
			type_list = type_data != NULL ? calloc(1, sizeof *type_list) : NULL;
			if (type_list == NULL) {
				free(type_data);
				goto done;
			}
			*type_list = type_data;
			classic_put16(type_data + NAVTYPELIST_COUNT, (uint16_t)count);
			for (i = 0; i < count; i++)
				memcpy(type_data + NAVTYPELIST_TYPES + 4 * i, rq->types + 4 * i, 4);
		}
		err = NavGetFile(have_location ? location : NULL, reply, options, NULL, NULL, rq->filter != NULL || rq->filter_yd != NULL || rq->num_types == 0 ? (void *)object_filter : NULL,
			type_list, rq);
	}
	if (err == 0 && reply[NAVREPLY_VALID] != 0
		&& AEGetNthPtr(reply + NAVREPLY_SELECTION, 1, TYPE_FSS, &keyword, &found, spec, FSSPEC_SIZE, &actual) == 0
		&& actual == FSSPEC_SIZE) {
		ok = 1;
		*replacing = reply[NAVREPLY_REPLACING] != 0;
		if (FSpGetFInfo(spec, finfo) == 0) {
			*type = classic_get32(finfo);
			*flags = classic_get16(finfo + 8);
		}
	}
	NavDisposeReply(reply);
done:
	if (have_location)
		AEDisposeDesc(location);
	call_hook(rq, HOOK_LAST_CALL);
	guest_free(rq->pb);
	free(type_list);
	free(type_data);
	free(buffer);
	return ok;
}

/* The working directory reference number for the directory with the file and the default directory of the next dialog */
static int16_t note_directory(const uint8_t spec[FSSPEC_SIZE])
{
	struct classic_tb *tb = classic_tb_process();
	int16_t vol = (int16_t)classic_get16(spec + FSS_VREF);
	int32_t dir = (int32_t)classic_get32(spec + FSS_PARID);

	set_sf_directory(vol, dir);
	return classic_tb_wd_ref(tb, vol, dir, 0);
}

static void fill_sf_reply(uint8_t *reply, int put, const uint8_t spec[FSSPEC_SIZE], uint32_t type)
{
	uint8_t len = spec[FSS_NAME] < SFR_NAME_MAX ? spec[FSS_NAME] : SFR_NAME_MAX;

	memset(reply, 0, SFREPLY_SIZE);
	reply[SFR_GOOD] = 1;
	if (!put)
		classic_put32(reply + SFR_TYPE, type);
	classic_put16(reply + SFR_VREF, (uint16_t)note_directory(spec));
	reply[SFR_NAME] = len;
	memcpy(reply + SFR_NAME + 1, spec + FSS_NAME + 1, len);
}

static void fill_standard_reply(uint8_t *reply, int put, const uint8_t spec[FSSPEC_SIZE], uint32_t type, uint16_t flags, int replacing)
{
	memset(reply, 0, STD_SIZE);
	reply[STD_GOOD] = 1;
	reply[STD_REPLACING] = (uint8_t)replacing;
	if (!put) {
		classic_put32(reply + STD_TYPE, type);
		classic_put16(reply + STD_FLAGS, flags);
	}
	memcpy(reply + STD_FILE, spec, FSSPEC_SIZE);
	note_directory(spec);
}

/* The dialog of the package is the current port while it runs (a hook draws in it), and the window or port the program had
   current before the call is current again when it returns: the dialog is the package's, and the program goes on drawing
   where it was. Inside Macintosh: Files does not say what the current port is afterwards; programs that draw or call
   ValidRect right after the call, with no SetPort of their own, rely on it being theirs (GUESS SF3). */
static void *current_port(void)
{
	void (*get_port)(void **) = (void (*)(void **))classic_glue_import("GetPort");
	void *port = NULL;

	if (get_port != NULL)
		get_port(&port);
	return port;
}

static void restore_port(void *port)
{
	void (*set_port)(void *) = (void (*)(void *))classic_glue_import("SetPort");

	if (set_port != NULL && port != NULL)
		set_port(port);
}

static void ask(struct request *rq, uint8_t *reply, int standard)
{
	uint8_t spec[FSSPEC_SIZE];
	uint32_t type = 0;
	uint16_t flags = 0;
	int replacing = 0, chosen;
	void *port;

	if (reply == NULL)
		return;
	rq->live_reply = standard ? reply : NULL;
	port = current_port();
	chosen = run_dialog(rq, spec, &type, &flags, &replacing);
	restore_port(port);
	if (!chosen) {
		memset(reply, 0, standard ? STD_SIZE : SFREPLY_SIZE);
		return;
	}
	if (standard)
		fill_standard_reply(reply, rq->put, spec, type, flags, replacing);
	else
		fill_sf_reply(reply, rq->put, spec, type);
}

static struct request get_request(void *filter, int16_t num_types, void *type_list)
{
	struct request rq = { .put = 0, .filter = (sf_filter_fn)filter, .num_types = num_types, .types = type_list };

	if (rq.num_types < -1)
		rq.num_types = -1;
	if (rq.types == NULL && rq.num_types > 0)
		rq.num_types = -1;
	return rq;
}

void classic_sf_StandardGetFile(void *filter, int16_t num_types, void *type_list, void *reply)
{
	struct request rq = get_request(filter, num_types, type_list);

	ask(&rq, reply, 1);
}

void classic_sf_StandardPutFile(void *prompt, void *default_name, void *reply)
{
	struct request rq = { .put = 1, .prompt = prompt, .name = default_name, .num_types = -1 };

	ask(&rq, reply, 1);
}

void classic_sf_SFGetFile(uint32_t where, void *prompt, void *filter, int16_t num_types, void *type_list, void *hook, void *reply)
{
	classic_sf_SFPGetFile(where, prompt, filter, num_types, type_list, hook, reply, 0, NULL);
}

void classic_sf_SFPutFile(uint32_t where, void *prompt, void *name, void *hook, void *reply)
{
	classic_sf_SFPPutFile(where, prompt, name, hook, reply, 0, NULL);
}

void classic_sf_SFPGetFile(uint32_t where, void *prompt, void *filter, int16_t num_types, void *type_list, void *hook, void *reply,
	int16_t dialog_id, void *modal_filter)
{
	struct request rq = get_request(filter, num_types, type_list);

	(void)prompt;  /* SFGetFile's prompt is not used by the dialog (Inside Macintosh volume I) */
	rq.hook = (sf_hook_fn)hook;
	rq.modal_filter = (sf_modal_fn)modal_filter;
	rq.dialog_id = dialog_id;
	rq.where = where;
	rq.package = 1;
	ask(&rq, reply, 0);
}

void classic_sf_SFPPutFile(uint32_t where, void *prompt, void *name, void *hook, void *reply, int16_t dialog_id, void *modal_filter)
{
	struct request rq = { .put = 1, .prompt = prompt, .name = name, .num_types = -1, .hook = (sf_hook_fn)hook,
		.modal_filter = (sf_modal_fn)modal_filter, .dialog_id = dialog_id, .where = where, .package = 1 };

	ask(&rq, reply, 0);
}

void classic_sf_CustomGetFile(void *filter, int16_t num_types, void *type_list, void *reply, int16_t dialog_id, uint32_t where,
	void *hook, void *modal_filter, void *active_list, void *activate, void *your_data)
{
	struct request rq = get_request(NULL, num_types, type_list);

	(void)active_list;  /* the items the program lists as active, and its activate procedure, are not used (GUESS SF2) */
	(void)activate;
	rq.filter_yd = (sf_filter_yd_fn)filter;
	rq.hook_yd = (sf_hook_yd_fn)hook;
	rq.modal_filter = (sf_modal_fn)modal_filter;
	rq.dialog_id = dialog_id;
	rq.where = where;
	rq.custom = 1;
	rq.package = 1;
	rq.your_data = your_data;
	ask(&rq, reply, 1);
}

void classic_sf_CustomPutFile(void *prompt, void *default_name, void *reply, int16_t dialog_id, uint32_t where, void *hook,
	void *modal_filter, void *active_list, void *activate, void *your_data)
{
	struct request rq = { .put = 1, .prompt = prompt, .name = default_name, .num_types = -1, .hook_yd = (sf_hook_yd_fn)hook,
		.modal_filter = (sf_modal_fn)modal_filter, .dialog_id = dialog_id, .where = where, .custom = 1, .package = 1, .your_data = your_data };

	(void)active_list;
	(void)activate;
	ask(&rq, reply, 1);
}

#else

/* A program with no Navigation Services (a host test of the bridge): the user cancels, which the packages answer with a zero record */
static void cancel(void *reply, unsigned size)
{
	if (reply != NULL)
		memset(reply, 0, size);
}

void classic_sf_StandardGetFile(void *filter, int16_t num_types, void *type_list, void *reply)
{
	(void)filter; (void)num_types; (void)type_list;
	cancel(reply, STD_SIZE);
}
void classic_sf_StandardPutFile(void *prompt, void *default_name, void *reply)
{
	(void)prompt; (void)default_name;
	cancel(reply, STD_SIZE);
}
void classic_sf_SFGetFile(uint32_t where, void *prompt, void *filter, int16_t num_types, void *type_list, void *hook, void *reply)
{
	(void)where; (void)prompt; (void)filter; (void)num_types; (void)type_list; (void)hook;
	cancel(reply, SFREPLY_SIZE);
}
void classic_sf_SFPutFile(uint32_t where, void *prompt, void *name, void *hook, void *reply)
{
	(void)where; (void)prompt; (void)name; (void)hook;
	cancel(reply, SFREPLY_SIZE);
}
void classic_sf_SFPGetFile(uint32_t where, void *prompt, void *filter, int16_t num_types, void *type_list, void *hook, void *reply,
	int16_t dialog_id, void *modal_filter)
{
	(void)dialog_id; (void)modal_filter;
	classic_sf_SFGetFile(where, prompt, filter, num_types, type_list, hook, reply);
}
void classic_sf_SFPPutFile(uint32_t where, void *prompt, void *name, void *hook, void *reply, int16_t dialog_id, void *modal_filter)
{
	(void)dialog_id; (void)modal_filter;
	classic_sf_SFPutFile(where, prompt, name, hook, reply);
}
void classic_sf_CustomGetFile(void *filter, int16_t num_types, void *type_list, void *reply, int16_t dialog_id, uint32_t where,
	void *hook, void *modal_filter, void *active_list, void *activate, void *your_data)
{
	(void)filter; (void)num_types; (void)type_list; (void)dialog_id; (void)where; (void)hook; (void)modal_filter; (void)active_list;
	(void)activate; (void)your_data;
	cancel(reply, STD_SIZE);
}
void classic_sf_CustomPutFile(void *prompt, void *default_name, void *reply, int16_t dialog_id, uint32_t where, void *hook,
	void *modal_filter, void *active_list, void *activate, void *your_data)
{
	(void)prompt; (void)default_name; (void)dialog_id; (void)where; (void)hook; (void)modal_filter; (void)active_list;
	(void)activate; (void)your_data;
	cancel(reply, STD_SIZE);
}

#endif
