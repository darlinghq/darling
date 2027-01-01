/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic Toolbox state of a PowerPC process (Classic/classic_toolbox.c) against a fake of Darling's Carbon and a flat
   guest memory: the result codes and the records of the calls Inside Macintosh gives, call by call. The routines run on the build
   machine, so the guest memory is a byte array whose addresses start at MEM_BASE and every record in it is big endian. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "classic_be.h"
#include "classic_toolbox.h"

#define CHECK(name, cond) do { \
	checks++; \
	if (cond) printf("PASS: classic-tb: %s\n", name); \
	else { printf("FAIL: classic-tb: %s\n", name); failures++; } \
} while (0)

static int checks, failures;

enum { MEM_BASE = 0x10000000, MEM_SIZE = 0x10000, BOOT = 0xFF9C /* -100 */, SCRATCH_AT = MEM_BASE + 0x8000, SCRATCH_SIZE = 0x400,
	LOWMEM_SIZE = 0x10000 };

static uint8_t mem[MEM_SIZE];
static uint8_t lowmem[LOWMEM_SIZE];

#define AT(off) ((uint32_t)(MEM_BASE + (off)))

static uint8_t *g_guest(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx;
	if (address < MEM_BASE || (uint64_t)address + length > (uint64_t)MEM_BASE + MEM_SIZE)
		return NULL;
	return mem + (address - MEM_BASE);
}
#define FK_GUEST(address, length) g_guest(NULL, (address), (length))

#include "fake_classic_carbon.h"

static uint32_t g_scratch(void *ctx, uint32_t length)
{
	(void)ctx;
	if (length > SCRATCH_SIZE)
		return 0;
	memset(mem + (SCRATCH_AT - MEM_BASE), 0xEE, length);
	return SCRATCH_AT;
}

static int g_timer(void *ctx, int on)
{
	(void)ctx;
	timer_state = on ? 1 : 2;
	return 1;
}

static struct classic_tb_env env = { NULL, g_guest, g_carbon, g_scratch, g_timer };

/* The addresses of Inside Macintosh's globals, for the globals the classic layer owns */
static int resolve(const char *name, uint32_t size, uint32_t *address)
{
	static const struct { const char *name; uint32_t size, address; } t[] = {
		{ "CurDirStore", 4, 0x398 }, { "SFSaveDisk", 2, 0x214 }, { "WindowList", 4, 0x9D6 }, { "ROM85", 2, 0x28E },
		{ "ApplZone", 4, 0x2AA }, { "SysZone", 4, 0x2A6 }, { "TheZone", 4, 0x118 }, { "WMgrPort", 4, 0x9DE }, { "VBLQueue", 10, 0x160 },
	};
	size_t i;

	for (i = 0; i < sizeof t / sizeof t[0]; i++)
		if (strcmp(t[i].name, name) == 0 && t[i].size == size) {
			*address = t[i].address;
			return 1;
		}
	return 0;
}

static int bad_resolve(const char *name, uint32_t size, uint32_t *address)
{
	return strcmp(name, "WMgrPort") != 0 && resolve(name, size, address);
}

static const struct classic_tb_trap traps[] = {
	{ "Unimplemented", 0x9F, 1, 1 }, { "SysBeep", 0x1C8, 1, 1 }, { "GetDefFontSize", 0x3F, 1, 1 }, { "Gestalt", 0x65, 0, 1 },
	{ "Gestalt", 0x1AD, 1, 1 }, { "NoSuchTrap", 0x44, 1, 0 }, { "NoSuchOSTrap", 0x50, 0, 0 }, { "PBOpen", 0x0, 0, 1 },
};

static struct classic_tb tb;

static void reset(void)
{
	memset(mem, 0, sizeof mem);
	memset(lowmem, 0, sizeof lowmem);
	ncalls = 0;
	default_vol = (int16_t)BOOT;
	default_dir = 2;
	next_ptr = AT(0x4000);
	next_rgn = 0x7000;
	memerr_set = 0;
	timer_state = 0;
	files[0].present = files[1].present = 1;
	classic_tb_init(&tb);
	if (classic_tb_bind_lowmem(&tb, lowmem, resolve) != NULL)
		abort();
	classic_tb_set_zones(&tb, AT(0x100), AT(0x200));
	classic_tb_set_traps(&tb, traps, sizeof traps / sizeof traps[0], AT(0x2000));
}

static void put_pstr(uint32_t at, const char *s)
{
	uint8_t *p = g_guest(NULL, at, (uint32_t)strlen(s) + 1);

	p[0] = (uint8_t)strlen(s);
	memcpy(p + 1, s, strlen(s));
}

/* ---- Color Window Manager ---- */

/* GetAuxWin answers FALSE and the default auxiliary window record (Imaging With QuickDraw, "Color Window Manager"): 28 bytes, no owner and no
   next record, awCTable the handle of a window color table of 13 entries (ctSize 12) whose part codes are 0 to 12. The same handle is answered
   for every window and every call, and the record is made once (GUESS WC1 for the colors). */
static void test_aux_win(void)
{
	uint32_t answer = 7, awhndl, master, table_handle, table;
	unsigned i;

	reset();
	CHECK("GetAuxWin answers FALSE", classic_tb_get_aux_win(&tb, &env, AT(0x2000), AT(0x3000), &answer) == NULL && answer == 0);
	awhndl = rd32(AT(0x3000));
	CHECK("GetAuxWin gives a handle", awhndl != 0 && called(0, "NewHandleClear") && called(1, "NewHandleClear"));
	master = rd32(awhndl);
	CHECK("the record has no owner and no next record", rd32(master) == 0 && rd32(master + 4) == 0);
	table_handle = rd32(master + 8);
	CHECK("awCTable is a handle", table_handle != 0);
	table = rd32(table_handle);
	CHECK("the color table has the 13 entries of System 7 (ctSize 12)", rd16(table + 6) == 12);
	for (i = 0; i < 13; i++)
		CHECK("an entry carries its part code", rd16(table + 8 + i * 8) == i);
	CHECK("the same handle is answered for another window, and nothing is allocated again", (ncalls = 0, classic_tb_get_aux_win(&tb, &env, AT(0x2100), AT(0x3010), &answer)) == NULL
		&& rd32(AT(0x3010)) == awhndl && answer == 0 && ncalls == 0);
	CHECK("with no way to reach Carbon the call says so", classic_tb_get_aux_win(&(struct classic_tb){ 0 }, &(struct classic_tb_env){ NULL, g_guest, NULL, NULL, NULL }, 0, AT(0x3020), &answer) != NULL);
}

/* ---- Memory Manager ---- */

static void test_memory(void)
{
	uint32_t p = 1;
	int32_t err;
	unsigned i;

	reset();
	CHECK("NewPtrSysClear asks Carbon's NewPtrClear for the size", classic_tb_new_ptr_sys_clear(&tb, &env, 300, &p) == NULL
		&& p == AT(0x4000) && called(0, "NewPtrClear") && calls[0].args[0] == 300);
	CHECK("a negative size is memFullErr in MemErr and NIL, and no block is asked for", (p = 1, classic_tb_new_ptr_sys_clear(&tb, &env, -1, &p)) == NULL
		&& p == 0 && memerr_set && memerr_value == -108 && ncalls == 2 && !called(1, "NewPtrClear"));
	CHECK("a size of 0 is a block (NewPtrClear's to answer)", (ncalls = 0, classic_tb_new_ptr_sys_clear(&tb, &env, 0, &p)) == NULL && called(0, "NewPtrClear"));
	CHECK("with no way to reach Carbon the call says so", classic_tb_new_ptr_sys_clear(&tb, &(struct classic_tb_env){ NULL, g_guest, NULL, NULL, NULL }, 4, &p) != NULL);

	CHECK("LockMemory of NIL is paramErr", classic_tb_lock_memory(&tb, 0, 100, &err) == NULL && err == -50);
	CHECK("LockMemory of 0 bytes is paramErr", classic_tb_lock_memory(&tb, AT(0x1000), 0, &err) == NULL && err == -50);
	CHECK("LockMemory of a range past 4 GiB is paramErr", classic_tb_lock_memory(&tb, 0xFFFFF000u, 0x2000, &err) == NULL && err == -50);
	CHECK("UnlockMemory of NIL is paramErr", classic_tb_unlock_memory(&tb, 0, 1, &err) == NULL && err == -50);
	CHECK("UnlockMemory of what was not locked is notLockedErr", classic_tb_unlock_memory(&tb, AT(0x1000), 16, &err) == NULL && err == -623);
	CHECK("LockMemory is noErr", classic_tb_lock_memory(&tb, AT(0x1000), 16, &err) == NULL && err == 0);
	CHECK("locking the same range again is noErr", classic_tb_lock_memory(&tb, AT(0x1000), 16, &err) == NULL && err == 0);
	CHECK("UnlockMemory of a byte of the page releases the page", classic_tb_unlock_memory(&tb, AT(0x1004), 1, &err) == NULL && err == 0);
	CHECK("and once released it is not locked", classic_tb_unlock_memory(&tb, AT(0x1000), 16, &err) == NULL && err == -623);
	CHECK("a range across two pages locks both, and the unlock of both releases it", classic_tb_lock_memory(&tb, 0x10001FF0u, 0x20, &err) == NULL && err == 0
		&& classic_tb_unlock_memory(&tb, 0x10001000u, 0x2000, &err) == NULL && err == 0);
	for (i = 0; i < CLASSIC_TB_LOCK_MAX; i++)
		classic_tb_lock_memory(&tb, 0x20000000u + i * 0x10000u, 16, &err);
	CHECK("a lock with no room in the record is notEnoughMemoryErr", classic_tb_lock_memory(&tb, 0x30000000u, 16, &err) == NULL && err == -620);
}

static void test_zones(void)
{
	reset();
	CHECK("TheZone starts as the application zone", classic_tb_get_zone(&tb) == AT(0x100));
	CHECK("ApplZone and SysZone are in the low-memory block, big endian", classic_get32(lowmem + 0x2AA) == AT(0x100)
		&& classic_get32(lowmem + 0x2A6) == AT(0x200) && classic_get32(lowmem + 0x118) == AT(0x100));
	CHECK("SystemZone is SysZone", classic_tb_system_zone(&tb) == AT(0x200));
	classic_tb_set_zone(&tb, AT(0x200));
	CHECK("SetZone(SystemZone) is TheZone, which GetZone and the low-memory global both give", classic_tb_get_zone(&tb) == AT(0x200)
		&& classic_get32(lowmem + 0x118) == AT(0x200));
	classic_put32(lowmem + 0x118, AT(0x100));
	CHECK("an application's own store to TheZone is what GetZone reads", classic_tb_get_zone(&tb) == AT(0x100));
	classic_put32(lowmem + 0x2A6, AT(0x300));
	CHECK("and SysZone likewise for SystemZone", classic_tb_system_zone(&tb) == AT(0x300));
	reset();
	{
		struct classic_tb t2;

		classic_tb_init(&t2);
		classic_tb_set_zones(&t2, 0x1000, 0x2000);
		CHECK("with no low-memory block the zones are the two records", classic_tb_get_zone(&t2) == 0x1000 && classic_tb_system_zone(&t2) == 0x2000);
	}
	CHECK("a global the list lacks is named in the message", classic_tb_bind_lowmem(&tb, lowmem, bad_resolve) != NULL);
}

static void test_lowmem(void)
{
	int32_t err;

	reset();
	CHECK("the accessors answer 0 before any value is stored", classic_tb_cur_dir_store(&tb) == 0 && classic_tb_sf_save_disk(&tb) == 0
		&& classic_tb_rom85(&tb) == 0);
	classic_put32(lowmem + 0x398, 0x00000064u);
	classic_put16(lowmem + 0x214, 0xFF9Cu ^ 0xFFFFu ^ 0u);
	classic_put16(lowmem + 0x28E, 0x7FFF);
	CHECK("CurDirStore, SFSaveDisk and ROM85 read what is in the window at their addresses", classic_tb_cur_dir_store(&tb) == 100
		&& classic_tb_sf_save_disk(&tb) == 0x63 && classic_tb_rom85(&tb) == 0x7FFF);
	classic_put16(lowmem + 0x214, 0xFF9C);
	CHECK("a negative short is sign extended", classic_tb_sf_save_disk(&tb) == -100);
	reset();
	CHECK("the first start of Standard File's globals takes the default directory: SFSaveDisk is the negative volume number, CurDirStore the directory",
		classic_tb_start_standard_file(&tb, &env) == NULL && classic_tb_sf_save_disk(&tb) == 100 && classic_tb_cur_dir_store(&tb) == 2);
	default_dir = 100;
	CHECK("a second start leaves them alone", classic_tb_start_standard_file(&tb, &env) == NULL && classic_tb_cur_dir_store(&tb) == 2);
	reset();
	default_dir = 100;
	classic_tb_set_launch_directory(-100, 7);
	CHECK("the folder of the launch comes before a default directory that the program has set since", classic_tb_start_standard_file(&tb, &env)
		== NULL && classic_tb_sf_save_disk(&tb) == 100 && classic_tb_cur_dir_store(&tb) == 7);
	classic_tb_set_launch_directory(0, 0);
	(void)err;
}

/* ---- File Manager ---- */

static uint32_t wd_made(uint32_t proc_at, int32_t dir, int32_t proc, int32_t *err)
{
	classic_tb_open_wd(&tb, &env, (int16_t)BOOT, dir, proc, proc_at, err);
	return rd16(proc_at);
}

static void test_wd(void)
{
	int32_t err = 99;
	uint32_t out = AT(0x10), a, b, c;
	unsigned i;

	reset();
	a = wd_made(out, 100, 0x41424344, &err);
	CHECK("OpenWD makes a working directory with a negative reference number that is not the volume's", err == 0 && (int16_t)a >= CLASSIC_TB_WD_FIRST
		&& (int16_t)a < CLASSIC_TB_WD_FIRST + CLASSIC_TB_WD_MAX && a != BOOT);
	CHECK("it checked the directory with FSMakeFSSpec", called(0, "FSMakeFSSpec") && calls[0].args[1] == 100);
	b = wd_made(out, 100, 0x41424344, &err);
	CHECK("the same directory and user identifier give the same working directory", err == 0 && b == a);
	c = wd_made(out, 100, 0x45464748, &err);
	CHECK("another user identifier gives another one", err == 0 && c != a);
	CHECK("the root directory needs none: the volume reference number comes back", (b = wd_made(out, 2, 1, &err)) == BOOT && err == 0);
	CHECK("a directory that is not there is fnfErr", (wd_made(out, 999, 1, &err), err == -43));
	CHECK("a volume that is not there is nsvErr", (classic_tb_open_wd(&tb, &env, -77, 100, 1, out, &err), err == -35));
	CHECK("a result pointer that is not guest memory is paramErr", (classic_tb_open_wd(&tb, &env, (int16_t)BOOT, 100, 1, 0, &err), err == -50));
	CHECK("OpenWD of a working directory with dirID 0 opens that directory under the new user",
		(classic_tb_open_wd(&tb, &env, (int16_t)a, 0, 7, out, &err), err == 0) && rd16(out) != a);
	classic_tb_open_wd(&tb, &env, 0, 200, 5, out, &err);
	CHECK("OpenWD on volume 0 is the default volume", err == 0 && (int16_t)rd16(out) >= CLASSIC_TB_WD_FIRST);

	reset();
	for (i = 0; i < CLASSIC_TB_WD_MAX; i++) {
		wd_made(out, 100, (int32_t)(1000 + i), &err);
		if (err != 0)
			break;
	}
	CHECK("the table holds CLASSIC_TB_WD_MAX working directories", i == CLASSIC_TB_WD_MAX && err == 0);
	CHECK("one more is tmwdoErr", (wd_made(out, 100, 5000, &err), err == -121));
	CHECK("CloseWD releases one", classic_tb_close_wd(&tb, (int16_t)CLASSIC_TB_WD_FIRST, &err) == NULL && err == 0);
	CHECK("and a closed one is rfNumErr", classic_tb_close_wd(&tb, (int16_t)CLASSIC_TB_WD_FIRST, &err) == NULL && err == -51);
	CHECK("so the table has room again, and reuses the number", (a = wd_made(out, 100, 5000, &err), err == 0 && (int16_t)a == CLASSIC_TB_WD_FIRST));
	CHECK("CloseWD of a volume reference number does nothing", classic_tb_close_wd(&tb, (int16_t)BOOT, &err) == NULL && err == 0);
}

static uint32_t pb_wdinfo(int16_t vref, int16_t index, uint32_t name, int32_t *err)
{
	uint32_t pb = AT(0x100);

	memset(g_guest(NULL, pb, 52), 0xAA, 52);
	classic_put32(g_guest(NULL, pb + 18, 4), name);
	wr16(pb + 22, (uint32_t)(uint16_t)vref);
	wr16(pb + 26, (uint32_t)(uint16_t)index);
	classic_tb_get_wd_info(&tb, &env, pb, err);
	return pb;
}

static void test_wd_info(void)
{
	int32_t err;
	uint32_t pb, wd, out = AT(0x10);

	reset();
	wd_made(out, 100, 0x41424344, &err);
	wd = rd16(out);
	pb = pb_wdinfo((int16_t)wd, 0, AT(0x400), &err);
	CHECK("PBGetWDInfo of a working directory answers its volume, directory and user, and ioVRefNum stays the working directory", err == 0
		&& rd16(pb + 22) == wd && rd32(pb + 28) == 0x41424344 && rd16(pb + 32) == BOOT && rd32(pb + 48) == 100 && rd16(pb + 16) == 0);
	CHECK("the volume's name is written through ioNamePtr", g_guest(NULL, AT(0x400), 5)[0] == 4 && memcmp(g_guest(NULL, AT(0x401), 4), "Disk", 4) == 0);
	pb = pb_wdinfo((int16_t)BOOT, 0, 0, &err);
	CHECK("a volume reference number is its root directory with no user identifier", err == 0 && rd16(pb + 22) == BOOT && rd32(pb + 28) == 0
		&& rd16(pb + 32) == BOOT && rd32(pb + 48) == 2);
	pb = pb_wdinfo(0, 0, 0, &err);
	CHECK("ioVRefNum 0 is the default volume and directory", err == 0 && rd16(pb + 32) == BOOT && rd32(pb + 48) == 2);
	pb = pb_wdinfo((int16_t)CLASSIC_TB_WD_FIRST + 5, 0, 0, &err);
	CHECK("a working directory that is not open is rfNumErr, in ioResult too", err == -51 && rd16(pb + 16) == (uint16_t)-51);
	pb = pb_wdinfo(-77, 0, 0, &err);
	CHECK("another volume is nsvErr", err == -35);
	wd_made(out, 200, 0x45464748, &err);
	pb = pb_wdinfo(0, 1, 0, &err);
	CHECK("index 1 is the first open working directory, and ioVRefNum answers its number", err == 0 && rd16(pb + 22) == wd && rd32(pb + 48) == 100);
	pb = pb_wdinfo(0, 2, 0, &err);
	CHECK("index 2 the next", err == 0 && rd32(pb + 48) == 200 && rd32(pb + 28) == 0x45464748);
	pb = pb_wdinfo((int16_t)BOOT, 2, 0, &err);
	CHECK("an index on a volume counts that volume's working directories", err == 0 && rd32(pb + 48) == 200);
	pb = pb_wdinfo(0, 3, 0, &err);
	CHECK("an index past the open ones is rfNumErr", err == -51);
	pb = pb_wdinfo(0, -1, 0, &err);
	CHECK("a negative index is paramErr", err == -50);
	CHECK("a NIL parameter block is paramErr", classic_tb_get_wd_info(&tb, &env, 0, &err) == NULL && err == -50);
}

static void test_vol(void)
{
	int32_t err;
	uint32_t out = AT(0x20), name = AT(0x40), wd, o2 = AT(0x10);

	reset();
	CHECK("GetVol answers the default volume and its name", classic_tb_get_vol(&tb, &env, name, out, &err) == NULL && err == 0
		&& rd16(out) == BOOT && g_guest(NULL, name, 5)[0] == 4);
	CHECK("GetVol with no name pointer is fine", classic_tb_get_vol(&tb, &env, 0, out, &err) == NULL && err == 0);
	CHECK("GetVol with no place for the number is paramErr", classic_tb_get_vol(&tb, &env, name, 0, &err) == NULL && err == -50);
	{
		int16_t vol;
		int32_t dir, proc;
		uint32_t first;

		/* a default directory that is not the root and has no working directory yet: GetVol opens one for it */
		default_dir = 100;
		CHECK("GetVol of a default directory that is not the root answers a working directory number", classic_tb_get_vol(&tb, &env, 0, out, &err) == NULL
			&& err == 0 && classic_tb_is_wd_ref((int16_t)rd16(out)));
		first = rd16(out);
		CHECK("that stands for the default directory", classic_tb_wd_lookup(&tb, (int16_t)first, &vol, &dir, &proc) && vol == (int16_t)BOOT && dir == 100);
		CHECK("and GetVol answers the same number again", classic_tb_get_vol(&tb, &env, 0, out, &err) == NULL && rd16(out) == first);
		classic_tb_close_wd(&tb, (int16_t)first, &err);
		default_dir = 2;
	}
	wd_made(o2, 100, 9, &err);
	wd = rd16(o2);
	CHECK("SetVol of a working directory makes its directory the default (HSetVol with the volume and the directory)", classic_tb_set_vol(&tb, &env, 0, (int16_t)wd, &err) == NULL
		&& err == 0 && default_dir == 100);
	CHECK("GetVol then answers the working directory's number", classic_tb_get_vol(&tb, &env, 0, out, &err) == NULL && rd16(out) == wd);
	CHECK("SetVol of the volume reference number makes the root the default directory", classic_tb_set_vol(&tb, &env, 0, (int16_t)BOOT, &err) == NULL
		&& err == 0 && default_dir == 2);
	CHECK("and GetVol answers the volume number", (classic_tb_get_vol(&tb, &env, 0, out, &err), rd16(out) == BOOT));
	put_pstr(AT(0x80), "Disk");
	CHECK("SetVol by name", classic_tb_set_vol(&tb, &env, AT(0x80), 0, &err) == NULL && err == 0);
	put_pstr(AT(0x80), "Disk");
	ncalls = 0;
	CHECK("SetVol with the bare volume name that GetVol hands out and a working directory number takes the working directory", classic_tb_set_vol(&tb, &env, AT(0x80), (int16_t)wd, &err) == NULL
		&& err == 0 && default_dir == 100 && called(0, "HSetVol") && calls[0].args[0] == 0);
	put_pstr(AT(0x80), "Disk:Folder");
	ncalls = 0;
	CHECK("a pathname goes on to HSetVol with the working directory it is relative to", classic_tb_set_vol(&tb, &env, AT(0x80), (int16_t)wd, &err) == NULL
		&& called(0, "HSetVol") && calls[0].args[0] == AT(0x80) && calls[0].args[2] == 100);
	put_pstr(AT(0x80), "Other");
	CHECK("SetVol of a name no volume has is nsvErr", classic_tb_set_vol(&tb, &env, AT(0x80), 0, &err) == NULL && err == -35);
	CHECK("SetVol with neither is paramErr", classic_tb_set_vol(&tb, &env, 0, 0, &err) == NULL && err == -50);
	CHECK("SetVol of a working directory that is not open is nsvErr", classic_tb_set_vol(&tb, &env, 0, (int16_t)CLASSIC_TB_WD_FIRST + 3, &err) == NULL && err == -35);
}

static void test_files(void)
{
	int32_t err;
	uint32_t name = AT(0x40), ref = AT(0x30), info = AT(0x50), o2 = AT(0x10), wd;
	uint8_t want[16] = { 'T', 'E', 'X', 'T', 'x', 'x', 'x', 'x' };

	reset();
	wd_made(o2, 100, 9, &err);
	wd = rd16(o2);
	put_pstr(name, "Data");
	CHECK("FSOpen in a working directory opens the data fork with fsCurPerm and answers the reference number",
		classic_tb_file_call(&tb, &env, CLASSIC_TB_FSOPEN, name, (int16_t)wd, ref, &err) == NULL && err == 0 && rd16(ref) == 7);
	{
		unsigned n = ncalls;

		CHECK("through FSMakeFSSpec (volume, directory of the working directory, the name) and FSpOpenDF", called(n - 2, "FSMakeFSSpec")
			&& calls[n - 2].args[0] == (uint32_t)(int32_t)(int16_t)BOOT && calls[n - 2].args[1] == 100 && calls[n - 2].args[2] == name
			&& called(n - 1, "FSpOpenDF") && calls[n - 1].args[1] == 0 && calls[n - 1].args[2] == ref);
	}
	CHECK("FSOpen on volume 0 uses the default directory (not the file's)", classic_tb_file_call(&tb, &env, CLASSIC_TB_FSOPEN, name, 0, ref, &err) == NULL && err == -43);
	default_dir = 100;
	CHECK("which is where a SetVol puts it", classic_tb_file_call(&tb, &env, CLASSIC_TB_FSOPEN, name, 0, ref, &err) == NULL && err == 0);
	CHECK("FSOpen on the volume reference number is its root (fnfErr for a file that is in a directory)", classic_tb_file_call(&tb, &env, CLASSIC_TB_FSOPEN, name,
		(int16_t)BOOT, ref, &err) == NULL && err == -43);
	CHECK("FSOpen with no place for the reference number is paramErr", classic_tb_file_call(&tb, &env, CLASSIC_TB_FSOPEN, name, 0, 0, &err) == NULL && err == -50);
	CHECK("FSOpen of a working directory that is not open is nsvErr", classic_tb_file_call(&tb, &env, CLASSIC_TB_FSOPEN, name, (int16_t)CLASSIC_TB_WD_FIRST + 9, ref, &err) == NULL
		&& err == -35);
	memset(g_guest(NULL, info, 16), 0, 16);
	CHECK("GetFInfo copies the Finder information", classic_tb_file_call(&tb, &env, CLASSIC_TB_GETFINFO, name, (int16_t)wd, info, &err) == NULL
		&& err == 0 && memcmp(g_guest(NULL, info, 16), want, 16) == 0);
	memcpy(g_guest(NULL, info, 16), "MPSRabcdefghijkl", 16);
	CHECK("SetFInfo sets it", classic_tb_file_call(&tb, &env, CLASSIC_TB_SETFINFO, name, (int16_t)wd, info, &err) == NULL && err == 0
		&& memcmp(files[0].finfo, "MPSRabcdefghijkl", 16) == 0);
	put_pstr(name, "Missing");
	CHECK("GetFInfo of a file that is not there is fnfErr", classic_tb_file_call(&tb, &env, CLASSIC_TB_GETFINFO, name, (int16_t)wd, info, &err) == NULL && err == -43);
	CHECK("SetFInfo of one is fnfErr", classic_tb_file_call(&tb, &env, CLASSIC_TB_SETFINFO, name, (int16_t)wd, info, &err) == NULL && err == -43);
	CHECK("GetFInfo with no record is paramErr", classic_tb_file_call(&tb, &env, CLASSIC_TB_GETFINFO, name, (int16_t)wd, 0, &err) == NULL && err == -50);
	CHECK("FSDelete of a file that is not there is fnfErr", classic_tb_file_call(&tb, &env, CLASSIC_TB_FSDELETE, name, (int16_t)wd, 0, &err) == NULL && err == -43);
	put_pstr(name, "Data");
	CHECK("SetFLock locks the file (FSpSetFLock)", classic_tb_file_call(&tb, &env, CLASSIC_TB_SETFLOCK, name, (int16_t)wd, 0, &err) == NULL && err == 0
		&& files[0].locked);
	CHECK("RstFLock unlocks it (FSpRstFLock)", classic_tb_file_call(&tb, &env, CLASSIC_TB_RSTFLOCK, name, (int16_t)wd, 0, &err) == NULL && err == 0
		&& !files[0].locked);
	put_pstr(name, "Missing");
	CHECK("RstFLock of a file that is not there is fnfErr", classic_tb_file_call(&tb, &env, CLASSIC_TB_RSTFLOCK, name, (int16_t)wd, 0, &err) == NULL
		&& err == -43);
	put_pstr(name, "Data");
	put_pstr(info, "Renamed");
	CHECK("Rename gives the file the new name (FSpRename)", classic_tb_file_call(&tb, &env, CLASSIC_TB_RENAME, name, (int16_t)wd, info, &err) == NULL
		&& err == 0 && strcmp(files[0].name, "Renamed") == 0);
	CHECK("and the old name is gone", classic_tb_file_call(&tb, &env, CLASSIC_TB_RENAME, name, (int16_t)wd, info, &err) == NULL && err == -43);
	CHECK("Rename with no new name is paramErr", classic_tb_file_call(&tb, &env, CLASSIC_TB_RENAME, name, (int16_t)wd, 0, &err) == NULL && err == -50);
	put_pstr(name, "Renamed");
	put_pstr(info, "Data");
	CHECK("Rename back", classic_tb_file_call(&tb, &env, CLASSIC_TB_RENAME, name, (int16_t)wd, info, &err) == NULL && err == 0);
	put_pstr(name, "Data");
	CHECK("FSDelete deletes it (FSpDelete)", classic_tb_file_call(&tb, &env, CLASSIC_TB_FSDELETE, name, (int16_t)wd, 0, &err) == NULL && err == 0 && !files[0].present);
	CHECK("and a second FSDelete is fnfErr", classic_tb_file_call(&tb, &env, CLASSIC_TB_FSDELETE, name, (int16_t)wd, 0, &err) == NULL && err == -43);

	reset();
	{
		uint32_t pb = AT(0x200);

		memset(g_guest(NULL, pb, 80), 0, 80);
		put_pstr(AT(0x60), "Root");
		classic_put32(g_guest(NULL, pb + 18, 4), AT(0x60));
		wr16(pb + 22, BOOT);
		CHECK("PBDeleteSync deletes the file ioNamePtr and ioVRefNum name and sets ioResult", classic_tb_pb_delete(&tb, &env, pb, &err) == NULL && err == 0
			&& !files[1].present && rd16(pb + 16) == 0);
		CHECK("a second PBDeleteSync is fnfErr in ioResult", classic_tb_pb_delete(&tb, &env, pb, &err) == NULL && err == -43 && rd16(pb + 16) == (uint16_t)-43);
		CHECK("PBDeleteSync of NIL is paramErr", classic_tb_pb_delete(&tb, &env, 0, &err) == NULL && err == -50);
	}
}

/* ---- Device Manager, Standard File, SysEnvirons ---- */

static void test_driver(void)
{
	int32_t err;
	uint32_t pb = AT(0x100);

	reset();
	put_pstr(AT(0x40), ".Sound");
	wr16(AT(0x30), 0x7777);
	CHECK("OpenDriver of a driver that is not there is dInstErr and leaves the reference number alone", classic_tb_open_driver(&tb, &env, AT(0x40), AT(0x30), &err) == NULL
		&& err == -26 && rd16(AT(0x30)) == 0x7777);
	put_pstr(AT(0x40), "Sound");
	CHECK("a name with no leading period is paramErr", classic_tb_open_driver(&tb, &env, AT(0x40), AT(0x30), &err) == NULL && err == -50);
	put_pstr(AT(0x40), ".");
	CHECK("so is a bare period", classic_tb_open_driver(&tb, &env, AT(0x40), AT(0x30), &err) == NULL && err == -50);
	CHECK("a NIL name is paramErr", classic_tb_open_driver(&tb, &env, 0, AT(0x30), &err) == NULL && err == -50);
	CHECK("no place for the reference number is paramErr", (put_pstr(AT(0x40), ".AOut"), classic_tb_open_driver(&tb, &env, AT(0x40), 0, &err) == NULL && err == -50));
	CHECK("CloseDriver of a unit that is empty is unitEmptyErr", classic_tb_close_driver(&tb, -1) == -22 && classic_tb_close_driver(&tb, -48) == -22);
	CHECK("a number that is no unit's is badUnitErr", classic_tb_close_driver(&tb, 5) == -21 && classic_tb_close_driver(&tb, 0) == -21
		&& classic_tb_close_driver(&tb, -49) == -21 && classic_tb_close_driver(&tb, -32768) == -21);
	memset(g_guest(NULL, pb, 40), 0, 40);
	wr16(pb + 24, (uint32_t)(uint16_t)-5);
	wr16(pb + 26, 1);
	CHECK("PBControlSync on an empty unit is unitEmptyErr in ioResult too", classic_tb_pb_control(&tb, &env, pb, &err) == NULL && err == -22 && rd16(pb + 16) == (uint16_t)-22);
	wr16(pb + 24, 3);
	CHECK("and on a number that is no unit's badUnitErr", classic_tb_pb_control(&tb, &env, pb, &err) == NULL && err == -21);
	CHECK("on a NIL block paramErr", classic_tb_pb_control(&tb, &env, 0, &err) == NULL && err == -50);
}

static void test_sf(void)
{
	int16_t first, second;

	reset();
	first = classic_tb_wd_ref(&tb, (int16_t)BOOT, 100, 0);
	CHECK("the Standard File Package's reference number for a directory is a working directory of the table", first >= CLASSIC_TB_WD_FIRST
		&& first < 0 && classic_tb_wd_ref(&tb, (int16_t)BOOT, 100, 0) == first);
	second = classic_tb_wd_ref(&tb, (int16_t)BOOT, 101, 0);
	CHECK("another directory has another working directory, and another user of the same directory too", second != first
		&& classic_tb_wd_ref(&tb, (int16_t)BOOT, 100, 7) != first);
	CHECK("the root directory is the volume reference number", classic_tb_wd_ref(&tb, (int16_t)BOOT, 2, 0) == (int16_t)BOOT);
}

static void test_sysenv(void)
{
	int32_t err;
	uint32_t w = AT(0x100);

	reset();
	memset(g_guest(NULL, w, 20), 0xEE, 20);
	CHECK("SysEnvirons(2) fills the 16 bytes of the version 2 record from Gestalt", classic_tb_sys_environs(&env, 2, w, &err) == NULL && err == 0
		&& rd16(w) == 2 && rd16(w + 4) == 0x0904 && rd16(w + 6) == 5 && g_guest(NULL, w + 8, 1)[0] == 1 && g_guest(NULL, w + 9, 1)[0] == 1
		&& rd16(w + 10) == 0x28 && rd16(w + 12) == 0 && rd16(w + 14) == 0 && g_guest(NULL, w + 16, 1)[0] == 0xEE);
	CHECK("SysEnvirons(1) is the version 1 record", classic_tb_sys_environs(&env, 1, w, &err) == NULL && err == 0 && rd16(w) == 1);
	CHECK("SysEnvirons(3) is the version 2 record and envVersTooBig", classic_tb_sys_environs(&env, 3, w, &err) == NULL && err == -5502 && rd16(w) == 2);
	memset(g_guest(NULL, w, 16), 0xEE, 16);
	CHECK("SysEnvirons(0) is envBadVers and writes nothing", classic_tb_sys_environs(&env, 0, w, &err) == NULL && err == -5501 && g_guest(NULL, w, 1)[0] == 0xEE);
	CHECK("SysEnvirons(-1) is envBadVers", classic_tb_sys_environs(&env, -1, w, &err) == NULL && err == -5501);
	CHECK("SysEnvirons with no record is paramErr", classic_tb_sys_environs(&env, 2, 0, &err) == NULL && err == -50);
}

/* ---- Trap Manager ---- */

static void test_traps(void)
{
	uint32_t un, sys, os_gestalt, tool_gestalt, none, os_none;
	const struct classic_tb_trap *t;

	reset();
	un = classic_tb_get_trap_address(&tb, 0xA89F, 1);
	CHECK("_Unimplemented has an address", un != 0 && un == classic_tb_unimplemented_address(&tb));
	sys = classic_tb_get_trap_address(&tb, 0xA9C8, 1);
	CHECK("an implemented trap has an address of its own that is not _Unimplemented's", sys != 0 && sys != un);
	none = classic_tb_get_trap_address(&tb, 0xA844, 1);
	CHECK("a trap that does not exist answers _Unimplemented's address", none == un);
	os_none = classic_tb_get_trap_address(&tb, 0x50, 0);
	CHECK("so does an OS trap that does not exist", os_none == un);
	os_gestalt = classic_tb_get_trap_address(&tb, 0x65, 0);
	tool_gestalt = classic_tb_get_trap_address(&tb, 0x1AD, 1);
	CHECK("the two tables are separate: an OS trap and a Toolbox trap of the same name have different addresses", os_gestalt != un && tool_gestalt != un
		&& os_gestalt != tool_gestalt);
	CHECK("a trap word is cut to the table's index (a Toolbox word's 10 bits, an OS word's 8)", classic_tb_get_trap_address(&tb, 0xA9C8, 1)
		== classic_tb_get_trap_address(&tb, 0x1C8, 1) && classic_tb_get_trap_address(&tb, 0xA065, 0) == os_gestalt);
	CHECK("every implemented trap has its own address", classic_tb_get_trap_address(&tb, 0x3F, 1) != sys && classic_tb_get_trap_address(&tb, 0, 0) != os_gestalt);
	t = classic_tb_trap_of_address(&tb, sys);
	CHECK("the address names its trap", t != NULL && strcmp(t->name, "SysBeep") == 0 && t->toolbox);
	CHECK("_Unimplemented's address names none", classic_tb_trap_of_address(&tb, un) == NULL);
	CHECK("nor does an address that is not a stub", classic_tb_trap_of_address(&tb, AT(0x10)) == NULL && classic_tb_trap_of_address(&tb, sys + 1) == NULL);
	CHECK("a routine descriptor stands for each trap, and back", classic_tb_descriptor_of_trap(&tb, sys) != 0
		&& classic_tb_trap_of_descriptor(&tb, classic_tb_descriptor_of_trap(&tb, sys)) == t && classic_tb_descriptor_of_trap(&tb, un) == 0);
	CHECK("the stub addresses are even and a descriptor is the odd address after its stub, which is no trap's address",
		(sys & 1) == 0 && classic_tb_descriptor_of_trap(&tb, sys) == sys + 1 && classic_tb_trap_of_address(&tb, sys + 1) == NULL
		&& classic_tb_trap_of_descriptor(&tb, sys) == NULL);
	classic_tb_set_trap_address(&tb, 0x12345678u, 0xA9C8, 1);
	CHECK("SetToolTrapAddress stores the address and Get answers it", classic_tb_get_trap_address(&tb, 0x1C8, 1) == 0x12345678u);
	CHECK("an OS trap of the same number is untouched", classic_tb_get_trap_address(&tb, 0xC8, 0) == un);
	classic_tb_set_trap_address(&tb, 0x2222, 0x50, 0);
	CHECK("SetOSTrapAddress likewise", classic_tb_get_trap_address(&tb, 0x50, 0) == 0x2222);
	{
		struct classic_tb t2;

		classic_tb_init(&t2);
		CHECK("with no tables the address is 0", classic_tb_get_trap_address(&t2, 0x1C8, 1) == 0);
	}
}

/* ---- Vertical Retrace Manager ---- */

static uint32_t ran[8];
static unsigned nran;
static struct classic_tb *current_tb = &tb;  /* the state whose tick runs */

static uint32_t remove_before;  /* a task that the program removes while its routine waits to run */

static int run_task(void *ctx, uint32_t task, uint32_t proc)
{
	int claimed;
	int32_t err;

	(void)ctx;
	if (task == remove_before)
		classic_tb_vremove(&tb, &env, task, &err);
	if (classic_tb_vbl_claim(current_tb, &env, task, &claimed) != NULL || !claimed)
		return 1;
	if (nran < 8)
		ran[nran] = task;
	nran++;
	if (proc == 0xDEAD)  /* the task reloads its count, as a periodic one does */
		wr16(task + 10, 3);
	return 1;
}

static void task_record(uint32_t at, uint16_t count, uint32_t proc)
{
	memset(g_guest(NULL, at, 14), 0xAA, 14);
	wr16(at + 4, 1);
	classic_put32(g_guest(NULL, at + 6, 4), proc);
	wr16(at + 10, count);
	wr16(at + 12, 0);
}

static void test_vbl(void)
{
	int32_t err;
	uint32_t t1 = AT(0x100), t2 = AT(0x120), t3 = AT(0x140);

	reset();
	task_record(t1, 2, 0xBEEF);
	task_record(t2, 1, 0xDEAD);
	CHECK("VInstall of a queue element that is not a VBL task is vTypErr", (wr16(t1 + 4, 2), classic_tb_vinstall(&tb, &env, t1, &err) == NULL && err == -2));
	task_record(t1, 2, 0xBEEF);
	CHECK("VInstall puts the task in the queue and starts the timer", classic_tb_vinstall(&tb, &env, t1, &err) == NULL && err == 0 && timer_state == 1
		&& classic_get32(lowmem + 0x162) == t1 && classic_get32(lowmem + 0x166) == t1 && rd32(t1) == 0);
	CHECK("a second VInstall appends", classic_tb_vinstall(&tb, &env, t2, &err) == NULL && err == 0 && rd32(t1) == t2 && classic_get32(lowmem + 0x166) == t2);
	CHECK("installing the same task again changes nothing", classic_tb_vinstall(&tb, &env, t1, &err) == NULL && err == 0 && rd32(t1) == t2 && rd32(t2) == 0);
	CHECK("VInstall of NIL is paramErr", classic_tb_vinstall(&tb, &env, 0, &err) == NULL && err == -50);
	nran = 0;
	classic_tb_vbl_tick(&tb, &env, run_task, NULL);
	CHECK("a tick counts the tasks down and runs the one whose count reaches 0", nran == 1 && ran[0] == t2 && rd16(t1 + 10) == 1 && rd16(t2 + 10) == 3);
	nran = 0;
	classic_tb_vbl_tick(&tb, &env, run_task, NULL);
	CHECK("the next tick runs the other one; a task that reloaded its count counts again", nran == 1 && ran[0] == t1 && rd16(t1 + 10) == 0 && rd16(t2 + 10) == 2);
	nran = 0;
	classic_tb_vbl_tick(&tb, &env, run_task, NULL);
	classic_tb_vbl_tick(&tb, &env, run_task, NULL);
	CHECK("a task with count 0 does not run again, the reloaded one runs every third tick", nran == 1 && ran[0] == t2 && rd16(t1 + 10) == 0);
	task_record(t3, 1, 0xBEEF);
	CHECK("VRemove of a task that is not in the queue is qErr", classic_tb_vremove(&tb, &env, t3, &err) == NULL && err == -1);
	CHECK("VRemove of a record that is not a VBL task is vTypErr", (wr16(t3 + 4, 0), classic_tb_vremove(&tb, &env, t3, &err) == NULL && err == -2));
	CHECK("VRemove of the first takes it out", classic_tb_vremove(&tb, &env, t1, &err) == NULL && err == 0 && classic_get32(lowmem + 0x162) == t2
		&& classic_get32(lowmem + 0x166) == t2 && timer_state == 1);
	nran = 0;
	classic_tb_vbl_tick(&tb, &env, run_task, NULL);
	classic_tb_vbl_tick(&tb, &env, run_task, NULL);
	classic_tb_vbl_tick(&tb, &env, run_task, NULL);
	CHECK("the removed task no longer runs", nran == 1 && ran[0] == t2);
	CHECK("VRemove of the last takes the queue empty and stops the timer", classic_tb_vremove(&tb, &env, t2, &err) == NULL && err == 0
		&& classic_get32(lowmem + 0x162) == 0 && classic_get32(lowmem + 0x166) == 0 && timer_state == 2);
	task_record(t1, 1, 0xBEEF); task_record(t2, 1, 0xBEEF); task_record(t3, 1, 0xBEEF);
	classic_tb_vinstall(&tb, &env, t1, &err); classic_tb_vinstall(&tb, &env, t2, &err); classic_tb_vinstall(&tb, &env, t3, &err);
	CHECK("VRemove of a middle task relinks and keeps the tail", classic_tb_vremove(&tb, &env, t2, &err) == NULL && err == 0 && rd32(t1) == t3
		&& classic_get32(lowmem + 0x166) == t3);
	CHECK("VRemove of the tail moves the tail back", classic_tb_vremove(&tb, &env, t3, &err) == NULL && err == 0 && rd32(t1) == 0 && classic_get32(lowmem + 0x166) == t1);
	nran = 0;
	remove_before = t1;
	classic_tb_vbl_tick(&tb, &env, run_task, NULL);
	remove_before = 0;
	CHECK("a task that is removed while it waits to run does not run and keeps its count", nran == 0 && rd16(t1 + 10) == 1 && classic_get32(lowmem + 0x162) == 0);
	classic_tb_vinstall(&tb, &env, t1, &err);
	classic_tb_vbl_tick(&tb, &env, run_task, NULL);
	CHECK("and runs at the next tick when it is installed again", err == 0 && nran == 1 && ran[0] == t1 && rd16(t1 + 10) == 0);
	task_record(t2, 1, 0);
	wr16(t1 + 10, 1);
	classic_tb_vremove(&tb, &env, t1, &err);
	classic_tb_vinstall(&tb, &env, t2, &err);
	classic_tb_vinstall(&tb, &env, t1, &err);
	nran = 0;
	classic_tb_vbl_tick(&tb, &env, run_task, NULL);
	CHECK("a task with no routine counts down, and the ones after it run", rd16(t2 + 10) == 0 && nran == 1 && ran[0] == t1);
	classic_tb_vremove(&tb, &env, t2, &err);
	{
		int claimed;

		wr16(t1 + 10, 5);
		CHECK("a count that the program set while the task waited counts on", classic_tb_vbl_claim(&tb, &env, t1, &claimed) == NULL && !claimed && rd16(t1 + 10) == 4);
		wr16(t1 + 10, 0);
		CHECK("a count that the program set to 0 stays 0", classic_tb_vbl_claim(&tb, &env, t1, &claimed) == NULL && !claimed && rd16(t1 + 10) == 0);
	}
	{
		struct classic_tb t4;

		classic_tb_init(&t4);
		task_record(t1, 1, 0xBEEF);
		CHECK("with no low-memory block the queue is kept in the state itself", classic_tb_vinstall(&t4, &env, t1, &err) == NULL && err == 0);
		nran = 0;
		current_tb = &t4;
		classic_tb_vbl_tick(&t4, &env, run_task, NULL);
		current_tb = &tb;
		CHECK("and a tick runs from it", nran == 1 && ran[0] == t1);
	}
}

/* ---- Window Manager ---- */

static void test_windows(void)
{
	uint32_t list, w = 0x50000000u;

	reset();
	CHECK("LMGetWindowList is Carbon's GetWindowList, and it is stored in the window where WindowList is", classic_tb_window_list(&tb, &env, &list) == NULL
		&& list == w && classic_get32(lowmem + 0x9D6) == w && classic_tb_window_list_cached(&tb) == w);

	/* the low-level routines are HIToolbox's: one call each, with the window and the region */
	ncalls = 0;
	CHECK("CalcVis of NIL does nothing", classic_tb_calc_vis(&tb, &env, 0) == NULL && ncalls == 0);
	ncalls = 0;
	CHECK("CalcVis is HIToolbox's", classic_tb_calc_vis(&tb, &env, w) == NULL && ncalls == 1 && called(0, "_HIWindowCalcVis")
		&& calls[0].args[0] == w);
	ncalls = 0;
	CHECK("CalcVisBehind is HIToolbox's, with the clobbered region", classic_tb_calc_vis_behind(&tb, &env, w, 0x7770) == NULL && ncalls == 1
		&& called(0, "_HIWindowCalcVisBehind") && calls[0].args[0] == w && calls[0].args[1] == 0x7770);
	ncalls = 0;
	CHECK("PaintOne is HIToolbox's, also for NIL (the desktop)", classic_tb_paint_one(&tb, &env, 0, 0x7770) == NULL && ncalls == 1
		&& called(0, "_HIWindowPaintOne") && calls[0].args[0] == 0 && calls[0].args[1] == 0x7770);
	ncalls = 0;
	CHECK("PaintBehind is HIToolbox's", classic_tb_paint_behind(&tb, &env, w, 0x7770) == NULL && ncalls == 1
		&& called(0, "_HIWindowPaintBehind") && calls[0].args[0] == w && calls[0].args[1] == 0x7770);

	ncalls = 0;
	CHECK("GetWMgrPort makes the port the first time: a graphics world of the screen's size", classic_tb_get_wmgr_port(&tb, &env, AT(0x500)) == NULL
		&& rd32(AT(0x500)) == 0x60000000u && classic_get32(lowmem + 0x9DE) == 0x60000000u);
	{
		unsigned n = ncalls;

		CHECK("and the second time answers the same port without making another", classic_tb_get_wmgr_port(&tb, &env, AT(0x504)) == NULL
			&& rd32(AT(0x504)) == 0x60000000u && ncalls == n);
	}
	CHECK("GetWMgrPort with no place for the port is refused", classic_tb_get_wmgr_port(&tb, &env, 0) != NULL);
}

static void test_midi(void)
{
	CHECK("MIDISignIn and MIDIAddPort fail with unimpErr: no MIDI Manager", classic_tb_midi_sign_in() == -4 && classic_tb_midi_add_port() == -4);
}

int main(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	test_memory();
	test_aux_win();
	test_zones();
	test_lowmem();
	test_wd();
	test_wd_info();
	test_vol();
	test_files();
	test_driver();
	test_sf();
	test_sysenv();
	test_traps();
	test_vbl();
	test_windows();
	test_midi();
	printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
