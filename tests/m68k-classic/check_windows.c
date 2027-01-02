/* SPDX-License-Identifier: GPL-3.0-only */
/* Windows in the application's own storage (classic_windows.c, and the alias table of classic_glue.c) over mocks of Darling's Window
   Manager: NewWindow and GetNewWindow with a wStorage return it and copy the window record to it, a pointer the 68k passes that equals a
   storage is Darling's window, the calls that give a window back give the storage (Macintosh Toolbox Essentials, "The Window
   Manager"). Guest memory is at host addresses below 4 GiB, as in the ppc guest, or in a window. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <sched.h>
#include <string.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../ppc-cfm/cfm_low_probe.h"
#include "classic_be.h"
#include "classic_glue.h"
#include "classic_grafport.h"
#include "classic_idle_trace.h"
#include "classic_internal.h"
#include "classic_mem.h"
#include "classic_zone.h"
#include "classic_test.h"
#include "classic_windows.h"

enum { LOW_AT = 0x30000000, RECORD = 156, KIND = 108, HILITED = 111, DEF_PROC = 126, NEXT = 144, REF_CON = 152, EVENT = 16, UPDATE_EVT = 6, ACTIVATE_EVT = 8, MOUSE_DOWN_EVT = 1 };

static uint8_t *low;
static size_t low_used;
static struct classic_glue_env env;
static uint32_t g(const void *p) { return cg_guest(&env, p); }

static struct {
	void *new_storage, *get_storage, *disposed, *storage_at_dispose;
	int16_t get_id;
	unsigned new_calls, disposed_calls, kind_calls, ref_con_calls, color;
	void *kind_window, *ref_con_window;
	int16_t kind;
	int32_t ref_con;
} seen;
static void *next_window;          /* what the mock NewWindow and GetNewWindow answer */
static void *front;                /* what the mock FrontWindow answers */
static void *find_slot_window;     /* what the mock FindWindow leaves in the slot */
static uint8_t next_event[EVENT];  /* what the mock event calls give, when they give one */
static uint8_t event_got;

/* The table's allocations, which --wrap=realloc routes here (CMakeLists.txt): the test makes the next one fail. Mach-O's linker has no --wrap:
   there the test defines the functions themselves, which the calls of the code linked with it go to, and the system's are the next ones. */
#ifdef __APPLE__
#define __wrap_realloc realloc
#define __wrap_gettimeofday gettimeofday
#define __wrap_clock_gettime clock_gettime
#define __wrap_pthread_mutex_lock pthread_mutex_lock
#define __wrap_pthread_mutex_unlock pthread_mutex_unlock
#define NEXT(name, ...) (((__typeof__(&name))dlsym(RTLD_NEXT, #name))(__VA_ARGS__))
#define __real_realloc(p, size) NEXT(realloc, p, size)
#define __real_gettimeofday(tv, tz) NEXT(gettimeofday, tv, tz)
#define __real_clock_gettime(clock, ts) NEXT(clock_gettime, clock, ts)
#define __real_pthread_mutex_lock(m) NEXT(pthread_mutex_lock, m)
#define __real_pthread_mutex_unlock(m) NEXT(pthread_mutex_unlock, m)
#else
void *__real_realloc(void *p, size_t size);
int __real_gettimeofday(struct timeval *tv, void *tz);
int __real_clock_gettime(clockid_t clock, struct timespec *ts);
int __real_pthread_mutex_lock(pthread_mutex_t *m);
int __real_pthread_mutex_unlock(pthread_mutex_t *m);
#endif
static int fail_realloc;

/* The desk accessories' side of FindWindow: a window of an accessory has the host's address here, not the guest address that the slot holds */
static int desk_on;
static void *desk_seen;
int classic_desk_window(void *window, int16_t *ref_num)
{
	(void)ref_num;
	desk_seen = window;
	return desk_on && window == find_slot_window;
}

static int fake_clock;
static uint64_t fake_time_us, fake_asleep_us;  /* the thread's CPU time is the clock less what it spent waiting */
enum { CPU_CLOCK_WORKS, CPU_CLOCK_FAILS, CPU_CLOCK_STUCK };
static int cpu_clock;

int __wrap_clock_gettime(clockid_t clock, struct timespec *ts)
{
	uint64_t us = clock == CLOCK_THREAD_CPUTIME_ID ? fake_time_us - fake_asleep_us : fake_time_us;

	if (!fake_clock || (clock != CLOCK_MONOTONIC && clock != CLOCK_THREAD_CPUTIME_ID))
		return __real_clock_gettime(clock, ts);
	if (clock == CLOCK_THREAD_CPUTIME_ID && cpu_clock == CPU_CLOCK_FAILS)
		return -1;
	if (clock == CLOCK_THREAD_CPUTIME_ID && cpu_clock == CPU_CLOCK_STUCK)
		us = 1000000000;
	ts->tv_sec = (time_t)(us / 1000000u);
	ts->tv_nsec = (long)(us % 1000000u) * 1000;
	return 0;
}

int __wrap_gettimeofday(struct timeval *tv, void *tz)
{
	if (!fake_clock)
		return __real_gettimeofday(tv, tz);
	if (tv) {
		tv->tv_sec = (time_t)(fake_time_us / 1000000u);
		tv->tv_usec = (suseconds_t)(fake_time_us % 1000000u);
	}
	return 0;
}

/* The table's lock, which --wrap=pthread_mutex_lock and --wrap=pthread_mutex_unlock route here: how deep the calling thread is in locks */
static _Thread_local unsigned lock_depth, lock_calls;
static unsigned realloc_unlocked;

int __wrap_pthread_mutex_lock(pthread_mutex_t *m)
{
	lock_depth++;
	lock_calls++;
	return __real_pthread_mutex_lock(m);
}

int __wrap_pthread_mutex_unlock(pthread_mutex_t *m)
{
	lock_depth--;
	return __real_pthread_mutex_unlock(m);
}

void *__wrap_realloc(void *p, size_t size)
{
	if (lock_depth == 0)
		realloc_unlocked++;
	return fail_realloc ? NULL : __real_realloc(p, size);
}

static uint8_t *carve(size_t size)
{
	uint8_t *p = low + low_used;

	low_used += (size + 15) & ~(size_t)15;
	return p;
}

/* The classic Memory Manager's handles, which the default auxiliary window record is made of: a master pointer and a block below 4 GiB */
static unsigned handles_made;

void *classic_NewHandleClear(int32_t size)
{
	uint8_t **h = (uint8_t **)carve(sizeof(uint8_t *));

	*h = carve((size_t)size);
	handles_made++;
	return h;
}

void classic_DisposeHandle(void *h)
{
	(void)h;
}

/* a window of Darling's: a record that the pattern of its id fills */
static uint8_t *make_window(uint8_t id)
{
	uint8_t *w = carve(RECORD + 32);
	size_t i;

	for (i = 0; i < RECORD + 32; i++)
		w[i] = (uint8_t)(i * 7 + id);
	return w;
}

/* The window definition function of the application: classic_windows_bind gives the resolver to _HISetClassicWindowDefinitions, and the mock
   creators send wNew through the thunk it resolves, as Darling's newClassicWindow does before the window is returned. */
typedef uint8_t (*resolver_fn)(int16_t proc_id, void **proc, uint32_t *cls, uint32_t *attributes);
typedef int32_t (*wdef_fn)(int16_t var_code, void *window, int16_t message, int32_t param);
static resolver_fn resolver;
static wdef_fn wdef_proc;
static uint32_t wdef_arg;
static unsigned wdef_calls;

static void send_wnew(void *window)
{
	if (wdef_proc)
		wdef_proc(0, window, 3 /* wNew */, 0);
}

static void *mock_NewWindow(void *storage, void *bounds, void *title, uint8_t visible, int16_t proc, void *behind, uint8_t go_away, int32_t ref_con)
{
	(void)bounds; (void)title; (void)visible; (void)proc; (void)behind; (void)go_away; (void)ref_con;
	seen.new_storage = storage;
	seen.new_calls++;
	send_wnew(next_window);
	return next_window;
}

static void *mock_GetNewWindow(int16_t id, void *storage, void *behind)
{
	(void)behind;
	seen.get_id = id;
	seen.get_storage = storage;
	send_wnew(next_window);
	return next_window;
}

static void *mock_NewCWindow(void *storage, void *bounds, void *title, uint8_t visible, int16_t proc, void *behind, uint8_t go_away, int32_t ref_con)
{
	seen.color = 1;
	return mock_NewWindow(storage, bounds, title, visible, proc, behind, go_away, ref_con);
}

static void *mock_GetNewCWindow(int16_t id, void *storage, void *behind)
{
	seen.color = 1;
	return mock_GetNewWindow(id, storage, behind);
}

/* The Dialog Manager: the dialog is next_window */
static void *dialog_storage, *dialog_items, *dialog_closed, *dialog_disposed;

static void *mock_NewDialog(void *storage, void *bounds, void *title, uint8_t visible, int16_t proc, void *behind, uint8_t go_away, int32_t ref_con,
	void *items)
{
	(void)bounds; (void)title; (void)visible; (void)proc; (void)behind; (void)go_away; (void)ref_con;
	dialog_storage = storage;
	dialog_items = items;
	send_wnew(next_window);
	return next_window;
}

static void *mock_GetNewDialog(int16_t id, void *storage, void *behind)
{
	(void)id; (void)behind;
	dialog_storage = storage;
	return next_window;
}

static void mock_CloseDialog(void *dialog) { dialog_closed = dialog; }
static void mock_DisposeDialog(void *dialog) { dialog_disposed = dialog; }

/* The clipping region of a port that has none is given to it as a region */
static uint8_t clip_region[4];
static unsigned clip_disposed;
static void *mock_NewRgn(void) { return clip_region; }
static void *mock_GetPortClipRegion(void *port, void *rgn) { (void)port; return rgn; }
static void mock_SetPortClipRegion(void *port, void *rgn) { classic_put32((uint8_t *)port + 28, g(rgn)); }
static void mock_DisposeRgn(void *rgn) { clip_disposed += rgn == clip_region; }

static void mock_SetClassicWindowDefinitions(void *r) { resolver = (resolver_fn)r; }
/* a 'WIND' resource is a record whose definition ID is wind_proc, any other resource is code at 1 MB */
static uint8_t *wind_record;
static uint32_t wdef_handle;  /* the handle of the last 'WDEF' asked for */
static void *mock_GetResource(uint32_t type, int16_t id)
{
	static uint8_t *master, *wind_master;

	(void)id;
	if (!master) {
		master = carve(4);
		wind_master = carve(4);
	}
	if (type == 0x57494E44 && wind_record) {
		classic_put32(wind_master, g(wind_record));
		return wind_master;
	}
	classic_put32(master, 0x00100000u);
	if (type == 0x57444546)
		wdef_handle = g(master);
	return master;
}
static void mock_HLock(void *h) { (void)h; }
static void mock_HNoPurge(void *h) { (void)h; }
/* the program of this test has no zone of its own: resource handles are Darling's */
static struct classic_mem fake_heap;
static int fake_zone;  /* 1: the program has a zone (only the helper that picks the resource path looks at it) */
struct classic_mem *classic_mem_peek(void)
{
	fake_heap.zone = fake_zone ? &fake_heap.zone_store : NULL;
	return fake_zone ? &fake_heap : NULL;
}
uint32_t classic_zone_deref(const struct classic_zone *z, uint32_t h) { (void)z; (void)h; return 0; }
int32_t classic_zone_ptr_size(struct classic_zone *z, uint32_t p) { (void)z; (void)p; return -1; }

static const char *mock_call68k(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs, unsigned nbufs,
	uint32_t *result)
{
	(void)ctx; (void)proc; (void)proc_info; (void)bufs; (void)nbufs;
	wdef_arg = args[1];
	wdef_calls++;
	*result = 0;
	return NULL;
}

static void mock_DisposeWindow(void *window)
{
	seen.disposed = window;
	seen.storage_at_dispose = classic_alias_storage(window);  /* what a window definition function would call the window during wDispose */
	seen.disposed_calls++;
}

static void mock_SetWindowKind(void *window, int16_t kind)
{
	seen.kind_window = window;
	seen.kind = kind;
	seen.kind_calls++;
}

static void mock_SetWRefCon(void *window, int32_t ref_con)
{
	seen.ref_con_window = window;
	seen.ref_con = ref_con;
	seen.ref_con_calls++;
}

/* Carbon has no CloseWindow: a name the Toolbox images do not have gives a routine that does nothing, after saying so (cfm_native_m68k.c) */
/* The window list observer that classic_windows_bind gives to HIToolbox */
static void *list_observer;
static void mock_SetWindowListObserver(void *observer) { list_observer = observer; }

static unsigned unresolved;
static void unresolved_import(void) { unresolved++; }

/* Classic screen state (HIToolbox ClassicScreen.c) and event-wait counters driven by test_idle_wait */
static uint8_t mock_screen_on, mock_screen_check, mock_screen_repaint, mock_qd_flush;
static unsigned gne_calls, wne_calls;
static int16_t last_wne_mask;
static int32_t last_wne_sleep;
static void *last_wne_rgn;
static uint64_t wne_advance_us;

static uint8_t mock__HIClassicScreenOn(void) { return mock_screen_on; }
static uint8_t mock__HIClassicScreenCheck(void) { return mock_screen_check; }
static uint8_t mock__HIClassicScreenRepaintChanged(void) { return mock_screen_repaint; }
static void mock__HIClassicScreenAcceptBlock(void) { }
static uint8_t mock__QDFlushChangedPorts(void) { return mock_qd_flush; }
static uint8_t mock_compose;
static unsigned compose_calls;
static uint8_t mock__QDWindowPortsComposeOnScreen(void) { compose_calls++; return mock_compose; }

/* the main display's memory: 3 rows of 10 bytes, or 4; its generation; CoreGraphics' count of its writes, 0 when it cannot count */
static uint8_t mock_pixels[40];
static uint8_t *mock_base = mock_pixels;
static size_t mock_row_bytes = 10, mock_height = 3;
static uint32_t mock_generation = 1, mock_generation_step, generation_moved;  /* a step: the display changes during a look */
static uint64_t mock_writes;
static unsigned pixel_looks;
static uint32_t mock_CGMainDisplayID(void) { generation_moved = 0; return 1; }
static void *mock_CGDisplayBaseAddress(uint32_t display) { (void)display; generation_moved = mock_generation_step; return mock_base; }
static size_t mock_CGDisplayBytesPerRow(uint32_t display) { (void)display; return mock_row_bytes; }
static size_t mock_CGDisplayPixelsHigh(uint32_t display) { (void)display; return mock_height; }
static uint32_t mock__CGSDisplayFramebufferGeneration(void) { return mock_generation + generation_moved; }
static uint64_t mock__CGSDisplayFramebufferWrites(uint32_t display) { (void)display; pixel_looks++; return mock_writes; }

/* HIToolbox's wait for a time in seconds, which an event due within it ends; mock_wait_still leaves the clock as it is */
static unsigned until_calls;
static uint64_t until_us, event_at;
static int16_t until_mask;
static int mock_wait_still;
static uint8_t give_event(int16_t mask, void *event);
static uint8_t mock__HIWaitNextEventFor(int16_t mask, void *event, double seconds)
{
	uint64_t us = (uint64_t)(seconds * 1e6 + 0.5);

	until_calls++;
	until_mask = mask;
	if (event_at && event_at <= fake_time_us + us) {
		us = event_at - fake_time_us;
		event_at = 0;
		event_got = 1;
	}
	if (!mock_wait_still) {
		fake_time_us += us;
		fake_asleep_us += us;
		until_us += us;
	}
	return give_event(mask, event);
}
static void mock_Microseconds(uint64_t *microseconds) { *microseconds = fake_time_us; }

/* classic_events.c's state calls: what they answer, and how often they were read; a press that arrives during the next wait */
static uint8_t input[16], press_in_wait;
static unsigned reads, new_waits;
static int old_hitoolbox_for_state;  /* one without _HIWaitForNewEvent */
uint8_t ClassicButton(void) { reads++; return input[0]; }
uint8_t ClassicStillDown(void) { reads++; return input[0]; }
uint8_t ClassicWaitMouseUp(void) { reads++; return input[0]; }
void ClassicGetMouse(void *where) { reads++; if (where) memcpy(where, input, 4); }
void ClassicGetKeys(void *keys) { reads++; if (keys) memcpy(keys, input, 16); }

/* the calls that look for an event: looks counted, and an event that comes during the next wait */
static unsigned looked, desk_calls;
static int event_in_wait, desk_takes;
static uint8_t give_event(int16_t mask, void *event);
static uint8_t mock_EventAvail(int16_t mask, void *event) { looked++; return give_event(mask, event); }
uint8_t ClassicGetOSEvent(int16_t mask, void *event) { looked++; return give_event(mask, event); }
uint8_t ClassicOSEventAvail(int16_t mask, void *event) { looked++; return give_event(mask, event); }
uint8_t classic_desk_event(void *event) { (void)event; desk_calls++; return (uint8_t)desk_takes; }

static void mock__HIWaitForNewEvent(double seconds)
{
	uint64_t us = (uint64_t)(seconds * 1e6 + 0.5);

	new_waits++;
	if (press_in_wait) {
		input[0] = 1;
		press_in_wait = 0;
	}
	if (event_in_wait) {
		event_got = 1;
		event_in_wait = 0;
	}
	if (!mock_wait_still) {
		fake_time_us += us;
		fake_asleep_us += us;
		until_us += us;
	}
}

/* what classic_windows.c told the Window Manager about a definition of the application's own (_HIWindowSetProgramDefinition) */
static void *own_def_window;
static int own_def_value = -1;
static unsigned own_def_calls;
static void mock__HIWindowSetProgramDefinition(void *window, uint8_t own, void *proc, int16_t variation)
{
	own_def_window = window;
	own_def_value = own;
	own_def_calls++;
}

/* what classic_windows.c asked of SizeWindow */
static void *sized_window;
static int sized_w, sized_h;
static unsigned sized_calls;
static void mock_SizeWindow(void *window, int16_t w, int16_t h, uint8_t update)
{
	(void)update;
	sized_window = window;
	sized_w = w;
	sized_h = h;
	sized_calls++;
	classic_put16((uint8_t *)window + 16, 0);  /* Darling's port rectangle of the new size */
	classic_put16((uint8_t *)window + 18, 0);
	classic_put16((uint8_t *)window + 20, (uint16_t)h);
	classic_put16((uint8_t *)window + 22, (uint16_t)w);
}

static uint8_t give_event(int16_t mask, void *event)
{
	(void)mask;
	if (event_got)
		memcpy(event, next_event, EVENT);
	return event_got;
}

static unsigned gne_cost_us;  /* CPU time of a GetNextEvent, which in Darling asks the window system */
static uint8_t mock_GetNextEvent(int16_t mask, void *event)
{
	gne_calls++;
	fake_time_us += gne_cost_us;
	return give_event(mask, event);
}

static uint8_t mock_WaitNextEvent(int16_t mask, void *event, int32_t sleep, void *rgn)
{
	wne_calls++;
	last_wne_mask = mask;
	last_wne_sleep = sleep;
	last_wne_rgn = rgn;
	fake_time_us += wne_advance_us;
	fake_asleep_us += wne_advance_us;
	return give_event(mask, event);
}
static void *mock_FrontWindow(void) { return front; }

static int16_t mock_FindWindow(uint32_t where, void *slot)
{
	(void)where;
	if (slot)
		classic_put32(slot, g(find_slot_window));
	return 4;
}

/* HIToolbox's records name a window as the program does: it is told of each window that has a storage, once the table has it */
static void *(*program_address)(const void *window);
static void *(*from_program_address)(const void *address);
static void *address_changed, *address_then;
static void mock__HISetProgramWindowAddresses(void *to_program, void *from_program)
{
	program_address = (void *(*)(const void *))(uintptr_t)to_program;
	from_program_address = (void *(*)(const void *))(uintptr_t)from_program;
}
static void mock__HIWindowProgramAddressChanged(void *window)
{
	address_changed = window;
	address_then = program_address(window);
}

static int old_hitoolbox;  /* one without _HIWaitNextEventFor */

/* the current port is find_slot_window too, and so is the Window Manager's */
static void mock_GetGWorld(void *port, void *gdh) { (void)gdh; classic_put32(port, g(find_slot_window)); }
static void mock__HIWindowGetWMgrPort(void **port) { *port = find_slot_window; }
static void *mock_GetGrayRgn(void) { return front; }
static char *port_bits_base;
static uint8_t mock__QDPortSetBitMap(void *port, char *base, int16_t row_bytes, const int16_t *bounds)
{
	(void)port; (void)row_bytes; (void)bounds;
	port_bits_base = base;
	return 1;
}

void (*classic_glue_import(const char *name))(void)
{
	static const struct { const char *n; void (*f)(void); } t[] = {
#define E(n) { #n, (void (*)(void))mock_##n }
		E(NewWindow), E(GetNewWindow), E(NewCWindow), E(GetNewCWindow), E(DisposeWindow), E(NewDialog), E(GetNewDialog),
		E(CloseDialog), E(DisposeDialog), E(NewRgn), E(GetPortClipRegion), E(SetPortClipRegion), E(DisposeRgn), E(SetWindowKind), E(SetWRefCon), E(GetNextEvent), E(EventAvail), E(WaitNextEvent), E(FrontWindow), E(FindWindow), E(GetResource), E(HLock), E(HNoPurge),
		E(_HIClassicScreenOn), E(_HIClassicScreenCheck), E(_HIClassicScreenRepaintChanged), E(_HIClassicScreenAcceptBlock), E(_QDFlushChangedPorts),
		E(_QDWindowPortsComposeOnScreen), E(_HIWindowSetProgramDefinition), E(_HISetProgramWindowAddresses), E(_HIWindowProgramAddressChanged), E(SizeWindow), E(GetGWorld), E(_HIWindowGetWMgrPort), E(GetGrayRgn), E(_QDPortSetBitMap),
		E(CGMainDisplayID), E(CGDisplayBaseAddress), E(CGDisplayBytesPerRow), E(CGDisplayPixelsHigh),
		E(_CGSDisplayFramebufferGeneration), E(_CGSDisplayFramebufferWrites), E(_HIWaitNextEventFor), E(_HIWaitForNewEvent), E(Microseconds),
		{ "_HISetClassicWindowDefinitions", (void (*)(void))mock_SetClassicWindowDefinitions },
		{ "_HISetWindowListObserver", (void (*)(void))mock_SetWindowListObserver } };
	size_t i;

	for (i = 0; i < sizeof t / sizeof t[0]; i++)
		if (!strcmp(t[i].n, name) && !(old_hitoolbox && !strcmp(name, "_HIWaitNextEventFor"))
			&& !(old_hitoolbox_for_state && !strcmp(name, "_HIWaitForNewEvent")))
			return t[i].f;
	return unresolved_import;
}

void *classic_glue_import_data(const char *name)
{
	void (*f)(void) = classic_glue_import(name);

	return f == unresolved_import ? NULL : (void *)(uintptr_t)f;
}

/* the entry that the other thread looks up while the main thread grows the table */
static uint8_t *hw, *hs;
static volatile int stop;
static volatile unsigned bad, looks;

static void *hammer(void *arg)
{
	(void)arg;
	while (!stop) {
		looks++;
		if (classic_alias_storage(hw) != hs || classic_alias_window(hs) != hw)
			bad++;
	}
	return NULL;
}

/* Dialogs in the application's storage: 170 bytes, a DialogRecord (Macintosh Toolbox Essentials, "The Dialog Record") */
static void test_dialogs(void)
{
	enum { DIALOG = 170, DEF_ITEM = 168, CLIP = 28 };
	uint8_t *d = make_window(3), *d2 = make_window(9), *plain = make_window(21), *storage = carve(DIALOG + 4), items[4];
	uint32_t next;

	memset(storage + DIALOG, 0xEE, 4);
	next_window = d;
	CHECK("NewDialog: the dialog is the storage", classic_NewDialog(storage, NULL, NULL, 0, 1, NULL, 0, 0, items) == storage);
	CHECK("NewDialog: Darling's gets the storage and the item list", dialog_storage == storage && dialog_items == items);
	CHECK("NewDialog: HIToolbox is told the storage as the program's address of the dialog", address_changed == d && address_then == storage
		&& from_program_address(storage) == d);
	next = classic_get32(storage + NEXT);
	classic_put32(storage + NEXT, classic_get32(d + NEXT));
	CHECK("NewDialog: the storage has the 170 bytes of the record", memcmp(storage, d, DIALOG) == 0);
	classic_put32(storage + NEXT, next);
	CHECK("NewDialog: and nothing after them is written", classic_get32(storage + DIALOG) == 0xEEEEEEEEu);
	classic_put16(storage + DEF_ITEM, 2);
	classic_alias_before();
	CHECK("a default item that the application stores is the dialog's", classic_get16(d + DEF_ITEM) == 2);
	classic_put16(d + DEF_ITEM, 3);
	classic_alias_sync();
	CHECK("a default item of the dialog is in the storage", classic_get16(storage + DEF_ITEM) == 3);
	classic_put32(d + CLIP, 0);
	classic_CloseDialog(d);
	CHECK("CloseDialog: the storage is the application's", dialog_closed == d && classic_alias_window(storage) == NULL);

	next_window = d2;
	classic_put32(d2 + CLIP, 0);
	CHECK("GetNewDialog: a storage that is used again", classic_GetNewDialog(128, storage, NULL) == storage && classic_alias_window(storage) == d2);
	CHECK("a port without a clipping region gets one", classic_get32(storage + CLIP) == g(clip_region) && clip_disposed == 1);
	classic_DisposeDialog(d2);
	CHECK("DisposeDialog: the storage is forgotten", dialog_disposed == d2 && classic_alias_window(storage) == NULL);

	next_window = plain;
	CHECK("GetNewDialog: without storage the dialog is Darling's", classic_GetNewDialog(128, NULL, NULL) == plain && dialog_storage == NULL
		&& classic_alias_storage(plain) == NULL);
	CHECK("the routines that a PowerPC program gets", classic_window_cfm_routine("NewDialog") == (void (*)(void))classic_NewDialog
		&& classic_window_cfm_routine("CloseWindow") == (void (*)(void))classic_CloseWindow && classic_window_cfm_routine("SetPort") == NULL);
}

/* the program of this test has no zone: a storage that is released goes to the hook */
static void *released;
static unsigned releases;
static void mock_release_storage(void *storage)
{
	released = storage;
	releases++;
}

static uint32_t observed_front;
static void observe_front(uint32_t f) { observed_front = f; }

/* WindowList of a PowerPC program is not in a block of classic_windows.c's: an observer gets it, with the names that the program knows */
static void test_front_observer(void)
{
	uint8_t *behind = make_window(30), *w = make_window(31), *behind_storage = carve(RECORD);

	classic_windows_bind(&env, NULL);
	classic_put32(behind + NEXT, 0);
	next_window = behind;
	classic_NewWindow(behind_storage, NULL, NULL, 1, 0, NULL, 1, 0);
	classic_put32(w + NEXT, g(behind));
	classic_windows_observe_front(observe_front);
	((void (*)(void *))list_observer)(w);
	CHECK("a front window without storage is itself", observed_front == g(w));
	CHECK("its nextWindow is the storage of the window behind", classic_get32(w + NEXT) == g(behind_storage));
	((void (*)(void *))list_observer)(behind);
	CHECK("a front window with a storage is the storage", observed_front == g(behind_storage));
	((void (*)(void *))list_observer)(NULL);
	CHECK("no window: WindowList is NIL", observed_front == 0);
}

static void set_event(uint16_t what, const void *message)
{
	memset(next_event, 0, EVENT);
	classic_put16(next_event, what);
	classic_put32(next_event + 2, g(message));
	event_got = 1;
}

static void reset_idle_counters(void)
{
	gne_calls = 0;
	wne_calls = 0;
	last_wne_mask = 0;
	last_wne_sleep = -1;
	last_wne_rgn = (void *)(uintptr_t)0x1;
}

static void poll_empty(unsigned n, uint64_t step_us, int16_t mask, uint8_t *event)
{
	unsigned i;

	for (i = 0; i < n; i++) {
		fake_time_us += step_us;
		classic_GetNextEvent(mask, event);
	}
}

/* one trap of the application, gap_us of its own time after the trap before */
static void traced_trap(const char *name, uint64_t gap_us)
{
	fake_time_us += gap_us;
	classic_idle_trace_enter(name);
	classic_idle_trace_exit();
}

/* what went to the descriptor 2 since the last call */
static const char *trace_log(int fd)
{
	static char got[4096];
	ssize_t n = pread(fd, got, sizeof got - 1, 0);

	got[n > 0 ? n : 0] = 0;
	if (ftruncate(fd, 0) != 0 || lseek(fd, 0, SEEK_SET) != 0)
		got[0] = 0;
	return got;
}

static void check_log(const char *name, int fd, const char *want)
{
	const char *got = trace_log(fd);

	CHECK(name, strcmp(got, want) == 0);
	if (strcmp(got, want) != 0)
		printf("%s", got);
}

/* one screen call that changes the screen by the check before it, the repaint or the flush after it, then a poll */
static void changed_poll(int check, int repaint, int flush, uint8_t *event)
{
	mock_screen_check = check;
	classic_screen_before();
	mock_screen_check = 0;
	mock_screen_repaint = repaint;
	mock_qd_flush = flush;
	classic_screen_after();
	mock_screen_repaint = mock_qd_flush = 0;
	poll_empty(1, 500, -1, event);
}

static void *count_elsewhere(void *event)
{
	classic_idle_trace_count(CLASSIC_IDLE_EVENT);
	classic_idle_trace_wne(0);
	classic_idle_trace_own(0);
	(void)event;
	return NULL;
}

#define IDLE_POLLS_LINE(a, b, c, d, e, f, g, h, i, j) "classic-idle: polls GetNextEvent=" #a " EventAvail=" #b " Button=" #c \
	" StillDown=" #d " WaitMouseUp=" #e " GetMouse=" #f " GetKeys=" #g " TickCount=" #h " WaitNextEvent(0)=" #i " WaitNextEvent(sleep)=" #j "\n"
#define IDLE_WAIT_LINE(a, b, c, d, e, f, g, h, i) "classic-idle: idle-wait direct-write=" #a " screen-check=" #b " port-flush=" #c \
	" between-polls=" #d " event=" #e " waited=" #f " streak=" #g " own-work=" #h " after-wait=" #i "\n"

static void test_idle_trace(uint8_t *event)
{
	static const char *const polls[] = { "GetNextEvent", "EventAvail", "Button", "StillDown", "WaitMouseUp", "GetMouse", "GetKeys", "TickCount" };
	/* the first trap has none before it; then one on each bound, which is in the bucket above, and one below the first */
	static const uint64_t gaps[] = { 0, 9, 10, 30, 100, 150, 300, 1000, 5000, 20000 };
	pthread_t other;
	unsigned i, k, t = 0, explained = 0;
	int log_fd, real_stderr;

	fake_clock = 1;
	/* from a whole second, so that the ticks, and with them the waits, fall as in every run */
	fake_time_us = (fake_time_us / 1000000 + 1) * 1000000;
	unsetenv("DARLING_CLASSIC_IDLE_TRACE");
	classic_idle_trace_init();
	CHECK("idle-trace: off without the variable", classic_idle_traced == 0);
	setenv("DARLING_CLASSIC_IDLE_TRACE", "1", 1);
	classic_idle_trace_init();
	CHECK("idle-trace: on with the variable", classic_idle_traced == 1);
	/* what was counted before init, and the trap that ended before it, are gone */
	classic_idle_trace_count(CLASSIC_IDLE_EVENT);
	traced_trap("Button", 0);
	classic_idle_trace_init();

	fflush(stderr);
	{
		FILE *tf = tmpfile();  /* memfd_create is Linux only */

		log_fd = tf != NULL ? dup(fileno(tf)) : -1;
		if (tf != NULL)
			fclose(tf);
	}
	real_stderr = dup(2);
	dup2(log_fd, 2);

	for (i = 0; i < 8; i++)
		for (k = 0; k <= i; k++, t++)
			traced_trap(polls[i], t < sizeof gaps / sizeof gaps[0] ? gaps[t] : 0);
	traced_trap("WaitNextEvent", 0);  /* counted by classic_WaitNextEvent, with its sleep time */
	traced_trap(NULL, 0);             /* a trap without a name */
	/* a trap inside a trap (a callback): no time of the program's own between the two entries, and the time after the outer trap counts
	   from its exit */
	classic_idle_trace_enter("Button");
	classic_idle_trace_enter("Button");
	classic_idle_trace_exit();
	fake_time_us += 200;
	classic_idle_trace_exit();
	traced_trap("Random", 5);

	event_got = 0;
	mock_screen_check = mock_screen_repaint = mock_qd_flush = 0;
	wne_advance_us = 0;
	classic_WaitNextEvent(-1, event, 0, NULL);
	classic_WaitNextEvent(-1, event, 0, NULL);
	classic_WaitNextEvent(-1, event, 6, NULL);
	pthread_create(&other, NULL, count_elsewhere, event);
	pthread_join(other, NULL);
	mock_screen_on = 0;
	poll_empty(1, 30000, -1, event);  /* screen off, and long after the poll before */
	mock_screen_on = 1;
	changed_poll(1, 0, 0, event);
	changed_poll(0, 1, 0, event);
	changed_poll(0, 0, 1, event);
	changed_poll(0, 0, 1, event);
	changed_poll(0, 0, 1, event);
	changed_poll(1, 0, 1, event);
	poll_empty(1, 20000, -1, event);
	event_got = 1;
	set_event(MOUSE_DOWN_EVT, NULL);
	poll_empty(1, 500, -1, event);  /* a streak of one poll, which returns an event */
	event_got = 0;
	poll_empty(8, 500, -1, event);
	/* with windows of the window system: a written pixel refuses the first wait 100 ms after the event, the next one is taken */
	mock_screen_on = 0;
	mock_wait_still = 1;
	mock_pixels[1] ^= 1;
	poll_empty(440, 500, -1, event);
	mock_wait_still = 0;

	CHECK("idle-trace: nothing before 5 s", trace_log(log_fd)[0] == 0);
	fake_time_us += 5000000;
	classic_idle_trace_enter("Button");
	classic_idle_trace_exit();
	/* the 5 s, and the 320 ms of the gaps and polls above */
	check_log("idle-trace: exact counts after 5 s", log_fd,
		"classic-idle: interval-ms=5320\n"
		IDLE_POLLS_LINE(1, 2, 5, 4, 5, 6, 7, 8, 2, 1)
		IDLE_WAIT_LINE(1, 3, 4, 2, 1, 81, 367, 0, 0)
		"classic-idle: gap-us <10=31 <30=1 <100=1 <150=1 <300=1 <1000=1 <5000=1 <20000=1 more=1\n"
		"classic-idle: own-us <100=0 <300=0 <1000=455 <2000=0 <5000=0 more=2\n");

	traced_trap("TickCount", 4999999);
	CHECK("idle-trace: nothing more before the next 5 s", trace_log(log_fd)[0] == 0);
	fake_time_us += 2000001;
	classic_idle_trace_enter("Button");
	check_log("idle-trace: each interval starts from zero, with its own time", log_fd,
		"classic-idle: interval-ms=7000\n"
		IDLE_POLLS_LINE(0, 0, 1, 0, 0, 0, 0, 1, 0, 0)
		IDLE_WAIT_LINE(0, 0, 0, 0, 0, 0, 0, 0, 0)
		"classic-idle: gap-us <10=0 <30=0 <100=0 <150=0 <300=0 <1000=0 <5000=0 <20000=0 more=2\n"
		"classic-idle: own-us <100=0 <300=0 <1000=0 <2000=0 <5000=0 more=0\n");
	fake_time_us += 1500000;
	classic_idle_trace_end();
	check_log("idle-trace: the end prints the partial interval", log_fd,
		"classic-idle: interval-ms=1500\n"
		IDLE_POLLS_LINE(0, 0, 1, 0, 0, 0, 0, 0, 0, 0)
		IDLE_WAIT_LINE(0, 0, 0, 0, 0, 0, 0, 0, 0)
		"classic-idle: gap-us <10=0 <30=0 <100=0 <150=0 <300=0 <1000=0 <5000=0 <20000=0 more=1\n"
		"classic-idle: own-us <100=0 <300=0 <1000=0 <2000=0 <5000=0 more=0\n");

	/* every poll that reaches program_is_waiting is explained: it waited, was in the streak or had a reason (not only an event) */
	for (i = 0; i < 64; i++) {
		unsigned long long n[9] = { 0 };
		const char *line;

		classic_idle_trace_init();
		mock_screen_on = (i & 1) == 0;
		mock_screen_check = (i & 2) != 0;
		classic_screen_before();
		mock_screen_check = 0;
		mock_qd_flush = (i & 4) != 0;
		classic_screen_after();
		mock_qd_flush = 0;
		event_got = (i & 16) != 0;
		set_event(MOUSE_DOWN_EVT, NULL);
		poll_empty(1, (i & 8) ? 30000 : 1000, -1, event);
		classic_idle_trace_end();
		line = strstr(trace_log(log_fd), "idle-wait ");
		if (line && sscanf(line, "idle-wait direct-write=%llu screen-check=%llu port-flush=%llu between-polls=%llu event=%llu waited=%llu streak=%llu own-work=%llu after-wait=%llu",
				&n[0], &n[1], &n[2], &n[3], &n[4], &n[5], &n[6], &n[7], &n[8]) == 9)
			explained += n[0] + n[1] + n[2] + n[3] + n[5] + n[6] + n[7] + n[8] > 0;
	}
	CHECK("idle-trace: each poll is a wait, part of the streak or has a reason", explained == 64);

	/* the buckets of the program's own time, each bound in the one above it */
	{
		static const uint64_t owns[] = { 0, 99999, 100000, 299999, 300000, 999999, 1000000, 1999999, 2000000, 4999999, 5000000 };

		classic_idle_trace_init();
		for (i = 0; i < sizeof owns / sizeof owns[0]; i++)
			classic_idle_trace_own(owns[i]);
		classic_idle_trace_end();
		CHECK("idle-trace: own-time buckets", strstr(trace_log(log_fd), "own-us <100=2 <300=2 <1000=2 <2000=2 <5000=2 more=1\n") != NULL);
	}
	/* just after a long wait: a poll soon after it, then one after 1.5 ms of the program's own */
	mock_screen_on = 1;
	event_got = 0;
	k = until_calls;
	while (until_calls < k + 2)
		poll_empty(1, 500, -1, event);
	classic_idle_trace_init();
	poll_empty(1, 500, -1, event);
	poll_empty(1, 1500, -1, event);
	classic_idle_trace_end();
	CHECK("idle-trace: the refused waits", strstr(trace_log(log_fd), "waited=0 streak=0 own-work=1 after-wait=1\n") != NULL);

	dup2(real_stderr, 2);
	close(real_stderr);
	close(log_fd);
	unsetenv("DARLING_CLASSIC_IDLE_TRACE");
	classic_idle_trace_init();
	event_got = 0;
	mock_screen_on = 0;
	fake_clock = 0;
}

/* A program in windows of the window system: it draws a frame every `period` ticks (never when 0), by QuickDraw or by a write into the
   screen's memory, and polls every poll_us; with `every` it draws at each poll. Returns the frames of 5 s. */
enum { BY_QUICKDRAW, BY_WRITE };
static unsigned run_program(int how, unsigned period, unsigned poll_us, int every, int waits, uint8_t *event)
{
	uint64_t start = fake_time_us, tick = start * 60 / 1000000, next = tick;
	unsigned frames = 0;

	while (fake_time_us - start < 5000000) {
		tick = fake_time_us * 60 / 1000000;
		if (every || (period && tick >= next)) {
			next += period;
			frames++;
			mock_pixels[2]++;
			if (mock_writes)
				mock_writes++;
			if (how == BY_QUICKDRAW) {
				mock_compose = 1;
				classic_screen_before();
				classic_screen_after();
				mock_compose = 0;
			}
		}
		if (waits)
			classic_GetNextEvent(-1, event);
		else
			mock_GetNextEvent(-1, event);
		fake_time_us += poll_us;
	}
	return frames;
}

/* polls 0.5 ms apart until the first wait; the time they took */
static uint64_t until_first_wait(uint8_t *event)
{
	uint64_t start = fake_time_us;
	unsigned waited = until_calls, i;

	for (i = 0; i < 1000 && until_calls == waited; i++)
		poll_empty(1, 500, -1, event);
	return until_calls == waited ? 0 : fake_time_us - start;
}

/* polls until a poll has just waited with a wait that took no time, so that the next one may wait too */
static void ready_to_wait(uint8_t *event)
{
	mock_wait_still = 1;
	until_first_wait(event);
	mock_wait_still = 0;
}

/* A program that computes for 2 s and polls after every chunk_us of it: how many times longer it takes than alone */
static double slowdown(unsigned chunk_us, uint8_t *event)
{
	uint64_t start = fake_time_us;
	unsigned done;

	for (done = 0; done < 2000000; done += chunk_us)
		poll_empty(1, chunk_us, -1, event);
	return (double)(fake_time_us - start) / done;
}

/* The limits on a wait: the program's own time since the last poll, and since the last wait */
static void test_idle_limits(uint8_t *event)
{
	static const unsigned chunks[] = { 100, 1000, 5000 };
	static const double at_most[] = { 5, 1.05, 1.05 };
	uint64_t slept;
	unsigned i, before;

	for (i = 0; i < 3; i++) {
		double times;

		until_first_wait(event);
		times = slowdown(chunks[i], event);
		printf("SIM computing, poll every %4u us, %s screen: %.2f times as long\n", chunks[i], mock_screen_on ? "classic" : "window", times);
		CHECK("idle limits: a program that computes and polls is hardly slowed", times <= at_most[i]);
	}
	until_first_wait(event);
	slept = fake_asleep_us;
	before = until_calls + wne_calls;
	for (i = 0; i < 100000; i++)
		poll_empty(1, 50, -1, event);
	slept = fake_asleep_us - slept;
	printf("SIM idle, poll every   50 us, %s screen: waited %.1f%%\n", mock_screen_on ? "classic" : "window",
		100.0 * slept / (slept + 100000 * 50));
	CHECK("idle limits: an idle program waits at least 75% of the time", slept * 4 >= (slept + 100000 * 50) * 3 && until_calls + wne_calls > before);
	/* 999 us or 1000 us of its own time since the last poll */
	for (i = 0; i < 2; i++) {
		ready_to_wait(event);
		before = until_calls + wne_calls;
		poll_empty(1, 999 + i, -1, event);
		if (i == 0)
			CHECK("idle limits: 999 us of own time waits", until_calls + wne_calls == before + 1);
		else
			CHECK("idle limits: 1000 us of own time does not wait", until_calls + wne_calls == before);
	}
	/* an idle program whose GetNextEvent itself costs CPU time */
	for (i = 0; i < 4; i++) {
		static const unsigned costs[] = { 0, 100, 300, 600 };
		uint64_t start, used;
		unsigned k;

		gne_cost_us = costs[i];
		until_first_wait(event);
		start = fake_time_us;
		slept = fake_asleep_us;
		before = until_calls + wne_calls;
		for (k = 0; k < 20000; k++)
			poll_empty(1, 20, -1, event);
		used = fake_time_us - start - (fake_asleep_us - slept);
		printf("SIM idle, a call costs %3u us, %s screen: busy %.1f%%\n", costs[i], mock_screen_on ? "classic" : "window",
			100.0 * used / (fake_time_us - start));
		CHECK("idle limits: an idle program with a costly call is busy at most 25% of the time",
			used * 4 <= fake_time_us - start && until_calls + wne_calls > before);
	}
	gne_cost_us = 0;
	/* a CPU clock that fails or stands still: at most one wait, and then none */
	for (i = CPU_CLOCK_FAILS; i <= CPU_CLOCK_STUCK; i++) {
		ready_to_wait(event);
		cpu_clock = (int)i;
		before = until_calls + wne_calls;
		poll_empty(2000, 500, -1, event);
		CHECK("idle limits: without a thread clock at most one wait", until_calls + wne_calls <= before + 1);
		cpu_clock = CPU_CLOCK_WORKS;
	}
	/* time in which the thread did not run is not the program's own */
	until_first_wait(event);
	poll_empty(30, 500, -1, event);
	before = until_calls + wne_calls;
	for (i = 0; i < 200; i++) {
		fake_time_us += 5000;
		fake_asleep_us += 5000;
		poll_empty(1, 500, -1, event);
	}
	CHECK("idle limits: a program that sleeps between its polls still waits", until_calls + wne_calls > before + 10);
}

static void test_window_idle(uint8_t *event)
{
	static const unsigned polls[] = { 100, 1000, 5000 }, periods[] = { 1, 2, 4, 12 };
	uint64_t t, tick, waited;
	unsigned i, j, how, counted, with, without, before;

	fake_clock = 1;
	fake_time_us = 1000000000;
	event_got = 0;
	mock_screen_on = 0;

	for (counted = 0; counted < 2; counted++) {
		mock_writes = counted;
		for (how = BY_QUICKDRAW; how <= BY_WRITE; how++)
			for (i = 0; i < 4; i++)
				for (j = 0; j < 3; j++) {
					without = run_program((int)how, periods[i], polls[j], 0, 0, event);
					waited = until_us;
					before = until_calls;
					with = run_program((int)how, periods[i], polls[j], 0, 1, event);
					printf("SIM count=%u %s %2u fps poll %4u us: %3u of %3u frames, waited %4.1f%% (%u waits)\n", counted,
						how ? "write    " : "QuickDraw", 60 / periods[i], polls[j], with, without, (double)(until_us - waited) / 50000,
						until_calls - before);
					CHECK("window idle: a program keeps its frame rate within 1%", with * 100 >= without * 99 && with * 100 <= without * 101);
				}
		for (j = 0; j < 3; j++) {
			before = until_calls;
			run_program(BY_WRITE, 0, polls[j], 1, 1, event);
			CHECK("window idle: a program that writes at full speed never waits", until_calls == before);
		}
		until_first_wait(event);
		waited = until_us;
		before = pixel_looks;
		run_program(BY_WRITE, 0, 100, 0, 1, event);
		printf("SIM count=%u idle: waited %4.1f%%, %u looks in 5 s\n", counted, (double)(until_us - waited) / 50000, pixel_looks - before);
		CHECK("window idle: an idle program waits at least 75% of the time", until_us - waited >= 3750000);
		CHECK("window idle: the memory is looked at 10 times a second at most", pixel_looks - before <= 51);

		/* two equal changes in a row are each seen: no wait for another 100 ms */
		for (i = 0; i < 2; i++) {
			before = pixel_looks;
			if (counted)
				mock_writes++;
			else
				mock_pixels[29] ^= 1;
			while (pixel_looks == before)
				poll_empty(1, 500, -1, event);
			t = until_first_wait(event);
			CHECK("window idle: a written pixel starts the quiet period again", t >= 100000 && t <= 118000);
		}
	}
	test_idle_limits(event);
	/* a short wait, up to a tick 1 ms away, asks for only 0.25 ms of running before the next one */
	ready_to_wait(event);
	t = (((fake_time_us + 1500) * 60 / 1000000 + 1) * 1000000 + 59) / 60 - 1500;
	fake_asleep_us += t - fake_time_us;
	fake_time_us = t;
	before = until_calls;
	poll_empty(1, 500, -1, event);
	poll_empty(1, 300, -1, event);
	CHECK("window idle: after a short wait, a short run is enough", until_calls == before + 2);

	/* long enough for a look without the count, which takes the copy */
	mock_writes = 0;
	poll_empty(600, 500, -1, event);

	/* the wait ends at the next tick, also where that is not a whole microsecond */
	ready_to_wait(event);
	while ((fake_time_us + 500) * 60 / 1000000 % 3 == 2) {
		mock_wait_still = 1;
		poll_empty(1, 500, -1, event);
		mock_wait_still = 0;
	}
	tick = (fake_time_us + 500) * 60 / 1000000;
	before = until_calls;
	poll_empty(1, 500, -1, event);
	CHECK("window idle: a wait ends when TickCount changes", until_calls == before + 1 && fake_time_us * 60 / 1000000 == tick + 1
		&& (fake_time_us - 1) * 60 / 1000000 == tick);
	ready_to_wait(event);
	event_at = fake_time_us + 3000;
	set_event(MOUSE_DOWN_EVT, NULL);
	event_got = 0;
	t = fake_time_us;
	CHECK("window idle: an event ends the wait at once", classic_GetNextEvent(-1, event) == 1 && fake_time_us == t + 3000);
	event_got = 0;
	t = until_first_wait(event);
	CHECK("window idle: an event starts the quiet period again", t >= 100000 && t <= 118000);
	fake_time_us += 30000;
	t = until_first_wait(event);
	CHECK("window idle: work between polls starts the quiet period again", t >= 100000 && t <= 118000);
	classic_screen_before();
	mock_compose = 1;
	before = compose_calls;
	classic_screen_before();
	classic_screen_after();
	CHECK("window idle: a nested call composes nothing", compose_calls == before);
	classic_screen_after();
	mock_compose = 0;
	CHECK("window idle: the outermost call composes", compose_calls == before + 1);
	t = until_first_wait(event);
	CHECK("window idle: drawing starts the quiet period again", t >= 100000 && t <= 118000);

	/* pixels that are not known: NULL, no size, a display that changes between the calls */
	for (i = 0; i < 3; i++) {
		mock_base = i == 0 ? NULL : mock_pixels;
		mock_row_bytes = i == 1 ? 0 : 10;
		mock_generation_step = i == 2;
		poll_empty(400, 500, -1, event);
		before = until_calls;
		poll_empty(1000, 500, -1, event);
		CHECK("window idle: no wait on unknown pixels", until_calls == before);
		mock_base = mock_pixels;
		mock_row_bytes = 10;
		mock_generation_step = 0;
		before = pixel_looks;
		t = until_first_wait(event);
		CHECK("window idle: known pixels are waited on again, after a first look", t > 0 && t <= 218000 && pixel_looks - before == 2);
	}
	/* a display that changed, and one that shrank: looked at afresh */
	for (i = 0; i < 2; i++) {
		if (i == 0)
			mock_generation++;
		else
			mock_height = 2;
		before = pixel_looks;
		while (pixel_looks == before)
			poll_empty(1, 500, -1, event);
		t = until_first_wait(event);
		CHECK("window idle: a changed display is looked at afresh", t >= 100000);
	}
	mock_height = 3;
	mock_screen_on = 1;
	before = compose_calls;
	classic_screen_before();
	classic_screen_after();
	CHECK("window idle: the classic screen does not compose", compose_calls == before);
	test_idle_limits(event);
	mock_screen_on = 0;
	fake_clock = 0;
}

/* A HIToolbox without the timed wait: nothing waits. In a child process, because classic_windows.c asks only once. */
static void test_old_hitoolbox(uint8_t *event)
{
	int old, screen, status;
	unsigned before;
	pid_t child;

	for (old = 0; old < 2; old++)
		for (screen = 0; screen < 2; screen++) {
			fflush(stdout);
			child = fork();
			if (child == 0) {
				fake_clock = 1;
				fake_time_us = 1000000000;
				old_hitoolbox = old;
				event_got = 0;
				mock_screen_on = (uint8_t)screen;
				before = until_calls + wne_calls;
				poll_empty(2000, 500, -1, event);
				_exit((until_calls + wne_calls == before) != old || unresolved != 0);
			}
			status = 1;
			CHECK("old HIToolbox: nothing waits, and with the timed wait something does",
				child > 0 && waitpid(child, &status, 0) == child && status == 0);
		}
}

static void test_idle_wait(uint8_t *iw, uint8_t *is, uint8_t *event)
{
	struct timeval now_tv;
	unsigned before, i;

	__real_gettimeofday(&now_tv, NULL);
	fake_time_us = (uint64_t)now_tv.tv_sec * 1000000ULL + (uint64_t)now_tv.tv_usec + 100000ULL;
	fake_clock = 1;
	event_got = 0;
	mock_screen_on = 0;
	mock_screen_check = 0;
	mock_screen_repaint = 0;
	mock_qd_flush = 0;
	wne_advance_us = 0;

	/* 2. Classic screen on: initial gap + 7 fast polls use GetNextEvent, 8th fast poll waits up to the next tick */
	mock_screen_on = 1;
	fake_time_us += 30000;
	reset_idle_counters();
	before = until_calls;
	poll_empty(8, 500, 0xFFFF, event);
	CHECK("idle-wait: gap plus first 7 fast empty polls stay on GetNextEvent", gne_calls == 8 && until_calls == before);
	fake_time_us += 500;
	classic_GetNextEvent(0x001F, event);
	CHECK("idle-wait: 8th consecutive fast empty poll waits for an event of its mask",
		gne_calls == 8 && until_calls == before + 1 && wne_calls == 0 && until_mask == 0x001F);

	/* the time of the wait is not the program's: the polls after it still count as polling */
	for (i = 0; i < 100; i++) {
		fake_time_us += 500;
		classic_GetNextEvent(0xFFFF, event);
	}
	CHECK("idle-wait: the wait itself does not count as program work between polls", gne_calls + until_calls == 109 && until_calls > 3);

	mock_wait_still = 1;
	poll_empty(40, 500, 0xFFFF, event);
	/* 3. Event arrival resets idle_polls and still translates UPDATE_EVT window alias */
	next_window = iw;
	classic_NewWindow(is, NULL, NULL, 1, 0, NULL, 1, 0);
	set_event(UPDATE_EVT, iw);
	memset(event, 0, EVENT);
	fake_time_us += 500;
	before = until_calls;
	CHECK("idle-wait: a wait still maps update event storage",
		classic_GetNextEvent(0xFFFF, event) == 1 && until_calls == before + 1 && classic_get32(event + 2) == g(is));
	event_got = 0;
	reset_idle_counters();
	before = until_calls;
	poll_empty(5, 500, 0xFFFF, event);
	set_event(MOUSE_DOWN_EVT, iw);
	fake_time_us += 500;
	classic_GetNextEvent(0xFFFF, event);
	event_got = 0;
	poll_empty(7, 500, 0xFFFF, event);
	CHECK("idle-wait: non-zero event on either branch resets idle count for 7 fast polls", gne_calls == 13 && until_calls == before);
	fake_time_us += 500;
	classic_GetNextEvent(0xFFFF, event);
	CHECK("idle-wait: 8th fast empty poll after event waits again", gne_calls == 13 && until_calls == before + 1);

	/* 4. Busy-time threshold boundary: >= 20000 us resets, 19999 us counts as fast */
	reset_idle_counters();
	before = until_calls;
	fake_time_us += 20000;
	classic_GetNextEvent(0xFFFF, event);
	CHECK("idle-wait: exact 20 ms gap resets idle count to GetNextEvent", gne_calls == 1 && until_calls == before);
	poll_empty(6, 500, 0xFFFF, event);
	fake_time_us += 19999;
	classic_GetNextEvent(0xFFFF, event);
	CHECK("idle-wait: a poll 19999 us after the last one is one of the streak, but does not wait", gne_calls == 8 && until_calls == before);
	fake_time_us += 500;
	classic_GetNextEvent(0xFFFF, event);
	CHECK("idle-wait: the next fast poll waits", gne_calls == 8 && until_calls == before + 1);

	/* 5. Screen changes via _HIClassicScreenCheck, _HIClassicScreenRepaintChanged, and _QDFlushChangedPorts reset idle_polls */
	mock_screen_check = 1;
	classic_screen_before();
	mock_screen_check = 0;
	classic_screen_after();
	reset_idle_counters();
	before = until_calls;
	poll_empty(8, 500, 0xFFFF, event);
	CHECK("idle-wait: _HIClassicScreenCheck resets idle count", gne_calls == 8 && until_calls == before);
	fake_time_us += 500;
	classic_GetNextEvent(0xFFFF, event);
	CHECK("idle-wait: waits again after _HIClassicScreenCheck reset", gne_calls == 8 && until_calls == before + 1);

	mock_screen_repaint = 1;
	classic_screen_before();
	classic_screen_after();
	mock_screen_repaint = 0;
	reset_idle_counters();
	before = until_calls;
	poll_empty(8, 500, 0xFFFF, event);
	CHECK("idle-wait: _HIClassicScreenRepaintChanged resets idle count", gne_calls == 8 && until_calls == before);
	fake_time_us += 500;
	classic_GetNextEvent(0xFFFF, event);
	CHECK("idle-wait: waits again after _HIClassicScreenRepaintChanged reset", gne_calls == 8 && until_calls == before + 1);

	mock_qd_flush = 1;
	classic_screen_before();
	classic_screen_after();
	mock_qd_flush = 0;
	reset_idle_counters();
	before = until_calls;
	poll_empty(8, 500, 0xFFFF, event);
	CHECK("idle-wait: _QDFlushChangedPorts resets idle count", gne_calls == 8 && until_calls == before);
	fake_time_us += 500;
	classic_GetNextEvent(0xFFFF, event);
	CHECK("idle-wait: waits again after _QDFlushChangedPorts reset", gne_calls == 8 && until_calls == before + 1);

	/* 6. Nested screen_before/after does not read or paint the block until outermost depth 0 */
	classic_screen_before();
	mock_screen_check = 1;
	classic_screen_before();
	mock_screen_check = 0;
	mock_screen_repaint = 1;
	mock_qd_flush = 1;
	classic_screen_after();
	mock_screen_repaint = 0;
	mock_qd_flush = 0;
	classic_screen_after();
	reset_idle_counters();
	before = until_calls;
	fake_time_us += 500;
	classic_GetNextEvent(0xFFFF, event);
	CHECK("idle-wait: nested screen check/flush does not end the waiting", gne_calls == 0 && until_calls == before + 1);

	/* 7. The classic screen's changes are known from its own checks: its memory is not looked at */
	pixel_looks = 0;
	mock_pixels[0] ^= 1;
	reset_idle_counters();
	before = until_calls;
	poll_empty(2, 500, 0xFFFF, event);
	CHECK("idle-wait: the classic screen waits without a look at the memory", pixel_looks == 0 && until_calls == before + 2);

	mock_wait_still = 0;
	classic_DisposeWindow(iw);
	mock_screen_on = 0;
	fake_clock = 0;
	event_got = 0;
	CHECK("idle-wait: no unresolved screen or event imports", unresolved == 0);
	CHECK("classic_windows_bind registers the window list observer", list_observer != NULL);
}

/* What the run loop reports of the program's work between two polls (classic_windows.h). Runs last: once an engine has counted, the CPU
   time alone no longer refuses a wait, which the limits before check */
static void *poll_elsewhere(void *event)
{
	poll_empty(1, 100, -1, event);
	return NULL;
}

/* In a callback, the application's own or one that another thread runs, no call waits */
static void test_idle_callback(uint8_t *event)
{
	unsigned before;
	pthread_t t;

	ready_to_wait(event);
	before = until_calls;
	classic_program_enter();
	classic_program_enter();
	poll_empty(1, 100, -1, event);
	CHECK("idle callback: a poll in a callback does not wait", until_calls == before);
	classic_program_leave();
	CHECK("idle callback: another thread's poll does not wait",
		pthread_create(&t, NULL, poll_elsewhere, event) == 0 && pthread_join(t, NULL) == 0 && until_calls == before);
	poll_empty(1, 100, -1, event);
	CHECK("idle callback: the application's own poll waits", until_calls == before + 1);
	/* the program's own work counts for its next poll whatever a callback polls in between */
	ready_to_wait(event);
	classic_program_ran(60000);
	classic_program_enter();
	poll_empty(1, 100, -1, event);
	classic_program_leave();
	before = until_calls;
	poll_empty(1, 100, -1, event);
	CHECK("idle callback: own work outlives a callback's poll", until_calls == before);
	ready_to_wait(event);
	classic_program_ran(60000);
	CHECK("idle callback: own work outlives another thread's poll",
		pthread_create(&t, NULL, poll_elsewhere, event) == 0 && pthread_join(t, NULL) == 0
		&& (before = until_calls, poll_empty(1, 100, -1, event), until_calls == before));
	classic_program_leave();
	ready_to_wait(event);
	before = until_calls;
	CHECK("idle callback: with the application off the engine another thread's poll does not wait",
		pthread_create(&t, NULL, poll_elsewhere, event) == 0 && pthread_join(t, NULL) == 0 && until_calls == before);
}

static void test_idle_work(uint8_t *event)
{
	unsigned i, before, screen;

	fake_clock = 1;
	event_got = 0;
	for (screen = 0; screen < 2; screen++) {
		mock_screen_on = (uint8_t)screen;
		until_first_wait(event);
		before = until_calls;
		for (i = 0; i < 200; i++) {
			classic_program_ran(500);
			poll_empty(1, 3000, -1, event);
		}
		CHECK("idle work: a few instructions on a slow core still wait", until_calls >= before + 90);
		for (i = 0; i < 2; i++) {
			ready_to_wait(event);
			before = until_calls;
			classic_program_ran(49999 + i);
			poll_empty(1, 100, -1, event);
			CHECK("idle work: 50,000 instructions between polls, and not fewer, prevent the wait", until_calls == before + 1 - i);
		}
		poll_empty(1, 100, -1, event);
		CHECK("idle work: the instructions count from the last poll", until_calls == before + 1);
		ready_to_wait(event);
		before = until_calls;
		for (i = 0; i < 5; i++)
			classic_program_ran(10000);
		poll_empty(1, 100, -1, event);
		CHECK("idle work: the instructions of several runs add up", until_calls == before);
		ready_to_wait(event);
		before = until_calls;
		classic_program_worked();
		poll_empty(1, 1000, -1, event);
		CHECK("idle work: a trap that does something and 1 ms of CPU time prevent the wait", until_calls == before);
		poll_empty(1, 3000, -1, event);
		CHECK("idle work: such a trap counts until the next poll only", until_calls == before + 1);
		ready_to_wait(event);
		before = until_calls;
		classic_program_worked();
		poll_empty(1, 500, -1, event);
		CHECK("idle work: a trap that does something quickly does not prevent the wait", until_calls == before + 1);
		test_idle_callback(event);
	}
	mock_screen_on = 0;
	fake_clock = 0;
}

enum { ASK_BUTTON, ASK_STILL_DOWN, ASK_WAIT_MOUSE_UP, ASK_MOUSE, ASK_KEYS, ASKS };
/* the call, 50 us of the program after the one before; the first byte of its answer */
static uint8_t ask(int which)
{
	uint8_t answer[16] = { 0 };

	fake_time_us += 50;
	switch (which) {
	case ASK_BUTTON: return classic_Button();
	case ASK_STILL_DOWN: return classic_StillDown();
	case ASK_WAIT_MOUSE_UP: return classic_WaitMouseUp();
	case ASK_MOUSE: classic_GetMouse(answer); return answer[3];
	default: classic_GetKeys(answer); return answer[15];
	}
}

/* the waits of the call asked for that long */
static unsigned asked_for(int which, uint64_t us)
{
	uint64_t start = fake_time_us;
	unsigned before = new_waits;

	while (fake_time_us - start < us)
		ask(which);
	return new_waits - before;
}

static void draw(void)
{
	mock_compose = !mock_screen_on;
	mock_qd_flush = mock_screen_on;
	classic_screen_before();
	classic_screen_after();
	mock_compose = mock_qd_flush = 0;
}

/* A program that draws every `period` ticks and asks for the button in between: its frames of 5 s */
static unsigned frames_with_button(unsigned period)
{
	uint64_t start = fake_time_us, next = start * 60 / 1000000;
	unsigned frames = 0;

	while (fake_time_us - start < 5000000) {
		if (fake_time_us * 60 / 1000000 >= next) {
			next += period;
			frames++;
			draw();
		}
		ask(ASK_BUTTON);
	}
	return frames;
}

/* asked for long enough, and then run long enough after the last wait for the next call to wait */
static void settle(int which)
{
	asked_for(which, 200000);
	fake_time_us += 5000;
}

static void *ask_elsewhere(void *which)
{
	ask(*(int *)which);
	return NULL;
}

/* one such call of a callback, or of a routine that another thread runs */
static void call_back(int which, int thread)
{
	pthread_t t;

	if (thread) {
		CHECK("idle state: a thread ran", pthread_create(&t, NULL, ask_elsewhere, &which) == 0 && pthread_join(t, NULL) == 0);
		return;
	}
	classic_program_enter();
	ask(which);
	classic_program_leave();
}

static void test_state_callbacks(uint8_t *event)
{
	unsigned before, i;
	int thread;

	for (thread = 0; thread < 2; thread++) {
		classic_program_enter();
		memset(input, 0, sizeof input);
		settle(ASK_BUTTON);
		input[0] = 1;
		call_back(ASK_BUTTON, thread);
		for (i = 0; i < 30; i++) {
			classic_program_ran(60000);
			poll_empty(1, 5000, -1, event);
		}
		fake_time_us += 5000;
		before = new_waits;
		CHECK("idle state: a press that a callback saw first is still new to the program", ask(ASK_BUTTON) == 1 && new_waits == before);
		settle(ASK_BUTTON);
		classic_program_ran(60000);
		call_back(ASK_BUTTON, thread);
		fake_time_us += 5000;
		before = new_waits;
		CHECK("idle state: own work outlives a callback's call", ask(ASK_BUTTON) == 1 && new_waits == before);
		classic_program_leave();
	}
	input[0] = 0;
}

/* Button and its siblings (classic_windows.h) */
static void test_idle_state_calls(uint8_t *event);
static uint8_t look(int which, uint8_t *event);

struct looking { int which; uint8_t *event; int32_t sleep; };

static void *look_elsewhere(void *p)
{
	struct looking *l = p;

	if (l->sleep)
		classic_WaitNextEvent(-1, l->event, l->sleep, NULL);
	else
		look(l->which, l->event);
	return NULL;
}

static void event_call_back(struct looking l, int thread)
{
	pthread_t t;

	if (thread) {
		CHECK("idle event: a thread ran", pthread_create(&t, NULL, look_elsewhere, &l) == 0 && pthread_join(t, NULL) == 0);
		return;
	}
	classic_program_enter();
	look_elsewhere(&l);
	classic_program_leave();
}

enum { LOOK_EVENT_AVAIL, LOOK_GET_OS_EVENT, LOOK_OS_EVENT_AVAIL, LOOK_WNE, LOOKS };
static uint8_t look(int which, uint8_t *event)
{
	static uint8_t rgn;

	fake_time_us += 5000;
	switch (which) {
	case LOOK_EVENT_AVAIL: return classic_EventAvail(-1, event);
	case LOOK_GET_OS_EVENT: return classic_GetOSEvent(-1, event);
	case LOOK_OS_EVENT_AVAIL: return classic_OSEventAvail(-1, event);
	default: return classic_WaitNextEvent(-1, event, 0, &rgn);
	}
}

/* the calls that look for an event */
static void test_idle_event_calls(uint8_t *event)
{
	unsigned before, was_looked, screen;
	int i;

	fake_clock = 1;
	wne_advance_us = 0;
	for (screen = 0; screen < 2; screen++) {
		mock_screen_on = (uint8_t)screen;
		for (i = 0; i < LOOKS; i++) {
			event_got = 0;
			for (before = 0; before < 40; before++)
				look(i, event);
			before = new_waits;
			was_looked = looked + wne_calls;
			CHECK("idle event: with nothing there, a call waits once and looks again",
				look(i, event) == 0 && new_waits == before + 1 && looked + wne_calls == was_looked + 2);
			event_got = 1;
			before = new_waits;
			was_looked = looked + wne_calls;
			CHECK("idle event: a pending event is returned at once",
				look(i, event) == 1 && new_waits == before && looked + wne_calls == was_looked + 1);
			event_got = 0;
			CHECK("idle event: no wait right after an event", look(i, event) == 0 && new_waits == before);
			for (before = 0; before < 40; before++)
				look(i, event);
			event_in_wait = 1;
			before = new_waits;
			CHECK("idle event: an event during the wait is returned by the same call",
				look(i, event) == 1 && new_waits == before + 1);
		}
	}
	for (screen = 0; screen < 2 * LOOKS; screen++) {
		int thread = screen >= LOOKS;

		i = (int)screen % LOOKS;
		event_got = 0;
		classic_program_enter();
		for (before = 0; before < 40; before++)
			look(i, event);
		classic_program_ran(60000);
		event_call_back((struct looking){ i, event, 0 }, thread);
		before = new_waits;
		CHECK("idle event: own work outlives a callback's call", look(i, event) == 0 && new_waits == before);
		for (before = 0; before < 40; before++)
			look(i, event);
		event_got = 1;
		event_call_back((struct looking){ i, event, 0 }, thread);
		event_call_back((struct looking){ i, event, 6 }, thread);
		event_got = 0;
		fake_time_us += 5000;
		before = new_waits;
		CHECK("idle event: an event that a callback gets does not end the quiet", look(i, event) == 0 && new_waits == before + 1);
		classic_program_leave();
	}
	CHECK("idle event: WaitNextEvent passes its region on", last_wne_rgn != NULL && last_wne_sleep == 0);
	/* an event that the desk layer handles */
	event_got = 0;
	for (before = 0; before < 40; before++)
		look(LOOK_WNE, event);
	event_got = 1;
	desk_takes = 1;
	before = new_waits;
	was_looked = desk_calls;
	CHECK("idle event: a handled event is neither waited after nor looked for again",
		look(LOOK_WNE, event) == 0 && new_waits == before && desk_calls == was_looked + 1);
	desk_takes = 0;
	/* an event that a WaitNextEvent with a sleep time returns ends the quiet as well */
	event_got = 0;
	for (before = 0; before < 40; before++)
		look(LOOK_EVENT_AVAIL, event);
	event_got = 1;
	classic_WaitNextEvent(-1, event, 6, NULL);
	event_got = 0;
	before = new_waits;
	look(LOOK_EVENT_AVAIL, event);
	CHECK("idle event: no wait after an event of a WaitNextEvent with a sleep time", new_waits == before);
	before = new_waits;
	for (i = 0; i < 40; i++) {
		fake_time_us += 5000;
		classic_WaitNextEvent(-1, event, 6, NULL);
	}
	CHECK("idle event: WaitNextEvent with a sleep time waits by itself", new_waits == before);
	mock_screen_on = 0;
	fake_clock = 0;
}

static void test_idle_state_calls(uint8_t *event)
{
	unsigned i, screen, before, was_read, rounds, frames;
	uint8_t keys[16];
	uint64_t t;

	fake_clock = 1;
	event_got = 0;
	mock_writes = 1;
	for (screen = 0; screen < 2; screen++) {
		mock_screen_on = (uint8_t)screen;
		for (i = 0; i < ASKS; i++) {
			asked_for((int)i, 200000);
			before = asked_for((int)i, 1000000);
			CHECK("idle state: a call that is asked again and again waits once a tick", before >= 55 && before <= 61);
		}
		/* drawing, then a loop that measures a tick: as many calls as ever; the first wait is 100 ms later */
		draw();
		t = fake_time_us;
		before = asked_for(ASK_BUTTON, 16000);
		CHECK("idle state: a loop that measures a tick after drawing does not wait", before == 0);
		for (before = new_waits; new_waits == before && fake_time_us - t < 1000000;)
			ask(ASK_BUTTON);
		CHECK("idle state: the first wait is 100 ms after the drawing", fake_time_us - t >= 100000 && fake_time_us - t < 140000);
		for (frames = 2; frames <= 4; frames += 2) {
			old_hitoolbox_for_state = 1;
			i = frames_with_button(frames);
			old_hitoolbox_for_state = 0;
			rounds = frames_with_button(frames);
			CHECK("idle state: a frame loop keeps its rate", rounds * 100 >= 99 * i && rounds * 100 <= 101 * i);
		}
		/* a changed answer is given at once: read first, then wait only for the same answer */
		for (i = 0; i < ASKS; i++) {
			memset(input, 0, sizeof input);
			settle((int)i);
			memset(input, 1, sizeof input);
			before = new_waits;
			was_read = reads;
			CHECK("idle state: a changed answer is given at once", ask((int)i) == 1 && new_waits == before && reads == was_read + 1);
			CHECK("idle state: a changed answer ends the quiet", asked_for((int)i, 50000) == 0);
			settle((int)i);
			before = new_waits;
			was_read = reads;
			CHECK("idle state: the same answer waits and is read again", ask((int)i) == 1 && new_waits == before + 1 && reads == was_read + 2);
		}
		memset(input, 0, sizeof input);
		settle(ASK_KEYS);
		input[15] = 1;
		before = new_waits;
		CHECK("idle state: the whole key map is compared", ask(ASK_KEYS) == 1 && new_waits == before);
		memset(input, 0, sizeof input);
		settle(ASK_MOUSE);
		input[3] = 1;
		before = new_waits;
		CHECK("idle state: the whole point is compared", ask(ASK_MOUSE) == 1 && new_waits == before);
		input[3] = 0;
		settle(ASK_BUTTON);
		press_in_wait = 1;
		before = new_waits;
		CHECK("idle state: a press during the wait is answered by the same call", ask(ASK_BUTTON) == 1 && new_waits == before + 1);
		input[0] = 0;
		/* a loop with several calls, each after more of the program's time than a wait asks for, waits once a round: a tick */
		asked_for(ASK_BUTTON, 200000);
		before = new_waits;
		t = fake_time_us;
		for (rounds = 0; fake_time_us - t < 1000000; rounds++)
			for (i = ASK_BUTTON; i <= ASK_MOUSE; i += ASK_MOUSE - ASK_BUTTON) {
				fake_time_us += 4500;
				ask((int)i);
				fake_time_us += 2250;
			}
		CHECK("idle state: a loop with two calls waits once a tick", rounds >= 55 && rounds <= 61 && new_waits - before <= rounds + 1);
		before = new_waits + until_calls;
		t = fake_time_us;
		for (rounds = 0; fake_time_us - t < 1000000; rounds++) {
			poll_empty(1, 4500, -1, event);
			fake_time_us += 4500;
			ask(ASK_BUTTON);
		}
		CHECK("idle state: GetNextEvent and Button wait once a tick together", rounds >= 55 && rounds <= 61
			&& new_waits + until_calls - before <= rounds + 1);
		asked_for(ASK_BUTTON, 200000);
		for (before = new_waits; new_waits == before;)
			ask(ASK_BUTTON);
		before = until_calls;
		fake_time_us += 5000;
		poll_empty(1, 50, -1, event);
		CHECK("idle state: GetNextEvent not yet called since the last wait does not wait", until_calls == before);
		/* a trap that does more than ask: no wait for 100 ms; GetNextEvent goes on waiting (TEIdle and the like) */
		asked_for(ASK_BUTTON, 200000);
		classic_program_worked();
		CHECK("idle state: a trap that does something stops the waits for 100 ms", asked_for(ASK_BUTTON, 99000) == 0);
		CHECK("idle state: and no longer", asked_for(ASK_BUTTON, 30000) > 0);
		before = until_calls;
		for (i = 0; i < 4000; i++) {
			classic_program_worked();
			poll_empty(1, 500, -1, event);
		}
		CHECK("idle state: GetNextEvent waits in a loop with such a trap", until_calls - before >= 50);
		settle(ASK_BUTTON);
		before = new_waits;
		classic_program_ran(50000);
		ask(ASK_BUTTON);
		CHECK("idle state: a call after the program's own work does not wait", new_waits == before);
		classic_program_enter();
		classic_program_enter();
		CHECK("idle state: no call waits in a callback", asked_for(ASK_BUTTON, 100000) == 0);
		classic_program_leave();
		classic_program_leave();
		old_hitoolbox_for_state = 1;
		CHECK("idle state: an older HIToolbox has no wait", asked_for(ASK_BUTTON, 200000) == 0);
		old_hitoolbox_for_state = 0;
		/* writes into the screen with no trap: the check of the classic screen, or a look at the memory */
		asked_for(ASK_BUTTON, 200000);
		mock_screen_check = (uint8_t)screen;
		before = new_waits;
		for (i = 0; i < 20000; i++) {
			if (!screen)
				mock_writes++;
			ask(ASK_BUTTON);
		}
		CHECK("idle state: a program that writes into the screen does not wait", new_waits == before);
		mock_screen_check = 0;
		test_state_callbacks(event);
		classic_GetKeys(NULL);
		classic_GetMouse(NULL);
		classic_program_enter();
		classic_program_enter();
		classic_GetKeys(NULL);
		classic_program_leave();
		classic_program_leave();
	}
	ready_to_wait(event);
	memset(keys, 0, sizeof keys);
	mock_screen_on = 0;
	mock_writes = 0;
	fake_clock = 0;
}

int main(void)
{
	uint8_t *w1, *w2, *w3, *s1, *s2, *s3, *plain, event[EVENT], slot[4], saved[RECORD];
	static struct cfm_posix posix_state;
	struct cfm_host host;
	int refused;

	refused = cfm_test_guest_memory(&posix_state, &host, LOW_AT, 1 << 20, &low, &env.base);
	if (refused)
		return refused;
	classic_alias_base = env.base;
	w1 = make_window(1);
	w2 = make_window(2);
	w3 = make_window(3);
	plain = make_window(9);
	s1 = carve(RECORD + 16);
	memset(s1 + RECORD, 0xA5, 16);
	s2 = carve(RECORD);
	s3 = carve(RECORD);

	CHECK("the table starts empty", classic_alias_count == 0);
	memset(s1, 0xEE, RECORD);
	CHECK("add: the storage is what the call returns", classic_alias_add(s1, w1) == s1);
	CHECK("add: the 156 bytes of the window record are copied to the storage", memcmp(s1, w1, RECORD) == 0);
	CHECK("add: the window of a storage", classic_alias_window(s1) == w1 && classic_alias_storage(w1) == s1);
	CHECK("add: unknown pointers have no alias", classic_alias_window(w1) == NULL && classic_alias_storage(s1) == NULL
		&& classic_alias_window(plain) == NULL && classic_alias_storage(plain) == NULL);
	classic_alias_before();
	CHECK("before: with no way to reach Darling's window nothing is applied (and nothing crashes)", seen.kind_calls == 0 && seen.ref_con_calls == 0);
	CHECK("add: a NIL storage is the window itself, with no entry", classic_alias_add(NULL, w2) == w2 && classic_alias_count == 1);
	CHECK("add: a NIL window is not registered", classic_alias_add(s2, NULL) == NULL && classic_alias_count == 1);

	CHECK("cg_ptr: a storage is the window", cg_ptr(&env, g(s1)) == w1);
	CHECK("cg_ptr: a window and any other pointer are themselves", cg_ptr(&env, g(w1)) == w1 && cg_ptr(&env, g(plain)) == plain);
	CHECK("cg_ptr: NIL stays NIL", cg_ptr(&env, 0) == NULL);

	w1[20] ^= 0x55;
	CHECK("sync: not before", memcmp(s1, w1, RECORD) != 0);
	classic_alias_sync();
	CHECK("sync: the storage follows the window", memcmp(s1, w1, RECORD) == 0);
	CHECK("sync: only the record is copied, not what follows it", s1[RECORD] == 0xA5 && s1[RECORD + 15] == 0xA5);

	classic_alias_add(s2, w2);
	classic_alias_add(s3, w3);
	CHECK("three windows have three entries", classic_alias_count == 3 && classic_alias_window(s2) == w2 && classic_alias_window(s3) == w3);
	classic_alias_remove(w2);
	CHECK("remove: the entry is gone", classic_alias_count == 2 && classic_alias_window(s2) == NULL && classic_alias_storage(w2) == NULL);
	CHECK("remove: the others still map", classic_alias_window(s1) == w1 && classic_alias_window(s3) == w3 && classic_alias_storage(w3) == s3);
	CHECK("remove: a storage that is not a window any more is itself for cg_ptr", cg_ptr(&env, g(s2)) == s2);
	classic_alias_remove(plain);
	CHECK("remove: a window that has no entry changes nothing", classic_alias_count == 2);
	classic_alias_remove(w1);
	classic_alias_remove(w3);
	CHECK("remove: the table is empty again", classic_alias_count == 0 && classic_alias_window(s1) == NULL);

	/* the trap handlers */
	memset(s1, 0xEE, RECORD);
	next_window = w1;
	CHECK("NewWindow: the storage is the window the application gets", classic_NewWindow(s1, NULL, NULL, 1, 0, NULL, 1, 0) == s1);
	CHECK("NewWindow: the framework is given the storage too", seen.new_storage == s1 && seen.new_calls == 1);
	CHECK("NewWindow: the record is in the storage", memcmp(s1, w1, RECORD) == 0 && classic_alias_window(s1) == w1);
	next_window = w2;
	CHECK("NewWindow: with a NIL storage the application gets Darling's window", classic_NewWindow(NULL, NULL, NULL, 1, 0, NULL, 1, 0) == w2
		&& classic_alias_count == 1 && classic_alias_storage(w2) == NULL);
	{
		/* the record of a window made without storage is Darling's: a windowDefProc the application stores there is seen before
		   its next call, and the one the window was made with again too */
		uint32_t made_def = classic_get32(w2 + 126);

		classic_screen_before();
		classic_screen_after();
		CHECK("windowDefProc: no change, nothing told", own_def_calls == 0);
		classic_put32(w2 + 126, made_def ^ 0x00100000);
		classic_screen_before();
		classic_screen_after();
		CHECK("windowDefProc: a definition of its own in a window without storage is told before the next call",
			own_def_calls == 1 && own_def_window == w2 && own_def_value == 1);
		classic_screen_before();
		classic_screen_after();
		CHECK("windowDefProc: told once", own_def_calls == 1);
		classic_put32(w2 + 126, made_def);
		classic_screen_before();
		classic_screen_after();
		CHECK("windowDefProc: the one the window was made with is not its own", own_def_calls == 2 && own_def_value == 0);
	}
	next_window = NULL;
	CHECK("NewWindow: a refused window is NIL and has no entry", classic_NewWindow(s3, NULL, NULL, 1, 0, NULL, 1, 0) == NULL
		&& classic_alias_count == 1 && classic_alias_window(s3) == NULL);
	next_window = w3;
	CHECK("GetNewWindow: the storage is the window", classic_GetNewWindow(128, s3, NULL) == s3 && seen.get_id == 128 && seen.get_storage == s3
		&& classic_alias_window(s3) == w3 && memcmp(s3, w3, RECORD) == 0);

	/* the color calls are the same, with a color window made behind them */
	classic_alias_remove(w3);
	seen.color = 0;
	next_window = w2;
	CHECK("NewCWindow: the storage is the window", classic_NewCWindow(s2, NULL, NULL, 1, 0, NULL, 1, 0) == s2 && seen.color == 1
		&& seen.new_storage == s2 && classic_alias_window(s2) == w2 && memcmp(s2, w2, RECORD) == 0);
	CHECK("NewCWindow: with a NIL storage the application gets Darling's window", classic_NewCWindow(NULL, NULL, NULL, 1, 0, NULL, 1, 0) == w2
		&& classic_alias_storage(w2) == s2);
	classic_alias_remove(w2);
	seen.color = 0;
	next_window = w3;
	CHECK("GetNewCWindow: the storage is the window", classic_GetNewCWindow(129, s3, NULL) == s3 && seen.color == 1 && seen.get_id == 129
		&& seen.get_storage == s3 && classic_alias_window(s3) == w3);
	CHECK("a refused color window is NIL and has no entry", (next_window = NULL, classic_NewCWindow(s2, NULL, NULL, 1, 0, NULL, 1, 0) == NULL)
		&& classic_alias_window(s2) == NULL);
	classic_alias_remove(w3);
	classic_alias_add(s3, w3);

	set_event(UPDATE_EVT, w1);
	memset(event, 0, EVENT);
	CHECK("GetNextEvent: an update event's message is the storage", classic_GetNextEvent(0xFFFF, event) == 1 && classic_get32(event + 2) == g(s1));
	set_event(UPDATE_EVT, w1);
	CHECK("EventAvail: an update event's message is the storage", classic_EventAvail(-1, event) == 1 && classic_get32(event + 2) == g(s1));
	set_event(ACTIVATE_EVT, w3);
	CHECK("WaitNextEvent: an activate event's message is the storage", classic_WaitNextEvent(0xFFFF, event, 0, NULL) == 1
		&& classic_get32(event + 2) == g(s3));
	set_event(UPDATE_EVT, w2);
	classic_GetNextEvent(0xFFFF, event);
	CHECK("events: the message of a window that has no storage is left alone", classic_get32(event + 2) == g(w2));
	set_event(MOUSE_DOWN_EVT, w1);
	classic_GetNextEvent(0xFFFF, event);
	CHECK("events: only update and activate events carry a window", classic_get32(event + 2) == g(w1));
	set_event(UPDATE_EVT, w1);
	event_got = 0;
	memset(event, 0xEE, EVENT);
	CHECK("events: no event, no change", classic_GetNextEvent(0xFFFF, event) == 0 && event[2] == 0xEE);
	CHECK("events: a NIL record is allowed", classic_GetNextEvent(0, NULL) == 0);

	front = w3;
	CHECK("FrontWindow: the storage", classic_FrontWindow() == s3);
	front = w2;
	CHECK("FrontWindow: a window with no storage is itself", classic_FrontWindow() == w2);
	front = NULL;
	CHECK("FrontWindow: NIL is NIL", classic_FrontWindow() == NULL);
	find_slot_window = w1;
	CHECK("FindWindow: the window slot holds the storage", classic_FindWindow(0, slot) == 4 && classic_get32(slot) == g(s1));
	find_slot_window = w2;
	classic_FindWindow(0, slot);
	CHECK("FindWindow: a window with no storage stays", classic_get32(slot) == g(w2));
	find_slot_window = w3;
	classic_GetGWorld(slot, NULL);
	CHECK("GetGWorld: a window with a storage is the storage", classic_get32(slot) == g(s3));
	CHECK("FindWindow: no slot is allowed", classic_FindWindow(0, NULL) == 4);
	desk_on = 1;
	find_slot_window = w1;
	CHECK("FindWindow: a click in an accessory's window is SystemClick's, and the window is the host's, not its guest address", classic_FindWindow(0, slot) == 2 && desk_seen == w1);
	desk_on = 0;

	memcpy(saved, s1, RECORD);
	classic_window_release_storage = mock_release_storage;
	classic_DisposeWindow(w1);
	CHECK("DisposeWindow: the storage is released", released == s1 && releases == 1);
	CHECK("DisposeWindow: Darling's window is disposed of", seen.disposed == w1 && seen.disposed_calls == 1);
	CHECK("DisposeWindow: the window definition function still knows the window by its storage while Darling disposes of it", seen.storage_at_dispose == s1);
	CHECK("DisposeWindow: the entry is gone and the storage is left as it was", classic_alias_window(s1) == NULL && memcmp(s1, saved, RECORD) == 0);
	CHECK("DisposeWindow: of a window with no storage is Darling's disposal alone", (classic_DisposeWindow(w2), seen.disposed == w2) && classic_alias_count == 1 && releases == 1);

	/* what the application writes into its storage: windowKind and refCon reach the window, once */
	next_window = w1;
	classic_NewWindow(s1, NULL, NULL, 1, 0, NULL, 1, 0);
	classic_alias_before();
	CHECK("before: a storage nobody wrote applies nothing", seen.kind_calls == 0 && seen.ref_con_calls == 0);
	classic_put32(s1 + REF_CON, 0xCAFE0001u);
	classic_alias_before();
	CHECK("before: refCon written into the storage reaches the window", seen.ref_con_calls == 1 && seen.ref_con_window == w1
		&& (uint32_t)seen.ref_con == 0xCAFE0001u && seen.kind_calls == 0);
	classic_alias_before();
	CHECK("before: a value is applied once", seen.ref_con_calls == 1);
	classic_put16(s1 + KIND, (uint16_t)-1);
	classic_alias_before();
	CHECK("before: windowKind written into the storage reaches the window", seen.kind_calls == 1 && seen.kind_window == w1 && seen.kind == -1
		&& seen.ref_con_calls == 1);
	s1[HILITED] ^= 1;
	classic_alias_before();
	CHECK("before: the other fields are not written back", seen.kind_calls == 1 && seen.ref_con_calls == 1);
	classic_put32(s1 + DEF_PROC, 0x00ABCDE0u);
	classic_alias_before();
	classic_alias_sync();
	CHECK("before: windowDefProc written into the storage reaches the window and stays", classic_get32(w1 + DEF_PROC) == 0x00ABCDE0u
		&& classic_get32(s1 + DEF_PROC) == 0x00ABCDE0u);
	classic_put32(w1 + REF_CON, 0x12345678u);
	classic_alias_sync();
	classic_alias_before();
	CHECK("sync: a change of Darling's window is not taken for a write of the application", seen.ref_con_calls == 1
		&& classic_get32(s1 + REF_CON) == 0x12345678u);
	classic_put32(s1 + REF_CON, 0x12345678u + 1);
	classic_alias_before();
	CHECK("before: a write after a sync is seen", seen.ref_con_calls == 2 && (uint32_t)seen.ref_con == 0x12345679u);

	/* the GrafPort part of the storage is the window's port: a field the application writes there reaches Darling's record */
	classic_put16(s1 + 48, 20);
	classic_put16(s1 + 50, 30);
	classic_alias_before();
	CHECK("before: a pen location written into the storage reaches the window's port", classic_get16(w1 + 48) == 20 && classic_get16(w1 + 50) == 30);
	classic_put32(s1 + 104, 0x00123450u);
	classic_alias_before();
	classic_alias_sync();
	CHECK("before: grafProcs written into the storage reaches the window's port and stays", classic_get32(w1 + 104) == 0x00123450u
		&& classic_get32(s1 + 104) == 0x00123450u);
	classic_put16(w1 + 68, 3);
	classic_alias_sync();
	classic_alias_before();
	CHECK("sync: a change of Darling's port is not taken for a write of the application", classic_get16(w1 + 68) == 3 && classic_get16(s1 + 68) == 3);
	classic_put32(s1 + 104, 0);
	classic_alias_before();
	CHECK("before: grafProcs cleared in the storage is cleared in the window's port", classic_get32(w1 + 104) == 0);
	/* the port rectangle: a new size resizes Darling's window, and the rectangle stays what the application wrote */
	classic_put16(s1 + 16, 0);
	classic_put16(s1 + 18, 0);
	classic_put16(s1 + 20, 100);
	classic_put16(s1 + 22, 200);
	classic_alias_before();
	classic_alias_sync();
	sized_calls = 0;
	classic_put16(s1 + 16, 4);
	classic_put16(s1 + 18, 8);
	classic_put16(s1 + 20, 336);
	classic_put16(s1 + 22, 552);
	classic_alias_before();
	CHECK("before: a port rectangle of a new size written into the storage resizes the window", sized_calls == 1 && sized_window == w1
		&& sized_w == 544 && sized_h == 332);
	classic_alias_sync();
	CHECK("before: the port rectangle is what the application wrote", classic_get16(w1 + 16) == 4 && classic_get16(w1 + 18) == 8
		&& classic_get16(w1 + 20) == 336 && classic_get16(w1 + 22) == 552 && classic_get16(s1 + 22) == 552);
	classic_put16(s1 + 16, 10);
	classic_put16(s1 + 20, 342);
	classic_alias_before();
	CHECK("before: a port rectangle moved, not resized, does not resize the window", sized_calls == 1 && classic_get16(w1 + 16) == 10);

	classic_put32(s1 + 2, g(plain));
	classic_put16(s1 + 6, 64);
	classic_alias_before();
	CHECK("before: the pixels of a BitMap written into portBits are given to QuickDraw", port_bits_base == (char *)plain);

	/* nextWindow: the window behind is named by its storage, when it has one */
	classic_put32(w1 + NEXT, g(w3));
	classic_alias_sync();
	CHECK("nextWindow: a window with a storage behind is the storage", classic_get32(s1 + NEXT) == g(s3) && classic_get32(w1 + NEXT) == g(w3));
	classic_put32(w1 + NEXT, g(w2));
	classic_alias_sync();
	CHECK("nextWindow: a window with no storage behind is itself", classic_get32(s1 + NEXT) == g(w2));
	classic_put32(w1 + NEXT, 0);
	classic_alias_sync();
	CHECK("nextWindow: nothing behind is NIL", classic_get32(s1 + NEXT) == 0);
	classic_put32(w1 + NEXT, g(w3));
	classic_alias_sync();
	classic_alias_before();
	CHECK("nextWindow: the mapping is not an application write", seen.kind_calls == 1 && seen.ref_con_calls == 2);
	classic_DisposeWindow(w1);

	/* CloseWindow */
	memcpy(saved, s3, RECORD);
	releases = 0;
	classic_CloseWindow(w3);
	CHECK("CloseWindow: the storage is not released", releases == 0);
	classic_window_release_storage = NULL;
	CHECK("CloseWindow: Darling's window is disposed of", seen.disposed == w3 && seen.disposed_calls == 4);
	CHECK("CloseWindow: the window definition function still knows the window by its storage while Darling disposes of it", seen.storage_at_dispose == s3);
	CHECK("CloseWindow: the entry is gone", classic_alias_window(s3) == NULL && classic_alias_storage(w3) == NULL && classic_alias_count == 0);
	CHECK("CloseWindow: the storage is left readable as it was", memcmp(s3, saved, RECORD) == 0);
	CHECK("CloseWindow: the storage is not a window any more: a trap on it does not reach one", cg_ptr(&env, g(s3)) == s3);
	CHECK("CloseWindow: no routine that Darling lacks is called", unresolved == 0);
	front = w3;
	CHECK("CloseWindow: FrontWindow of a closed window is not the storage", classic_FrontWindow() == w3);
	front = NULL;
	next_window = w1;
	CHECK("a storage is made a window again after CloseWindow", classic_NewWindow(s3, NULL, NULL, 1, 0, NULL, 1, 0) == s3
		&& cg_ptr(&env, g(s3)) == w1 && classic_alias_count == 1 && memcmp(s3, w1, RECORD) == 0);
	classic_CloseWindow(NULL);
	CHECK("CloseWindow of NIL does not touch the table", classic_alias_count == 1);
	classic_CloseWindow(w2);
	CHECK("CloseWindow of a window with no storage is Darling's disposal alone", seen.disposed == w2 && classic_alias_count == 1);

	/* a storage given a second window without a call between, and a window address made again: the newest is the one that counts */
	next_window = w3;
	CHECK("a storage that is reused while it is a window maps to the new window only", classic_NewWindow(s3, NULL, NULL, 1, 0, NULL, 1, 0) == s3
		&& cg_ptr(&env, g(s3)) == w3 && classic_alias_count == 1 && classic_alias_storage(w1) == NULL);
	next_window = w3;
	CHECK("a window address that is made again belongs to the new storage only", classic_NewWindow(s2, NULL, NULL, 1, 0, NULL, 1, 0) == s2
		&& classic_alias_storage(w3) == s2 && classic_alias_window(s3) == NULL && classic_alias_count == 1);
	classic_DisposeWindow(w3);
	CHECK("the table is empty again", classic_alias_count == 0);

	/* more windows than a table of fixed size holds: every one of them is its storage */
	{
		enum { MANY = 200 };
		uint8_t *ws[MANY + 100], *ss[MANY + 100];
		unsigned i, ok = 1, made = 0;
		void *got;

		for (i = 0; i < MANY; i++) {
			ws[i] = make_window((uint8_t)i);
			ss[i] = carve(RECORD);
			next_window = ws[i];
			got = classic_NewWindow(ss[i], NULL, NULL, 1, 0, NULL, 1, 0);
			ok &= got == ss[i] && memcmp(ss[i], ws[i], RECORD) == 0;
		}
		for (i = 0; i < MANY; i++)
			ok &= classic_alias_window(ss[i]) == ws[i] && classic_alias_storage(ws[i]) == ss[i] && cg_ptr(&env, g(ss[i])) == ws[i];
		CHECK("200 windows in their storage: all of them map both ways", ok && classic_alias_count == MANY);

		/* the table cannot grow: the window is not made, and says so by being NIL */
		fail_realloc = 1;
		for (i = MANY; i < MANY + 100 && made == 0; i++) {
			unsigned before = classic_alias_count;

			ws[i] = make_window((uint8_t)i);
			ss[i] = carve(RECORD);
			next_window = ws[i];
			seen.disposed = NULL;
			got = classic_NewWindow(ss[i], NULL, NULL, 1, 0, NULL, 1, 0);
			if (got == NULL)
				made = i;
			else
				ok &= got == ss[i] && classic_alias_count == before + 1;
		}
		fail_realloc = 0;
		CHECK("a table that cannot grow: NewWindow is NIL, not Darling's window", made != 0 && ok);
		CHECK("a table that cannot grow: Darling's window is disposed of and has no entry", made != 0 && seen.disposed == ws[made]
			&& classic_alias_window(ss[made]) == NULL && classic_alias_storage(ws[made]) == NULL);
		CHECK("a table that cannot grow: the earlier windows still map", classic_alias_window(ss[0]) == ws[0] && classic_alias_window(ss[MANY - 1]) == ws[MANY - 1]);
		next_window = ws[made];
		CHECK("a table that can grow again takes the window", classic_NewWindow(ss[made], NULL, NULL, 1, 0, NULL, 1, 0) == ss[made]);
	}

	/* the window definition function of the application gets the storage in its wNew message, whichever call makes the window */
	{
		static struct classic_glue_env wdef_env;
		static struct classic_grafport port_manager;  /* no thePort slot: the window system only asks for the active manager around a definition call */
		uint8_t *ww = make_window(77);
		void *proc = NULL;
		uint32_t cls, attributes;
		unsigned i;
		static const char *const name[4] = { "NewWindow", "GetNewWindow", "NewCWindow", "GetNewCWindow" };
		uint8_t *storage_of_call[4];

		wdef_env = env;
		wdef_env.call68k = mock_call68k;
		classic_grafport_install(&port_manager);
		classic_windows_bind(&wdef_env, low);
		CHECK("the resolver is given to the window system", resolver != NULL);
		{
			/* which path the code of a definition procedure comes by (classic_code_from_zone): over a base with a zone, or 24-bit, the copy in the
			   zone; a 32-bit program without a base keeps Darling's handle */
			static uint8_t some_base;
			uint8_t *const was_base = wdef_env.base;
			const uint32_t was_mask = wdef_env.addr_mask;

			wdef_env.addr_mask = 0;
			wdef_env.base = NULL;
			fake_zone = 1;
			CHECK("resource code: no base, a zone: Darling's handle", !classic_code_from_zone(&wdef_env));
			wdef_env.base = &some_base;
			CHECK("resource code: a base and a zone: the zone's copy", classic_code_from_zone(&wdef_env));
			fake_zone = 0;
			/* the launch refuses a program in a window that has no zone (classic_launch.c); this is only what the helper answers */
			CHECK("resource code: a base and no zone: Darling's handle", !classic_code_from_zone(&wdef_env));
			wdef_env.addr_mask = 0x00FFFFFFu;
			CHECK("resource code: 24-bit addressing: the zone's copy", classic_code_from_zone(&wdef_env));
			wdef_env.base = was_base;
			wdef_env.addr_mask = was_mask;
		}
		CHECK("a definition function of the application's resource chain resolves", resolver && resolver(2 << 4, &proc, &cls, &attributes) == 1 && proc != NULL);
		wdef_proc = (wdef_fn)proc;
		for (i = 0; i < 4; i++)
			storage_of_call[i] = carve(RECORD);
		wind_record = carve(20);
		memset(wind_record, 0, 20);
		classic_put16(wind_record + 8, 2 << 4);  /* the definition ID of a 'WIND' resource */
		for (i = 0; i < 4; i++) {
			char what[128];
			uint8_t *st = storage_of_call[i];

			wdef_arg = 0;
			wdef_calls = 0;
			next_window = ww;
			if (i == 0)
				classic_NewWindow(st, NULL, NULL, 1, 2 << 4, NULL, 1, 0);
			else if (i == 1)
				classic_GetNewWindow(128, st, NULL);
			else if (i == 2)
				classic_NewCWindow(st, NULL, NULL, 1, 2 << 4, NULL, 1, 0);
			else
				classic_GetNewCWindow(129, st, NULL);
			snprintf(what, sizeof what, "%s: the definition function's wNew message names the application's storage", name[i]);
			CHECK(what, wdef_calls == 1 && wdef_arg == g(st));
			CHECK("windowDefProc of the window is the handle of its 'WDEF'", wdef_handle != 0 && classic_get32(st + DEF_PROC) == wdef_handle);
			classic_alias_remove(ww);
		}
		wdef_proc = NULL;

		/* the Window Manager port, and the globals that name it and the desktop region */
		{
			uint8_t *globals = carve(0x10000);
			uint32_t wmgr_port, gray_rgn;
			struct classic_error e;

			classic_windows_bind(&wdef_env, globals);
			find_slot_window = w1;
			front = w2;
			classic_GetWMgrPort(slot);
			CHECK("GetWMgrPort: the port, in the variable and in the global, and the desktop region", classic_get32(slot) == g(w1)
				&& classic_lowmem_address("WMgrPort", 4, &wmgr_port, &e) == CLASSIC_OK && classic_get32(globals + wmgr_port) == g(w1)
				&& classic_lowmem_address("GrayRgn", 4, &gray_rgn, &e) == CLASSIC_OK && classic_get32(globals + gray_rgn) == g(w2));
			classic_GetCWMgrPort(slot);
			CHECK("GetCWMgrPort: the same port", classic_get32(slot) == g(w1));
			front = NULL;
		}
	}

	/* the table is shared with other threads (a callback that runs traps while a trap runs the Toolbox): every call takes the lock, the table
	   is never grown without it, and a thread that looks up while another adds past the growth boundaries finds its entry every time */
	{
		enum { ADDED = 700 };
		pthread_t th;
		unsigned i, before;
		void *got;

		hw = make_window(55);
		hs = carve(RECORD);
		next_window = hw;
		classic_NewWindow(hs, NULL, NULL, 1, 0, NULL, 1, 0);
		before = lock_calls;
		classic_alias_storage(hw);
		CHECK("lock: a lookup of the storage takes the table's lock", lock_calls > before);
		before = lock_calls;
		classic_alias_window(hs);
		CHECK("lock: a lookup of the window takes the table's lock", lock_calls > before);
		before = lock_calls;
		classic_alias_sync();
		CHECK("lock: sync takes the table's lock", lock_calls > before);
		before = lock_calls;
		classic_alias_before();
		CHECK("lock: before takes the table's lock", lock_calls > before);
		before = lock_calls;
		classic_alias_remove(NULL);
		CHECK("lock: remove takes the table's lock", lock_calls > before);
		CHECK("lock: nothing holds the lock after these calls", lock_depth == 0);

		pthread_create(&th, NULL, hammer, NULL);
		while (looks == 0)  /* the other thread is looking before the table starts to grow */
			sched_yield();
		realloc_unlocked = 0;
		for (i = 0; i < ADDED; i++) {
			uint8_t *w = make_window((uint8_t)(i + 5)), *st = carve(RECORD);

			next_window = w;
			got = classic_NewWindow(st, NULL, NULL, 1, 0, NULL, 1, 0);
			if (got != st)
				bad++;
		}
		stop = 1;
		pthread_join(th, NULL);
		CHECK("lock: the table grew while another thread looked", classic_alias_count > 512 && looks > 0);
		CHECK("lock: the table is never grown without its lock", realloc_unlocked == 0);
		CHECK("lock: a thread that looks up while the table grows always finds its entry", bad == 0);
	}

	{
		/* GetAuxWin (Imaging With QuickDraw, Color Window Manager): FALSE and the default auxiliary window record, the same one each time */
		uint8_t out[4], out2[4], **aux, *record, **ctab_handle, *ctab;
		unsigned i;

		memset(out, 0xEE, sizeof out);
		CHECK("GetAuxWin: a window with no color table of its own gives FALSE", classic_GetAuxWin(w1, out) == 0);
		aux = (uint8_t **)(void *)cg_host(&env, classic_get32(out));
		CHECK("GetAuxWin: and the handle of the default record", classic_get32(out) != 0);
		record = *aux;
		CHECK("GetAuxWin: the default record has no owner and no next record", classic_get32(record) == 0 && classic_get32(record + 4) == 0);
		ctab_handle = (uint8_t **)(void *)cg_host(&env, classic_get32(record + 8));
		CHECK("GetAuxWin: its awCTable is a handle", classic_get32(record + 8) != 0);
		ctab = *ctab_handle;
		CHECK("GetAuxWin: the table has the 13 entries of System 7 (ctSize 12)", classic_get16(ctab + 6) == 12);
		for (i = 0; i < 13; i++)
			CHECK("GetAuxWin: the value of each entry is the part code", classic_get16(ctab + 8 + i * 8) == i);
		for (i = 0; i < 5; i++)
			CHECK("GetAuxWin: the first entries are gray",
				classic_get16(ctab + 10 + i * 8) == classic_get16(ctab + 12 + i * 8)
				&& classic_get16(ctab + 12 + i * 8) == classic_get16(ctab + 14 + i * 8));
		CHECK("GetAuxWin: the content and title bar are white, the frame, text and highlight black",
			classic_get16(ctab + 10) == 0xFFFF && classic_get16(ctab + 18) == 0 && classic_get16(ctab + 26) == 0 && classic_get16(ctab + 34) == 0
			&& classic_get16(ctab + 42) == 0xFFFF);
		CHECK("GetAuxWin: another window, and a second call, give the same record", classic_GetAuxWin(w2, out2) == 0
			&& classic_get32(out2) == classic_get32(out) && handles_made == 2);
		CHECK("GetAuxWin: a NIL VAR argument is allowed", classic_GetAuxWin(w1, NULL) == 0);
	}
	test_dialogs();
	test_old_hitoolbox(event);
	test_idle_wait(make_window(88), carve(RECORD), event);
	test_idle_trace(event);
	test_window_idle(event);
	test_idle_work(event);
	test_idle_state_calls(event);
	test_idle_event_calls(event);
	test_front_observer();

	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
