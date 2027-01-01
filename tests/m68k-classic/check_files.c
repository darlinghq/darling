/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The old-style and working directory File Manager calls of the classic layer (classic_files.c) over mocks of Darling's File Manager: what
   volume reference number and directory ID the call receives for a name relative to the default directory, a working directory or a volume
   (Inside Macintosh: Files, "Working Directories" and "Specifying a Volume"), what the block holds after the call, and the working directory
   calls on the classic layer's table. The parameter blocks are the 68k records (big-endian). */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#include "../ppc-cfm/cfm_low_probe.h"
#include "classic_be.h"
#include "classic_driver.h"
#include "classic_files.h"
#include "classic_glue.h"
#include "classic_mem.h"
#include "classic_test.h"
#include "classic_toolbox.h"

enum { NAMES = 1024, NAMES2 = 2048, HEAP = 0x4000, HEAP_SIZE = 0x4000, GUEST_SIZE = HEAP + HEAP_SIZE };  /* offsets from LOW_AT */
enum { LOW_AT = 0x30000000, VREF = 22, NAME = 18, SLOT = 48, RESULT = 16, MISC = 28, WDINDEX = 26, WDPROC = 28, WDVOL = 32, BLOCK = 128 };
enum { BOOT = -100, ROOT = 2, NSV = -35, FNF = -43, PARAM = -50, RFNUM = -51, BUSY = -47, EOF_ERR = -39 };

/* What the last mock of Darling's File Manager saw, at the time of the call */
static struct { char fn[24]; int16_t vref; int32_t dir; uint32_t name; uint32_t misc; int calls; uint16_t ioresult; } seen;
static int16_t mock_result;
static int answer_name_len;        /* when not 0, the call writes a name of this length at its name pointer */
static uint32_t mock_slot;          /* what a call answers in the slot (the file number of GetFInfo) */
static int32_t default_dir = ROOT;  /* the default directory HGetVol and PBHGetVol answer */
static int16_t spec_result;         /* FSMakeFSSpec's answer */
static const uint8_t *hgetvol_name;  /* the name HGetVol received */

static int driver_open_calls;
int classic_driver_open_named(const uint8_t *name, void *pb, int16_t *ref_num, int16_t *result)
{
	(void)name; (void)pb; (void)ref_num; (void)result;
	driver_open_calls++;
	return 0;
}
int classic_driver_has_ref(int16_t ref_num) { (void)ref_num; return 0; }
int16_t classic_driver_close(int16_t ref_num) { (void)ref_num; return 0; }
int16_t classic_driver_dispatch(void *pb, enum classic_driver_call call) { (void)pb; (void)call; return 0; }

/* The program's memory: names and name buffers in a page at LOW_AT, then a heap. In a window the File Manager is told where that is. */
static struct classic_glue_env genv;

static int16_t record(const char *fn, void *block)
{
	uint8_t *pb = block;

	snprintf(seen.fn, sizeof seen.fn, "%s", fn);
	seen.vref = (int16_t)classic_get16(pb + VREF);
	seen.dir = (int32_t)classic_get32(pb + SLOT);
	seen.name = classic_get32(pb + NAME);
	seen.misc = classic_get32(pb + MISC);
	seen.calls++;
	seen.ioresult = (uint16_t)classic_get16(pb + RESULT);
	if (answer_name_len != 0 && seen.name != 0) {  /* the host's name, as long as a host file name may be */
		uint8_t *name = cg_host(&genv, seen.name);

		name[0] = (uint8_t)answer_name_len;
		memset(name + 1, 'n', (size_t)answer_name_len);
	}
	return mock_result;
}

#define MOCK(n) static int16_t mock_##n(void *pb) { int16_t r = record(#n, pb); return r; }
MOCK(PBHOpenSync) MOCK(PBHOpenRFSync) MOCK(PBHOpenDFSync) MOCK(PBHCreateSync) MOCK(PBHDeleteSync) MOCK(PBHRenameSync)
MOCK(PBHSetFInfoSync) MOCK(PBHSetFLockSync) MOCK(PBHRstFLockSync) MOCK(PBHSetVolSync)
MOCK(PBSetCatInfoSync) MOCK(PBDirCreateSync) MOCK(PBCatMoveSync) MOCK(PBFlushVolSync)
MOCK(PBUnmountVol) MOCK(PBHOpenDenySync) MOCK(PBHCopyFileSync) MOCK(PBHMoveRenameSync) MOCK(PBHGetDirAccessSync) MOCK(PBHSetDirAccessSync)
MOCK(PBExchangeFilesSync) MOCK(PBHMapIDSync) MOCK(PBHMapNameSync) MOCK(PBGetFCBInfoSync)
MOCK(PBHOpenRFDenySync) MOCK(PBAllocContigSync) MOCK(PBSetFPosSync)

/* the catalog lookup that finds the directory ID of the user's classic System Folder (classic_files.c) answers mock_slot, as the file calls do */
static int cat_answers;
static int16_t vinfo_drive;         /* the drive number PBHGetVInfo answers in ioVDrvInfo (offset 66) */

static int16_t mock_PBHGetVInfoSync(void *pb)
{
	int16_t r = record("PBHGetVInfoSync", pb);

	memset((uint8_t *)pb + 64, 0x11, 58);  /* the H record is longer than the old one: its fields at 64 to 121 */
	classic_put16((uint8_t *)pb + 66, (uint16_t)vinfo_drive);
	return r;
}


/* The lookup of a directory by its name (PBOpenWD): it answers a directory, and remembers whether the name field held an address inside the
   block of the launch's name buffers and the name it found there (a field that holds anything else is not read) */
static int cat_directory, cat_name_in_block;
static uint8_t cat_name_seen[32];
static uint32_t names_low, names_high;  /* the guest addresses of the block of name buffers */

static int16_t mock_PBGetCatInfoSync(void *pb)
{
	int16_t r = record("PBGetCatInfoSync", pb);

	if (cat_answers)
		classic_put32((uint8_t *)pb + SLOT, mock_slot);
	if (cat_directory) {
		((uint8_t *)pb)[30] = 0x10;
		classic_put32((uint8_t *)pb + SLOT, 321);
		cat_name_in_block = names_high != 0 && seen.name >= names_low && seen.name < names_high;
		if (cat_name_in_block)
			memcpy(cat_name_seen, cg_host(&genv, seen.name), sizeof cat_name_seen);
		else if (names_high == 0 && seen.name != 0)  /* no base: the field is the host address cut, and the address itself */
			memcpy(cat_name_seen, (const void *)(uintptr_t)seen.name, sizeof cat_name_seen);
	}
	return r;
}

/* the System Folder's directory ID comes by way of its path (an FSRef, then the nodeID at offset 8 of its catalog information) */
static int32_t mock_FSPathMakeRef(const uint8_t *path, void *ref, uint8_t *is_directory)
{
	(void)path;
	(void)is_directory;
	memset(ref, 0, 80);
	return cat_answers ? 0 : -43;
}

static int16_t mock_FSGetCatalogInfo(const void *ref, uint32_t which, void *info, void *name, void *spec, void *parent)
{
	(void)ref;
	(void)which;
	(void)name;
	(void)spec;
	(void)parent;
	memcpy((uint8_t *)info + 8, &mock_slot, sizeof mock_slot);
	return 0;
}

static int16_t mock_PBHGetFInfoSync(void *pb)
{
	int16_t r = record("PBHGetFInfoSync", pb);

	classic_put32((uint8_t *)pb + SLOT, mock_slot);
	return r;
}

static int16_t mock_PBHGetVolSync(void *pb)
{
	uint8_t *p = pb;

	record("PBHGetVolSync", pb);
	classic_put16(p + VREF, (uint16_t)BOOT);
	classic_put32(p + WDPROC, 0);
	classic_put16(p + WDVOL, (uint16_t)BOOT);
	classic_put32(p + SLOT, (uint32_t)default_dir);
	return 0;
}

static int16_t mock_HGetVol(void *name, int16_t *vol, int32_t *dir)
{
	hgetvol_name = name;
	*vol = BOOT;
	*dir = default_dir;
	return 0;
}

static int fill_spec;               /* FSMakeFSSpec writes volume 7, parent 99, name "Lib" into the specification */

static int16_t mock_FSMakeFSSpec(int16_t vol, int32_t dir, const void *name, void *spec)
{
	(void)name;
	if (fill_spec && spec_result == 0) {
		memset(spec, 0, 70);
		classic_put16(spec, 7);
		classic_put32((uint8_t *)spec + 2, 99);
		memcpy((uint8_t *)spec + 6, "\3Lib", 4);
	}
	seen.vref = vol;
	seen.dir = dir;
	return spec_result;
}

/* a data fork of 16 bytes as the File Manager mocks serve it */
static uint8_t fork_data[16];
static struct { uint8_t spec[70]; int opens, eofs, setfpos, reads, closes; int16_t open_result, read_result, set_result, eof_result; int32_t pos, set_off; int16_t set_mode;
	int32_t eof, short_by; } fk;

static int16_t mock_FSpOpenDF(const void *spec, int8_t permission, int16_t *ref)
{
	(void)permission;
	fk.opens++;
	memcpy(fk.spec, spec, 70);
	*ref = 5;
	return fk.open_result;
}

static int16_t mock_GetEOF(int16_t ref, int32_t *eof)
{
	(void)ref;
	fk.eofs++;
	*eof = fk.eof;
	return fk.eof_result;
}

static int16_t mock_SetFPos(int16_t ref, int16_t mode, int32_t off)
{
	(void)ref;
	fk.setfpos++;
	fk.set_mode = mode;
	fk.set_off = off;
	fk.pos = off;
	return fk.set_result;
}

static int16_t mock_FSRead(int16_t ref, int32_t *count, void *buffer)
{
	(void)ref;
	fk.reads++;
	if (fk.read_result != 0)
		return fk.read_result;
	if (fk.pos + *count > (int32_t)sizeof fork_data)
		*count = (int32_t)sizeof fork_data - fk.pos;
	*count -= fk.short_by;
	memcpy(buffer, fork_data + fk.pos, (size_t)*count);
	return 0;
}

static int16_t mock_FSClose(int16_t ref)
{
	(void)ref;
	fk.closes++;
	return 0;
}

static struct { uint32_t proc, proc_info, d0, a0; int calls; } completion;

static const char *mock_call68k(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs, unsigned nbufs,
	uint32_t *result)
{
	(void)ctx;
	(void)bufs;
	(void)nbufs;
	completion.proc = proc;
	completion.proc_info = proc_info;
	completion.d0 = args[0];
	completion.a0 = args[1];
	completion.calls++;
	*result = 0;
	return NULL;
}

void (*classic_glue_import(const char *name))(void)
{
	static const struct { const char *n; void (*f)(void); } t[] = {
#define E(n) { #n, (void (*)(void))mock_##n }
		E(PBHOpenSync), E(PBHOpenRFSync), E(PBHOpenDFSync), E(PBHCreateSync), E(PBHDeleteSync), E(PBHRenameSync), E(PBHGetFInfoSync),
		E(PBHSetFInfoSync), E(PBHSetFLockSync), E(PBHRstFLockSync), E(PBHGetVolSync), E(PBHSetVolSync), E(PBGetCatInfoSync),
		E(PBSetCatInfoSync), E(PBDirCreateSync), E(PBCatMoveSync), E(PBHGetVInfoSync), E(PBFlushVolSync),
		E(PBUnmountVol), E(HGetVol), E(FSMakeFSSpec), E(PBHOpenDenySync), E(PBHCopyFileSync), E(PBHMoveRenameSync),
		E(PBHGetDirAccessSync), E(PBHSetDirAccessSync), E(PBExchangeFilesSync), E(PBHMapIDSync), E(PBHMapNameSync), E(PBGetFCBInfoSync),
		E(PBHOpenRFDenySync), E(PBAllocContigSync), E(PBSetFPosSync), E(FSPathMakeRef), E(FSGetCatalogInfo),
		E(FSpOpenDF), E(GetEOF), E(SetFPos), E(FSRead), E(FSClose) };
	size_t i;

	for (i = 0; i < sizeof t / sizeof t[0]; i++)
		if (!strcmp(t[i].n, name))
			return t[i].f;
	return NULL;
}

void *classic_glue_import_data(const char *name) { return (void *)(uintptr_t)classic_glue_import(name); }

static void fresh(uint8_t pb[BLOCK], int16_t vref, uint32_t name, uint32_t slot)
{
	memset(pb, 0xEE, BLOCK);
	memset(&seen, 0, sizeof seen);
	mock_result = 0;
	classic_put16(pb + RESULT, 0x7777);
	classic_put32(pb + NAME, name);
	classic_put16(pb + VREF, (uint16_t)vref);
	classic_put32(pb + SLOT, slot);
}

static int16_t mem_err;
static int16_t get_mem_err(void *ctx) { (void)ctx; return mem_err; }
static void set_mem_err(void *ctx, int16_t err) { (void)ctx; mem_err = err; }

/* The record and the name are in unlocked handles of a heap that is nearly full: an allocation during the call would move both under it, and
   leave its error in MemErr */
static void check_full_heap(uint8_t *low, int16_t wd)
{
	static const struct classic_carbon carbon = { .mem_error = get_mem_err, .set_mem_error = set_mem_err };
	static uint8_t globals[CLASSIC_GLUE_LOWMEM_SIZE];
	static struct classic_lm lm;
	static struct classic_mem mem;
	const uint32_t zone_at = cg_guest(&genv, low + HEAP);
	struct classic_error e;
	void *gap, *gap2, *block, *name;
	uint32_t block_at, name_at;
	uint8_t *pb, *str;
	unsigned i, ok;

	CHECK("a heap for the record and the name", classic_lm_bind(&lm, globals, &e) == CLASSIC_OK
		&& (classic_LMSetApplLimit(&lm, zone_at + HEAP_SIZE), 1)
		&& classic_mem_init_zone(&mem, &carbon, &genv, &lm, HEAP_SIZE, zone_at, HEAP_SIZE, &e) == CLASSIC_OK);
	if (mem.zone == NULL)
		return;
	classic_mem_install(&mem);
	gap = classic_NewHandle(400);
	block = classic_NewHandle(BLOCK);
	name = classic_NewHandle(64);
	gap2 = classic_NewHandle(400);
	while (classic_MaxBlock() >= 400 && classic_NewHandle(300) != NULL)
		;
	classic_DisposeHandle(gap);
	classic_DisposeHandle(gap2);
	block_at = classic_zone_deref(mem.zone, cg_guest(&genv, block));
	name_at = classic_zone_deref(mem.zone, cg_guest(&genv, name));
	pb = cg_host(&genv, block_at);
	str = cg_host(&genv, name_at);
	memset(str, 0xA5, 64);
	memcpy(str, "\4file", 5);
	fresh(pb, wd, name_at, 0);
	mem_err = 77;
	answer_name_len = 40;
	CHECK("PBGetCatInfo of a record in a full heap is noErr", classic_PBGetCatInfoSync(pb) == 0);
	answer_name_len = 0;
	for (ok = str[0] == 31, i = 1; i < 64; i++)
		ok = ok && str[i] == (i <= 31 ? 'n' : 0xA5);
	CHECK("the name is in the program's block", ok && classic_get32(pb + NAME) == name_at && (int16_t)classic_get16(pb + VREF) == wd);
	CHECK("no block moved, and MemErr is the program's", mem_err == 77 && classic_zone_deref(mem.zone, cg_guest(&genv, block)) == block_at
		&& classic_zone_deref(mem.zone, cg_guest(&genv, name)) == name_at);
	CHECK("an allocation of the size of the name buffers would have moved them", classic_NewPtr(CLASSIC_FILES_NAMES_SIZE) != NULL
		&& (classic_zone_deref(mem.zone, cg_guest(&genv, block)) != block_at || classic_zone_deref(mem.zone, cg_guest(&genv, name)) != name_at));
	classic_mem_install(NULL);
	classic_mem_free(&mem);
}

/* The program of a second launch has a window of its own: the calls use the name buffers there, and leave the first window alone */
static void check_second_window(uint8_t *low, int16_t wd)
{
	static struct cfm_posix second;
	const struct classic_glue_env first = genv;
	struct cfm_host host;
	uint8_t *low2;

	if (cfm_test_guest_memory(&second, &host, LOW_AT, GUEST_SIZE, &low2, &genv.base) != 0) {
		failures++;
		genv = first;
		return;
	}
	memset(low + NAMES, 0x5A, CLASSIC_FILES_NAMES_SIZE);
	memcpy(low2, "\4file", 5);
	classic_files_bind(NULL, NULL);
	classic_files_bind(&genv, low2 + NAMES2);
	{
		uint8_t pb[BLOCK];
		unsigned i, same = 0;

		fresh(pb, wd, cg_guest(&genv, low2), 0);
		answer_name_len = 7;
		CHECK("a second launch: the call names the buffer of its own window", classic_PBGetCatInfoSync(pb) == 0
			&& seen.name == cg_guest(&genv, low2 + NAMES2) && low2[0] == 7 && !memcmp(low2 + 1, "nnnnnnn", 7));
		answer_name_len = 0;
		CHECK("a second launch: and so does PBSetFVers", classic_PBSetFVersSync(pb) == 0);
		for (i = 0; i < CLASSIC_FILES_NAMES_SIZE; i++)
			same += low[NAMES + i] == 0x5A;
		CHECK("a second launch: the buffers of the first are not touched", same == CLASSIC_FILES_NAMES_SIZE);
	}
	genv = first;
	classic_files_bind(&genv, low + NAMES);
}

int main(void)
{
	/* names are pointers in the 68k record, so the strings are in guest memory */
	static struct cfm_posix posix_state;
	struct cfm_host host;
	uint8_t *low;
	const int refused = cfm_test_guest_memory(&posix_state, &host, LOW_AT, GUEST_SIZE, &low, &genv.base);
	uint8_t pb[BLOCK];
	struct classic_tb *tb = classic_tb_process();
	uint32_t file, driver, bare, path;
	int16_t wd, wd2, vol, answer, ref;
	int32_t dir, proc;

	if (refused)
		return refused;
	if (genv.base != NULL)
		classic_files_bind(&genv, low + NAMES);
	memcpy(low, "\4file", 5);
	memcpy(low + 16, "\4Disk", 5);
	memcpy(low + 32, "\12:sub:file2", 11);
	file = cg_guest(&genv, low);
	memcpy(low + 48, "\4.dev", 5);
	driver = cg_guest(&genv, low + 48);
	bare = cg_guest(&genv, low + 16);
	path = cg_guest(&genv, low + 32);
	classic_tb_init(tb);
	wd = classic_tb_wd_ref(tb, BOOT, 100, 0);
	CHECK("a working directory of the table exists", wd != 0 && wd != BOOT && classic_tb_is_wd_ref(wd));

	/* an old-style call: the directory ID goes into the slot for the call and the block is put back */
	fresh(pb, 0, file, 0x11223344u);
	CHECK("PBOpen: the default directory is directory 0", classic_PBOpenSync(pb) == 0 && !strcmp(seen.fn, "PBHOpenSync") && seen.vref == 0 && seen.dir == 0);
	CHECK("PBOpen: an ordinary file name is never offered to the Device Manager", driver_open_calls == 0);
	CHECK("PBOpen: the block is put back", classic_get16(pb + VREF) == 0 && classic_get32(pb + SLOT) == 0x11223344u && seen.name == file);
	fresh(pb, 0, driver, 0);
	CHECK("PBOpen: only a period-prefixed device name is offered to the Device Manager", classic_PBOpenSync(pb) == 0
		&& driver_open_calls == 1 && !strcmp(seen.fn, "PBHOpenSync"));
	fresh(pb, wd, file, 0x11223344u);
	CHECK("PBOpen: a working directory reference number names its directory", classic_PBOpenSync(pb) == 0 && seen.vref == BOOT && seen.dir == 100);
	CHECK("PBOpen: the working directory number and the slot are put back", (int16_t)classic_get16(pb + VREF) == wd && classic_get32(pb + SLOT) == 0x11223344u);
	fresh(pb, BOOT, file, 0);
	CHECK("PBOpen: a volume reference number names the root directory", classic_PBOpenSync(pb) == 0 && seen.vref == BOOT && seen.dir == ROOT);
	fresh(pb, wd, file, 0);
	mock_result = -43;
	CHECK("PBCreate: the call's error is the result", classic_PBCreateSync(pb) == -43 && !strcmp(seen.fn, "PBHCreateSync") && seen.dir == 100);
	fresh(pb, wd + 7, file, 0);
	CHECK("PBDelete: a working directory number that is not open is nsvErr, in ioResult too, and nothing is called",
		classic_PBDeleteSync(pb) == NSV && (int16_t)classic_get16(pb + RESULT) == NSV && seen.calls == 0);
	fresh(pb, wd, file, 0);
	classic_put32(pb + MISC, 0x12345678u);
	CHECK("PBRename: the new name in ioMisc passes through", classic_PBRenameSync(pb) == 0 && !strcmp(seen.fn, "PBHRenameSync") && seen.misc == 0x12345678u && seen.dir == 100);
	fresh(pb, wd, file, 0x55u);
	mock_slot = 777;
	CHECK("PBGetFInfo: the file number the call answers in the slot stays", classic_PBGetFInfoSync(pb) == 0 && classic_get32(pb + SLOT) == 777 && (int16_t)classic_get16(pb + VREF) == wd && seen.dir == 100);
	fresh(pb, wd, file, 0);
	CHECK("PBSetFInfo, PBSetFLock, PBRstFLock, PBOpenRF, PBOpenDF go to the HFS calls",
		classic_PBSetFInfoSync(pb) == 0 && !strcmp(seen.fn, "PBHSetFInfoSync") && classic_PBSetFLockSync(pb) == 0 && !strcmp(seen.fn, "PBHSetFLockSync")
		&& classic_PBRstFLockSync(pb) == 0 && !strcmp(seen.fn, "PBHRstFLockSync") && classic_PBOpenRFSync(pb) == 0 && !strcmp(seen.fn, "PBHOpenRFSync")
		&& classic_PBOpenDFSync(pb) == 0 && !strcmp(seen.fn, "PBHOpenDFSync"));
	CHECK("a NIL block is paramErr", classic_PBOpenSync(NULL) == PARAM && classic_PBHOpenSync(NULL) == PARAM && classic_PBGetVolSync(NULL) == PARAM);

	/* an HFS call: only a working directory number with a directory ID of 0 is translated */
	fresh(pb, wd, file, 0);
	CHECK("PBHOpen: a working directory number with ioDirID 0 is its directory", classic_PBHOpenSync(pb) == 0 && seen.vref == BOOT && seen.dir == 100
		&& (int16_t)classic_get16(pb + VREF) == wd);
	fresh(pb, wd, file, 555);
	CHECK("PBHOpen: a directory ID is kept", classic_PBHOpenSync(pb) == 0 && seen.dir == 555 && seen.vref == BOOT);
	fresh(pb, BOOT, file, 0);
	CHECK("PBHOpen: a volume reference number is the call's own business", classic_PBHOpenSync(pb) == 0 && seen.vref == BOOT && seen.dir == 0);
	fresh(pb, wd + 9, file, 0);
	CHECK("PBHCreate: a working directory number that is not open is nsvErr", classic_PBHCreateSync(pb) == NSV && seen.calls == 0);
	fresh(pb, wd, file, 0);
	CHECK("the catalog calls take working directory numbers too", classic_PBGetCatInfoSync(pb) == 0 && seen.dir == 100 && classic_PBSetCatInfoSync(pb) == 0
		&& seen.dir == 100 && classic_PBDirCreateSync(pb) == 0 && seen.dir == 100 && classic_PBCatMoveSync(pb) == 0 && seen.dir == 100
		&& classic_PBHRenameSync(pb) == 0 && classic_PBHSetVolSync(pb) == 0 && seen.dir == 100);

	/* the Finder information of the volume names the user's classic System Folder, which is made when first asked for (the first call finds its
	   directory ID by a catalog call, so it is made before the checks that look at the last call) */
	{
		char home[] = "/tmp/classic-files-home.XXXXXX", path[256];
		struct stat st;

		CHECK("a scratch home is made", mkdtemp(home) != NULL);
		setenv("HOME", home, 1);
		mock_slot = 777;
		cat_answers = 1;
		fresh(pb, wd, 0, 0);
		CHECK("PBHGetVInfo: ioVFndrInfo[0] is the ID of the user's classic System Folder", classic_PBHGetVInfoSync(pb) == 0 && classic_get32(pb + 90) == 777);
		cat_answers = 0;
		snprintf(path, sizeof path, "%s/Library/Classic/System Folder/Preferences", home);
		CHECK("the System Folder has its Preferences folder", stat(path, &st) == 0 && S_ISDIR(st.st_mode));
		{
			static const char *const dirs[] = { "Library/Classic/System Folder/Preferences", "Library/Classic/System Folder/Extensions",
				"Library/Classic/System Folder/Control Panels", "Library/Classic/System Folder/Fonts", "Library/Classic/System Folder/Startup Items",
				"Library/Classic/System Folder/Apple Menu Items", "Library/Classic/System Folder", "Library/Classic", "Library", "" };
			unsigned i;

			for (i = 0; i < sizeof dirs / sizeof dirs[0]; i++) {
				snprintf(path, sizeof path, "%s/%s", home, dirs[i]);
				rmdir(path);
			}
		}
	}

	/* volume calls: a working directory number stands for its volume */
	fresh(pb, wd, 0, 0);
	CHECK("PBGetVInfo: the volume of a working directory, answered by PBHGetVInfo (the Carbon PBGetVInfoSync answers paramErr)", classic_PBGetVInfoSync(pb) == 0 && seen.vref == BOOT && !strcmp(seen.fn, "PBHGetVInfoSync"));
	{
		unsigned i, changed = 0;

		for (i = 64; i < BLOCK; i++)
			changed += pb[i] != 0xEE;
		CHECK("PBGetVInfo: the 64-byte old record is all the call fills, the bytes after it are the program's own", changed == 0);
	}
	CHECK("PBHGetVInfo: the volume of a working directory", classic_PBHGetVInfoSync(pb) == 0 && seen.vref == BOOT);
	fresh(pb, wd, 0, 0);
	CHECK("PBFlushVol: the volume of a working directory, put back", classic_PBFlushVolSync(pb) == 0 && seen.vref == BOOT && (int16_t)classic_get16(pb + VREF) == wd);
	fresh(pb, wd, 0, 0);
	mock_result = BUSY;
	CHECK("PBEject: the startup volume cannot be taken away (GUESS F2)", classic_PBEject(pb) == BUSY && !strcmp(seen.fn, "PBUnmountVol") && seen.vref == BOOT);
	fresh(pb, wd + 9, 0, 0);
	CHECK("PBEject: a working directory number that is not open is nsvErr", classic_PBEject(pb) == NSV && seen.calls == 0);

	/* the old calls are served by longer HFS records (HVolumeParam is 122 bytes, VolumeParam 64; IOParam is 50 bytes, FileParam 80): a program keeps
	   an old record in a frame of its own, and what follows it is other data, which the call leaves alone (Inside Macintosh: Files, the records) */
	{
		static const struct { const char *label; int16_t (*call)(void *); unsigned size; } old[] = {
			{ "PBOpen", classic_PBOpenSync, 50 }, { "PBOpenRF", classic_PBOpenRFSync, 50 }, { "PBOpenDF", classic_PBOpenDFSync, 50 },
			{ "PBCreate", classic_PBCreateSync, 50 }, { "PBDelete", classic_PBDeleteSync, 50 }, { "PBRename", classic_PBRenameSync, 50 },
			{ "PBSetFLock", classic_PBSetFLockSync, 50 }, { "PBRstFLock", classic_PBRstFLockSync, 50 }, { "PBGetFInfo", classic_PBGetFInfoSync, 80 },
			{ "PBSetFInfo", classic_PBSetFInfoSync, 80 }, { "PBGetVol", classic_PBGetVolSync, 50 }, { "PBSetVol", classic_PBSetVolSync, 50 },
			{ "PBGetVInfo", classic_PBGetVInfoSync, 64 } };
		uint8_t before[BLOCK];
		char label[96];
		unsigned i;

		for (i = 0; i < sizeof old / sizeof old[0]; i++) {
			fresh(pb, BOOT, file, 0x01020304u);
			memcpy(before, pb, BLOCK);
			(void)old[i].call(pb);
			snprintf(label, sizeof label, "%s: the %u-byte old record is all the call touches", old[i].label, old[i].size);
			CHECK(label, seen.calls == 1 && memcmp(pb + old[i].size, before + old[i].size, BLOCK - old[i].size) == 0);
		}
	}

	/* the names a call returns are Str31 in the old records (Inside Macintosh: Files), the names of Darling's File Manager are the host's: a longer
	   name is cut to 31 characters, and a call that does not write a name leaves the buffer alone */
	{
		static const struct { const char *label; int16_t (*call)(void *); int16_t vref; } named[] = {
			{ "PBGetFInfo", classic_PBGetFInfoSync, BOOT }, { "PBHGetFInfo", classic_PBHGetFInfoSync, BOOT }, { "PBGetCatInfo", classic_PBGetCatInfoSync, BOOT },
			{ "PBGetVInfo", classic_PBGetVInfoSync, BOOT }, { "PBHGetVInfo", classic_PBHGetVInfoSync, BOOT }, { "PBGetVol", classic_PBGetVolSync, 0 },
			{ "PBHGetVol", classic_PBHGetVolSync, 0 }, { "PBGetFCBInfo", classic_PBGetFCBInfoSync, 0 } };
		uint8_t *buf = low + 256, kept[96];
		char label[96];
		unsigned i, j;
		int ok;

		for (i = 0; i < sizeof named / sizeof named[0]; i++) {
			memset(buf, 0xA5, 96);
			buf[0] = 0;
			memcpy(kept, buf, sizeof kept);
			fresh(pb, named[i].vref, cg_guest(&genv, buf), 0);
			answer_name_len = 0;
			(void)named[i].call(pb);
			snprintf(label, sizeof label, "%s: a call that writes no name leaves the buffer alone", named[i].label);
			CHECK(label, seen.calls == 1 && memcmp(buf, kept, sizeof kept) == 0);

			fresh(pb, named[i].vref, cg_guest(&genv, buf), 0);
			answer_name_len = 40;
			(void)named[i].call(pb);
			answer_name_len = 0;
			for (ok = buf[0] == 31, j = 1; j <= 31; j++)
				ok = ok && buf[j] == 'n';
			for (j = 32; j < 96; j++)
				ok = ok && buf[j] == 0xA5;
			snprintf(label, sizeof label, "%s: a 40-character name is cut to 31 and nothing after the Str31 is written", named[i].label);
			CHECK(label, ok);

			memset(buf, 0xA5, 96);
			buf[0] = 0;
			fresh(pb, named[i].vref, cg_guest(&genv, buf), 0);
			answer_name_len = 7;
			(void)named[i].call(pb);
			answer_name_len = 0;
			for (ok = buf[0] == 7, j = 1; j <= 7; j++)
				ok = ok && buf[j] == 'n';
			for (j = 8; j < 96; j++)
				ok = ok && buf[j] == 0xA5;
			snprintf(label, sizeof label, "%s: a short name is returned as it is", named[i].label);
			CHECK(label, ok);
		}
	}

	/* GetVol: the working directory number of the default directory, made when there is none */
	fresh(pb, 0x1234, file, 0x66u);
	default_dir = ROOT;
	CHECK("PBGetVol: the root directory is the volume", classic_PBGetVolSync(pb) == 0 && (int16_t)classic_get16(pb + VREF) == BOOT);
	CHECK("PBGetVol: the other fields are put back", classic_get32(pb + SLOT) == 0x66u && classic_get32(pb + NAME) == file);
	default_dir = 100;
	fresh(pb, 0, 0, 0);
	CHECK("PBGetVol: the default directory's working directory", classic_PBGetVolSync(pb) == 0 && (int16_t)classic_get16(pb + VREF) == wd);
	default_dir = 321;
	fresh(pb, 0, 0, 0);
	CHECK("PBGetVol: a directory with no working directory gets one", classic_PBGetVolSync(pb) == 0 && classic_tb_is_wd_ref((int16_t)classic_get16(pb + VREF))
		&& classic_tb_wd_lookup(tb, (int16_t)classic_get16(pb + VREF), &vol, &dir, &proc) && vol == BOOT && dir == 321 && proc == 0);
	wd2 = (int16_t)classic_get16(pb + VREF);
	fresh(pb, 0, 0, 0);
	CHECK("PBGetVol: it is the same one the second time", classic_PBGetVolSync(pb) == 0 && (int16_t)classic_get16(pb + VREF) == wd2);

	default_dir = 555;
	wd2 = classic_tb_wd_ref(tb, BOOT, 555, 9);
	fresh(pb, 0, 0, 0);
	CHECK("PBGetVol: a working directory of another user for the directory is the answer", classic_PBGetVolSync(pb) == 0 && (int16_t)classic_get16(pb + VREF) == wd2);
	/* SetVol */
	fresh(pb, wd, bare, 0x77u);
	CHECK("PBSetVol: the bare name that GetVol hands out is dropped with a number", classic_PBSetVolSync(pb) == 0 && seen.name == 0 && seen.dir == 100 && seen.vref == BOOT);
	CHECK("PBSetVol: the block is put back", classic_get32(pb + NAME) == bare && (int16_t)classic_get16(pb + VREF) == wd && classic_get32(pb + SLOT) == 0x77u);
	fresh(pb, wd, path, 0);
	CHECK("PBSetVol: a pathname is relative to the directory the number names", classic_PBSetVolSync(pb) == 0 && seen.name == path && seen.dir == 100);
	fresh(pb, 0, path, 0);
	CHECK("PBSetVol: with no number the name is a pathname of the default directory", classic_PBSetVolSync(pb) == 0 && seen.name == path && seen.dir == 0);
	fresh(pb, 0, 0, 0);
	CHECK("PBSetVol: neither a name nor a number is paramErr", classic_PBSetVolSync(pb) == PARAM && seen.calls == 0);

	/* OpenWD, CloseWD, GetWDInfo */
	default_dir = 100;
	fresh(pb, 0, 0, 0);
	classic_put32(pb + WDPROC, 0x4D41504Cu);
	spec_result = 0;
	CHECK("PBOpenWD: the default directory when dirID and volume are 0", classic_PBOpenWDSync(pb) == 0 && seen.dir == 100 && seen.vref == BOOT);
	ref = (int16_t)classic_get16(pb + VREF);
	CHECK("PBOpenWD: a new working directory for the user", ref != wd && classic_tb_wd_lookup(tb, ref, &vol, &dir, &proc) && vol == BOOT && dir == 100 && proc == 0x4D41504C);
	fresh(pb, wd, 0, 100);
	classic_put32(pb + WDPROC, 0);
	CHECK("PBOpenWD: the same directory and user again is the same number", classic_PBOpenWDSync(pb) == 0 && (int16_t)classic_get16(pb + VREF) == wd);
	fresh(pb, BOOT, 0, ROOT);
	CHECK("PBOpenWD: the root directory is the volume", classic_PBOpenWDSync(pb) == 0 && (int16_t)classic_get16(pb + VREF) == BOOT);
	fresh(pb, BOOT, 0, 4444);
	spec_result = FNF;
	CHECK("PBOpenWD: a directory that does not exist is fnfErr and opens nothing", classic_PBOpenWDSync(pb) == FNF && (int16_t)classic_get16(pb + RESULT) == FNF);
	spec_result = 0;
	/* a name: the lookup of the directory is given a buffer that the program's memory holds, whatever the host's address of the stack is */
	if (genv.base != NULL) {
		names_low = cg_guest(&genv, low + NAMES);
		names_high = names_low + CLASSIC_FILES_NAMES_SIZE;
	}
	fill_spec = 1;
	cat_directory = 1;
	fresh(pb, BOOT, path, 100);
	CHECK("PBOpenWD with a name: the lookup is made, and opens a directory", classic_PBOpenWDSync(pb) == 0 && seen.calls == 1 && !strcmp("PBGetCatInfoSync", seen.fn));
	CHECK("PBOpenWD with a name: the lookup finds the name in the program's memory", (genv.base == NULL || cat_name_in_block) && !memcmp(cat_name_seen, "\3Lib", 4));
	fill_spec = 0;
	cat_directory = 0;
	names_high = 0;
	fresh(pb, wd + 11, 0, 0);
	CHECK("PBOpenWD: a working directory number that is not open is nsvErr", classic_PBOpenWDSync(pb) == NSV);
	fresh(pb, ref, 0, 0);
	CHECK("PBCloseWD: closes it", classic_PBCloseWDSync(pb) == 0 && !classic_tb_wd_lookup(tb, ref, &vol, &dir, &proc));
	fresh(pb, ref, 0, 0);
	CHECK("PBCloseWD: closing again is rfNumErr", classic_PBCloseWDSync(pb) == RFNUM);
	fresh(pb, BOOT, 0, 0);
	CHECK("PBCloseWD: a volume reference number is left alone", classic_PBCloseWDSync(pb) == 0);
	fresh(pb, wd, bare, 0);
	classic_put16(pb + WDINDEX, 0);
	CHECK("PBGetWDInfo: the working directory of ioVRefNum", classic_PBGetWDInfoSync(pb) == 0 && (int16_t)classic_get16(pb + VREF) == wd
		&& (int16_t)classic_get16(pb + WDVOL) == BOOT && classic_get32(pb + SLOT) == 100 && classic_get32(pb + WDPROC) == 0 && hgetvol_name != NULL && !memcmp(hgetvol_name, "\4Disk", 5));  /* a name buffer of the call's own (limit_name) */
	fresh(pb, 0, 0, 0);
	classic_put16(pb + WDINDEX, 1);
	answer = 0;
	CHECK("PBGetWDInfo: the first open working directory by index", classic_PBGetWDInfoSync(pb) == 0 && (answer = (int16_t)classic_get16(pb + VREF)) == wd);
	fresh(pb, 0, 0, 0);
	classic_put16(pb + WDINDEX, 30);
	CHECK("PBGetWDInfo: an index past the open ones is rfNumErr", classic_PBGetWDInfoSync(pb) == RFNUM);
	fresh(pb, BOOT, 0, 0);
	classic_put16(pb + WDINDEX, 0);
	CHECK("PBGetWDInfo: a volume number is the root directory", classic_PBGetWDInfoSync(pb) == 0 && classic_get32(pb + SLOT) == ROOT);
	fresh(pb, BOOT, 0, 0);
	classic_put16(pb + WDINDEX, (uint16_t)-1);
	CHECK("PBGetWDInfo: a negative index is paramErr", classic_PBGetWDInfoSync(pb) == PARAM);

	/* the asynchronous forms (Inside Macintosh: Files, "Asynchronous calls"): the work is done at once; ioResult is inProgress (1) while the call runs
	   and the result when it returns; the completion routine gets D0 = the result and A0 = the block (uppIOCompletionProcInfo: a two byte
	   parameter in D0, a four byte one in A0, register code 4); a block with no completion routine calls none */
	{
		struct classic_glue_env env;
		uint8_t blk[BLOCK];
		uint32_t guest_pb;

		env = genv;
		env.call68k = mock_call68k;
		classic_files_bind(&env, env.base != NULL ? low + NAMES : NULL);
		memset(&completion, 0, sizeof completion);
		fresh(blk, wd, file, 0);
		mock_result = NSV;
		classic_put32(blk + 12, 0x4000u);
		guest_pb = cg_guest(&env, blk);
		CHECK("PBHRenameAsync: the call of the twin sees ioResult inProgress", classic_PBHRenameAsync(blk) == NSV && !strcmp(seen.fn, "PBHRenameSync") && seen.ioresult == 1);
		CHECK("PBHRenameAsync: the completion routine is called once with D0 = the result and A0 = the block",
			completion.calls == 1 && completion.proc == 0x4000u && (int16_t)completion.d0 == NSV && completion.a0 == guest_pb && completion.proc_info == 0x131002u);
		fresh(blk, wd, file, 0);
		classic_put32(blk + 12, 0);
		memset(&completion, 0, sizeof completion);
		CHECK("PBHOpenDenyAsync: no completion routine, none is called; the call runs in the working directory",
			classic_PBHOpenDenyAsync(blk) == 0 && completion.calls == 0 && !strcmp(seen.fn, "PBHOpenDenySync") && seen.vref == BOOT && seen.dir == 100);
		CHECK("async: a null block is paramErr", classic_PBHRenameAsync(NULL) == PARAM);
		classic_files_bind(genv.base != NULL ? &genv : NULL, genv.base != NULL ? low + NAMES : NULL);
	}

	mock_result = 0;
	check_full_heap(low, wd);
	if (genv.base != NULL)
		check_second_window(low, wd);

	/* the HFS calls that follow the working directory rule */
	fresh(pb, wd, file, 0);
	CHECK("PBHOpenDeny: a working directory number names its directory", classic_PBHOpenDenySync(pb) == 0 && !strcmp(seen.fn, "PBHOpenDenySync") && seen.vref == BOOT && seen.dir == 100
		&& (int16_t)classic_get16(pb + VREF) == wd);
	fresh(pb, wd, file, 0);
	CHECK("PBHCopyFile: a working directory number names its directory", classic_PBHCopyFileSync(pb) == 0 && !strcmp(seen.fn, "PBHCopyFileSync") && seen.dir == 100);
	fresh(pb, wd, file, 0);
	CHECK("PBHMoveRename: a working directory number names its directory", classic_PBHMoveRenameSync(pb) == 0 && !strcmp(seen.fn, "PBHMoveRenameSync") && seen.dir == 100);
	fresh(pb, wd, file, 0);
	CHECK("PBHGetDirAccess and PBHSetDirAccess: a working directory number names its directory", classic_PBHGetDirAccessSync(pb) == 0 && seen.dir == 100
		&& classic_PBHSetDirAccessSync(pb) == 0 && !strcmp(seen.fn, "PBHSetDirAccessSync") && seen.dir == 100);
	fresh(pb, 0, file, 0);
	classic_put32(pb + 28, 0x30000100u);
	CHECK("PBExchangeFiles: the second name pointer reaches the call and is put back", classic_PBExchangeFilesSync(pb) == 0 && seen.misc == 0x30000100u && classic_get32(pb + 28) == 0x30000100u && !strcmp(seen.fn, "PBExchangeFilesSync"));
	fresh(pb, 0, file, 0);
	classic_put32(pb + 28, bare);  /* ioObjNamePtr: a Str31 for the name of the user or group */
	CHECK("PBHMapID and PBHMapName reach Darling's calls", classic_PBHMapIDSync(pb) == 0 && !strcmp(seen.fn, "PBHMapIDSync") && !memcmp(cg_host(&genv, seen.misc), "\4Disk", 5) && classic_PBHMapNameSync(pb) == 0
		&& !strcmp(seen.fn, "PBHMapNameSync"));
	fresh(pb, 0, file, 0);
	CHECK("PBHMapID: a null block is paramErr", classic_PBHMapIDSync(NULL) == PARAM);

	/* OffLine and MountVol (GUESS.tsv F4, F5) */
	fresh(pb, wd, 0, 0);
	mock_result = BUSY;
	CHECK("PBOffLine: answers what UnmountVol answers, for the volume of the working directory", classic_PBOffLine(pb) == BUSY && !strcmp(seen.fn, "PBUnmountVol") && seen.vref == BOOT);
	vinfo_drive = 3;
	fresh(pb, 3, 0, 0);
	CHECK("PBMountVol: the drive of the startup volume is volOnLinErr", classic_PBMountVol(pb) == -55 && (int16_t)classic_get16(pb + RESULT) == -55);
	fresh(pb, 4, 0, 0);
	CHECK("PBMountVol: any other drive number is nsDrvErr", classic_PBMountVol(pb) == -56);
	vinfo_drive = 0;
	fresh(pb, 0, 0, 0);
	CHECK("PBMountVol: drive 0 is nsDrvErr even when the volume reports drive 0", classic_PBMountVol(pb) == -56);
	CHECK("PBMountVol: a null block is paramErr", classic_PBMountVol(NULL) == PARAM);

	/* classic_fork_read (GUESS C153, C154): a 16-byte fork 0x00..0x0F */
	{
		uint8_t spec[70], *buf;
		uint32_t got, i;
		int16_t r;

		for (i = 0; i < sizeof fork_data; i++)
			fork_data[i] = (uint8_t)i;
		memset(&fk, 0, sizeof fk);
		fk.eof = 16;
		fill_spec = 1;
		spec_result = 0;
		CHECK("a specification is made", classic_FSMakeFSSpec(0, 0, NULL, spec) == 0 && classic_get16(spec) == 7 && classic_get32(spec + 2) == 99);
		fill_spec = 0;

		r = classic_fork_read(spec, 0, 0, &buf, &got);
		CHECK("fork read: the 70 bytes of the specification reach the open as they are", r == 0 && fk.opens == 1 && !memcmp(fk.spec, spec, 70));
		CHECK("fork read: length 0 reads to the end", got == 16 && buf != NULL && !memcmp(buf, fork_data, 16) && fk.set_mode == 1 && fk.set_off == 0);
		CHECK("fork read: closed exactly once", fk.closes == 1);
		free(buf);

		memset(&fk, 0, sizeof fk);
		fk.eof = 16;
		r = classic_fork_read(spec, 5, 0, &buf, &got);
		CHECK("fork read: offset 5, length 0 gives the bytes 5..15", r == 0 && got == 11 && !memcmp(buf, fork_data + 5, 11) && fk.set_off == 5);
		free(buf);
		memset(&fk, 0, sizeof fk);
		fk.eof = 16;
		r = classic_fork_read(spec, 5, 4, &buf, &got);
		CHECK("fork read: offset 5, length 4 gives exactly bytes 5..8, from SetFPos(fsFromStart, 5)", r == 0 && got == 4 && !memcmp(buf, fork_data + 5, 4)
			&& fk.set_mode == 1 && fk.set_off == 5 && fk.closes == 1);
		free(buf);

		classic_put16(spec, (uint16_t)wd);
		memset(&fk, 0, sizeof fk);
		fk.eof = 16;
		r = classic_fork_read(spec, 0, 0, &buf, &got);
		CHECK("fork read: a working directory reference in the volume slot is rewritten", r == 0 && classic_get16(fk.spec) == (uint16_t)BOOT && classic_get32(fk.spec + 2) == 99 && !memcmp(fk.spec + 6, spec + 6, 64));
		free(buf);
		classic_put32(spec + 2, 0);
		memset(&fk, 0, sizeof fk);
		fk.eof = 16;
		r = classic_fork_read(spec, 0, 0, &buf, &got);
		CHECK("fork read: a parent directory ID of 0 becomes the working directory's directory", r == 0 && classic_get16(fk.spec) == (uint16_t)BOOT && classic_get32(fk.spec + 2) == 100);
		free(buf);
		classic_put16(spec, (uint16_t)(wd + 9));
		memset(&fk, 0, sizeof fk);
		CHECK("fork read: a closed working directory is nsvErr and the open is not called", classic_fork_read(spec, 0, 0, &buf, &got) == NSV && fk.opens == 0);
		classic_put16(spec, 7);

		#define NOCALLS() (fk.setfpos == 0 && fk.reads == 0 && buf == NULL && got == 0 && fk.closes == 1)
		memset(&fk, 0, sizeof fk);
		fk.eof = 16;
		CHECK("fork read: offset past the end is eofErr, no SetFPos or read", classic_fork_read(spec, 17, 0, &buf, &got) == EOF_ERR && NOCALLS());
		memset(&fk, 0, sizeof fk);
		fk.eof = 16;
		CHECK("fork read: offset + length past the end is eofErr", classic_fork_read(spec, 10, 7, &buf, &got) == EOF_ERR && NOCALLS());
		memset(&fk, 0, sizeof fk);
		fk.eof = 16;
		CHECK("fork read: the sum is made in 64 bits (0xFFFFFFF0 + 0x20)", classic_fork_read(spec, 0xFFFFFFF0u, 0x20, &buf, &got) == EOF_ERR && NOCALLS());
		memset(&fk, 0, sizeof fk);
		fk.eof = 16;
		CHECK("fork read: a sum that wraps in 32 bits (8 + 0xFFFFFFF8) is eofErr, nothing is allocated or read", classic_fork_read(spec, 8, 0xFFFFFFF8u, &buf, &got) == EOF_ERR && NOCALLS());
		memset(&fk, 0, sizeof fk);
		fk.eof = 16;
		CHECK("fork read: an offset of 2^31 or more is eofErr before SetFPos", classic_fork_read(spec, 0x80000000u, 0, &buf, &got) == EOF_ERR && NOCALLS());
		memset(&fk, 0, sizeof fk);
		fk.eof = 16;
		CHECK("fork read: offset == EOF with length 0 is paramErr", classic_fork_read(spec, 16, 0, &buf, &got) == PARAM && NOCALLS());
		memset(&fk, 0, sizeof fk);
		CHECK("fork read: a NIL specification is paramErr", classic_fork_read(NULL, 0, 0, &buf, &got) == PARAM && fk.opens == 0);

		memset(&fk, 0, sizeof fk);
		fk.open_result = FNF;
		CHECK("fork read: an open error comes back as it is, nothing is closed", classic_fork_read(spec, 0, 0, &buf, &got) == FNF && fk.closes == 0 && buf == NULL);
		memset(&fk, 0, sizeof fk);
		fk.eof_result = -36;
		CHECK("fork read: a GetEOF error comes back, the fork is closed once and nothing is read", classic_fork_read(spec, 0, 0, &buf, &got) == -36 && fk.closes == 1 && fk.reads == 0 && fk.setfpos == 0);
		memset(&fk, 0, sizeof fk);
		fk.eof = 16;
		fk.read_result = -36;
		CHECK("fork read: a read error comes back and the fork is closed", classic_fork_read(spec, 0, 0, &buf, &got) == -36 && fk.closes == 1 && buf == NULL && got == 0);
		memset(&fk, 0, sizeof fk);
		fk.eof = 16;
		fk.short_by = 1;
		CHECK("fork read: a short read is eofErr and the fork is closed", classic_fork_read(spec, 0, 0, &buf, &got) == EOF_ERR && fk.closes == 1 && buf == NULL && got == 0);
		memset(&fk, 0, sizeof fk);
		fk.eof = 16;
		fk.set_result = -40;
		CHECK("fork read: a SetFPos error comes back and the fork is closed", classic_fork_read(spec, 0, 0, &buf, &got) == -40 && fk.closes == 1 && fk.reads == 0);
		#undef NOCALLS
	}

	/* the calls that only the PowerPC bridge reaches: PBSetFVers, PBMakeFSSpec, PBHOpenRFDeny and the calls on an open file */
	fresh(pb, wd, file, 0x33u);
	CHECK("PBSetFVers: the file is only looked up", classic_PBSetFVersSync(pb) == 0 && seen.calls == 1 && !strcmp(seen.fn, "PBHGetFInfoSync")
		&& seen.vref == BOOT && seen.dir == 100);
	CHECK("PBSetFVers: under the program's name", seen.name != 0 && !memcmp(cg_host(&genv, seen.name), "\4file", 5));
	CHECK("PBSetFVers: the block is not changed but for ioResult", classic_get16(pb + RESULT) == 0 && classic_get32(pb + SLOT) == 0x33u
		&& classic_get32(pb + NAME) == file && (int16_t)classic_get16(pb + VREF) == wd);
	fresh(pb, wd, file, 0);
	mock_result = FNF;
	CHECK("PBSetFVers: a file that is not there is fnfErr", classic_PBSetFVersSync(pb) == FNF && (int16_t)classic_get16(pb + RESULT) == FNF);
	fresh(pb, wd + 11, file, 0);
	CHECK("PBSetFVers: a working directory number that is not open is nsvErr", classic_PBSetFVersSync(pb) == NSV && seen.calls == 0);
	fresh(pb, wd, file, 0);
	classic_put32(pb + MISC, cg_guest(&genv, low + 256));
	spec_result = FNF;
	CHECK("PBMakeFSSpec: FSMakeFSSpec of the working directory's directory", classic_PBMakeFSSpecSync(pb) == FNF && seen.vref == BOOT && seen.dir == 100
		&& (int16_t)classic_get16(pb + RESULT) == FNF);
	spec_result = 0;
	fresh(pb, wd, file, 0);
	classic_put32(pb + MISC, 0);
	CHECK("PBMakeFSSpec with no place for the specification is paramErr", classic_PBMakeFSSpecSync(pb) == PARAM);
	fresh(pb, wd, file, 0);
	CHECK("PBHOpenRFDeny takes a working directory number", classic_PBHOpenRFDenySync(pb) == 0 && seen.vref == BOOT && seen.dir == 100);
	fresh(pb, wd, file, 0x44u);
	CHECK("a call on an open file passes its block as it is", classic_PBAllocContigSync(pb) == 0 && !strcmp(seen.fn, "PBAllocContigSync")
		&& seen.dir == 0x44 && classic_PBSetFPosSync(pb) == 0 && !strcmp(seen.fn, "PBSetFPosSync"));

	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
