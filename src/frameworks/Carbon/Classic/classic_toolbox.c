/* SPDX-License-Identifier: GPL-3.0-only */
#include "classic_toolbox.h"

#include <stdio.h>
#include <string.h>

#include "classic_auxwin.h"
#include "classic_be.h"

/* The Toolbox's record layouts, as Inside Macintosh gives them (Files: the parameter blocks; Processes: the VBL task) */
enum {
	PB_IORESULT = 16, PB_IONAMEPTR = 18, PB_IOVREFNUM = 22,            /* the header every parameter block starts with */
	PB_IOREFNUM = 24, PB_CSCODE = 26,                                  /* a Device Manager block */
	WDPB_IOWDINDEX = 26, WDPB_IOWDPROCID = 28, WDPB_IOWDVREFNUM = 32, WDPB_IOWDDIRID = 48, WDPB_SIZE = 52,
	VBL_QLINK = 0, VBL_QTYPE = 4, VBL_VBLADDR = 6, VBL_VBLCOUNT = 10, VBL_SIZE = 14, V_TYPE = 1,
	QHDR_QHEAD = 2, QHDR_QTAIL = 6, QHDR_SIZE = 10,
	FSSPEC_SIZE = 70,
	ROOT_DIR_ID = 2,                                                   /* fsRtDirID */
	UNIT_TABLE_ENTRIES = 48,                                           /* the default unit table (GUESS TB3) */
};

/* The message of a call the environment cannot make: the routine, what it needs */
static const char *refuse(const char *routine, const char *what, const char *name)
{
	static _Thread_local char message[200];

	snprintf(message, sizeof message, "%s: %s%s", routine, what, name);
	return message;
}

static uint8_t *guest(const struct classic_tb_env *env, uint32_t address, uint32_t length)
{
	return env != NULL && env->guest != NULL && address != 0 ? env->guest(env->ctx, address, length) : NULL;
}

/* Runs Darling's Carbon routine name. NULL, or why it could not be run. */
static const char *carbon(const struct classic_tb_env *env, const char *routine, const char *name, const uint32_t a[8],
	uint32_t *r3)
{
	if (env == NULL || env->carbon == NULL)
		return refuse(routine, "this environment cannot call Darling's Carbon for ", name);
	if (!env->carbon(env->ctx, name, a, r3))
		return refuse(routine, "Darling's Carbon has no ", name);
	return NULL;
}

/* length bytes of scratch guest memory with their host address */
static const char *scratch(const struct classic_tb_env *env, const char *routine, uint32_t length, uint32_t *at, uint8_t **host)
{
	if (env == NULL || env->scratch == NULL || (*at = env->scratch(env->ctx, length)) == 0
		|| (*host = guest(env, *at, length)) == NULL)
		return refuse(routine, "there is no guest memory for ", "the parameters of Darling's Carbon");
	return NULL;
}

static int16_t as_short(uint32_t r3)
{
	return (int16_t)(r3 & 0xFFFFu);
}

/* ---- low memory ---- */

static const struct { const char *name; uint32_t size; size_t at; } globals[] = {
	{ "CurDirStore", 4, offsetof(struct classic_tb, at_cur_dir_store) },
	{ "SFSaveDisk", 2, offsetof(struct classic_tb, at_sf_save_disk) },
	{ "WindowList", 4, offsetof(struct classic_tb, at_window_list) },
	{ "ROM85", 2, offsetof(struct classic_tb, at_rom85) },
	{ "ApplZone", 4, offsetof(struct classic_tb, at_appl_zone) },
	{ "SysZone", 4, offsetof(struct classic_tb, at_sys_zone) },
	{ "TheZone", 4, offsetof(struct classic_tb, at_the_zone) },
	{ "WMgrPort", 4, offsetof(struct classic_tb, at_wmgr_port) },
	{ "VBLQueue", QHDR_SIZE, offsetof(struct classic_tb, at_vbl_queue) },
};

void classic_tb_init(struct classic_tb *tb)
{
	memset(tb, 0, sizeof *tb);
}

struct classic_tb *classic_tb_process(void)
{
	static struct classic_tb process;

	return &process;
}

/* A global's place in the block, or NULL before the block is bound */
static uint8_t *lm(const struct classic_tb *tb, uint16_t at)
{
	return tb->lowmem != NULL ? tb->lowmem + at : NULL;
}

const char *classic_tb_bind_lowmem(struct classic_tb *tb, uint8_t *block, classic_tb_resolve_fn resolve)
{
	static _Thread_local char message[120];
	uint16_t at[sizeof globals / sizeof globals[0]];
	size_t i;

	for (i = 0; i < sizeof globals / sizeof globals[0]; i++) {
		uint32_t a;

		if (!resolve(globals[i].name, globals[i].size, &a) || a + globals[i].size > 0x10000u) {
			snprintf(message, sizeof message, "the low-memory list has no global %s of %u bytes", globals[i].name,
				(unsigned)globals[i].size);
			return message;
		}
		at[i] = (uint16_t)a;
	}
	for (i = 0; i < sizeof globals / sizeof globals[0]; i++)
		memcpy((uint8_t *)tb + globals[i].at, &at[i], sizeof at[i]);
	tb->lowmem = block;
	tb->resolve = resolve;
	classic_tb_set_zones(tb, tb->appl_zone, tb->sys_zone);
	return NULL;
}

uint8_t *classic_tb_global(const struct classic_tb *tb, const char *name, uint32_t size)
{
	uint32_t at;

	if (tb->lowmem == NULL || tb->resolve == NULL || !tb->resolve(name, size, &at) || at + size > 0x10000u)
		return NULL;
	return tb->lowmem + at;
}

void classic_tb_set_zones(struct classic_tb *tb, uint32_t appl_zone, uint32_t sys_zone)
{
	tb->appl_zone = appl_zone;
	tb->sys_zone = sys_zone;
	if (tb->lowmem == NULL)
		return;
	classic_put32(lm(tb, tb->at_appl_zone), appl_zone);
	classic_put32(lm(tb, tb->at_sys_zone), sys_zone);
	if (classic_get32(lm(tb, tb->at_the_zone)) == 0)
		classic_put32(lm(tb, tb->at_the_zone), appl_zone);
}

int32_t classic_tb_cur_dir_store(const struct classic_tb *tb)
{
	return tb->lowmem != NULL ? (int32_t)classic_get32(lm(tb, tb->at_cur_dir_store)) : 0;
}

int16_t classic_tb_sf_save_disk(const struct classic_tb *tb)
{
	return tb->lowmem != NULL ? (int16_t)classic_get16(lm(tb, tb->at_sf_save_disk)) : 0;
}

int16_t classic_tb_rom85(const struct classic_tb *tb)
{
	return tb->lowmem != NULL ? (int16_t)classic_get16(lm(tb, tb->at_rom85)) : 0;
}

uint32_t classic_tb_the_zone(const struct classic_tb *tb)
{
	return tb->lowmem != NULL ? classic_get32(lm(tb, tb->at_the_zone)) : tb->appl_zone;
}

uint32_t classic_tb_window_list_cached(const struct classic_tb *tb)
{
	return tb->lowmem != NULL ? classic_get32(lm(tb, tb->at_window_list)) : 0;
}

void classic_tb_note_window_list(struct classic_tb *tb, uint32_t front)
{
	if (tb->lowmem != NULL)
		classic_put32(lm(tb, tb->at_window_list), front);
}

/* ---- Memory Manager ---- */

enum { NEW_PTR_FAILED = 0 };

/* NewPtrSysClear(size): the system heap zone is not a separate heap here (there is one heap, malloc's, and the zone records
   only stand for the two zones), so the block comes from NewPtrClear, which zeroes it as the call says. A negative size is
   not a size that can be had: memFullErr in MemErr and NIL, the way the classic layer answers it for the 68k (classic_mem.h). */
const char *classic_tb_new_ptr_sys_clear(struct classic_tb *tb, const struct classic_tb_env *env, int32_t size, uint32_t *ptr)
{
	uint32_t a[8] = { (uint32_t)size }, ignore;
	const char *m;

	(void)tb;
	*ptr = NEW_PTR_FAILED;
	if (size < 0) {
		a[0] = (uint32_t)CLASSIC_TB_MEMFULLERR;
		return carbon(env, "NewPtrSysClear", "LMSetMemErr", a, &ignore);
	}
	return (m = carbon(env, "NewPtrSysClear", "NewPtrClear", a, ptr)) != NULL ? m : NULL;
}

/* The pages that cover count bytes at address, rounded as the Virtual Memory Manager rounds: the page the address lies in
   to the page that holds its last byte. 0 if the range is not one. */
static int page_range(uint32_t address, uint32_t count, uint32_t *first, uint32_t *pages)
{
	uint64_t end;

	if (address == 0 || count == 0)
		return 0;
	end = (uint64_t)address + (uint64_t)count - 1;
	if (end > UINT32_MAX)
		return 0;
	*first = address / CLASSIC_TB_VM_PAGE;
	*pages = (uint32_t)(end / CLASSIC_TB_VM_PAGE) - *first + 1;
	return 1;
}

/* LockMemory(address, count): with no virtual memory every page is resident already, so the call keeps the record that
   UnlockMemory is checked against: an unlock of a range that was not locked is notLockedErr, a lock that finds no room in the
   record notEnoughMemoryErr. A range that is not one (address NIL, count 0, or past 4 GiB) is paramErr. */
const char *classic_tb_lock_memory(struct classic_tb *tb, uint32_t address, uint32_t count, int32_t *err)
{
	uint32_t first, pages;
	size_t i, free_slot = CLASSIC_TB_LOCK_MAX;

	if (!page_range(address, count, &first, &pages)) {
		*err = CLASSIC_TB_PARAMERR;
		return NULL;
	}
	for (i = 0; i < CLASSIC_TB_LOCK_MAX; i++) {
		if (tb->locked[i].count == 0)
			free_slot = free_slot == CLASSIC_TB_LOCK_MAX ? i : free_slot;
		else if (tb->locked[i].page <= first && first + pages <= tb->locked[i].page + tb->locked[i].count) {
			*err = CLASSIC_TB_NOERR;  /* already inside a locked range */
			return NULL;
		}
	}
	if (free_slot == CLASSIC_TB_LOCK_MAX) {
		*err = CLASSIC_TB_NOTENOUGHMEMORYERR;
		return NULL;
	}
	tb->locked[free_slot].page = first;
	tb->locked[free_slot].count = pages;
	*err = CLASSIC_TB_NOERR;
	return NULL;
}

/* UnlockMemory(address, count): releases every locked range the pages of the call cover entirely */
const char *classic_tb_unlock_memory(struct classic_tb *tb, uint32_t address, uint32_t count, int32_t *err)
{
	uint32_t first, pages;
	size_t i;
	int any = 0;

	if (!page_range(address, count, &first, &pages)) {
		*err = CLASSIC_TB_PARAMERR;
		return NULL;
	}
	for (i = 0; i < CLASSIC_TB_LOCK_MAX; i++)
		if (tb->locked[i].count != 0 && first <= tb->locked[i].page
			&& tb->locked[i].page + tb->locked[i].count <= first + pages) {
			tb->locked[i].count = 0;
			any = 1;
		}
	*err = any ? CLASSIC_TB_NOERR : CLASSIC_TB_NOTLOCKEDERR;
	return NULL;
}

/* GetZone, SetZone, SystemZone: TheZone is in low memory, so an application that reads it directly and one that calls GetZone
   agree. SetZone stores whatever it is given, as the book gives it no failure. */
uint32_t classic_tb_get_zone(const struct classic_tb *tb)
{
	return classic_tb_the_zone(tb);
}

/* A handle of size zeroed bytes from Carbon, and the host address of its block. NULL, or why not. */
static const char *new_clear_handle(const struct classic_tb_env *env, uint32_t size, uint32_t *handle, uint8_t **block)
{
	uint32_t a[8] = { size }, master;
	uint8_t *m;
	const char *why = carbon(env, "GetAuxWin", "NewHandleClear", a, handle);

	if (why != NULL)
		return why;
	if (*handle == 0 || (m = guest(env, *handle, 4)) == NULL)
		return refuse("GetAuxWin", "there is no memory for ", "the default auxiliary window record");
	master = classic_get32(m);
	if ((*block = guest(env, master, size)) == NULL)
		return refuse("GetAuxWin", "there is no memory for ", "the default auxiliary window record");
	return NULL;
}

const char *classic_tb_get_aux_win(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t window, uint32_t handle_out, uint32_t *answer)
{
	uint8_t *out;

	(void)window;  /* no window has a color table of its own, as SetWinColor keeps none */
	*answer = 0;
	if (tb->default_aux_win == 0) {
		uint32_t table_handle, aux_handle;
		uint8_t *table, *aux;
		const char *why = new_clear_handle(env, CLASSIC_WCTB_SIZE, &table_handle, &table);

		if (why != NULL || (why = new_clear_handle(env, CLASSIC_AUXWIN_SIZE, &aux_handle, &aux)) != NULL)
			return why;
		classic_wctb_fill(table);
		classic_auxwin_fill(aux, table_handle);
		tb->default_aux_win = aux_handle;
	}
	if (handle_out != 0) {
		if ((out = guest(env, handle_out, 4)) == NULL)
			return refuse("GetAuxWin", "the place for ", "the handle is not guest memory");
		classic_put32(out, tb->default_aux_win);
	}
	return NULL;
}

void classic_tb_set_zone(struct classic_tb *tb, uint32_t zone)
{
	if (tb->lowmem != NULL)
		classic_put32(lm(tb, tb->at_the_zone), zone);
}

uint32_t classic_tb_system_zone(const struct classic_tb *tb)
{
	return tb->lowmem != NULL ? classic_get32(lm(tb, tb->at_sys_zone)) : tb->sys_zone;
}

/* ---- File Manager: working directories ---- */

static int is_wd_ref(int16_t ref)
{
	return ref >= CLASSIC_TB_WD_FIRST && ref < CLASSIC_TB_WD_FIRST + CLASSIC_TB_WD_MAX;
}

static struct classic_tb_wd *wd_of(struct classic_tb *tb, int16_t ref)
{
	struct classic_tb_wd *w;

	if (!is_wd_ref(ref))
		return NULL;
	w = &tb->wds[ref - CLASSIC_TB_WD_FIRST];
	return w->ref == ref ? w : NULL;
}

/* The (volume, directory) pair a volume specification stands for, as FSMakeFSSpec takes them: 0 is the default volume and
   directory, which Carbon keeps (HSetVol), a working directory reference number is the directory it names, and a volume reference
   number is the root of that volume (Inside Macintosh: Files, "Specifying a Volume"). A working directory number that is not
   open names no volume: nsvErr. */
static int resolve(struct classic_tb *tb, int16_t vref, int16_t *vol, int32_t *dir)
{
	struct classic_tb_wd *w;

	if (vref == 0) {
		*vol = 0;
		*dir = 0;
		return CLASSIC_TB_NOERR;
	}
	if (is_wd_ref(vref)) {
		if ((w = wd_of(tb, vref)) == NULL)
			return CLASSIC_TB_NSVERR;
		*vol = w->vref;
		*dir = w->dir;
		return CLASSIC_TB_NOERR;
	}
	*vol = vref;
	*dir = ROOT_DIR_ID;
	return CLASSIC_TB_NOERR;
}

/* The default volume and directory, from Carbon's HGetVol, with its name copied to name (guest address, may be 0) */
static const char *default_volume(const struct classic_tb_env *env, const char *routine, uint32_t name, int16_t *vol, int32_t *dir,
	int32_t *err)
{
	uint32_t a[8] = { name }, at, r3;
	uint8_t *s;
	const char *m;

	if ((m = scratch(env, routine, 8, &at, &s)) != NULL)
		return m;
	a[1] = at;
	a[2] = at + 4;
	if ((m = carbon(env, routine, "HGetVol", a, &r3)) != NULL)
		return m;
	*err = as_short(r3);
	*vol = (int16_t)classic_get16(s);
	*dir = (int32_t)classic_get32(s + 4);
	return NULL;
}

static int16_t launch_vol;
static int32_t launch_dir;

void classic_tb_set_launch_directory(int16_t vol, int32_t dir)
{
	launch_vol = vol;
	launch_dir = dir;
}

int classic_tb_launch_directory(int16_t *vol, int32_t *dir)
{
	*vol = launch_vol;
	*dir = launch_dir;
	return launch_vol != 0 && launch_dir != 0;
}

const char *classic_tb_start_standard_file(struct classic_tb *tb, const struct classic_tb_env *env)
{
	int16_t vol;
	int32_t dir, err;
	const char *m;

	if (tb->lowmem == NULL || classic_tb_cur_dir_store(tb) != 0 || classic_tb_sf_save_disk(tb) != 0)
		return NULL;
	if (!classic_tb_launch_directory(&vol, &dir)
		&& ((m = default_volume(env, "LMGetCurDirStore", 0, &vol, &dir, &err)) != NULL || err != CLASSIC_TB_NOERR))
		return m;
	classic_put16(lm(tb, tb->at_sf_save_disk), (uint16_t)-vol);
	classic_put32(lm(tb, tb->at_cur_dir_store), (uint32_t)dir);
	return NULL;
}

int classic_tb_wd_for_dir(struct classic_tb *tb, int16_t vol, int32_t dir)
{
	size_t i;

	for (i = 0; i < CLASSIC_TB_WD_MAX; i++)
		if (tb->wds[i].ref != 0 && tb->wds[i].vref == vol && tb->wds[i].dir == dir)
			return tb->wds[i].ref;
	return 0;
}

/* GetVol(volName, *vRefNum): the default volume, with the name of the volume, and a working directory reference number for the
   default directory when that is not the root (Inside Macintosh: Files, "Manipulating the Default Volume" and GetVol): one that is
   open for the directory already, else a new one, as PBGetVol answers. Carbon keeps the default directory, and HGetVol answers it.
   Test: tests/ppc-cfm/check_classic_tb.c (test_vol) */
const char *classic_tb_get_vol(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t name, uint32_t vref_out, int32_t *err)
{
	int16_t vol = 0;
	int32_t dir = 0;
	uint8_t *out;
	const char *m;

	*err = CLASSIC_TB_PARAMERR;
	if ((out = guest(env, vref_out, 2)) == NULL)
		return NULL;
	if (name != 0 && guest(env, name, 28) == NULL)
		return NULL;  /* a Str27 */
	if ((m = default_volume(env, "GetVol", name, &vol, &dir, err)) != NULL)
		return m;
	if (*err == CLASSIC_TB_NOERR) {
		int wd = dir != ROOT_DIR_ID && dir != 0 ? classic_tb_wd_for_dir(tb, vol, dir) : 0;

		if (wd == 0 && dir != ROOT_DIR_ID && dir != 0)
			wd = classic_tb_wd_ref(tb, vol, dir, 0);
		classic_put16(out, (uint16_t)(wd != 0 ? wd : vol));
	}
	return NULL;
}

/* SetVol(volName, vRefNum): HSetVol on the volume and directory the specification stands for. A volume or working directory number
   designates the volume or directory, and the volume name that GetVol hands out with it (a bare name, no colon in it) is the same
   specification said twice, so that the pair can be passed back unchanged (Inside Macintosh: Files, GetVol and SetVol): only a
   name that is a pathname (it has a colon) is passed on with the number, where it is relative to the directory the number names. */
const char *classic_tb_set_vol(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t name, int16_t vref, int32_t *err)
{
	uint32_t a[8] = { name }, r3;
	int16_t vol;
	int32_t dir;
	const char *m;

	if (vref == 0 && name == 0) {  /* no volume to make the default */
		*err = CLASSIC_TB_PARAMERR;
		return NULL;
	}
	if ((*err = resolve(tb, vref, &vol, &dir)) != CLASSIC_TB_NOERR)
		return NULL;
	if (vref != 0 && name != 0) {
		const uint8_t *s = guest(env, name, 1);

		if (s != NULL && (s = guest(env, name, 1u + s[0])) != NULL && memchr(s + 1, ':', s[0]) == NULL)
			a[0] = 0;
	}
	a[1] = (uint32_t)(int32_t)vol;
	a[2] = (uint32_t)dir;
	if ((m = carbon(env, "SetVol", "HSetVol", a, &r3)) != NULL)
		return m;
	*err = as_short(r3);
	return NULL;
}

/* OpenWD(vRefNum, dirID, procID, *wdRefNum) */
const char *classic_tb_open_wd(struct classic_tb *tb, const struct classic_tb_env *env, int16_t vref, int32_t dir, int32_t proc,
	uint32_t wd_out, int32_t *err)
{
	uint32_t a[8] = { 0 }, r3, at;
	int16_t vol;
	int32_t base;
	uint8_t *out, *s;
	int16_t ref;
	const char *m;

	*err = CLASSIC_TB_PARAMERR;
	if ((out = guest(env, wd_out, 2)) == NULL)
		return NULL;
	if (vref == 0) {  /* the default volume, and its directory when dirID is 0 */
		if ((m = default_volume(env, "OpenWD", 0, &vol, &base, err)) != NULL)
			return m;
	} else if ((*err = resolve(tb, vref, &vol, &base)) != CLASSIC_TB_NOERR)
		return NULL;
	if (dir == 0)
		dir = base;
	/* the directory must exist: the spec of its (empty) name is made, which fnfErr refuses */
	if ((m = scratch(env, "OpenWD", FSSPEC_SIZE + 2, &at, &s)) != NULL)
		return m;
	s[FSSPEC_SIZE] = 0;  /* the empty Pascal name */
	a[0] = (uint32_t)(int32_t)vol;
	a[1] = (uint32_t)dir;
	a[2] = at + FSSPEC_SIZE;
	a[3] = at;
	if ((m = carbon(env, "OpenWD", "FSMakeFSSpec", a, &r3)) != NULL)
		return m;
	if (as_short(r3) != CLASSIC_TB_NOERR) {
		*err = as_short(r3) == CLASSIC_TB_NSVERR ? CLASSIC_TB_NSVERR : CLASSIC_TB_FNFERR;
		return NULL;
	}
	*err = CLASSIC_TB_NOERR;
	if ((ref = classic_tb_wd_ref(tb, vol, dir, proc)) == 0) {
		*err = CLASSIC_TB_TMWDOERR;
		return NULL;
	}
	classic_put16(out, (uint16_t)ref);
	return NULL;
}

int16_t classic_tb_wd_ref(struct classic_tb *tb, int16_t vol, int32_t dir, int32_t proc)
{
	size_t i, slot = CLASSIC_TB_WD_MAX;

	if (dir == ROOT_DIR_ID)  /* the root directory needs no working directory: the volume stands for it */
		return vol;
	for (i = 0; i < CLASSIC_TB_WD_MAX; i++) {
		if (tb->wds[i].ref == 0) {
			slot = slot == CLASSIC_TB_WD_MAX ? i : slot;
		} else if (tb->wds[i].vref == vol && tb->wds[i].dir == dir && tb->wds[i].proc == proc) {
			return tb->wds[i].ref;  /* the working directory of this user exists already */
		}
	}
	if (slot == CLASSIC_TB_WD_MAX)
		return 0;
	tb->wds[slot] = (struct classic_tb_wd){ (int16_t)(CLASSIC_TB_WD_FIRST + (int)slot), vol, dir, proc };
	return tb->wds[slot].ref;
}

/* CloseWD(wdRefNum): releases the working directory; a volume reference number is left alone, and a working directory number
   that is not open is rfNumErr. */
const char *classic_tb_close_wd(struct classic_tb *tb, int16_t wd, int32_t *err)
{
	struct classic_tb_wd *w;

	if (!is_wd_ref(wd)) {
		*err = CLASSIC_TB_NOERR;
		return NULL;
	}
	if ((w = wd_of(tb, wd)) == NULL) {
		*err = CLASSIC_TB_RFNUMERR;
		return NULL;
	}
	memset(w, 0, sizeof *w);
	*err = CLASSIC_TB_NOERR;
	return NULL;
}

int classic_tb_is_wd_ref(int16_t ref)
{
	return is_wd_ref(ref);
}

int classic_tb_wd_lookup(const struct classic_tb *tb, int16_t ref, int16_t *vol, int32_t *dir, int32_t *proc)
{
	const struct classic_tb_wd *w = wd_of((struct classic_tb *)tb, ref);

	if (w == NULL)
		return 0;
	*vol = w->vref;
	*dir = w->dir;
	*proc = w->proc;
	return 1;
}

/* PBGetWDInfo: the working directory vref names (index 0) or the index-th open one (on vref's volume when that is not 0). The volume is
   always a volume reference number; the answer's reference number is a working directory reference number when the call asks by one or by
   index. A volume reference number is the root directory of that volume, without a working directory (user identifier 0). Darling has one
   volume, which the default volume names: any other volume reference number is nsvErr. An index past the open ones is rfNumErr (GUESS TB2). */
int32_t classic_tb_wd_info(struct classic_tb *tb, int16_t vref, int16_t index, int16_t def_vol, int32_t def_dir, int16_t *answer_vref,
	int16_t *vol, int32_t *dir, int32_t *proc)
{
	size_t i, seen = 0;

	*vol = def_vol;
	*dir = def_dir;
	*proc = 0;
	if (index < 0)
		return CLASSIC_TB_PARAMERR;
	if (index == 0) {
		struct classic_tb_wd *w;

		*answer_vref = vref;
		if (vref == 0) {
			*answer_vref = def_vol;
		} else if (is_wd_ref(vref)) {
			if ((w = wd_of(tb, vref)) == NULL)
				return CLASSIC_TB_RFNUMERR;
			*vol = w->vref;
			*dir = w->dir;
			*proc = w->proc;
		} else {
			if (vref != def_vol)
				return CLASSIC_TB_NSVERR;
			*dir = ROOT_DIR_ID;
		}
		if (vref == 0)
			*dir = (int32_t)(*dir != 0 ? *dir : ROOT_DIR_ID);
		return CLASSIC_TB_NOERR;
	}
	if (vref != 0 && !is_wd_ref(vref) && vref != def_vol)
		return CLASSIC_TB_NSVERR;
	for (i = 0; i < CLASSIC_TB_WD_MAX; i++) {
		if (tb->wds[i].ref == 0 || (vref != 0 && tb->wds[i].vref != (is_wd_ref(vref) && wd_of(tb, vref) ? wd_of(tb, vref)->vref : vref)))
			continue;
		if (++seen == (size_t)index) {
			*answer_vref = tb->wds[i].ref;
			*vol = tb->wds[i].vref;
			*dir = tb->wds[i].dir;
			*proc = tb->wds[i].proc;
			return CLASSIC_TB_NOERR;
		}
	}
	return CLASSIC_TB_RFNUMERR;
}

/* PBGetWDInfoSync(pb) of a guest's parameter block: the answer of classic_tb_wd_info, ioNamePtr, if not NIL, receives the name of the volume. */
const char *classic_tb_get_wd_info(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t pb, int32_t *err)
{
	uint8_t *p;
	uint32_t name;
	int16_t vref, index, vol, answer_vref = 0, def_vol;
	int32_t dir, proc, def_dir;
	const char *m;

	if ((p = guest(env, pb, WDPB_SIZE)) == NULL) {
		*err = CLASSIC_TB_PARAMERR;
		return NULL;
	}
	name = classic_get32(p + PB_IONAMEPTR);
	vref = (int16_t)classic_get16(p + PB_IOVREFNUM);
	index = (int16_t)classic_get16(p + WDPB_IOWDINDEX);
	if (index < 0) {
		*err = CLASSIC_TB_PARAMERR;
		goto done;
	}
	/* the boot volume, which names the one volume (and fills the name asked for) */
	if ((m = default_volume(env, "PBGetWDInfoSync", name, &def_vol, &def_dir, err)) != NULL)
		return m;
	if (*err != CLASSIC_TB_NOERR)
		goto done;
	if ((*err = classic_tb_wd_info(tb, vref, index, def_vol, def_dir, &answer_vref, &vol, &dir, &proc)) != CLASSIC_TB_NOERR)
		goto done;
	classic_put16(p + PB_IOVREFNUM, (uint16_t)answer_vref);
	classic_put32(p + WDPB_IOWDPROCID, (uint32_t)proc);
	classic_put16(p + WDPB_IOWDVREFNUM, (uint16_t)vol);
	classic_put32(p + WDPB_IOWDDIRID, (uint32_t)dir);
done:
	classic_put16(p + PB_IORESULT, (uint16_t)*err);
	return NULL;
}

/* ---- File Manager: the file calls that take a name and a volume ---- */

/* The spec of name in the volume and directory the specification stands for. NULL and *err (noErr when the spec is made) or the
   message of a call that cannot be made. */
static const char *make_spec(struct classic_tb *tb, const struct classic_tb_env *env, const char *routine, uint32_t name,
	int16_t vref, uint32_t *spec, int32_t *err)
{
	uint8_t *s;
	uint32_t at, a[8] = { 0 }, r3;
	int16_t vol;
	int32_t dir;
	const char *m;

	if ((*err = resolve(tb, vref, &vol, &dir)) != CLASSIC_TB_NOERR)
		return NULL;
	if ((m = scratch(env, routine, FSSPEC_SIZE, &at, &s)) != NULL)
		return m;
	a[0] = (uint32_t)(int32_t)vol;
	a[1] = (uint32_t)dir;
	a[2] = name;
	a[3] = at;
	if ((m = carbon(env, routine, "FSMakeFSSpec", a, &r3)) != NULL)
		return m;
	*spec = at;
	*err = as_short(r3);
	return NULL;
}

/* FSOpen(fileName, vRefNum, *refNum), FSDelete(fileName, vRefNum), GetFInfo(fileName, vRefNum, *fndrInfo) and SetFInfo(fileName,
   vRefNum, *fndrInfo): the file the name, the volume and the default directory give is found with FSMakeFSSpec and the work is done
   by FSpOpenDF (permission fsCurPerm, the data fork, as the book has FSOpen do), FSpDelete, FSpGetFInfo and FSpSetFInfo (Rename,
   SetFLock and RstFLock: FSpRename, FSpSetFLock and FSpRstFLock), so
   that their errors are Carbon's: fnfErr for a file that is not there and the rest. */
const char *classic_tb_file_call(struct classic_tb *tb, const struct classic_tb_env *env, enum classic_tb_file_call which,
	uint32_t name, int16_t vref, uint32_t arg, int32_t *err)
{
	static const char *const routines[] = { "FSOpen", "FSDelete", "GetFInfo", "SetFInfo", "Rename", "SetFLock", "RstFLock" };
	static const char *const carbons[] = { "FSpOpenDF", "FSpDelete", "FSpGetFInfo", "FSpSetFInfo", "FSpRename", "FSpSetFLock", "FSpRstFLock" };
	uint32_t spec, a[8] = { 0 }, r3;
	const char *m;

	if (which != CLASSIC_TB_FSDELETE && which != CLASSIC_TB_SETFLOCK && which != CLASSIC_TB_RSTFLOCK
		&& guest(env, arg, which == CLASSIC_TB_FSOPEN ? 2 : which == CLASSIC_TB_RENAME ? 1 : 16) == NULL) {
		*err = CLASSIC_TB_PARAMERR;  /* no place for the answer, or no information or new name to set */
		return NULL;
	}
	if ((m = make_spec(tb, env, routines[which], name, vref, &spec, err)) != NULL || *err != CLASSIC_TB_NOERR)
		return m;
	a[0] = spec;
	switch (which) {
	case CLASSIC_TB_FSOPEN:
		a[1] = 0;  /* fsCurPerm */
		a[2] = arg;
		break;
	case CLASSIC_TB_FSDELETE:
	case CLASSIC_TB_SETFLOCK:
	case CLASSIC_TB_RSTFLOCK:
		break;
	default:
		a[1] = arg;
	}
	if ((m = carbon(env, routines[which], carbons[which], a, &r3)) != NULL)
		return m;
	*err = as_short(r3);
	return NULL;
}

/* Create(fileName, vRefNum, creator, fileType): an empty file, made with FSpCreate in the directory the volume specification stands for. The
   spec of a name that is not there is made all the same (FSMakeFSSpec answers fnfErr with the spec filled in), so that fnfErr is the way to a new
   file; a file that is there is dupFNErr (Inside Macintosh: Files, "Create") and the other errors are Carbon's. */
const char *classic_tb_create(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t name, int16_t vref, uint32_t creator,
	uint32_t file_type, int32_t *err)
{
	uint32_t spec, a[8] = { 0 }, r3;
	const char *m;

	if ((m = make_spec(tb, env, "Create", name, vref, &spec, err)) != NULL || (*err != CLASSIC_TB_NOERR && *err != CLASSIC_TB_FNFERR))
		return m;
	a[0] = spec;
	a[1] = creator;
	a[2] = file_type;
	a[3] = 0;  /* smSystemScript */
	if ((m = carbon(env, "Create", "FSpCreate", a, &r3)) != NULL)
		return m;
	*err = as_short(r3);
	return NULL;
}

/* PBDeleteSync(paramBlock): FSDelete on ioNamePtr and ioVRefNum; ioResult gets the result */
const char *classic_tb_pb_delete(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t pb, int32_t *err)
{
	uint8_t *p = guest(env, pb, 26);
	const char *m;

	if (p == NULL) {
		*err = CLASSIC_TB_PARAMERR;
		return NULL;
	}
	m = classic_tb_file_call(tb, env, CLASSIC_TB_FSDELETE, classic_get32(p + PB_IONAMEPTR), (int16_t)classic_get16(p + PB_IOVREFNUM), 0, err);
	if (m == NULL)
		classic_put16(p + PB_IORESULT, (uint16_t)*err);
	return m;
}

/* ---- Device Manager ---- */

/* The unit number a driver reference number stands for (the reference number is the one's complement of it, Inside Macintosh: Devices),
   or -1 for a number that is none */
static int unit_of(int16_t ref)
{
	int unit = ~(int)ref;

	return ref < 0 && unit < UNIT_TABLE_ENTRIES ? unit : -1;
}

/* OpenDriver(name, *drvrRefNum): the driver of that name is in the unit table or in a 'DRVR' resource of the application or the
   system. Darling has no device drivers (the unit table is empty and no DRVR resource is a driver it can run), so every name is
   a driver resource that is not found: dInstErr, and the reference number is left alone. A name that is not a Pascal string
   of a period and 1 to 254 more bytes is paramErr. */
const char *classic_tb_open_driver(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t name, uint32_t ref_out, int32_t *err)
{
	uint8_t *n = guest(env, name, 1);

	(void)tb;
	if (n == NULL || n[0] < 2 || (n = guest(env, name, 1u + n[0])) == NULL || n[1] != '.' || guest(env, ref_out, 2) == NULL) {
		*err = CLASSIC_TB_PARAMERR;
		return NULL;
	}
	*err = CLASSIC_TB_DINSTERR;
	return NULL;
}

/* CloseDriver(refNum): a reference number of a unit table entry that is empty is unitEmptyErr, any other badUnitErr */
int32_t classic_tb_close_driver(struct classic_tb *tb, int16_t ref)
{
	(void)tb;
	return unit_of(ref) >= 0 ? CLASSIC_TB_UNITEMPTYERR : CLASSIC_TB_BADUNITERR;
}

/* PBControlSync(paramBlock): the driver ioRefNum names takes the control call csCode. No driver is open, so the answer is the
   one of an empty unit (unitEmptyErr) or of a number that names none (badUnitErr), in ioResult too. */
const char *classic_tb_pb_control(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t pb, int32_t *err)
{
	uint8_t *p = guest(env, pb, PB_CSCODE + 2);

	if (p == NULL) {
		*err = CLASSIC_TB_PARAMERR;
		return NULL;
	}
	*err = classic_tb_close_driver(tb, (int16_t)classic_get16(p + PB_IOREFNUM));
	classic_put16(p + PB_IORESULT, (uint16_t)*err);
	return NULL;
}

/* ---- Operating System Utilities: SysEnvirons ---- */

enum {
	ENV_VERSION = 0, ENV_MACHINE = 2, ENV_SYSTEM_VERSION = 4, ENV_PROCESSOR = 6, ENV_HAS_FPU = 8, ENV_HAS_COLOR_QD = 9,
	ENV_KEYBOARD = 10, ENV_APPLETALK = 12, ENV_SYS_VREFNUM = 14, ENV_SIZE = 16,
	ENV_NOT_PRESENT = -5500, ENV_BAD_VERS = -5501, ENV_VERS_TOO_BIG = -5502,
	ENV_CUR_VERS = 2, ENV_68040 = 5, ENV_MACH_UNKNOWN = 0,
};

/* The response of Gestalt for selector, 0 if Carbon does not answer it */
static const char *gestalt(const struct classic_tb_env *env, const char *routine, uint32_t selector, uint32_t scratch_at, uint8_t *s,
	uint32_t *value)
{
	uint32_t a[8] = { selector, scratch_at }, r3;
	const char *m;

	classic_put32(s, 0);
	if ((m = carbon(env, routine, "Gestalt", a, &r3)) != NULL)
		return m;
	*value = as_short(r3) == CLASSIC_TB_NOERR ? classic_get32(s) : 0;
	return NULL;
}

/* SysEnvirons(versionRequested, *theWorld): the 16-byte record of Inside Macintosh: Operating System Utilities, built from Gestalt
   as that book says the call stands in for it. A nonpositive version is envBadVers; a version above 2 gets the version 2 record
   and envVersTooBig. The machine is unknown, the processor is the 68040 a PowerPC Mac's emulator reports for 68k code (GUESS
   TB4), the FPU and Color QuickDraw are there, the keyboard is Gestalt's 'kbd ', AppleTalk is not loaded and the system
   volume is the default one. */
const char *classic_tb_sys_environs(const struct classic_tb_env *env, int16_t version, uint32_t world, int32_t *err)
{
	uint8_t *w = guest(env, world, ENV_SIZE), *s;
	uint32_t at, sysv, kbd;
	const char *m;

	if (w == NULL) {
		*err = CLASSIC_TB_PARAMERR;
		return NULL;
	}
	if (version <= 0) {
		*err = ENV_BAD_VERS;
		return NULL;
	}
	if ((m = scratch(env, "SysEnvirons", 4, &at, &s)) != NULL)
		return m;
	if ((m = gestalt(env, "SysEnvirons", 0x73797376u /* 'sysv' */, at, s, &sysv)) != NULL
		|| (m = gestalt(env, "SysEnvirons", 0x6B626420u /* 'kbd ' */, at, s, &kbd)) != NULL)
		return m;
	memset(w, 0, ENV_SIZE);
	classic_put16(w + ENV_VERSION, (uint16_t)(version > ENV_CUR_VERS ? ENV_CUR_VERS : version));
	classic_put16(w + ENV_MACHINE, ENV_MACH_UNKNOWN);
	classic_put16(w + ENV_SYSTEM_VERSION, (uint16_t)sysv);
	classic_put16(w + ENV_PROCESSOR, ENV_68040);
	w[ENV_HAS_FPU] = 1;
	w[ENV_HAS_COLOR_QD] = 1;
	classic_put16(w + ENV_KEYBOARD, (uint16_t)kbd);
	classic_put16(w + ENV_APPLETALK, 0);
	classic_put16(w + ENV_SYS_VREFNUM, 0);
	*err = version > ENV_CUR_VERS ? ENV_VERS_TOO_BIG : CLASSIC_TB_NOERR;
	return NULL;
}

/* ---- Trap Manager ---- */

enum { UNIMPLEMENTED_TOOL_SLOT = 0x9F };  /* _Unimplemented is $A89F, a Toolbox trap: slot $9F */

uint32_t classic_tb_unimplemented_address(const struct classic_tb *tb)
{
	return tb->trap_base;
}

static uint32_t stub_address(const struct classic_tb *tb, int toolbox, uint32_t index)
{
	return tb->trap_base + 2u * (1u + (toolbox ? CLASSIC_TB_OS_SLOTS : 0u) + index);
}

/* The tables: every slot answers _Unimplemented's address, except the slots of the traps the list says exist, which answer an address
   of their own (the stub area has one per slot), as a Mac's tables do (Inside Macintosh: Operating System Utilities, Trap Manager: a trap
   that is not implemented has the address of the code that _Unimplemented runs). _Unimplemented itself answers that address. */
void classic_tb_set_traps(struct classic_tb *tb, const struct classic_tb_trap *traps, size_t ntraps, uint32_t base)
{
	size_t i;

	tb->traps = traps;
	tb->ntraps = ntraps;
	tb->trap_base = base;
	for (i = 0; i < CLASSIC_TB_OS_SLOTS; i++)
		tb->os_table[i] = base;
	for (i = 0; i < CLASSIC_TB_TOOL_SLOTS; i++)
		tb->tool_table[i] = base;
	for (i = 0; i < ntraps; i++) {
		const struct classic_tb_trap *t = &traps[i];

		if (!t->present || t->index >= (t->toolbox ? CLASSIC_TB_TOOL_SLOTS : CLASSIC_TB_OS_SLOTS))
			continue;
		(t->toolbox ? tb->tool_table : tb->os_table)[t->index] = stub_address(tb, t->toolbox, t->index);
	}
	tb->tool_table[UNIMPLEMENTED_TOOL_SLOT] = base;
	tb->traps_built = base != 0;
}

/* NGetTrapAddress(trapNum, tTyp) and GetToolTrapAddress(trapNum): the table entry. A trap number or word is cut to the table's index
   (the Toolbox table has 1024 entries, the OS table 256); an answer of 0 means there are no tables. */
uint32_t classic_tb_get_trap_address(struct classic_tb *tb, uint16_t trap, int kind)
{
	if (!tb->traps_built)
		return 0;
	return kind ? tb->tool_table[trap & (CLASSIC_TB_TOOL_SLOTS - 1)] : tb->os_table[trap & (CLASSIC_TB_OS_SLOTS - 1)];
}

/* NSetTrapAddress, SetToolTrapAddress: stores the address as given, so that a later get answers it */
void classic_tb_set_trap_address(struct classic_tb *tb, uint32_t address, uint16_t trap, int kind)
{
	if (!tb->traps_built)
		return;
	if (kind)
		tb->tool_table[trap & (CLASSIC_TB_TOOL_SLOTS - 1)] = address;
	else
		tb->os_table[trap & (CLASSIC_TB_OS_SLOTS - 1)] = address;
}

const struct classic_tb_trap *classic_tb_trap_of_address(const struct classic_tb *tb, uint32_t address)
{
	uint32_t slot;
	int toolbox;
	size_t i;

	if (!tb->traps_built || address <= tb->trap_base || address >= tb->trap_base + CLASSIC_TB_STUB_BYTES
		|| (address - tb->trap_base) % 2 != 0)
		return NULL;
	slot = (address - tb->trap_base) / 2 - 1;
	toolbox = slot >= CLASSIC_TB_OS_SLOTS;
	if (toolbox)
		slot -= CLASSIC_TB_OS_SLOTS;
	for (i = 0; i < tb->ntraps; i++)
		if (tb->traps[i].present && tb->traps[i].toolbox == toolbox && tb->traps[i].index == slot)
			return &tb->traps[i];
	return NULL;
}

/* The routine descriptor of a trap is the odd address after the trap's stub */
uint32_t classic_tb_descriptor_of_trap(const struct classic_tb *tb, uint32_t address)
{
	return classic_tb_trap_of_address(tb, address) != NULL ? address + 1 : 0;
}

const struct classic_tb_trap *classic_tb_trap_of_descriptor(const struct classic_tb *tb, uint32_t descriptor)
{
	return (descriptor & 1u) != 0 ? classic_tb_trap_of_address(tb, descriptor - 1) : NULL;
}

/* ---- Vertical Retrace Manager ---- */

static uint8_t *vbl_queue(struct classic_tb *tb)
{
	if (tb->vbl_header != NULL)
		return tb->vbl_header;
	return tb->lowmem != NULL ? tb->lowmem + tb->at_vbl_queue : tb->vbl_fallback;
}

uint8_t *classic_tb_vbl_queue_header(struct classic_tb *tb)
{
	return vbl_queue(tb);
}

void classic_tb_set_vbl_header(struct classic_tb *tb, uint8_t *header)
{
	memset(header, 0, QHDR_SIZE);
	tb->vbl_header = header;
}

void classic_tb_move_vbl_header(struct classic_tb *tb, uint8_t *header)
{
	uint8_t *now = vbl_queue(tb);

	if (now != header)
		memmove(header, now, QHDR_SIZE);
	tb->vbl_header = header;
}

/* QUIRK: the VBL queue a 68k program finds is not empty before its first VInstall: an element of the system's is at its head, so the
   program's own task has a predecessor. Not documented (Inside Macintosh: Processes says the Operating System's tasks are not kept in this
   queue). Evidence: inference from one application's own code, which looks for its task only as the successor of an element (weakest tier;
   maintainer approved 2026-12-29).
   The element never runs (vblCount 0). Test: tests/m68k-classic/vblremove1. */
void classic_tb_set_vbl_system_task(struct classic_tb *tb, uint32_t task, uint8_t *host)
{
	uint8_t *q = vbl_queue(tb);

	memset(host, 0, VBL_SIZE);
	classic_put16(host + VBL_QTYPE, V_TYPE);
	classic_put32(q + QHDR_QHEAD, task);
	classic_put32(q + QHDR_QTAIL, task);
	tb->vbl_system = task;
}

/* VInstall(vblTaskPtr): appends the task to the system VBL queue (VBLQueue, a queue header in low memory whose elements are linked
   through qLink). A queue element that is not a VBL task (qType not 1) is vTypErr; one that is in the queue already is left where it
   is. The first install starts the 60 Hz timer on the event loop. */
const char *classic_tb_vinstall(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t task, int32_t *err)
{
	uint8_t *t = guest(env, task, VBL_SIZE), *q = vbl_queue(tb), *e;
	uint32_t at;
	size_t hops = 0;

	if (t == NULL) {
		*err = CLASSIC_TB_PARAMERR;
		return NULL;
	}
	if (classic_get16(t + VBL_QTYPE) != V_TYPE) {
		*err = CLASSIC_TB_VTYPERR;
		return NULL;
	}
	for (at = classic_get32(q + QHDR_QHEAD); at != 0 && hops < 65536; hops++) {
		if (guest(env, at, VBL_SIZE) == t) {  /* the same element, whatever flag byte either address has */
			*err = CLASSIC_TB_NOERR;
			return NULL;
		}
		if ((e = guest(env, at, VBL_SIZE)) == NULL)
			break;
		at = classic_get32(e + VBL_QLINK);
	}
	classic_put32(t + VBL_QLINK, 0);
	if ((at = classic_get32(q + QHDR_QTAIL)) != 0 && (e = guest(env, at, VBL_SIZE)) != NULL)
		classic_put32(e + VBL_QLINK, task);
	else
		classic_put32(q + QHDR_QHEAD, task);
	classic_put32(q + QHDR_QTAIL, task);
	*err = CLASSIC_TB_NOERR;
	if (!tb->timer_on && env->timer != NULL && env->timer(env->ctx, 1))
		tb->timer_on = 1;
	return NULL;
}

/* Whether the queue holds more than the system's element, which needs no tick */
static int vbl_has_tasks(struct classic_tb *tb, const struct classic_tb_env *env)
{
	uint32_t head = classic_get32(vbl_queue(tb) + QHDR_QHEAD);
	uint8_t *e;

	if (head == 0 || head != tb->vbl_system)
		return head != 0;
	return (e = guest(env, head, VBL_SIZE)) != NULL && classic_get32(e + VBL_QLINK) != 0;
}

/* VRemove(vblTaskPtr): takes the task out of the queue. A task that is not in it is qErr; one that is not a VBL task, vTypErr. The
   timer stops with the last task. */
const char *classic_tb_vremove(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t task, int32_t *err)
{
	uint8_t *t = guest(env, task, VBL_SIZE), *q = vbl_queue(tb), *prev = NULL, *e;
	uint32_t at, next;
	size_t hops = 0;

	if (t == NULL) {
		*err = CLASSIC_TB_PARAMERR;
		return NULL;
	}
	if (classic_get16(t + VBL_QTYPE) != V_TYPE) {
		*err = CLASSIC_TB_VTYPERR;
		return NULL;
	}
	*err = CLASSIC_TB_QERR;
	for (at = classic_get32(q + QHDR_QHEAD); at != 0 && hops < 65536; hops++) {
		if ((e = guest(env, at, VBL_SIZE)) == NULL)
			break;
		next = classic_get32(e + VBL_QLINK);
		if (e == t) {
			if (prev != NULL)
				classic_put32(prev + VBL_QLINK, next);
			else
				classic_put32(q + QHDR_QHEAD, next);
			if (classic_get32(q + QHDR_QTAIL) == at) {
				uint32_t tail = 0;
				size_t i;

				/* the new tail is the element before this one */
				for (i = 0, tail = classic_get32(q + QHDR_QHEAD); tail != 0 && i < 65536; i++) {
					uint8_t *te = guest(env, tail, VBL_SIZE);

					if (te == NULL || classic_get32(te + VBL_QLINK) == 0)
						break;
					tail = classic_get32(te + VBL_QLINK);
				}
				classic_put32(q + QHDR_QTAIL, tail);
			}
			classic_put32(t + VBL_QLINK, 0);
			*err = CLASSIC_TB_NOERR;
			break;
		}
		prev = e;
		at = next;
	}
	if (!vbl_has_tasks(tb, env) && tb->timer_on && env->timer != NULL) {
		env->timer(env->ctx, 0);
		tb->timer_on = 0;
	}
	return NULL;
}

const char *classic_tb_vbl_claim(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t task, int *claimed)
{
	uint8_t *q = vbl_queue(tb), *e;
	uint32_t at;
	uint16_t count;
	size_t hops;

	*claimed = 0;
	for (at = classic_get32(q + QHDR_QHEAD), hops = 0; at != 0; hops++) {
		if (at == task) {
			if ((e = guest(env, at, VBL_SIZE)) != NULL && (count = classic_get16(e + VBL_VBLCOUNT)) != 0) {
				classic_put16(e + VBL_VBLCOUNT, (uint16_t)(count - 1));
				*claimed = count == 1;
			}
			return NULL;
		}
		if (hops >= 65536)
			return "the VBL queue has more than 65536 elements or loops";
		if ((e = guest(env, at, VBL_SIZE)) == NULL)
			return "the VBL queue has a link that is not guest memory";
		at = classic_get32(e + VBL_QLINK);
	}
	return NULL;
}

void classic_tb_vbl_tick(struct classic_tb *tb, const struct classic_tb_env *env, classic_tb_vbl_run_fn run, void *run_ctx)
{
	uint8_t *q = vbl_queue(tb), *e;
	uint32_t at, next, proc;
	size_t hops = 0;

	for (at = classic_get32(q + QHDR_QHEAD); at != 0 && hops < 65536; at = next, hops++) {
		uint16_t count;

		if ((e = guest(env, at, VBL_SIZE)) == NULL)
			break;
		next = classic_get32(e + VBL_QLINK);
		count = classic_get16(e + VBL_VBLCOUNT);
		if (count == 0)
			continue;
		proc = classic_get32(e + VBL_VBLADDR);
		if (count > 1 || proc == 0)
			classic_put16(e + VBL_VBLCOUNT, (uint16_t)(count - 1));
		else if (!run(run_ctx, at, proc))  /* it takes the last count off: classic_tb_vbl_claim */
			break;
	}
}

/* ---- Window Manager ---- */

/* WindowList: the first window of the window list, shown or not (Inside Macintosh: Macintosh Toolbox Essentials, "Window Manager": the list has
   all the windows; FrontWindow is the first visible one), which Carbon's GetWindowList says. A program follows nextWindow from there, so a
   hidden window that is in front must not be left out. The answer is kept in low memory, where an application reads WindowList directly.
   Carbon's window references are the window pointers, so that is the value. */
const char *classic_tb_window_list(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t *list)
{
	uint32_t a[8] = { 0 }, front;
	const char *m = carbon(env, "LMGetWindowList", "GetWindowList", a, &front);

	if (m != NULL)
		return m;
	if (tb->lowmem != NULL)
		classic_put32(lm(tb, tb->at_window_list), front);
	*list = front;
	return NULL;
}

/* The low-level routines of the Window Manager (Inside Macintosh volume I and Macintosh Toolbox Essentials, Window Manager): CalcVis,
   CalcVisBehind, PaintOne and PaintBehind are HIToolbox's (MacWindows.c), which serves the same traps of the 68k applications. */
static const char *window_manager(const struct classic_tb_env *env, const char *routine, const char *name, uint32_t window, uint32_t rgn)
{
	uint32_t a[8] = { window, rgn }, ignore;

	return carbon(env, routine, name, a, &ignore);
}

const char *classic_tb_calc_vis(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t window)
{
	(void)tb;
	return window == 0 ? NULL : window_manager(env, "CalcVis", "_HIWindowCalcVis", window, 0);
}

const char *classic_tb_calc_vis_behind(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t start, uint32_t clobbered)
{
	(void)tb;
	return start == 0 ? NULL : window_manager(env, "CalcVisBehind", "_HIWindowCalcVisBehind", start, clobbered);
}

/* A NIL window is the desktop */
const char *classic_tb_paint_one(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t window, uint32_t clobbered)
{
	(void)tb;
	return window_manager(env, "PaintOne", "_HIWindowPaintOne", window, clobbered);
}

const char *classic_tb_paint_behind(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t start, uint32_t clobbered)
{
	(void)tb;
	return window_manager(env, "PaintBehind", "_HIWindowPaintBehind", start, clobbered);
}

/* GetWMgrPort(*wPort): the Window Manager port, which draws on the whole screen outside every window. There is no desktop for an
   application to draw on, so the port is an offscreen graphics world the size of the main screen, made on the first call and kept in
   WMgrPort, in low memory. If it cannot be made, *wPort is NIL. */
const char *classic_tb_get_wmgr_port(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t port_out)
{
	uint8_t *out = guest(env, port_out, 4), *s;
	uint32_t at, a[8] = { 0 }, r3, port = 0;
	const char *m;

	if (out == NULL)
		return refuse("GetWMgrPort", "wPort is not in guest memory", "");
	if (tb->lowmem != NULL)
		port = classic_get32(lm(tb, tb->at_wmgr_port));
	if (port == 0) {
		if ((m = scratch(env, "GetWMgrPort", 14 + 4, &at, &s)) != NULL)
			return m;
		a[0] = at;  /* the screen's BitMap: its bounds are the last 8 bytes */
		if ((m = carbon(env, "GetWMgrPort", "GetQDGlobalsScreenBits", a, &r3)) != NULL)
			return m;
		classic_put32(s + 14, 0);
		a[0] = at + 14; a[1] = 0; a[2] = at + 6; a[3] = 0; a[4] = 0; a[5] = 0;
		if ((m = carbon(env, "GetWMgrPort", "NewGWorld", a, &r3)) != NULL)
			return m;
		port = as_short(r3) == CLASSIC_TB_NOERR ? classic_get32(s + 14) : 0;
		if (port != 0 && tb->lowmem != NULL)
			classic_put32(lm(tb, tb->at_wmgr_port), port);
	}
	classic_put32(out, port);
	return NULL;
}

/* ---- MIDI Manager ---- */

int32_t classic_tb_midi_sign_in(void)
{
	return CLASSIC_TB_UNIMPERR;
}

int32_t classic_tb_midi_add_port(void)
{
	return CLASSIC_TB_UNIMPERR;
}
