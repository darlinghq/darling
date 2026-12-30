/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* See cfm_records.h. A guest address is a host address in this process. */
#define _DARWIN_C_SOURCE
#include "cfm_records.h"

#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "cfm_appheap.h"
#include "cfm_codepool.h"
#include "cfm_trap_export.h"
#include "classic_be.h"
#include "classic_glue.h"
#include "classic_late.h"
#include "classic_menus.h"
#include "classic_windows.h"

#define MAX_WRAPPED 0x7FF0u  /* the index of a thunk is the immediate of a li */

enum { PORT_BITS = 2, UPDATE_EVT = 6, ACTIVATE_EVT = 8, EVENT_SIZE = 16 };

static int classic_program;
static int main_thread_known;
static pthread_t main_thread;

void cfm_records_set_classic(void *ctx, int classic)
{
	(void)ctx;
	classic_program = classic;
	main_thread = pthread_self();
	main_thread_known = 1;
	classic_window_release_storage = cfm_appheap_release;
}

/* The records are the program's: a routine that another thread runs meanwhile (a completion routine of the Sound Manager) does not take or refresh
   them, as the program may be in the middle of writing one; the pointers it passes are translated all the same. The program runs on the main
   thread, or on a thread that the Thread Manager gave the processor to, while the application's thread is not the running one (Inside Macintosh:
   Processes, "Thread Manager": one thread of the application runs at a time). GUESS: WR3 */
CLASSIC_LATE(int16_t, GetThreadState, (uint32_t thread, uint16_t *state), (thread, state))

static int is_program(void)
{
	enum { APPLICATION_THREAD = 2, RUNNING_STATE = 2 };
	uint16_t state = RUNNING_STATE;

	if (!main_thread_known || pthread_equal(pthread_self(), main_thread))
		return main_thread_known;
	return GetThreadState(APPLICATION_THREAD, &state) == 0 && state != RUNNING_STATE;
}

cfm_routine cfm_records_routine(const char *name)
{
	classic_ppcmem_fn menu;

	if (!classic_program)
		return NULL;
	/* A MenuHandle of a classic program is a MenuInfo record, for the program's imports and for the Toolbox traps of its 68K code alike. A
	   disposed handle goes through the Memory Manager that serves the caller (launchcfmapp.c puts the menu's part in front of it). */
	menu = strcmp(name, "DisposeHandle") != 0 ? classic_menu_cfm_routine(name, NULL) : NULL;
	return menu != NULL ? (cfm_routine)menu : (cfm_routine)classic_window_cfm_routine(name);
}

/* ---- which parameters are windows ---- */

/* The calls that are not traps (they came with Mac OS 8 and the shared libraries of the Appearance, Control, Window and Drag Managers, QuickTime
   and OpenGL, whose names the generated list of traps does not have), with their parameters as cfm_trap_signature gives them: w a window, a dialog
   or a port, W the address of one, e an event record, . anything else. The end of the list may be left out. */
static const struct { const char *name, *kinds; } not_traps[] = {
	/* Control Manager */
	{ "CreateRootControl", "w" }, { "GetRootControl", "w" }, { "AdvanceKeyboardFocus", "w" }, { "ReverseKeyboardFocus", "w" },
	{ "ClearKeyboardFocus", "w" }, { "GetKeyboardFocus", "w" }, { "SetKeyboardFocus", "w" }, { "FindControlUnderMouse", ".w" },
	{ "IdleControls", "w" }, { "AutoEmbedControl", ".w" }, { "DumpControlHierarchy", "w" }, { "HandleControlClick", "" },
	{ "HandleControlKey", "" }, { "DrawControlInCurrentPort", "" }, { "SetControlVisibility", "" }, { "ActivateControl", "" },
	{ "DeactivateControl", "" }, { "EmbedControl", "" },
	/* Dialog Manager */
	{ "AppendDITL", "w" }, { "CountDITL", "w" }, { "ShortenDITL", "w" }, { "AppendDialogItemList", "w" }, { "AutoSizeDialog", "w" },
	{ "GetDialogItemAsControl", "w" }, { "MoveDialogItem", "w" }, { "SizeDialogItem", "w" }, { "NewFeaturesDialog", ".....w" },
	{ "SetDialogTimeout", "w" }, { "GetDialogTimeout", "w" }, { "SetModalDialogEventMask", "w" }, { "GetModalDialogEventMask", "w" },
	{ "StdFilterProc", "we" }, { "DialogCut", "w" }, { "DialogCopy", "w" }, { "DialogPaste", "w" }, { "DialogDelete", "w" },
	{ "GetDialogWindow", "w" }, { "GetDialogFromWindow", "w" }, { "GetDialogPort", "w" }, { "GetDialogTextEditHandle", "w" },
	{ "GetDialogDefaultItem", "w" }, { "GetDialogCancelItem", "w" }, { "GetDialogKeyboardFocusItem", "w" }, { "SetPortDialogPort", "w" },
	{ "StandardAlert", "" },
	/* Window Manager */
	{ "FrontNonFloatingWindow", "" }, { "ShowFloatingWindows", "" }, { "HideFloatingWindows", "" }, { "AreFloatingWindowsVisible", "" },
	{ "ActivateWindow", "w" }, { "IsWindowActive", "w" }, { "IsValidWindowPtr", "w" }, { "SetWindowKind", "w" }, { "GetWindowKind", "w" },
	{ "GetWindowClass", "w" }, { "GetWindowAttributes", "w" }, { "ChangeWindowAttributes", "w" }, { "GetWindowPort", "w" },
	{ "GetWindowFromPort", "w" }, { "SetPortWindowPort", "w" }, { "GetNextWindow", "w" }, { "GetFrontWindowOfClass", "" },
	{ "GetNextWindowOfClass", "w" }, { "SetWindowModified", "w" }, { "IsWindowModified", "w" }, { "SetWindowProxyFSSpec", "w" },
	{ "GetWindowProxyFSSpec", "w" }, { "SetWindowProxyAlias", "w" }, { "GetWindowProxyAlias", "w" }, { "SetWindowProxyIcon", "w" },
	{ "GetWindowProxyIcon", "w" }, { "SetWindowProxyCreatorAndType", "w" }, { "RemoveWindowProxy", "w" }, { "BeginWindowProxyDrag", "w" },
	{ "EndWindowProxyDrag", "w" }, { "TrackWindowProxyDrag", "w" }, { "TrackWindowProxyFromExistingDrag", "w" },
	{ "HiliteWindowFrameForDrag", "w" }, { "IsWindowPathSelectClick", "we" }, { "WindowPathSelect", "w" }, { "TransitionWindow", "w" },
	{ "SetWindowContentColor", "w" }, { "GetWindowContentColor", "w" }, { "SetWindowContentPattern", "w" },
	{ "GetWindowContentPattern", "w" }, { "SetWindowProperty", "w" }, { "GetWindowProperty", "w" }, { "GetWindowPropertySize", "w" },
	{ "RemoveWindowProperty", "w" }, { "RepositionWindow", "ww" }, { "SetWindowBounds", "w" }, { "GetWindowBounds", "w" },
	{ "MoveWindowStructure", "w" }, { "InvalWindowRect", "w" }, { "InvalWindowRgn", "w" }, { "ValidWindowRect", "w" },
	{ "ValidWindowRgn", "w" }, { "IsWindowInStandardState", "w" }, { "ZoomWindowIdeal", "w" }, { "GetWindowIdealUserState", "w" },
	{ "SetWindowIdealUserState", "w" }, { "GetWindowGreatestAreaDevice", "w" }, { "ConstrainWindowToScreen", "w" },
	{ "GetWindowStructureWidths", "w" }, { "ScrollWindowRect", "w" }, { "ScrollWindowRegion", "w" }, { "CloneWindow", "w" },
	{ "GetWindowOwnerCount", "w" }, { "ReleaseWindow", "w" }, { "SetWindowClass", "w" }, { "SetUserFocusWindow", "w" },
	{ "GetUserFocusWindow", "" }, { "IsWindowVisible", "w" }, { "IsWindowHilited", "w" }, { "ToggleDrawer", "w" },
	/* the low-memory globals that hold a window or a port */
	{ "LMGetWindowList", "" }, { "LMSetWindowList", "w" }, { "LMGetGhostWindow", "" }, { "LMSetGhostWindow", "w" }, { "LMGetCurActivate", "" },
	{ "LMSetCurActivate", "w" }, { "LMGetCurDeactive", "" }, { "LMSetCurDeactive", "w" }, { "LMGetWMgrPort", "" }, { "LMSetWMgrPort", "w" },
	/* QuickDraw, the Palette Manager, the List Manager, the Text Services Manager, the Help Manager */
	{ "SetPalette", "w" }, { "QDFlushPortBuffer", "w" }, { "CreateNewPort", "" }, { "TSMEvent", "e" }, { "IsShowContextualMenuClick", "e" },
	{ "HMSetWindowHelpContent", "w" }, { "HMGetWindowHelpContent", "w" }, { "SetThemeWindowBackground", "w" },
	/* the movie controllers and OpenGL */
	{ "MCSetMovie", "..w" }, { "MCNewAttachedController", "..w" }, { "MCIsPlayerEvent", ".e" }, { "MCDraw", ".w" }, { "MCActivate", ".w" },
	{ "MCClick", ".w" }, { "MCGetWindowRgn", ".w" }, { "MCSetControllerPort", ".w" }, { "MCGetControllerPort", "" }, { "MCKey", "" },
	{ "MCIdle", "" }, { "MCDoAction", "" }, { "MoviesTask", "" },
	{ "aglSetDrawable", ".w" }, { "aglGetDrawable", "" },
};

static int signature_of(const char *name, struct cfm_records_signature *s)
{
	size_t i;
	enum cfm_trap_class c;

	memset(s, 0, sizeof *s);
	for (i = 0; i < sizeof not_traps / sizeof not_traps[0]; i++)
		if (strcmp(not_traps[i].name, name) == 0) {
			strncpy(s->kinds, not_traps[i].kinds, sizeof s->kinds);
			s->sync = 1;
			return 1;
		}
	c = cfm_trap_signature(name, s->kinds);
	s->sync = c == CFM_TRAP_TOOLBOX;
	return c == CFM_TRAP_TOOLBOX || c == CFM_TRAP_ASKS_RECORD;
}

/* ---- the translation ---- */

/* GUESS: when the records are taken from the storage and refreshed, WR1 */

uint32_t cfm_records_guest(uint32_t window)
{
	void *storage = classic_alias_count && window != 0 ? classic_alias_storage((const void *)(uintptr_t)window) : NULL;

	return storage != NULL ? (uint32_t)(uintptr_t)storage : window;
}

static uint32_t to_native(uint32_t pointer)
{
	void *native = pointer != 0 ? classic_alias_pointer((const void *)(uintptr_t)pointer) : NULL;

	return native != NULL ? (uint32_t)(uintptr_t)native : pointer;
}

/* The message of an update or activate event is the window (Inside Macintosh: Macintosh Toolbox Essentials, "The Event Record") */
static int event_message(uint32_t event, uint32_t (*map)(uint32_t))
{
	uint8_t *e = (uint8_t *)(uintptr_t)event;
	uint32_t was, now;

	if (e == NULL || (classic_get16(e) != UPDATE_EVT && classic_get16(e) != ACTIVATE_EVT))
		return 0;
	was = classic_get32(e + 2);
	now = map(was);
	if (now == was)
		return 0;
	classic_put32(e + 2, now);
	return 1;
}

static void before(const struct cfm_records_signature *s, uint32_t args[8])
{
	unsigned i;

	if (s->sync && is_program())
		classic_alias_before();
	for (i = 0; i < 8; i++) {
		if (s->kinds[i] == 'w')
			args[i] = to_native(args[i]);
		else if (s->kinds[i] == 'e')
			event_message(args[i], to_native);
	}
}

static uint32_t after(const struct cfm_records_signature *s, const uint32_t args[8], uint32_t result)
{
	unsigned i;

	for (i = 0; i < 8; i++) {
		if (s->kinds[i] == 'W' && args[i] != 0)
			classic_put32((uint8_t *)(uintptr_t)args[i], cfm_records_guest(classic_get32((const uint8_t *)(uintptr_t)args[i])));
		else if (s->kinds[i] == 'e')
			event_message(args[i], cfm_records_guest);
	}
	if (s->sync && is_program())
		classic_alias_sync();
	return cfm_records_guest(result);
}

void cfm_records_before(struct cfm_records_signature *signature, const char *name, uint32_t args[8])
{
	if (classic_program && classic_alias_count && signature_of(name, signature))
		before(signature, args);
	else
		memset(signature, 0, sizeof *signature);
}

uint32_t cfm_records_after(const struct cfm_records_signature *signature, const uint32_t args[8], uint32_t result)
{
	return classic_program && classic_alias_count ? after(signature, args, result) : result;
}

void cfm_records_trap_before(void)
{
	if (classic_program && classic_alias_count && is_program())
		classic_alias_before();
}

void cfm_records_trap_after(void)
{
	if (classic_program && classic_alias_count && is_program())
		classic_alias_sync();
}

/* ---- the thunks ---- */

static struct wrapped { uint32_t target; struct cfm_records_signature signature; } *imports;
static unsigned import_count, import_capacity;
static struct cfm_codepool pool;
static uint32_t callback_entry;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

/* Where the 16-bit displacement of a load is signed, the high half of an address is one more when the low half is negative */
#define HA(address) (((address) + 0x8000u) >> 16 & 0xFFFFu)
#define LO(address) ((address) & 0xFFFFu)

static unsigned jump(uint32_t *w, uint32_t address)
{
	w[0] = 0x3D800000u | address >> 16;      /* lis r12,hi16(address) */
	w[1] = 0x618C0000u | LO(address);        /* ori r12,r12,lo16(address) */
	w[2] = 0x7D8903A6u;                      /* mtctr r12 */
	w[3] = 0x4E800420u;                      /* bctr */
	return 4;
}

#if defined(__ppc__)
extern void cfm_records_import_entry(void);
extern void cfm_records_callback(void);
#endif

int cfm_records_wrap(const struct cfm_host *host, const char *library, const char *name, uint32_t target, uint32_t *wrapped)
{
#if defined(__ppc__)
	const uint32_t count_at = (uint32_t)(uintptr_t)&classic_alias_count;
	struct cfm_records_signature s;
	uint32_t w[13];
	unsigned n = 0, i;
	int ok = 0;

	/* the C libraries have names of their own */
	if (!classic_program || strcmp(library, "StdCLib") == 0 || strcmp(library, "MathLib") == 0 || !signature_of(name, &s))
		return 0;
	pthread_mutex_lock(&lock);
	i = import_count;
	if (i == import_capacity && i < MAX_WRAPPED) {
		unsigned capacity = import_capacity != 0 ? 2 * import_capacity : 256;
		struct wrapped *grown = realloc(imports, capacity * sizeof *grown);

		if (grown != NULL) {
			imports = grown;
			import_capacity = capacity;
		}
	}
	if (i < import_capacity && i < MAX_WRAPPED) {
		imports[i] = (struct wrapped){ target, s };
		import_count++;
		w[n++] = 0x3D800000u | HA(count_at);  /* lis r12,ha16(classic_alias_count) */
		w[n++] = 0x818C0000u | LO(count_at);  /* lwz r12,lo16(classic_alias_count)(r12) */
		w[n++] = 0x2C0C0000u;                 /* cmpwi r12,0 */
		w[n++] = 0x40820014u;                 /* bne .+20: the program has a window in storage of its own */
		n += jump(w + n, target);
		w[n++] = 0x39600000u | i;             /* li r11,index */
		n += jump(w + n, (uint32_t)(uintptr_t)cfm_records_import_entry);
		if (pool.host == NULL)
			cfm_codepool_init(&pool, host);
		ok = cfm_codepool_put(&pool, w, n, wrapped);
	}
	pthread_mutex_unlock(&lock);
	return ok;
#else
	(void)host; (void)library; (void)name; (void)target; (void)wrapped;
	return 0;
#endif
}

uint32_t cfm_records_callback_entry(const struct cfm_host *host)
{
#if defined(__ppc__)
	const uint32_t count_at = (uint32_t)(uintptr_t)&classic_alias_count, slow = (uint32_t)(uintptr_t)cfm_records_callback;

	pthread_mutex_lock(&lock);
	if (callback_entry == 0) {
		const uint32_t w[] = {
			0x3D600000u | HA(count_at),   /* lis r11,ha16(classic_alias_count) */
			0x816B0000u | LO(count_at),   /* lwz r11,lo16(classic_alias_count)(r11) */
			0x2C0B0000u,                  /* cmpwi r11,0 */
			0x40820014u,                  /* bne .+20 */
			0x800C0000u,                  /* lwz r0,0(r12) */
			0x804C0004u,                  /* lwz r2,4(r12) */
			0x7C0903A6u,                  /* mtctr r0 */
			0x4E800420u,                  /* bctr */
			0x3D600000u | slow >> 16,     /* lis r11,hi16(cfm_records_callback) */
			0x616B0000u | LO(slow),       /* ori r11,r11,lo16(cfm_records_callback) */
			0x7D6903A6u,                  /* mtctr r11 */
			0x4E800420u,                  /* bctr */
		};

		if (pool.host == NULL)
			cfm_codepool_init(&pool, host);
		if (!cfm_codepool_put(&pool, w, sizeof w / sizeof w[0], &callback_entry))
			callback_entry = 0;
	}
	pthread_mutex_unlock(&lock);
	return callback_entry;
#else
	(void)host;
	return 0;
#endif
}

/* ---- calls into the program ---- */

/* The event record that a filter procedure is given is a variable of Darling's dialog loop, on this thread's stack: whether an argument, whose
   type is not known here, points at such a record is asked only of the part of the stack that is in use */
static int in_stack(const void *frame, uint32_t address)
{
	uintptr_t top = (uintptr_t)pthread_get_stackaddr_np(pthread_self());

	return (address & 1u) == 0 && address > (uintptr_t)frame && address < top && top - address >= EVENT_SIZE;
}

/* The parameters of the program's routine are not typed here. A register that holds the address of Darling's window can only be that window: the
   program is never given the address in any other way, so no value of its own equals it. GUESS: WR2 */
static uint32_t enter_program(struct cfm_records_frame *f)
{
	unsigned i;

	if (is_program())
		classic_alias_sync();
	f->event = 0;
	for (i = 0; i < 8; i++) {
		uint32_t arg = f->gpr[i], guest = cfm_records_guest(arg);

		if (guest == arg && arg > PORT_BITS) {  /* the portBits of a window's port */
			guest = cfm_records_guest(arg - PORT_BITS);
			guest = guest != arg - PORT_BITS ? guest + PORT_BITS : arg;
		}
		f->gpr[i] = guest;
		if (f->event == 0 && in_stack(f, arg) && event_message(arg, cfm_records_guest))
			f->event = arg;
	}
	return classic_get32((const uint8_t *)(uintptr_t)f->vector);
}

uint32_t cfm_records_enter(struct cfm_records_frame *f)
{
	struct wrapped w;

	if (f->vector != 0)
		return enter_program(f);
	pthread_mutex_lock(&lock);
	w = imports[f->index];
	pthread_mutex_unlock(&lock);
	before(&w.signature, f->gpr);
	return w.target;
}

void cfm_records_leave(struct cfm_records_frame *f)
{
	struct wrapped w;

	if (f->vector != 0) {
		if (f->event != 0)
			event_message(f->event, to_native);
		if (is_program())
			classic_alias_before();
		return;
	}
	pthread_mutex_lock(&lock);
	w = imports[f->index];
	pthread_mutex_unlock(&lock);
	f->result[0] = after(&w.signature, f->gpr, f->result[0]);
}
