/* SPDX-License-Identifier: GPL-3.0-only */
/* The records whose guest address the program gives to a call or gets from one: the video driver calls (Classic/classic_video.c itself, on a
   fake of QuickDraw's screen), the queue headers and the File Manager's tables of cfm_classic_absent.c and PPostEvent's queue element. All go
   through the bridge table, with guest memory at its own host addresses (base 0, where the system has low addresses) and in a window. */
#define _DEFAULT_SOURCE
#include <stdlib.h>

#include "cfm_bridge.h"
#include "cfm_host_posix.h"
#include "cfm_native.h"
#include "cfm_test.h"
#include "classic_glue.h"
#include "classic_be.h"
#include "classic_toolbox.h"
#include "classic_video.h"

enum {
	WINDOW_SIZE = 16 * 1024 * 1024, WINDOW_HINT = 0x00100000,
	/* the places in guest memory: the program's records, the host's, and what stands for the heap and the screen */
	PB = 0, REC = 0x100, SPECS = 0x200, TABLE = 0x400, OUT = 0x800, RECORDS = 0x900, FCBS = 0xA00, SCREEN = 0xB00, GAMMA = 0x1000,
	HEAP = GAMMA + CLASSIC_VIDEO_GAMMA_BLOCK, LONG_TABLE = 0x30000, MEMORY = 0x50000,
	TASKS = 0x42000, REF = -6, CONTROL_ERR = -17, STATUS_ERR = -18, POST_EVENT = 0x111,
};

static struct cfm_posix posix_state;
static struct cfm_host host;
static uint8_t *memory;
static uint32_t base;
static const char *mode;

#define CHECK_IN(name, cond) do { char s_[160]; snprintf(s_, sizeof s_, "%s: %s", mode, name); CHECK(s_, cond); } while (0)

static uint8_t *guest(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx;
	if (address < base || length > MEMORY || address - base > MEMORY - length)
		return NULL;
	return memory + (address - base);
}

static int guest_address(void *ctx, const void *p, uint32_t *address)
{
	(void)ctx;
	return cfm_posix_host_to_guest(&posix_state, p, address);
}

/* ---- the fakes: QuickDraw's screen, the Memory Manager, the File Manager's tables and PostEvent ---- */

struct color { int16_t value; uint16_t red, green, blue; };

static struct color palette[4];
static uint8_t ramp_first, ramp_last, *screen;
static int ramp_set, heap_blocks;
static int16_t depth;
static size_t heap_used;

static uint8_t fake_exists(int16_t ref) { return ref == REF; }

static int16_t fake_set_entries(int16_t ref, int16_t start, int16_t count, const struct color *table)
{
	(void)ref;
	memcpy(palette + start, table, ((size_t)count + 1) * sizeof *table);
	return 0;
}

static int16_t fake_get_entries(int16_t ref, int16_t start, int16_t count, struct color *table)
{
	(void)ref;
	memcpy(table, palette + start, ((size_t)count + 1) * sizeof *table);
	return 0;
}

static int16_t fake_get_mode(int16_t ref, int16_t *d, void **at)
{
	(void)ref;
	*d = depth;
	*at = screen;
	return 0;
}

static int16_t fake_set_mode(int16_t ref, int16_t d)
{
	(void)ref;
	depth = d;
	return 0;
}

static int16_t fake_set_gamma(int16_t ref, const uint8_t *ramp)
{
	(void)ref;
	ramp_set = ramp != NULL;
	ramp_first = ramp != NULL ? ramp[0] : 0;
	ramp_last = ramp != NULL ? ramp[255] : 0;
	return 0;
}

static void *fake_new_ptr(int32_t size)
{
	uint8_t *p = memory + HEAP + heap_used;

	heap_blocks++;
	heap_used += (size_t)size;
	return memset(p, 0, (size_t)size);
}

void (*classic_glue_import(const char *name))(void)
{
	static const struct { const char *name; void (*fn)(void); } fakes[] = {
		{ "_QDVideoDriverExists", (void (*)(void))fake_exists }, { "_QDVideoSetEntries", (void (*)(void))fake_set_entries },
		{ "_QDVideoGetEntries", (void (*)(void))fake_get_entries }, { "_QDVideoGetMode", (void (*)(void))fake_get_mode },
		{ "_QDVideoSetMode", (void (*)(void))fake_set_mode }, { "_QDVideoSetGamma", (void (*)(void))fake_set_gamma },
		{ "NewPtrClear", (void (*)(void))fake_new_ptr },
	};
	unsigned i;

	for (i = 0; i < sizeof fakes / sizeof fakes[0]; i++)
		if (strcmp(name, fakes[i].name) == 0)
			return fakes[i].fn;
	printf("no fake of %s\n", name);
	exit(2);
}

static uint8_t outside[16];  /* a table that is not in guest memory */
static void *fcb_table(void) { return memory + FCBS; }
static void *outside_table(void) { return outside; }

cfm_native_fn cfm_native_find_in_toolbox(void *ctx, const char *name)
{
	(void)ctx;
	return (cfm_native_fn)(strcmp(name, "_FSGetFCBTable") == 0 ? fcb_table : outside_table);
}

static int carbon(void *ctx, const char *name, uint32_t *address)
{
	(void)ctx;
	*address = POST_EVENT;
	return strcmp(name, "PostEvent") == 0;
}

static uint32_t invoke(void *ctx, uint32_t code, const uint32_t args[CFM_INVOKE_ARGS])
{
	(void)ctx; (void)args;
	return code == POST_EVENT ? 0 : 1;
}

static uint32_t records(void *ctx)
{
	(void)ctx;
	return base + RECORDS;
}

/* ---- the calls ---- */

static int refused, windowed, no_records, no_guest_address;
static uint32_t rec_at = REC;

static uint32_t call(const char *name, uint32_t a0, uint32_t a1, uint32_t a2)
{
	const struct cfm_toolbox_source tb = { .carbon = carbon, .records = windowed && !no_records ? records : NULL };
	const struct cfm_bridge_env env = { .guest = guest, .guest_address = windowed && !no_guest_address ? guest_address : NULL, .call = invoke, .tb = &tb,
		.classic = classic_tb_process(), .host = &host };
	const struct cfm_bridge_routine *r = cfm_bridge_find("InterfaceLib", name);
	uint32_t args[CFM_BRIDGE_ARGS] = { a0, a1, a2 }, result = a0;

	refused = r == NULL || r->fn(&env, args, &result) != NULL;
	return result;
}

/* A control or status call of the screen's driver, whose csParam names the record at rec_at; the result of the call */
static int video(int is_status, int16_t code)
{
	memset(memory + PB, 0, 50);
	classic_put16(memory + PB + 24, (uint16_t)REF);
	classic_put16(memory + PB + 26, (uint16_t)code);
	classic_put32(memory + PB + 28, base + rec_at);
	return (int16_t)call(is_status ? "PBStatusSync" : "PBControlSync", base + PB, 0, 0);
}

static void entries(void)
{
	memset(memory + REC, 0, 0x300);
	classic_put32(memory + REC, base + SPECS);
	classic_put16(memory + REC + 4, 1);
	classic_put16(memory + REC + 6, 1);  /* two entries */
	classic_put16(memory + SPECS + 2, 0x1234);
	classic_put16(memory + SPECS + 8 + 6, 0x5678);
	CHECK_IN("cscSetEntries reads the record and its array", video(0, 3) == 0 && palette[1].red == 0x1234 && palette[2].blue == 0x5678);
	memset(memory + SPECS, 0, 16);
	CHECK_IN("cscGetEntries fills the array", video(1, 3) == 0 && classic_get16(memory + SPECS + 2) == 0x1234 && classic_get16(memory + SPECS + 14) == 0x5678);
	if (windowed) {
		classic_put32(memory + REC, base + MEMORY - 8);
		CHECK_IN("an array that leaves guest memory is an error", video(0, 3) == CONTROL_ERR && video(1, 3) == STATUS_ERR);
		rec_at = MEMORY - 4;
		CHECK_IN("a record that leaves guest memory is an error", video(0, 3) == CONTROL_ERR && video(1, 3) == STATUS_ERR && video(1, 5) == STATUS_ERR);
		CHECK_IN("and changes nothing", palette[1].red == 0x1234 && palette[2].blue == 0x5678);
		rec_at = REC;
	}
}

/* A table of one channel and two 8-bit values at TABLE, set through the record */
static int set_gamma(uint8_t first, uint8_t last)
{
	memset(memory + TABLE, 0, 14);
	classic_put16(memory + TABLE + 6, 1);
	classic_put16(memory + TABLE + 8, 2);
	classic_put16(memory + TABLE + 10, 8);
	memory[TABLE + 12] = first;
	memory[TABLE + 13] = last;
	classic_put32(memory + REC, base + TABLE);
	return video(0, 4);
}

/* The table whose address cscGetGamma gives, through that address, or NULL */
static const uint8_t *get_gamma(void)
{
	classic_put32(memory + REC, 0);
	return video(1, 8) == 0 ? guest(NULL, classic_get32(memory + REC), 12 + 256) : NULL;
}

/* What a program does that dims the screen and restores it: the address that cscGetGamma gave is set again after another table */
static void restore_gamma(void)
{
	const uint8_t *t;
	uint32_t saved;

	set_gamma(10, 200);
	get_gamma();
	saved = classic_get32(memory + REC);
	CHECK_IN("a dark table replaces the program's", set_gamma(1, 2) == 0 && ramp_last == 2 && (t = get_gamma()) != NULL && t[13] == 2);
	classic_put32(memory + REC, saved);
	CHECK_IN("the address that was saved sets the old table again", video(0, 4) == 0 && ramp_first == 10 && ramp_last == 200);
	CHECK_IN("which cscGetGamma gives then", (t = get_gamma()) != NULL && t[12] == 10 && t[13] == 200);
	saved = classic_get32(memory + REC);
	set_gamma(1, 2);
	get_gamma();
	CHECK_IN("the current table can be set again", video(0, 4) == 0 && ramp_last == 2);
	classic_put32(memory + REC, saved);
	CHECK_IN("which does not cost the older one", video(0, 4) == 0 && ramp_first == 10 && ramp_last == 200);
	get_gamma();
	saved = classic_get32(memory + REC);
	classic_put32(memory + REC, 0);
	video(0, 4);
	get_gamma();
	classic_put32(memory + REC, saved);
	CHECK_IN("and it survives the linear table as well", video(0, 4) == 0 && ramp_first == 10 && ramp_last == 200);
}

/* Tables that are refused or not kept: the screen's gamma and the driver's table */
static void odd_gamma(void)
{
	const uint8_t *t;

	set_gamma(10, 200);
	memcpy(memory + LONG_TABLE, memory + TABLE, 12);
	classic_put16(memory + LONG_TABLE + 4, 0xFFFF);  /* a formula, which makes the table longer than the driver keeps */
	memory[LONG_TABLE + 12 + 0xFFFF] = 3;
	memory[LONG_TABLE + 13 + 0xFFFF] = 4;
	classic_put32(memory + REC, base + LONG_TABLE);
	CHECK_IN("a table over the limit is shown but not kept", video(0, 4) == 0 && ramp_last == 4 && (t = get_gamma()) != NULL && t[13] == 200);
	if (!windowed)
		return;
	set_gamma(10, 200);
	memcpy(memory + MEMORY - 13, memory + TABLE, 13);
	classic_put32(memory + REC, base + MEMORY - 13);
	CHECK_IN("a table that leaves guest memory is an error", video(0, 4) == CONTROL_ERR);
	classic_put32(memory + REC, base + MEMORY - 8);
	CHECK_IN("and so is one whose header does", video(0, 4) == CONTROL_ERR);
	CHECK_IN("which leaves the gamma as it was", ramp_last == 200 && (t = get_gamma()) != NULL && t[12] == 10 && t[13] == 200);
}

static void gamma_tables(void)
{
	const uint8_t *t = get_gamma();

	CHECK_IN("cscGetGamma gives the linear table at first", t != NULL && classic_get16(t + 8) == 256 && t[12] == 0 && t[12 + 255] == 255);
	CHECK_IN("cscSetGamma reads the record and its table", set_gamma(10, 200) == 0 && ramp_set && ramp_first == 10 && ramp_last == 200);
	t = get_gamma();
	CHECK_IN("and cscGetGamma gives that table then", t != NULL && t != memory + TABLE && classic_get16(t + 8) == 2 && t[12] == 10 && t[13] == 200);
	CHECK_IN("which can be set again", video(0, 4) == 0 && ramp_first == 10 && ramp_last == 200 && (t = get_gamma()) != NULL && t[13] == 200);
	classic_put32(memory + REC, 0);
	CHECK_IN("no table goes back to the linear one", video(0, 4) == 0 && !ramp_set && (t = get_gamma()) != NULL && classic_get16(t + 4) == 0
		&& classic_get16(t + 8) == 256 && t[12 + 200] == 200);
	restore_gamma();
	odd_gamma();
	CHECK_IN("the tables are in the program's heap at base 0 only", windowed ? heap_blocks == 0 : heap_blocks > 0);
}

static void modes(void)
{
	static const int16_t others[] = { 2, 4, 9, 10 };  /* cscGetMode, cscGetPageCnt, cscGetDefaultMode and cscGetCurMode */
	unsigned i;

	classic_put16(memory + REC, 131);
	CHECK_IN("cscSwitchMode reads the record", video(0, 10) == 0 && depth == 8);
	memset(memory + REC, 0xEE, 12);
	CHECK_IN("cscGetPageBase gives the address of the screen", video(1, 5) == 0 && classic_get16(memory + REC) == 131
		&& classic_get32(memory + REC + 8) == base + SCREEN);
	CHECK_IN("cscGetPageCnt gives one page", video(1, 4) == 0 && classic_get16(memory + REC + 6) == 1
		&& classic_get32(memory + REC + 8) == base + SCREEN);
	memset(memory + REC, 0xEE, 2);
	CHECK_IN("cscGetInterrupt fills the flag", video(1, 7) == 0 && memory[REC] == 0 && memory[REC + 1] == 0);
	if (windowed) {
		screen = outside;
		CHECK_IN("a screen outside guest memory has no address to give", video(1, 5) == STATUS_ERR);
		for (i = 0; i < 4; i++) {
			memset(memory + REC, 0xEE, 12);
			CHECK_IN("but its mode, with a base of 0", video(1, others[i]) == 0 && classic_get16(memory + REC) == 131
				&& classic_get32(memory + REC + 2) == 1 && classic_get32(memory + REC + 8) == 0);
		}
		screen = memory + SCREEN;
	}
}

static void system_records(void)
{
	static const char *const queues[] = { "LMGetEventQueue", "CRMGetHeader", "GetVBLQHdr", "GetFSQHdr" };
	static const uint8_t zeros[22];
	uint32_t at[5];
	unsigned i, j, apart = 1;

	memset(memory + RECORDS, 0xEE, CFM_TB_RECORDS_SIZE);
	call("PPostEvent", 1, 2, base + OUT);
	at[4] = classic_get32(memory + OUT);
	if (!windowed) {  /* the static records, which this program is linked low for */
		CHECK_IN("PPostEvent gives its static element", !refused && at[4] != 0 && memcmp((void *)(uintptr_t)at[4], zeros, 22) == 0);
		for (i = 0; i < 4; i++) {
			at[i] = call(queues[i], 0, 0, 0);
			CHECK_IN(queues[i], !refused && at[i] != 0 && memcmp((void *)(uintptr_t)at[i], zeros, 10) == 0);
		}
		return;
	}
	CHECK_IN("PPostEvent's element is in guest memory, cleared", !refused && guest(NULL, at[4], 22) != NULL
		&& memcmp(guest(NULL, at[4], 22), zeros, 22) == 0);
	for (i = 0; i < 4; i++) {
		const uint8_t *p;

		at[i] = call(queues[i], 0, 0, 0);
		p = guest(NULL, at[i], 10);
		CHECK_IN(queues[i], !refused && p != NULL && memcmp(p, zeros, 10) == 0);
	}
	for (i = 0; i < 5; i++)
		for (j = 0; j < i; j++)
			apart &= at[i] >= at[j] + 10 || at[j] >= at[i] + 22;
	CHECK_IN("the records do not overlap", apart);
	no_records = 1;
	call(queues[0], 0, 0, 0);
	CHECK_IN("without a block of the host's a queue is refused", refused);
	classic_put32(memory + OUT, 0xEEEEEEEEu);
	call("PPostEvent", 1, 2, base + OUT);
	CHECK_IN("and so is PPostEvent", refused && classic_get32(memory + OUT) == 0xEEEEEEEEu);
	no_records = 0;
}

/* The bytes at a guest address of the queue's records: in guest memory in a window, as they are at base 0 */
static const uint8_t *view(uint32_t address, uint32_t length)
{
	return windowed ? guest(NULL, address, length) : (const uint8_t *)(uintptr_t)address;
}

/* The elements of the queue that GetVBLQHdr gives, as a program walks them (qHead, then qLink), as a list of guest addresses; -1 if a link is
   not readable */
static int walk(uint32_t header, uint32_t *list, int max)
{
	const uint8_t *h = view(header, 10), *e;
	uint32_t at;
	int n = 0;

	if (h == NULL)
		return -1;
	for (at = classic_get32(h + 2); at != 0 && n < max; n++) {
		list[n] = at;
		if ((e = view(at, 14)) == NULL)
			return -1;
		at = classic_get32(e);
	}
	return n;
}

/* A program that installs a task, asks for the queue and walks it finds its own tasks, in a window too, whether the task went in before the
   first GetVBLQHdr or after it */
static void vbl_queue(void)
{
	uint32_t first = base + TASKS, second = base + TASKS + 16, header, list[4];
	const uint8_t *tail;

	if (windowed) {
		classic_tb_init(classic_tb_process());
		no_records = 1;
		call("GetVBLQHdr", 0, 0, 0);
		CHECK_IN("GetVBLQHdr without a block of the host's is refused in a window", refused);
		no_records = 0;
		classic_tb_init(classic_tb_process());
		no_guest_address = 1;
		header = call("GetVBLQHdr", 0, 0, 0);
		CHECK_IN("with the block and no guest_address the header is in the block", !refused && header == base + RECORDS + CFM_TB_VBL_QUEUE);
		no_guest_address = 0;
	}
	classic_tb_init(classic_tb_process());
	memset(memory + TASKS, 0, 32);
	classic_put16(memory + TASKS + 4, 1);
	classic_put16(memory + TASKS + 16 + 4, 1);
	call("VInstall", first, 0, 0);
	CHECK_IN("VInstall takes a task", !refused);
	header = call("GetVBLQHdr", 0, 0, 0);
	CHECK_IN("GetVBLQHdr gives a header in guest memory", !refused && view(header, 10) != NULL);
	CHECK_IN("whose queue holds the task installed before", walk(header, list, 4) == 1 && list[0] == first
		&& classic_get32(view(header, 10) + 6) == first);
	CHECK_IN("and is the same header again", call("GetVBLQHdr", 0, 0, 0) == header);
	call("VInstall", second, 0, 0);
	CHECK_IN("a second task follows the first", walk(header, list, 4) == 2 && list[0] == first && list[1] == second
		&& classic_get32(view(header, 10) + 6) == second);
	call("VRemove", first, 0, 0);
	CHECK_IN("VRemove takes the first out", walk(header, list, 4) == 1 && list[0] == second);
	call("VRemove", second, 0, 0);
	tail = view(header, 10);
	CHECK_IN("and the last one leaves it empty", walk(header, list, 4) == 0 && tail != NULL && classic_get32(tail + 6) == 0);
	classic_tb_init(classic_tb_process());  /* the header that was in the window is not there any more */
}

/* One run of all checks: at base 0 with guest memory at low, or in a window (low is 0). 0 if there is no such memory */
static int run(uintptr_t low)
{
	static struct classic_video_memory video_memory;

	windowed = low == 0;
	mode = windowed ? "window" : "base 0";
	if (windowed ? !cfm_posix_init_window(&posix_state, WINDOW_SIZE, WINDOW_HINT, NULL, &host)
		: (cfm_posix_init(&posix_state, low, NULL, &host), 0))
		return 0;
	if (!host.map(host.ctx, MEMORY, &memory, &base))
		return 0;
	screen = memory + SCREEN;
	heap_blocks = 0;
	heap_used = 0;
	video_memory = (struct classic_video_memory){ .guest = guest, .guest_address = guest_address, .gamma = memory + GAMMA };
	classic_video_bind(windowed ? &video_memory : NULL);
	entries();
	gamma_tables();
	modes();
	system_records();
	vbl_queue();
	CHECK_IN("LMGetFCBSPtr gives the address of the table", call("LMGetFCBSPtr", 0, 0, 0) == base + FCBS);
	CHECK_IN("a table outside a window is NIL", call("GetVCBQHdr", 0, 0, 0) == (windowed ? 0 : (uint32_t)(uintptr_t)outside)
		&& call("GetDrvQHdr", 0, 0, 0) == (windowed ? 0 : (uint32_t)(uintptr_t)outside));
	classic_video_bind(NULL);
	host.unmap(host.ctx, memory, MEMORY);
	cfm_posix_destroy_window(&posix_state);
	return 1;
}

int main(void)
{
	static const uintptr_t lows[] = { 0x50000000u, 0x70000000u, 0x30000000u, 0x20000000u };
	unsigned i, ran = 0;

	for (i = 0; !ran && i < sizeof lows / sizeof lows[0]; i++)
		ran = (unsigned)run(lows[i]);
	/* a program that is itself below 4 GiB (-no-pie) shows that the machine has low addresses */
	if (!ran && (uintptr_t)&posix_state <= UINT32_MAX)
		CHECK("base 0: guest memory at one of the low addresses", 0);
	if (!run(0))
		CHECK("window: guest memory", 0);
	printf("%s: %d checks, %d failures\n", ran ? "at base 0 and in a window"
		: "in a window only, as this machine gives a program no low addresses", checks, failures);
	return failures != 0;
}
