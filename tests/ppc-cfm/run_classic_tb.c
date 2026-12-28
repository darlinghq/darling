/* SPDX-License-Identifier: GPL-3.0-only */
/* Runs the classic-only Toolbox calls (cfm_classic_calls.c over Classic/classic_toolbox.c) from PEF applications on the PowerPC harness
   (pefrun.c): scripts of calls to InterfaceLib (fixture_script.h) whose names the bridge resolves, run by the core that DARLING_PPC_CORE
   names (the interpreter by default, the cached interpreter or the JIT), against the fake of Darling's Carbon (fake_classic_carbon.h).
   Each scenario checks what the application read back (the results of the calls and the records it gave the routines) against the
   Inside Macintosh contracts, the registers as a PowerPC caller passes them included: a short is the low half of a register and an
   OSErr comes back as a sign extended short.
   Usage: test_pef_classic_tb [--mutate=skip-lock|zone-swap|trap-same|skip-wd]
   A mutant breaks one thing a scenario must notice; its ctest entry passes only if the named check then fails. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "classic_be.h"
#include "classic_toolbox.h"
#include "cfm_run.h"
#include "cfm_upp.h"

#pragma GCC diagnostic ignored "-Wunused-function"  /* fixture.h's fixture_build, which this driver does not use */
#include "fixture_script.h"
#include "pefrun.h"

#define CHECK(name, cond) do { \
	checks++; \
	if (cond) printf("PASS: classic-tb: %s\n", name); \
	else { printf("FAIL: classic-tb: %s\n", name); failures++; } \
} while (0)

static int checks, failures, mutate_skip_lock, mutate_zone_swap, mutate_trap_same, mutate_skip_wd;

/* What fake_call saw of a guest routine that a call ran: the parameter it got, and ioResult of the parameter block at that moment */
static uint32_t guest_routine_arg;
static int guest_routine_runs, guest_routine_io_result;

#define FK_GUEST(address, length) pefrun_host(address)
#define SCRATCH_AT 0x30080000u
#define SCRATCH_SIZE 0x400u
#define CODE_BASE 0x70000000u
#define BOOT 0xFF9Cu
#include "fake_classic_carbon.h"
#include "fake_video.h"

enum { TRAP_BASE = 0x30100000, APPL_ZONE = 0x30090000, SYS_ZONE = 0x30090040, ROM85_VALUE = 0x7FFF };

static uint8_t lowmem[0x10000];
static struct classic_tb tb;
static struct cfm_upp upp;
static struct cfm_bridge_env env;
static struct classic_tb_trap traps[] = {
	{ "Unimplemented", 0x9F, 1, 1 }, { "GetDefFontSize", 0x3F, 1, 1 }, { "SysBeep", 0x1C8, 1, 1 }, { "Gestalt", 0x65, 0, 1 },
	{ "NoSuchTrap", 0x44, 1, 0 }, { "OSNoSuchTrap", 0x50, 0, 0 },
};

/* The addresses of Inside Macintosh's globals; the mutant swaps the two zones' */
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
			if (mutate_zone_swap && (strcmp(name, "ApplZone") == 0 || strcmp(name, "SysZone") == 0))
				*address = strcmp(name, "ApplZone") == 0 ? 0x2A6 : 0x2AA;
			return 1;
		}
	return 0;
}

/* The Carbon routines the fake has, by the code address it gives out: CODE_BASE + 16 * index into this list. Like a real host
   (cfm_native.c binds the names of cfm_toolbox_carbon_names at start and finds no other), it has only the names of that list. */
static char carbon_names[64][40];
static unsigned ncarbon;

static int fake_carbon_find(void *ctx, const char *name, uint32_t *address)
{
	unsigned i;

	(void)ctx;
	for (i = 0; i < CFM_TOOLBOX_CARBON_COUNT && strcmp(cfm_toolbox_carbon_names[i], name) != 0; i++)
		;
	if (i == CFM_TOOLBOX_CARBON_COUNT)
		return 0;
	for (i = 0; i < ncarbon; i++)
		if (strcmp(carbon_names[i], name) == 0) {
			*address = CODE_BASE + 16 * i;
			return 1;
		}
	if (ncarbon == sizeof carbon_names / sizeof carbon_names[0])
		return 0;
	snprintf(carbon_names[ncarbon], sizeof carbon_names[0], "%s", name);
	*address = CODE_BASE + 16 * ncarbon++;
	return 1;
}

static uint32_t fake_scratch_block(void *ctx, uint32_t length)
{
	(void)ctx;
	if (length > SCRATCH_SIZE)
		return 0;
	memset(pefrun_host(SCRATCH_AT), 0xEE, length);
	return SCRATCH_AT;
}

static int fake_timer(void *ctx, int on)
{
	(void)ctx;
	timer_state = on ? 1 : 2;
	return 1;
}

static uint32_t fake_zone(void *ctx) { (void)ctx; return APPL_ZONE; }
static uint32_t fake_sys_zone(void *ctx) { (void)ctx; return SYS_ZONE; }
static uint32_t fake_trap_area(void *ctx) { (void)ctx; return TRAP_BASE; }

/* The call of Carbon from a routine: the fake's, by the code address; any other code is a guest routine (a descriptor's thunk) */
static uint32_t fake_call(void *ctx, uint32_t code, const uint32_t args[CFM_INVOKE_ARGS])
{
	uint32_t r3 = 0;

	if (code >= CODE_BASE && code < CODE_BASE + 16 * 64 && (code - CODE_BASE) / 16 < ncarbon) {
		g_carbon(NULL, carbon_names[(code - CODE_BASE) / 16], args, &r3);
		return r3;
	}
	guest_routine_runs++;
	guest_routine_arg = args[0];
	if (args[0] >= 0x1000 && pefrun_host(args[0] + 16) != NULL)
		guest_routine_io_result = (int16_t)classic_get16(pefrun_host(args[0] + 16));
	return pefrun_invoke(ctx, code, args);
}

static const struct cfm_toolbox_source tb_source = {
	.carbon = fake_carbon_find,
	.scratch = fake_scratch_block,
	.application_zone = fake_zone,
	.system_zone = fake_sys_zone,
	.trap_area = fake_trap_area,
	.vbl_timer = fake_timer,
};

static void fake_reset(void)
{
	size_t i;

	memset(lowmem, 0, sizeof lowmem);
	ncalls = 0;
	ncarbon = 0;
	default_vol = (int16_t)BOOT;
	default_dir = 2;
	next_ptr = 0x30060000u;
	next_rgn = 0x7000;
	memerr_set = 0;
	timer_state = 0;
	guest_routine_runs = 0;
	guest_routine_arg = 0;
	guest_routine_io_result = 0;
	files[0].present = files[1].present = 1;
	memcpy(files[0].finfo, "TEXTxxxx\0\0\0\0\0\0\0\0", 16);
	for (i = 0; i < sizeof traps / sizeof traps[0]; i++)
		traps[i].present = mutate_trap_same ? 0 : (i < 4);
	classic_tb_init(&tb);
	if (classic_tb_bind_lowmem(&tb, lowmem, resolve) != NULL)
		abort();
	classic_tb_set_zones(&tb, APPL_ZONE, SYS_ZONE);
	classic_tb_set_traps(&tb, traps, sizeof traps / sizeof traps[0], TRAP_BASE);
	classic_put16(lowmem + 0x28E, ROM85_VALUE);  /* ROM85, as the launcher's fill puts it */
}

static const uint8_t *out;
static size_t out_len;
static uint32_t toc;
static char fault[300];

static uint32_t res(unsigned i)
{
	return out_len >= FS_RESULTS_AT - FS_USER_AT + 4 * (size_t)(i + 1) ? pefrun_be32(out + FS_USER_LEN + 4 * i) : 0xDEADBEEFu;
}

static uint32_t u32(unsigned off) { return pefrun_be32(out + off); }
static uint32_t u16(unsigned off) { return (uint32_t)out[off] << 8 | out[off + 1]; }
#define OSERR(n) ((uint32_t)(int32_t)(n))

typedef void (*filler)(uint8_t *data);
typedef void (*fixer)(uint32_t toc);

static void put_str(uint8_t *data, unsigned off, const char *s)
{
	data[FS_USER_AT + off] = (uint8_t)strlen(s);
	memcpy(data + FS_USER_AT + off + 1, s, strlen(s));
}

static void put_ptr(uint8_t *data, unsigned off, uint32_t guest_at)
{
	classic_put32(data + FS_USER_AT + off, guest_at);
}

/* Builds and runs the script. fill puts the records into the data before the application is prepared and fix, with the guest address
   of the data, the pointers that need it. Returns 1 if the application ran to its end and wrote its data (out, res and u32 read
   it), 0 otherwise, with fault set; a prepare-only run (check_imports_only) returns 1 if every import resolved. */
static int run_script(const struct fs_call *calls, unsigned ncallsx, filler fill, fixer fix, int check_imports_only, int patch_call)
{
	static uint8_t b[FS_MAX];
	uint8_t *data;
	struct cfm_fragment f;
	struct cfm_error err;
	char msg[200];
	uint32_t result = 0xFFFFFFFFu, code;
	const struct cfm_host *host = pefrun_cfm_host();
	size_t len = fs_build(b, sizeof b, calls, ncallsx, &data);
	enum cfm_status st;

	out = NULL;
	out_len = 0;
	fault[0] = 0;
	if (len == 0) {
		printf("the script does not fit\n");
		exit(2);
	}
	if (fill != NULL)
		fill(data);
	fake_reset();
	pefrun_reset();
	if (!cfm_upp_init(&upp, host)) {
		printf("no thunk pool\n");
		exit(2);
	}
	memset(&env, 0, sizeof env);
	env.tb = &tb_source;
	env.call = fake_call;
	env.upp = &upp;
	env.classic = &tb;
	env.host = host;
	pefrun_set_bridge_env(&env);
	st = cfm_prepare(b, len, host, &f, &err);
	if (st != CFM_OK) {
		cfm_error_message(&err, msg, sizeof msg);
		snprintf(fault, sizeof fault, "cfm_prepare: %s", msg);
		cfm_upp_destroy(&upp);
		return 0;
	}
	if (check_imports_only) {
		cfm_upp_destroy(&upp);
		return 1;
	}
	toc = pefrun_be32(pefrun_host(f.entries.main.address) + 4);
	code = pefrun_be32(pefrun_host(f.entries.main.address));
	if (fix != NULL)
		fix(toc);
	if (patch_call >= 0)  /* a mutant: the call of the import is a nop */
		pefrun_patch(code + 4 * fs_bctrl[patch_call], 0x60000000);
	if (cfm_run(&f, host, 0, &result, &err) != CFM_OK || result != 0) {
		snprintf(fault, sizeof fault, "%s", pefrun_fault());
		cfm_upp_destroy(&upp);
		return 0;
	}
	out = pefrun.out;
	out_len = pefrun.out_len;
	cfm_upp_destroy(&upp);
	return out_len == FS_RESULTS_AT - FS_USER_AT + 4 * (size_t)ncallsx;
}

#define RUN(calls, fill, fix, patch) run_script(calls, (unsigned)(sizeof calls / sizeof calls[0]), fill, fix, 0, patch)

static int ran_or_report(const char *what, int ran)
{
	char name[160];

	snprintf(name, sizeof name, "the %s scenario ran to its end and wrote its data", what);
	CHECK(name, ran);
	if (!ran)
		printf("  %s\n", fault);
	return ran;
}

/* ---- Memory Manager and the low-memory accessors ---- */

static void scenario_memory(void)
{
	static const struct fs_call c[] = {
		{ "NewPtrSysClear", { IMM(300) } },                         /* 0 */
		{ "NewPtrSysClear", { IMM(-1) } },                          /* 1 */
		{ "SystemZone", { { 0 } } },                                /* 2 */
		{ "GetZone", { { 0 } } },                                   /* 3 */
		{ "SetZone", { RES(2) } },                                  /* 4 */
		{ "GetZone", { { 0 } } },                                   /* 5 */
		{ "LockMemory", { PTR(0), IMM(100) } },                     /* 6 */
		{ "UnlockMemory", { PTR(0), IMM(100) } },                   /* 7 */
		{ "UnlockMemory", { PTR(0), IMM(100) } },                   /* 8 */
		{ "LockMemory", { IMM(0), IMM(10) } },                      /* 9 */
		{ "LockMemory", { PTR(0), IMM(0) } },                       /* 10 */
		{ "LMGetROM85", { { 0 } } },                                /* 11 */
		{ "LMGetSFSaveDisk", { { 0 } } },                           /* 12 */
		{ "LMGetCurDirStore", { { 0 } } },                          /* 13 */
	};

	if (!ran_or_report("memory", RUN(c, NULL, NULL, mutate_skip_lock ? 6 : -1)))
		return;
	CHECK("NewPtrSysClear(300) is the pointer NewPtrClear gave, through Carbon", res(0) == 0x30060000u && called(0, "NewPtrClear") && calls[0].args[0] == 300);
	CHECK("NewPtrSysClear(-1) is NIL with memFullErr in MemErr", res(1) == 0 && memerr_set && memerr_value == -108);
	CHECK("SystemZone is the system zone record, the one SysZone holds", res(2) == SYS_ZONE && classic_get32(lowmem + 0x2A6) == SYS_ZONE);
	CHECK("GetZone is the application zone at the start, the one ApplZone holds", res(3) == APPL_ZONE && classic_get32(lowmem + 0x2AA) == APPL_ZONE);
	CHECK("SetZone(SystemZone) makes TheZone the system zone: GetZone says so and so does the low-memory global", res(5) == SYS_ZONE
		&& classic_get32(lowmem + 0x118) == SYS_ZONE);
	CHECK("LockMemory is noErr and the first UnlockMemory too", res(6) == 0 && res(7) == 0);
	CHECK("a second UnlockMemory is notLockedErr, sign extended in r3", res(8) == OSERR(-623));
	CHECK("LockMemory of NIL and of 0 bytes are paramErr", res(9) == OSERR(-50) && res(10) == OSERR(-50));
	CHECK("LMGetROM85 reads the word the launcher put in the window, a short in the register", res(11) == ROM85_VALUE);
	CHECK("LMGetSFSaveDisk and LMGetCurDirStore start as the default directory: the negative of the volume number (a short), and its directory",
		res(12) == 100 && res(13) == 2 && classic_get16(lowmem + 0x214) == 100 && classic_get32(lowmem + 0x398) == 2);
}

/* ---- File Manager ---- */

static void fill_files(uint8_t *data)
{
	put_str(data, 0, "Data");
	put_str(data, 16, "Missing");
	memcpy(data + FS_USER_AT + 48, "MPSRabcdefghijkl", 16);
	memset(data + FS_USER_AT + 64, 0xEE, 32);
}

static void scenario_files(void)
{
	static const struct fs_call c[] = {
		{ "OpenWD", { IMM((int16_t)BOOT), IMM(100), IMM(0x54455854), PTR(32) } },              /* 0: the working directory at +32 */
		{ "OpenWD", { IMM((int16_t)BOOT), IMM(100), IMM(0x54455854), PTR(34) } },              /* 1: the same: the same number, at +34 */
		{ "OpenWD", { IMM((int16_t)BOOT), IMM(999), IMM(1), PTR(36) } },                       /* 2: fnfErr */
		{ "OpenWD", { IMM((int16_t)BOOT), IMM(2), IMM(1), PTR(38) } },                         /* 3: the root: the volume */
		{ "SetVol", { IMM(0), LD16(32) } },                                                    /* 4: into the working directory */
		{ "GetVol", { PTR(300), PTR(40) } },                                                   /* 5: the working directory, and the name */
		{ "FSOpen", { PTR(0), IMM(0), PTR(42) } },                                             /* 6: Data in the default directory */
		{ "FSOpen", { PTR(0), LD16(32), PTR(44) } },                                           /* 7: in the working directory */
		{ "FSOpen", { PTR(16), LD16(32), PTR(46) } },                                          /* 8: fnfErr */
		{ "GetFInfo", { PTR(0), LD16(32), PTR(64) } },                                         /* 9 */
		{ "SetFInfo", { PTR(0), LD16(32), PTR(48) } },                                         /* 10 */
		{ "FSDelete", { PTR(0), LD16(32) } },                                                  /* 11 */
		{ "FSDelete", { PTR(0), LD16(32) } },                                                  /* 12: fnfErr */
		{ "CloseWD", { LD16(32) } },                                                           /* 13 */
		{ "CloseWD", { LD16(32) } },                                                           /* 14: rfNumErr */
		{ "SetVol", { PTR(300), IMM(0) } },                                                    /* 15: by the volume's name */
	};
	uint32_t wd;

	if (!ran_or_report("file manager", RUN(c, fill_files, NULL, mutate_skip_wd ? 0 : -1)))
		return;
	wd = u16(32);
	CHECK("OpenWD gave a working directory reference number, a negative short that is not the volume's", res(0) == 0 && (int16_t)wd < -32000 && wd != BOOT);
	CHECK("the same directory and user identifier: the same number", res(1) == 0 && u16(34) == wd);
	CHECK("a directory that is not there: fnfErr, nothing stored", res(2) == OSERR(-43) && u16(36) == 0);
	CHECK("the root directory: the volume reference number, no working directory", res(3) == 0 && u16(38) == BOOT);
	CHECK("SetVol(NIL, wd) made the working directory's directory the default", res(4) == 0 && default_dir == 100);
	CHECK("GetVol answers the working directory number, and the volume's name", res(5) == 0 && u16(40) == wd && out[300] == 4 && memcmp(out + 301, "Disk", 4) == 0);
	CHECK("FSOpen on volume 0 finds Data in the default directory and gives the reference number through the pointer", res(6) == 0 && u16(42) == 7);
	CHECK("FSOpen through the working directory the same", res(7) == 0 && u16(44) == 7);
	CHECK("FSOpen of a file that is not there is fnfErr, and writes no reference number", res(8) == OSERR(-43) && u16(46) == 0);
	CHECK("GetFInfo copies the Finder information into the application's record", res(9) == 0 && memcmp(out + 64, "TEXTxxxx", 8) == 0);
	CHECK("SetFInfo sets it", res(10) == 0 && memcmp(files[0].finfo, "MPSRabcdefghijkl", 16) == 0);
	CHECK("FSDelete deletes the file, a second FSDelete is fnfErr", res(11) == 0 && !files[0].present && res(12) == OSERR(-43));
	CHECK("CloseWD of the open one is noErr, then rfNumErr", res(13) == 0 && res(14) == OSERR(-51));
	CHECK("SetVol by the volume's name, volume 0", res(15) == 0);
}

static void fill_flag_files(uint8_t *data)
{
	fill_files(data);
	put_str(data, 80, "Renamed");
}

/* The File Manager's C interface: the same calls with C strings for names */
static void fill_c_names(uint8_t *data)
{
	memcpy(data + FS_USER_AT, "Data", 5);
	memcpy(data + FS_USER_AT + 16, "Missing", 8);
	memcpy(data + FS_USER_AT + 48, "Renamed", 8);
	memcpy(data + FS_USER_AT + 64, "Made", 5);
	memset(data + FS_USER_AT + 128, 'x', 300);
	data[FS_USER_AT + 428] = 0;
}

static void scenario_c_names(void)
{
	static const struct fs_call c[] = {
		{ "OpenWD", { IMM((int16_t)BOOT), IMM(100), IMM(0x54455854), PTR(32) } },              /* 0 */
		{ "fsopen", { PTR(0), LD16(32), PTR(42) } },                                           /* 1 */
		{ "fsopen", { PTR(16), LD16(32), PTR(46) } },                                          /* 2: fnfErr */
		{ "getfinfo", { PTR(0), LD16(32), PTR(96) } },                                         /* 3 */
		{ "fsrename", { PTR(0), LD16(32), PTR(48) } },                                         /* 4 */
		{ "fsopen", { PTR(48), LD16(32), PTR(44) } },                                          /* 5: the new name */
		{ "fsdelete", { PTR(48), LD16(32) } },                                                 /* 6 */
		{ "fsdelete", { PTR(48), LD16(32) } },                                                 /* 7: fnfErr */
		{ "fsopen", { IMM(0), LD16(32), PTR(46) } },                                           /* 8: paramErr */
		{ "fsopen", { PTR(128), LD16(32), PTR(46) } },                                         /* 9: bdNamErr */
		{ "PrOpen", { { 0 } } },                                                               /* 10 */
		{ "PrError", { { 0 } } },                                                              /* 11 */
		{ "PrSetError", { IMM(0) } },                                                          /* 12 */
		{ "PrError", { { 0 } } },                                                              /* 13 */
		{ "PrOpenDoc", { IMM(0), IMM(0), IMM(0) } },                                           /* 14 */
		{ "PrJobDialog", { IMM(0) } },                                                         /* 15 */
		{ "PrClose", { { 0 } } },                                                              /* 16 */
	};

	if (!ran_or_report("C names", RUN(c, fill_c_names, NULL, -1)))
		return;
	CHECK("fsopen takes the name as a C string and gives the reference number through the pointer", res(1) == 0 && u16(42) == 7);
	CHECK("fsopen of a file that is not there is fnfErr, and writes no reference number", res(2) == OSERR(-43) && u16(46) == 0);
	CHECK("getfinfo copies the Finder information", res(3) == 0 && memcmp(out + 96, "TEXTxxxx", 8) == 0);
	CHECK("fsrename takes both names as C strings", res(4) == 0 && res(5) == 0 && u16(44) == 7);
	CHECK("fsdelete deletes the file, a second fsdelete is fnfErr", res(6) == 0 && !files[0].present && res(7) == OSERR(-43));
	CHECK("no name is paramErr, a name longer than a Pascal string bdNamErr", res(8) == OSERR(-50) && res(9) == OSERR(-37));
	CHECK("PrOpen with no printer chosen leaves resNotFound in PrError", res(11) == OSERR(-192));
	CHECK("PrSetError sets what PrError answers", res(13) == 0);
	CHECK("PrOpenDoc makes no printing port and PrJobDialog is cancelled", res(14) == 0 && res(15) == 0);
	strcpy(files[0].name, "Data");  /* the scenarios that follow start with the file under its first name */
}

/* Rename, SetFLock and RstFLock run FSpRename, FSpSetFLock and FSpRstFLock, which a host binds at start only if
   cfm_toolbox_carbon_names has them (the fake has no other name than that list's) */
static void scenario_file_flags(void)
{
	static const struct fs_call c[] = {
		{ "OpenWD", { IMM((int16_t)BOOT), IMM(100), IMM(0x54455854), PTR(32) } },              /* 0 */
		{ "SetFLock", { PTR(0), LD16(32) } },                                                  /* 1 */
		{ "RstFLock", { PTR(0), LD16(32) } },                                                  /* 2 */
		{ "SetFLock", { PTR(16), LD16(32) } },                                                 /* 3: fnfErr */
		{ "SetFLock", { PTR(0), LD16(32) } },                                                  /* 4 */
		{ "Rename", { PTR(0), LD16(32), PTR(80) } },                                           /* 5 */
	};

	if (!ran_or_report("file flags", RUN(c, fill_flag_files, NULL, -1)))
		return;
	CHECK("SetFLock and RstFLock of a file in the working directory are noErr", res(1) == 0 && res(2) == 0);
	CHECK("a file that is not there is fnfErr", res(3) == OSERR(-43));
	CHECK("SetFLock after RstFLock locks the file again", res(4) == 0 && files[0].locked == 1);
	CHECK("Rename gives the file its new name", res(5) == 0 && strcmp(files[0].name, "Renamed") == 0);
}

/* PBGetWDInfoSync, PBDeleteSync and PBControlSync: parameter blocks the application fills */
enum { PB_WD = 0, PB_DEL = 128, PB_CTL1 = 192, PB_CTL2 = 224, PB_WD0 = 256, PB_NAME = 400, PB_ROOT = 200 };

static void fill_pb(uint8_t *data)
{
	put_str(data, PB_ROOT, "Root");
	classic_put16(data + FS_USER_AT + PB_WD + 26, 1);                      /* ioWDIndex 1 */
	classic_put16(data + FS_USER_AT + PB_DEL + 22, BOOT);                  /* ioVRefNum the volume */
	classic_put16(data + FS_USER_AT + PB_CTL1 + 24, (uint16_t)-5);          /* ioRefNum: the empty unit 4 */
	classic_put16(data + FS_USER_AT + PB_CTL1 + 26, 1);
	classic_put16(data + FS_USER_AT + PB_CTL2 + 24, 3);                    /* ioRefNum: no unit's */
	memset(data + FS_USER_AT + PB_WD + 28, 0xEE, 4);
}

static void fix_pb(uint32_t t)
{
	uint8_t *d = pefrun_host(t + FS_USER_AT);

	classic_put32(d + PB_WD + 18, t + FS_USER_AT + PB_NAME);
	classic_put32(d + PB_DEL + 18, t + FS_USER_AT + PB_ROOT);
}

static void scenario_pb(void)
{
	static const struct fs_call c[] = {
		{ "OpenWD", { IMM((int16_t)BOOT), IMM(100), IMM(0x41424344), PTR(300) } },            /* 0 */
		{ "PBGetWDInfoSync", { PTR(PB_WD) } },                                                 /* 1: index 1: that working directory */
		{ "PBDeleteSync", { PTR(PB_DEL) } },                                                   /* 2: Root */
		{ "PBDeleteSync", { PTR(PB_DEL) } },                                                   /* 3: fnfErr */
		{ "PBDeleteSync", { IMM(0) } },                                                        /* 4: paramErr */
		{ "PBGetWDInfoSync", { IMM(0) } },                                                     /* 5: paramErr */
		{ "PBControlSync", { PTR(PB_CTL1) } },                                                 /* 6: an empty unit */
		{ "PBControlSync", { PTR(PB_CTL2) } },                                                 /* 7: badUnitErr */
		{ "PBGetWDInfoSync", { PTR(PB_WD0) } },                                                /* 8: the default volume and directory */
	};

	if (!ran_or_report("parameter block", RUN(c, fill_pb, fix_pb, -1)))
		return;
	CHECK("PBGetWDInfoSync by index answers the working directory: ioVRefNum its number, ioWDProcID, ioWDVRefNum, ioWDDirID, ioResult noErr", res(0) == 0
		&& res(1) == 0 && u16(PB_WD + 22) == u16(300) && u32(PB_WD + 28) == 0x41424344 && u16(PB_WD + 32) == BOOT && u32(PB_WD + 48) == 100
		&& u16(PB_WD + 16) == 0);
	CHECK("and the volume's name through ioNamePtr", out[PB_NAME] == 4 && memcmp(out + PB_NAME + 1, "Disk", 4) == 0);
	CHECK("PBDeleteSync deletes the file ioNamePtr and ioVRefNum name", res(2) == 0 && !files[1].present);
	CHECK("a second PBDeleteSync is fnfErr, in ioResult too", res(3) == OSERR(-43) && u16(PB_DEL + 16) == 0xFFD5);
	CHECK("PBDeleteSync(NIL) and PBGetWDInfoSync(NIL) are paramErr", res(4) == OSERR(-50) && res(5) == OSERR(-50));
	CHECK("PBControlSync on an empty unit is unitEmptyErr in ioResult too, on a number that is no unit's badUnitErr", res(6) == OSERR(-22)
		&& u16(PB_CTL1 + 16) == 0xFFEA && res(7) == OSERR(-21));
	CHECK("PBGetWDInfoSync with ioVRefNum 0 and ioWDIndex 0 is the default volume and its directory", res(8) == 0 && u16(PB_WD0 + 32) == BOOT
		&& u32(PB_WD0 + 48) == 2);
}

/* The same calls to a unit that a screen's driver has (fake_video.h): the driver gets the program's parameter block and its result goes
   back in r3 and ioResult */
enum { VPB_CONTROL = 0, VPB_STATUS = 64, VPB_ASYNC = 128, VPB_RECORD = 192, VPB_SIZE = 64 };

static void fill_video(uint8_t *data)
{
	unsigned i;

	for (i = 0; i < 3; i++) {
		classic_put16(data + FS_USER_AT + i * VPB_SIZE + 16, 0x7777);
		classic_put16(data + FS_USER_AT + i * VPB_SIZE + 24, (uint16_t)FAKE_VIDEO_REF);
		classic_put16(data + FS_USER_AT + i * VPB_SIZE + 26, (uint16_t)(2 + i));  /* csCode */
	}
}

static uint32_t video_record_at;

static void fix_video(uint32_t t)
{
	unsigned i;

	video_record_at = t + FS_USER_AT + VPB_RECORD;
	for (i = 0; i < 3; i++)
		classic_put32(pefrun_host(t + FS_USER_AT + i * VPB_SIZE + 28), video_record_at + i);
}

static void scenario_video(void)
{
	static const struct fs_call c[] = {
		{ "PBControlSync", { PTR(VPB_CONTROL) } },
		{ "PBStatusSync", { PTR(VPB_STATUS) } },
		{ "PBControlAsync", { PTR(VPB_ASYNC) } },
	};

	fake_video_count = 0;
	if (!ran_or_report("screen driver", RUN(c, fill_video, fix_video, -1)))
		return;
	CHECK("a screen's driver takes PBControlSync, PBStatusSync and PBControlAsync with their csCode and csParam", fake_video_count == 3
		&& fake_video_took(0, 0, 2, video_record_at) && fake_video_took(1, 1, 3, video_record_at + 1) && fake_video_took(2, 0, 4, video_record_at + 2));
	CHECK("and its result is the call's, in ioResult too", res(0) == OSERR(FAKE_VIDEO_CONTROL_ERR) && u16(VPB_CONTROL + 16) == 0xFFEF
		&& res(1) == 0 && u16(VPB_STATUS + 16) == 0 && res(2) == OSERR(FAKE_VIDEO_CONTROL_ERR) && u16(VPB_ASYNC + 16) == 0xFFEF);
}

/* ---- Device Manager, Standard File, MIDI Manager ---- */

enum { PB_DRV = 432, PB_ASYNC = 512 };

static void fill_misc(uint8_t *data)
{
	classic_put16(data + FS_USER_AT + PB_DRV + 24, 0x7777);
	classic_put16(data + FS_USER_AT + PB_ASYNC + 24, (uint16_t)-5);
	put_str(data, 0, ".Sound");
	put_str(data, 16, "Sound");
	classic_put16(data + FS_USER_AT + 32, 0x7777);
	put_str(data, 48, "Open");
	put_str(data, 56, "Draft");
	memset(data + FS_USER_AT + 96, 0xEE, 80);
	memset(data + FS_USER_AT + 176, 0xEE, 80);
}

static void fix_misc(uint32_t t)
{
	uint8_t *d = pefrun_host(t + FS_USER_AT);

	classic_put32(d + PB_DRV + 18, t + FS_USER_AT);  /* ".Sound" */
}

static void scenario_misc(void)
{
	static const struct fs_call c[] = {
		{ "OpenDriver", { PTR(0), PTR(32) } },                                                  /* 0: dInstErr */
		{ "OpenDriver", { PTR(16), PTR(32) } },                                                 /* 1: paramErr */
		{ "CloseDriver", { IMM(-1) } },                                                         /* 2: unitEmptyErr */
		{ "CloseDriver", { IMM(5) } },                                                          /* 3: badUnitErr */
		{ "SFGetFile", { IMM(0x00500060), PTR(48), IMM(0), IMM(1), PTR(80), IMM(0), PTR(96) } },   /* 4 */
		{ "SFPutFile", { IMM(0x00500060), PTR(48), PTR(56), IMM(0), PTR(176) } },                   /* 5 */
		{ "MIDISignIn", { IMM(0x61626364), IMM(0), IMM(0), PTR(48) } },                         /* 6 */
		{ "MIDIAddPort", { IMM(0x61626364), IMM(1024), PTR(32), IMM(0) } },                     /* 7 */
		{ "MIDISignOut", { IMM(0x61626364) } },                                                 /* 8 */
		{ "MIDIRemovePort", { IMM(3) } },                                                       /* 9 */
		{ "SysEnvirons", { IMM(2), PTR(300) } },                                                /* 10 */
		{ "SysEnvirons", { IMM(1), PTR(332) } },                                                /* 11 */
		{ "SysEnvirons", { IMM(3), PTR(364) } },                                                /* 12 */
		{ "SysEnvirons", { IMM(0), PTR(396) } },                                                /* 13 */
		{ "SysEnvirons", { IMM(-1), PTR(396) } },                                               /* 14 */
		{ "SysEnvirons", { IMM(2), IMM(0) } },                                                  /* 15 */
		{ "PBOpenSync", { PTR(PB_DRV) } },                                                      /* 16: a driver that is not there */
		{ "PBControlAsync", { PTR(PB_ASYNC) } },                                                /* 17: an empty unit, no completion */
	};

	if (!ran_or_report("device, Standard File, MIDI and SysEnvirons", RUN(c, fill_misc, fix_misc, -1)))
		return;
	CHECK("OpenDriver of a driver that is not there is dInstErr and leaves the reference number alone", res(0) == OSERR(-26) && u16(32) == 0x7777);
	CHECK("a name with no period is paramErr", res(1) == OSERR(-50));
	CHECK("PBOpenSync of a driver that is not there is dInstErr in ioResult too and leaves ioRefNum alone", res(16) == OSERR(-26)
		&& u16(PB_DRV + 16) == 0xFFE6 && u16(PB_DRV + 24) == 0x7777);
	CHECK("PBControlAsync on an empty unit is unitEmptyErr in ioResult too", res(17) == OSERR(-22) && u16(PB_ASYNC + 16) == 0xFFEA);
	CHECK("CloseDriver of a unit that is empty is unitEmptyErr, of a number that is no unit's badUnitErr", res(2) == OSERR(-22) && res(3) == OSERR(-21));
	CHECK("SFGetFile and SFPutFile zero the whole 74 bytes of the reply, the user cancelled, and write no more", out[96] == 0 && u16(96 + 72) == 0
		&& out[96 + 74] == 0xEE && out[176] == 0 && out[176 + 73] == 0 && out[176 + 74] == 0xEE);
	CHECK("MIDISignIn and MIDIAddPort fail with unimpErr: there is no MIDI Manager", res(6) == OSERR(-4) && res(7) == OSERR(-4));
	CHECK("MIDISignOut and MIDIRemovePort return nothing and leave r3 alone", res(8) == 0x61626364 && res(9) == 3);
	CHECK("SysEnvirons(2) fills the version 2 record: version, machine, system version from Gestalt, processor, FPU, Color QuickDraw, keyboard",
		res(10) == 0 && u16(300) == 2 && u16(302) == 0 && u16(304) == 0x0904 && u16(306) == 5 && out[308] == 1 && out[309] == 1 && u16(310) == 0x28
		&& u16(312) == 0 && u16(314) == 0);
	CHECK("SysEnvirons(1) the version 1 record, SysEnvirons(3) the version 2 record and envVersTooBig", res(11) == 0 && u16(332) == 1 && res(12) == OSERR(-5502)
		&& u16(364) == 2);
	CHECK("SysEnvirons(0) and (-1) are envBadVers, SysEnvirons(2, NIL) paramErr", res(13) == OSERR(-5501) && res(14) == OSERR(-5501) && res(15) == OSERR(-50));
}

/* PBControlAsync with a completion routine (ioCompletion, offset 12 of the parameter block): the routine, here NewPtrSysClear (a NewPtrClear of the block's address in Carbon), runs before
   the call returns, with the parameter block as its parameter and ioResult already set (Inside Macintosh: Devices, "Completion
   Routines"). One block holds the transition vector itself and one a static routine descriptor of it, the two forms of a
   ProcPtr that a PowerPC application passes. */
enum { PB_CMPL_VECTOR = 600, PB_CMPL_DESCRIPTOR = 680, CMPL_DESCRIPTOR = 760, CMPL_SLOT = FS_SLOTS_AT + 4 };

static void fill_async(uint8_t *data)
{
	uint8_t *d = data + FS_USER_AT + CMPL_DESCRIPTOR;

	classic_put16(data + FS_USER_AT + PB_CMPL_VECTOR + 24, (uint16_t)-5);
	classic_put16(data + FS_USER_AT + PB_CMPL_VECTOR + 16, 1);
	classic_put16(data + FS_USER_AT + PB_CMPL_DESCRIPTOR + 24, 3);
	classic_put16(data + FS_USER_AT + PB_CMPL_DESCRIPTOR + 16, 1);
	memset(d, 0, 32);
	classic_put16(d, 0xAAFE);      /* goMixedModeTrap */
	d[2] = 7;                      /* version */
	d[17] = 1;                     /* the routine record's ISA: PowerPC */
}

static void fix_async(uint32_t t)
{
	uint8_t *d = pefrun_host(t + FS_USER_AT);
	uint32_t vector = pefrun_be32(pefrun_host(t + CMPL_SLOT));  /* the second import's slot: NewPtrSysClear's transition vector */

	classic_put32(d + CMPL_DESCRIPTOR + 20, vector);
	classic_put32(d + PB_CMPL_VECTOR + 12, vector);
	classic_put32(d + PB_CMPL_DESCRIPTOR + 12, t + FS_USER_AT + CMPL_DESCRIPTOR);
}

static void scenario_pb_async(void)
{
	static const struct fs_call one[] = {
		{ "PBControlAsync", { PTR(PB_CMPL_VECTOR) } },                                          /* 0: an empty unit */
		{ "NewPtrSysClear", { IMM(8) } },                                                          /* 1: a call after it */
	};
	static const struct fs_call two[] = {
		{ "PBControlAsync", { PTR(PB_CMPL_DESCRIPTOR) } },                                      /* 0: a number that is no unit's */
		{ "NewPtrSysClear", { IMM(8) } },
	};

	if (ran_or_report("completion routine", RUN(one, fill_async, fix_async, -1))) {
		CHECK("PBControlAsync runs the completion routine once, before it returns, with the parameter block", res(0) == OSERR(-22)
			&& guest_routine_runs == 1 && guest_routine_arg == toc + FS_USER_AT + PB_CMPL_VECTOR && ncalls == 2
			&& called(0, "NewPtrClear") && calls[0].args[0] == toc + FS_USER_AT + PB_CMPL_VECTOR && calls[1].args[0] == 8);
		CHECK("ioResult of the block is set when the completion routine runs", guest_routine_io_result == -22
			&& u16(PB_CMPL_VECTOR + 16) == 0xFFEA);
	}
	if (ran_or_report("completion routine descriptor", RUN(two, fill_async, fix_async, -1)))
		CHECK("a completion routine given as a routine descriptor runs the same way", res(0) == OSERR(-21) && guest_routine_runs == 1
			&& guest_routine_arg == toc + FS_USER_AT + PB_CMPL_DESCRIPTOR && guest_routine_io_result == -21);
}

/* ---- Trap Manager ---- */

static void scenario_traps(void)
{
	static const struct fs_call c[] = {
		{ "GetToolTrapAddress", { IMM(0xA89F) } },                                              /* 0: _Unimplemented */
		{ "GetToolTrapAddress", { IMM(0xA9C8) } },                                              /* 1: SysBeep */
		{ "NGetTrapAddress", { IMM(0x44), IMM(1) } },                                           /* 2: a Toolbox trap that does not exist */
		{ "NGetTrapAddress", { IMM(0x50), IMM(0) } },                                           /* 3: an OS trap that does not exist */
		{ "NGetTrapAddress", { IMM(0x65), IMM(0) } },                                           /* 4: Gestalt, OS table */
		{ "GetOSTrapAddress", { IMM(0x65) } },                                                  /* 5: the same by the other name */
		{ "GetToolTrapAddress", { IMM(0x3F) } },                                                /* 6: GetDefFontSize */
		{ "NewRoutineDescriptor", { RES(6), IMM(0x31), IMM(0) } },                              /* 7: a 68K descriptor of the trap */
		{ "CallUniversalProc", { RES(7), IMM(0x31) } },                                         /* 8: runs the trap natively: 12 */
		{ "GetDefFontSize", { { 0 } } },                                                        /* 9: 12 */
		{ "NewRoutineDescriptor", { IMPORT("GetDefFontSize"), IMM(0x31), IMM(1) } },            /* 10: a PowerPC descriptor */
		{ "SetToolTrapAddress", { RES(10), IMM(0xA9C8) } },                                     /* 11: patches SysBeep */
		{ "GetToolTrapAddress", { IMM(0x1C8) } },                                               /* 12: the patch */
		{ "CallUniversalProc", { RES(12), IMM(0x31) } },                                        /* 13: runs the PowerPC routine: 12 */
		{ "SetOSTrapAddress", { IMM(0x1234), IMM(0x65) } },                                     /* 14 */
		{ "NGetTrapAddress", { IMM(0x65), IMM(0) } },                                           /* 15: 0x1234 */
		{ "NSetTrapAddress", { IMM(0x5678), IMM(0x65), IMM(0) } },                              /* 16 */
		{ "GetOSTrapAddress", { IMM(0x65) } },                                                  /* 17: 0x5678 */
		{ "GetToolTrapAddress", { IMM(0xA9C8) } },                                              /* 18 */
		{ "NGetTrapAddress", { IMM(0xA9C8), IMM(0) } },                                         /* 19: the OS table's slot 0xC8, untouched */
		{ "GetToolboxTrapAddress", { IMM(0xA89F) } },                                           /* 20: the Carbon-era name of GetToolTrapAddress */
	};

	if (!ran_or_report("trap manager", RUN(c, NULL, NULL, -1)))
		return;
	CHECK("_Unimplemented has an address", res(0) >= TRAP_BASE && res(0) < TRAP_BASE + CLASSIC_TB_STUB_BYTES);
	CHECK("an implemented trap's address is distinct and not _Unimplemented's", res(1) != res(0) && res(6) != res(0) && res(6) != res(1) && res(4) != res(0));
	CHECK("a Toolbox trap and an OS trap that do not exist answer _Unimplemented's address", res(2) == res(0) && res(3) == res(0));
	CHECK("GetOSTrapAddress is NGetTrapAddress with kind 0", res(5) == res(4));
	CHECK("NewRoutineDescriptor with the 68K instruction set of a trap's address makes a descriptor that is not the address", res(7) != 0 && res(7) != res(6));
	CHECK("CallUniversalProc of it runs the trap's routine natively: GetDefFontSize's 12 (a bridge routine)", res(8) == 12 && res(9) == 12);
	CHECK("SetToolTrapAddress with a PowerPC descriptor patches the table: GetToolTrapAddress answers it", res(10) != 0 && res(12) == res(10) && res(11) == res(10));
	CHECK("and a call through the table runs the PowerPC routine", res(13) == 12);
	CHECK("SetOSTrapAddress and NSetTrapAddress patch the OS table", res(15) == 0x1234 && res(17) == 0x5678);
	CHECK("the OS table's slot of the same number is not the Toolbox table's", res(19) == res(0) && res(18) == res(12));
	CHECK("GetToolboxTrapAddress is GetToolTrapAddress", res(20) == res(0));
}

/* CallUniversalProc of what is not a descriptor of ours, or of a trap that no routine here serves, is reported and ends the run */
static void scenario_trap_refusals(void)
{
	static const struct fs_call patch68k[] = {
		{ "SetToolTrapAddress", { PTR(0), IMM(0x1C8) } },
		{ "GetToolTrapAddress", { IMM(0x1C8) } },
		{ "CallUniversalProc", { RES(1), IMM(0x31) } },
	};
	static const struct fs_call wrap68k[] = {
		{ "NewRoutineDescriptor", { IMM(0x12345678), IMM(0x31), IMM(0) } },
	};
	static const struct fs_call unserved[] = {
		{ "GetToolTrapAddress", { IMM(0x1C8) } },
		{ "NewRoutineDescriptor", { RES(0), IMM(0x31), IMM(0) } },
		{ "CallUniversalProc", { RES(1), IMM(0x31) } },
	};

	CHECK("a trap patched with 68K code cannot be called: the run stops and says there is no 68K engine", !RUN(patch68k, NULL, NULL, -1)
		&& strstr(fault, "CallUniversalProc") != NULL && strstr(fault, "68K") != NULL);
	CHECK("a 68K descriptor of an address that is no trap's is refused when made", !RUN(wrap68k, NULL, NULL, -1)
		&& strstr(fault, "NewRoutineDescriptor") != NULL && strstr(fault, "68K") != NULL);
	CHECK("a trap that has no routine in the Toolbox images here is named in the refusal", !RUN(unserved, NULL, NULL, -1) && strstr(fault, "SysBeep") != NULL);
}

/* ---- Vertical Retrace Manager ---- */

static void fill_vbl(uint8_t *data)
{
	uint8_t *t1 = data + FS_USER_AT, *t2 = data + FS_USER_AT + 32;

	classic_put16(t1 + 4, 1);
	classic_put32(t1 + 6, 0x4242);
	classic_put16(t1 + 10, 2);
	classic_put16(t2 + 4, 2);  /* not a VBL task */
}

static void scenario_vbl(void)
{
	static const struct fs_call c[] = {
		{ "VInstall", { PTR(0) } },                                                             /* 0 */
		{ "VInstall", { PTR(32) } },                                                            /* 1: vTypErr */
		{ "VInstall", { IMM(0) } },                                                             /* 2: paramErr */
		{ "VRemove", { PTR(0) } },                                                              /* 3 */
		{ "VRemove", { PTR(0) } },                                                              /* 4: qErr */
		{ "SlotVInstall", { PTR(0), IMM(9) } },                                                 /* 5 */
		{ "SlotVInstall", { PTR(32), IMM(9) } },                                                /* 6: vTypErr */
		{ "SlotVRemove", { PTR(0), IMM(9) } },                                                  /* 7 */
		{ "SlotVRemove", { PTR(0), IMM(9) } },                                                  /* 8: qErr */
	};

	if (!ran_or_report("vertical retrace", RUN(c, fill_vbl, NULL, -1)))
		return;
	CHECK("VInstall of a VBL task is noErr, of another queue element vTypErr, of NIL paramErr", res(0) == 0 && res(1) == OSERR(-2) && res(2) == OSERR(-50));
	CHECK("VRemove takes it out, a second VRemove is qErr, and the 60 Hz timer ran from the first install to the removal", res(3) == 0 && res(4) == OSERR(-1)
		&& timer_state == 2 && classic_get32(lowmem + 0x162) == 0 && classic_get32(lowmem + 0x166) == 0);
	CHECK("SlotVInstall and SlotVRemove work on the same queue whatever the slot: a VBL task in, vTypErr for another element, out, then qErr",
		res(5) == 0 && res(6) == OSERR(-2) && res(7) == 0 && res(8) == OSERR(-1));
}

/* ---- Window Manager ---- */

static void scenario_windows(void)
{
	static const struct fs_call c[] = {
		{ "LMGetWindowList", { { 0 } } },                                                       /* 0 */
		{ "CalcVis", { RES(0) } },                                                              /* 1 */
		{ "CalcVisBehind", { RES(0), IMM(0) } },                                                /* 2 */
		{ "PaintOne", { RES(0), IMM(0x7770) } },                                                /* 3 */
		{ "PaintBehind", { RES(0), IMM(0) } },                                                  /* 4 */
		{ "GetWMgrPort", { PTR(0) } },                                                          /* 5 */
		{ "GetWMgrPort", { PTR(4) } },                                                          /* 6 */
	};
	unsigned i, set_vis = 0, inval = 0, gworlds = 0;

	if (!ran_or_report("window manager", RUN(c, NULL, NULL, -1)))
		return;
	for (i = 0; i < ncalls && i < 256; i++) {
		set_vis += strcmp(calls[i].name, "_HIWindowCalcVis") == 0 || strcmp(calls[i].name, "_HIWindowCalcVisBehind") == 0;
		inval += strcmp(calls[i].name, "_HIWindowPaintOne") == 0 || strcmp(calls[i].name, "_HIWindowPaintBehind") == 0;
		gworlds += strcmp(calls[i].name, "NewGWorld") == 0;
	}
	CHECK("LMGetWindowList is the front window, and WindowList in the window holds it", res(0) == 0x50000000u && classic_get32(lowmem + 0x9D6) == 0x50000000u);
	CHECK("CalcVis and CalcVisBehind are HIToolbox's low-level routines", set_vis == 2);
	CHECK("PaintOne and PaintBehind are HIToolbox's low-level routines", inval == 2);
	CHECK("GetWMgrPort makes the port once (a graphics world), stores it through the pointer and in WMgrPort", gworlds == 1 && u32(0) == 0x60000000u
		&& u32(4) == 0x60000000u && classic_get32(lowmem + 0x9DE) == 0x60000000u);
}

/* ---- the names an application can reach ---- */

static const char *const new_names[] = { "PBDeleteSync", "PBGetWDInfoSync", "PBControlSync", "OpenWD", "CloseWD", "GetVol", "SetVol", "GetFInfo",
	"SetFInfo", "FSOpen", "FSDelete", "LMGetCurDirStore", "LMGetSFSaveDisk", "SFGetFile", "SFPutFile", "NewPtrSysClear", "LockMemory",
	"UnlockMemory", "GetZone", "SetZone", "SystemZone", "OpenDriver", "CloseDriver", "VInstall", "VRemove", "SlotVInstall", "SlotVRemove", "PtrZone", "Rename", "SetFLock", "RstFLock", "NGetTrapAddress",
	"GetToolTrapAddress", "GetToolboxTrapAddress", "SetToolTrapAddress", "SysEnvirons", "LMGetROM85", "CalcVis", "CalcVisBehind", "PaintOne", "PaintBehind",
	"GetWMgrPort", "LMGetWindowList", "MIDISignIn", "MIDISignOut", "MIDIAddPort", "MIDIRemovePort",
	"create", "fsopen", "fsdelete", "fsrename", "getfinfo", "setfinfo", "setflock", "rstflock", "PrOpen", "PrClose", "PrError", "PrSetError", "PrStlDialog",
	"PrJobDialog", "PrOpenDoc", "PrCloseDoc", "PrOpenPage", "PrClosePage", "PrPicFile", "setwtitle", "getwtitle", "newwindow", "newcwindow",
	"getnamedresource" };
/* The classic routines that Carbon has but that were not bridged for classic applications (the earlier list) */
static const char *const earlier_names[] = { "ApplicationZone", "CallUniversalProc", "CheckItem", "CloseDeskAcc", "CountMItems", "Delay",
	"DisableItem", "DisposeMCInfo", "DisposeRoutineDescriptor", "EnableItem", "GetDefFontSize", "GetMCInfo", "GetScrap", "GetVRefNum", "GetWTitle",
	"InitCursor", "InitDialogs", "InitFonts", "InitGraf", "InitMenus", "InitWindows", "InvalRect", "LMGetApplLimit", "LMGetCurApName",
	"MaxApplZone", "MeasureText", "NewRoutineDescriptor", "OpenDeskAcc", "PBDTAddAPPLSync", "PBDTAddIconSync", "PBDTCloseDown", "PBDTFlushSync",
	"PutScrap", "SetGWorld", "SetMCInfo", "SetPort", "StandardGetFile", "StandardPutFile", "SystemClick", "SystemEdit", "SystemTask",
	"UpdateDialog", "ValidRect", "ZeroScrap" };

static int reach(const char *const *names, unsigned n, const char *extra)
{
	static struct fs_call c[FS_MAX_CALLS];
	unsigned i;

	memset(c, 0, sizeof c);
	for (i = 0; i < n; i++)
		c[i].name = names[i];
	if (extra != NULL)
		c[n++].name = extra;
	return run_script(c, n, NULL, NULL, 1, -1);
}

static void scenario_reach(void)
{
	CHECK("a PEF application that imports the 64 new classic-only routines from InterfaceLib has every import resolved", reach(new_names, 64, NULL));
	CHECK("so does one that imports the 44 routines of the earlier list (Carbon has them; the bridge serves them classic)", reach(earlier_names, 44, NULL));
	CHECK("and an import that no bridge routine has is a missing symbol (the check can fail)", !reach(new_names, 2, "NoSuchToolboxRoutine") && strstr(fault, "NoSuchToolboxRoutine") != NULL);
}

static void usage(void)
{
	fprintf(stderr, "usage: test_pef_classic_tb [--mutate=skip-lock|zone-swap|trap-same|skip-wd]\n");
	exit(2);
}

int main(int argc, char **argv)
{
	int i;

	setvbuf(stdout, NULL, _IOLBF, 0);
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--mutate=skip-lock") == 0)
			mutate_skip_lock = 1;
		else if (strcmp(argv[i], "--mutate=zone-swap") == 0)
			mutate_zone_swap = 1;
		else if (strcmp(argv[i], "--mutate=trap-same") == 0)
			mutate_trap_same = 1;
		else if (strcmp(argv[i], "--mutate=skip-wd") == 0)
			mutate_skip_wd = 1;
		else
			usage();
	}
	if (!pefrun_init()) {
		fprintf(stderr, "test_pef_classic_tb: cannot map guest memory or the backend's ABI version differs\n");
		return 2;
	}
	alarm(120);
	scenario_memory();
	scenario_files();
	scenario_c_names();
	scenario_file_flags();
	scenario_pb();
	scenario_video();
	scenario_misc();
	scenario_pb_async();
	scenario_traps();
	scenario_trap_refusals();
	scenario_vbl();
	scenario_windows();
	scenario_reach();
	printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
