/* SPDX-License-Identifier: GPL-3.0-only */
/* The environment of the bridge routines (cfm_bridge.h) in the real LaunchCFMApp, a process whose guest memory is its own: a
   guest address is a pointer, Darling's QuickDraw is the ppc slice of the QD framework that dlsym finds, and a guest
   routine is called as any function of the process is. Everything here is plain C; the tests run it on the build machine
   with functions of their own in place of QD's and a recording invoke (a guest address is not a pointer there). */
#ifndef CFM_NATIVE_H
#define CFM_NATIVE_H

#include "cfm_bridge.h"
#include "cfm_callable.h"
#include "cfm_upp.h"

/* The routines of QD.h (ApplicationServices/QD/include/QD/QD.h), Dialogs.h and MacWindows.h (HIToolbox) that the bridge needs: their C names, in the order of
   the names in cfm_native.c */
enum cfm_native_qd {
	CFM_NATIVE_GETPORT,       /* void GetPort(GrafPtr *port) */
	CFM_NATIVE_WHITE,         /* Pattern *GetQDGlobalsWhite(Pattern *) and the four after it, likewise */
	CFM_NATIVE_BLACK,
	CFM_NATIVE_GRAY,
	CFM_NATIVE_LTGRAY,
	CFM_NATIVE_DKGRAY,
	CFM_NATIVE_ARROW,         /* Cursor *GetQDGlobalsArrow(Cursor *) */
	CFM_NATIVE_SCREENBITS,    /* BitMap *GetQDGlobalsScreenBits(BitMap *) */
	CFM_NATIVE_INITCURSOR,    /* void InitCursor(void) */
	CFM_NATIVE_SETPORT,       /* void SetPort(GrafPtr) */
	CFM_NATIVE_SETGWORLD,     /* void SetGWorld(CGrafPtr, GDHandle) */
	CFM_NATIVE_SETPORTWINDOWPORT,  /* void SetPortWindowPort(WindowRef), HIToolbox */
	CFM_NATIVE_SETPORTDIALOGPORT,  /* void SetPortDialogPort(DialogRef), HIToolbox */
	CFM_NATIVE_COUNT
};

/* Any function of the process: to be cast to its real type before a call */
typedef void (*cfm_native_fn)(void);

/* A routine of the process by its C name, or NULL if there is none. In the ppc process a routine is below 4 GiB, as
   a guest address (the Carbon ones are passed to cfm_toolbox_source as such). */
typedef cfm_native_fn (*cfm_native_find)(void *ctx, const char *name);

/* Where the trap stubs start in the page at trap_at: the engine's native routines are those from CFM_M68K_FIRST_NATIVE (cfm_m68k.h),
   so the trap stubs follow the 256 below it, which are its exception vectors (cfm_native_m68k.h) */
#define CFM_NATIVE_TRAP_STUBS_AT 512u

struct cfm_native {
	struct cfm_bridge_env env;
	struct cfm_qd_source qd;
	cfm_native_fn qd_fn[CFM_NATIVE_COUNT];
	struct cfm_toolbox_source tb;
	cfm_native_fn tb_fn[CFM_TOOLBOX_CARBON_COUNT];  /* the Carbon routines of cfm_toolbox_carbon_names, in its order */
	uint8_t *block;      /* one page of guest memory: the Zone record, CurApName and the scratch of the Carbon calls */
	uint32_t block_at;   /* its guest address */
	int16_t (*set_gestalt)(uint32_t selector, int32_t value);  /* SetGestaltValue, found at init (the pointer cfm_gestalt_install uses) */
	int has_name;        /* whether CurApName was set from app_path */
	uint8_t *(*get_cur_ap_name)(void);
	uint8_t *(*get_finder_name)(void);
	struct cfm_upp upp;
	struct cfm_callable callable;  /* the converter that CarbonCore's hook calls (cfm_callable.h) */
	struct cfm_callable_hook callable_hook;
	struct cfm_vectors vectors;  /* the transition vectors of the Mach-O function pointers a routine gives to PEF code */
	uint8_t *trap_block;
	uint32_t system_zone_at, trap_at;  /* the guest addresses of the system zone record and of the trap stub area */
	cfm_native_fn loop_fn[3];  /* GetMainEventLoop, InstallEventLoopTimer and RemoveEventLoopTimer, which take and return doubles and are called directly */
	void *vbl_timer;           /* the event loop timer of the vertical retrace tasks, or NULL */
	volatile uint32_t vbl_clock;  /* the ticks that mldr's clock has counted since it started (cfm_native.c, native_vbl_hook_start); 4-byte aligned, which it writes */
	uint32_t vbl_served;       /* the value of vbl_clock when the tasks last ran or the ticks were let go */
	int vbl_hooked;            /* mldr's clock runs: the tasks also run at the program's safe points */
	int vbl_busy;              /* the tasks are running (they do not run inside themselves) */
	uint32_t the_port_at;  /* where InitGraf recorded the application's thePort (cfm_bridge.h): the env's the_port_at */
	char message[400];
};

/* Fills n->env for the bridge routines: the guest memory of this process (an address below the first page, or a range that does not fit 32 bits, is no guest
   memory), the QuickDraw source and InitCursor from the routines that find returns, the descriptor pool over host (it lives
   as long as n, which must last until the process ends: a termination routine can still call CallUniversalProc) and the
   call of guest code. Opens the images of InterfaceLib's group first, so a message can name the one that does not load. Binds
   the Carbon routines of the classic Toolbox calls (cfm_toolbox.h: every name of cfm_toolbox_carbon_names) the same way, and
   gives them one page of guest memory from host->map for the application's zone, CurApName (the base name of app_path, cut
   at 31 bytes; NULL leaves it unset) and the scratch of the Carbon calls. Returns NULL, or a message that names what is
   missing (an image that does not open, a routine find does not have, a page the host cannot
   map, or a host that has no flush); n is then not usable. */
const char *cfm_native_init(struct cfm_native *n, const struct cfm_host *host, cfm_native_find find, void *find_ctx,
	const char *app_path);

/* Calls code as a function of eight word parameters and returns its r3: the call of a guest routine as a Mach-O caller makes it
   (cfm_invoke). Public so that a test can give it a function of the build machine. */
uint32_t cfm_native_call(uint32_t (*code)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t),
	const uint32_t args[CFM_INVOKE_ARGS]);

/* Makes the folder that app_path is in the default volume and directory of the process (HSetVol), as the system makes an application's
   folder the default directory when it launches the application (Inside Macintosh: Files, "The Default Volume"), so that the calls that
   name a file with no volume or directory (FSMakeFSSpec with vRefNum 0 and parentDirID 0, the names of the Standard C library of a
   classic program, GetVol) find the files beside the application whatever the current directory of the process is. A relative app_path
   is taken from the current directory. HSetVol is given the volume and the directory ID, because the path is in UTF-8 and the names of the File Manager's
   Pascal strings are in Mac OS Roman. Returns NULL, or a message if there is no folder to name (the launch goes on without it). */
const char *cfm_native_set_default_directory(struct cfm_native *n, const char *app_path);

/* The find of the launcher: the images of InterfaceLib's group in order (cfm_libmap.h), through host->lookup of the
   cfm_host that ctx points to */
cfm_native_fn cfm_native_find_in_toolbox(void *ctx, const char *name);
/* The calls of PrintCore and Print, the Carbon Printing Manager (the classic layer's Printing Manager asks for them) */
cfm_native_fn cfm_native_find_in_printing(void *ctx, const char *name);
/* The calls of the QuickTime framework (the Movie Toolbox traps of the classic layer) */
cfm_native_fn cfm_native_find_in_quicktime(void *ctx, const char *name);

#endif
