/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic Toolbox state of a PowerPC process, and the classic-only calls that sit on it. These are the parts of the
   Toolbox that Carbon dropped and that therefore have no Carbon function to forward to: working-directory reference
   numbers, heap zones, the trap tables, vertical retrace tasks, the Device Manager and MIDI Manager entry points, and the
   low-memory globals that belong to them. Where Carbon has a routine, the call is made through it (the File Manager's
   FSMakeFSSpec, FSpOpenDF and the rest, the Window Manager's FrontWindow, GetNextWindow and InvalWindowRgn, the Memory
   Manager's NewPtrClear), never reimplemented here.

   The state is one structure per process (a PowerPC process runs one classic application), and the globals it owns live
   in one backing store, the low-memory window of the process (mldr registers it with the PowerPC-only low-memory system
   call, d2834ef2a). The accessors read and write that block, so that an application that reads CurDirStore, SFSaveDisk,
   WindowList, ApplZone, SysZone, TheZone or ROM85 from its fixed address and one that calls LMGetCurDirStore and its
   siblings see the same value. Values in the block and in the guest's records are big endian; the structures here are
   host-endian.

   Nothing here knows the process: the environment of the calls (struct classic_tb_env) says how to reach guest memory,
   Carbon, scratch space and the 60 Hz timer, and the launcher and the tests each give their own. */
#ifndef CLASSIC_TOOLBOX_H
#define CLASSIC_TOOLBOX_H

#include <stddef.h>
#include <stdint.h>

/* Result codes of the Toolbox, as Inside Macintosh gives them */
enum {
	CLASSIC_TB_NOERR = 0,
	CLASSIC_TB_QERR = -1,          /* qErr: the VBL task is not in the queue */
	CLASSIC_TB_VTYPERR = -2,       /* vTypErr: the queue element is not a VBL task */
	CLASSIC_TB_UNIMPERR = -4,      /* unimpErr: unimplemented core routine */
	CLASSIC_TB_CONTROLERR = -17,   /* controlErr: the driver cannot respond to the Control call */
	CLASSIC_TB_BADUNITERR = -21,   /* badUnitErr: the driver reference number does not match the unit table */
	CLASSIC_TB_UNITEMPTYERR = -22, /* unitEmptyErr: the unit table entry is empty */
	CLASSIC_TB_DINSTERR = -26,     /* dInstErr: the driver resource is not found */
	CLASSIC_TB_NSVERR = -35,       /* nsvErr: no such volume */
	CLASSIC_TB_FNFERR = -43,       /* fnfErr: no such file or directory */
	CLASSIC_TB_PARAMERR = -50,     /* paramErr */
	CLASSIC_TB_RFNUMERR = -51,     /* rfNumErr: bad reference number */
	CLASSIC_TB_MEMFULLERR = -108,  /* memFullErr */
	CLASSIC_TB_TMWDOERR = -121,    /* tmwdoErr: too many working directories open */
	CLASSIC_TB_NOTENOUGHMEMORYERR = -620,
	CLASSIC_TB_NOTLOCKEDERR = -623,
};

/* What a call reaches. Every member but timer may be NULL in an environment that lacks it; a call that needs one then
   refuses with a message (the launcher ends the process with it), the way the bridge routines do. */
struct classic_tb_env {
	void *ctx;
	/* The host address of the length bytes at the guest address, or NULL if they are not all guest memory */
	uint8_t *(*guest)(void *ctx, uint32_t address, uint32_t length);
	/* Runs Darling's Carbon routine called name (its C name) with r3 to r10 in args. Returns 0 if Carbon has no such
	   routine, else 1 and its r3 in *r3. */
	int (*carbon)(void *ctx, const char *name, const uint32_t args[8], uint32_t *r3);
	/* length bytes of guest memory that a call may use until it returns (the parameter block of a Carbon call); 0 if
	   there is none */
	uint32_t (*scratch)(void *ctx, uint32_t length);
	/* Starts (on != 0) or stops the 60 Hz timer on the event loop that calls classic_tb_vbl_tick. Returns 0 if the
	   host cannot. */
	int (*timer)(void *ctx, int on);
};

/* ---- low memory ---- */

/* The address of a low-memory global of size bytes, from the generated list (classic_lowmem_address) or, in a test, from a
   table of the addresses Inside Macintosh gives. Returns 0 if there is no such global, or it has another size. */
typedef int (*classic_tb_resolve_fn)(const char *name, uint32_t size, uint32_t *address);

enum { CLASSIC_TB_WD_MAX = 40, CLASSIC_TB_LOCK_MAX = 32 };
/* The first working directory reference number: a negative number far below the volume reference numbers (the boot volume is
   -100) and counting up. GUESS TB1. */
enum { CLASSIC_TB_WD_FIRST = -32767 };

struct classic_tb_wd {
	int16_t ref;     /* 0 for a free slot */
	int16_t vref;    /* the volume reference number */
	int32_t dir;     /* the directory ID */
	int32_t proc;    /* the working directory's user identifier */
};

/* One entry of the trap tables as the launcher's generated list gives it */
struct classic_tb_trap {
	const char *name;      /* the Multiversal name of the trap */
	uint16_t index;        /* the slot in its table */
	uint8_t toolbox;       /* 1: the Toolbox table (1024 slots), 0: the OS table (256) */
	uint8_t present;       /* 0: the trap does not exist on the reported System (it shares _Unimplemented's address) */
};
enum { CLASSIC_TB_OS_SLOTS = 256, CLASSIC_TB_TOOL_SLOTS = 1024 };

struct classic_tb {
	uint8_t *lowmem;  /* the host address of low-memory address 0 (the window's backing store), or NULL */
	classic_tb_resolve_fn resolve;  /* the list the block was bound with */
	uint16_t at_cur_dir_store, at_sf_save_disk, at_window_list, at_rom85, at_appl_zone, at_sys_zone, at_the_zone,
		at_wmgr_port, at_vbl_queue;
	uint32_t appl_zone, sys_zone;  /* the guest addresses of the two zone records */
	uint32_t default_aux_win;      /* the handle of the default auxiliary window record (GetAuxWin), 0 until it is first asked for */
	struct classic_tb_wd wds[CLASSIC_TB_WD_MAX];
	struct { uint32_t page, count; } locked[CLASSIC_TB_LOCK_MAX];  /* LockMemory's page ranges: first page and page count */
	/* the trap tables: the address each slot answers, and the list that says which slots exist */
	const struct classic_tb_trap *traps;
	size_t ntraps;
	uint32_t trap_base;                        /* the guest address of the trap stub area, 0 if there is none */
	uint32_t os_table[CLASSIC_TB_OS_SLOTS];
	uint32_t tool_table[CLASSIC_TB_TOOL_SLOTS];
	int traps_built;
	/* the device, VBL and MIDI managers */
	int timer_on;
	uint8_t vbl_fallback[10];                  /* the VBL queue header when there is no low-memory block to hold it */
	uint8_t *vbl_header;                       /* VBLQueue in a 68k program's low memory, when the block is not the one bound above */
	uint32_t vbl_system;                       /* the element that is in the queue from the start, or 0 */
};

/* The page size LockMemory and UnlockMemory round to (the Virtual Memory Manager's) */
enum { CLASSIC_TB_VM_PAGE = 4096 };

/* Starts from nothing. */
void classic_tb_init(struct classic_tb *tb);
/* The state of this process (one classic application runs in a process): the launcher binds it, the bridge routines read it. */
struct classic_tb *classic_tb_process(void);
/* The traps of the generated list (classic_traps.h), which the launcher passes to classic_tb_set_traps: NULL and 0 where the list is
   not generated. */
const struct classic_tb_trap *classic_trap_list(size_t *count);

/* Binds the low-memory globals to their addresses in block, a 64 KiB block that stands for the addresses below 0x10000.
   Returns NULL, or the message that says which global resolve does not know. */
const char *classic_tb_bind_lowmem(struct classic_tb *tb, uint8_t *block, classic_tb_resolve_fn resolve);

/* The global of that name and size in the bound block; NULL before the block is bound or for a name the list lacks */
uint8_t *classic_tb_global(const struct classic_tb *tb, const char *name, uint32_t size);

/* The guest addresses of the application zone record and the system zone record. Stores them and, when the low-memory block is
   bound, ApplZone, SysZone and TheZone with them (TheZone is the application zone until SetZone says otherwise). */
void classic_tb_set_zones(struct classic_tb *tb, uint32_t appl_zone, uint32_t sys_zone);
/* Keeps the VBL queue in the header at `header` (VBLQueue of the program's low memory), which is made empty. */
void classic_tb_set_vbl_header(struct classic_tb *tb, uint8_t *header);
/* Moves the queue to the header at `header`, with what it holds: the links are guest addresses, so they stay as they are.
   Called from the thread that runs the tasks (there is no lock): VInstall and VRemove on another thread could lose a change between the copy and the switch. */
void classic_tb_move_vbl_header(struct classic_tb *tb, uint8_t *header);
/* Puts the system's own element (guest address task, at host, 14 bytes) at the head of the queue of classic_tb_set_vbl_header. */
void classic_tb_set_vbl_system_task(struct classic_tb *tb, uint32_t task, uint8_t *host);
/* The host address of the VBL queue header that VInstall and VRemove keep (qFlags, qHead, qTail: 10 bytes): what GetVBLQHdr returns */
uint8_t *classic_tb_vbl_queue_header(struct classic_tb *tb);

/* The trap tables: the list says which slots exist, base is the guest address of the stub area (2 bytes per slot, the even addresses a
   68K routine has, and one for _Unimplemented: CLASSIC_TB_STUB_BYTES in all; the odd address after a trap's stands for its routine
   descriptor, which NewRoutineDescriptor of the trap's address with the 68K instruction set makes). Builds the tables. */
enum { CLASSIC_TB_STUB_BYTES = 2 * (1 + CLASSIC_TB_OS_SLOTS + CLASSIC_TB_TOOL_SLOTS) };
enum { CLASSIC_TB_STUB_AREA_BYTES = CLASSIC_TB_STUB_BYTES };
void classic_tb_set_traps(struct classic_tb *tb, const struct classic_tb_trap *traps, size_t ntraps, uint32_t base);

/* The folder that the program was launched from, in which Standard File starts (Inside Macintosh: Files, Standard File Package, "Setting the
   Current Directory"): a default directory that the program sets before its first dialog does not change that. The launcher tells it; until
   then, and in a host that does not, it is 0, 0. */
void classic_tb_set_launch_directory(int16_t vol, int32_t dir);
int classic_tb_launch_directory(int16_t *vol, int32_t *dir);

/* Standard File's globals start as the folder of the launch, else as the default directory: SFSaveDisk the negative of its volume's reference
   number, CurDirStore its directory ID. They are set when the first accessor asks, if both are still 0 (Standard File itself sets them after each dialog). */
const char *classic_tb_start_standard_file(struct classic_tb *tb, const struct classic_tb_env *env);

/* The accessors of the low-memory globals (LMGetCurDirStore and its siblings read these). With no block bound they answer 0. */
int32_t classic_tb_cur_dir_store(const struct classic_tb *tb);
int16_t classic_tb_sf_save_disk(const struct classic_tb *tb);
int16_t classic_tb_rom85(const struct classic_tb *tb);
uint32_t classic_tb_the_zone(const struct classic_tb *tb);
uint32_t classic_tb_window_list_cached(const struct classic_tb *tb);
/* The Window Manager says the front of its list of windows changed: front (a WindowPtr, 0 for none) is what the program reads as
   WindowList in low memory. Nothing happens before the low-memory block is bound. */
void classic_tb_note_window_list(struct classic_tb *tb, uint32_t front);

/* ---- the calls; each returns NULL, or the message that says the environment cannot make the call ---- */

/* Memory Manager */
const char *classic_tb_new_ptr_sys_clear(struct classic_tb *tb, const struct classic_tb_env *env, int32_t size, uint32_t *ptr);
const char *classic_tb_lock_memory(struct classic_tb *tb, uint32_t address, uint32_t count, int32_t *err);
const char *classic_tb_unlock_memory(struct classic_tb *tb, uint32_t address, uint32_t count, int32_t *err);
uint32_t classic_tb_get_zone(const struct classic_tb *tb);

/* GetAuxWin(theWindow, VAR awHndl): Boolean, as classic_GetAuxWin (classic_windows.c) answers it for a 68k launch: FALSE, and the handle of
   the default auxiliary window record in *awHndl (the guest address of the VAR parameter), the record being made on first use from Carbon's
   NewHandleClear. Returns NULL, or why the call could not be served; *answer is the Boolean. */
const char *classic_tb_get_aux_win(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t window, uint32_t handle_out, uint32_t *answer);
void classic_tb_set_zone(struct classic_tb *tb, uint32_t zone);
uint32_t classic_tb_system_zone(const struct classic_tb *tb);

/* File Manager (the default volume and working directories) */
const char *classic_tb_open_wd(struct classic_tb *tb, const struct classic_tb_env *env, int16_t vref, int32_t dir, int32_t proc,
	uint32_t wd_out, int32_t *err);
const char *classic_tb_close_wd(struct classic_tb *tb, int16_t wd, int32_t *err);
/* The reference number that stands for directory dir of volume vol for the user proc, as OpenWD gives it: a working directory of the table
   (made if there is none), or the volume reference number for the root directory. 0 when the table is full. For the Standard File
   Package, whose reply names the directory of the chosen file this way. */
int16_t classic_tb_wd_ref(struct classic_tb *tb, int16_t vol, int32_t dir, int32_t proc);
const char *classic_tb_get_wd_info(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t pb, int32_t *err);
/* The working directory that the reference number ref stands for: 1, with its volume, directory ID and user identifier, or 0 when ref is not
   an open working directory. For the old-style File Manager calls of a 68K program (classic_files.h), which name a directory this way. */
int classic_tb_wd_lookup(const struct classic_tb *tb, int16_t ref, int16_t *vol, int32_t *dir, int32_t *proc);
/* Whether ref is in the range of working directory reference numbers (open or not) */
int classic_tb_is_wd_ref(int16_t ref);
/* The reference number of an open working directory for directory dir of volume vol, of any user; 0 if there is none. */
int classic_tb_wd_for_dir(struct classic_tb *tb, int16_t vol, int32_t dir);
/* What PBGetWDInfo answers, on plain values: for the working directory vref names (index 0) or the index-th open one (on vref's volume when
   that is not 0). def_vol and def_dir are the default volume and directory. Returns the result code; on noErr *answer_vref is the reference
   number the call answers in ioVRefNum, and *vol, *dir and *proc the volume, directory and user identifier. */
int32_t classic_tb_wd_info(struct classic_tb *tb, int16_t vref, int16_t index, int16_t def_vol, int32_t def_dir, int16_t *answer_vref,
	int16_t *vol, int32_t *dir, int32_t *proc);
const char *classic_tb_get_vol(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t name, uint32_t vref_out, int32_t *err);
const char *classic_tb_set_vol(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t name, int16_t vref, int32_t *err);
/* FSOpen, FSDelete, GetFInfo, SetFInfo, Rename, SetFLock and RstFLock: name and vref as the call has them, arg the pointer the call's third parameter holds */
const char *classic_tb_create(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t name, int16_t vref, uint32_t creator,
	uint32_t file_type, int32_t *err);
/* Rename(oldName, vRefNum, newName) is the same call with the new name as arg; SetFLock and RstFLock take no arg */
enum classic_tb_file_call { CLASSIC_TB_FSOPEN, CLASSIC_TB_FSDELETE, CLASSIC_TB_GETFINFO, CLASSIC_TB_SETFINFO, CLASSIC_TB_RENAME, CLASSIC_TB_SETFLOCK,
	CLASSIC_TB_RSTFLOCK };
const char *classic_tb_file_call(struct classic_tb *tb, const struct classic_tb_env *env, enum classic_tb_file_call which,
	uint32_t name, int16_t vref, uint32_t arg, int32_t *err);
const char *classic_tb_pb_delete(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t pb, int32_t *err);

/* Device Manager */
const char *classic_tb_open_driver(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t name, uint32_t ref_out, int32_t *err);
int32_t classic_tb_close_driver(struct classic_tb *tb, int16_t ref);
const char *classic_tb_pb_control(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t pb, int32_t *err);

/* Operating System Utilities */
const char *classic_tb_sys_environs(const struct classic_tb_env *env, int16_t version, uint32_t world, int32_t *err);

/* Trap Manager. A trap number or word is masked to the table's index as the glue does (10 bits for the Toolbox table, 8 for
   the OS table). The "kind" of NGetTrapAddress is 0 for OSTrap and 1 for ToolTrap, as in Traps.h. */
uint32_t classic_tb_get_trap_address(struct classic_tb *tb, uint16_t trap, int kind);
void classic_tb_set_trap_address(struct classic_tb *tb, uint32_t address, uint16_t trap, int kind);
/* The trap a guest address stands for: its table and slot and its name, or 0 if the address is not one of the stubs. */
const struct classic_tb_trap *classic_tb_trap_of_address(const struct classic_tb *tb, uint32_t address);
/* The routine descriptor that stands for the trap at address (a stub address), and the trap a descriptor stands for. 0 / NULL if there
   is none: the address is not a trap's, or the descriptor is not one of these. */
uint32_t classic_tb_descriptor_of_trap(const struct classic_tb *tb, uint32_t address);
const struct classic_tb_trap *classic_tb_trap_of_descriptor(const struct classic_tb *tb, uint32_t descriptor);
/* The address _Unimplemented answers */
uint32_t classic_tb_unimplemented_address(const struct classic_tb *tb);

/* Vertical Retrace Manager. The queue is VBLQueue in low memory, linked through the tasks' qLink fields in guest memory.
   run is called for a task whose count is down to 1, with the task's guest address and the address in its vblAddr; it calls
   classic_tb_vbl_claim when the routine can run, and returns nonzero to go on. */
typedef int (*classic_tb_vbl_run_fn)(void *ctx, uint32_t task, uint32_t proc);
const char *classic_tb_vinstall(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t task, int32_t *err);
const char *classic_tb_vremove(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t task, int32_t *err);
/* The last step of the countdown, when nothing can come between it and the task's routine: *claimed says that the count reached 0 now and the
   routine must run. A task that was removed while it waited to run must not run, and keeps its count, so that it runs when it is installed
   again: the decrement and the call are one interrupt (Inside Macintosh: Processes, "Vertical Retrace Manager"). */
/* NULL, or what is wrong with the queue (a loop, a link outside guest memory) */
const char *classic_tb_vbl_claim(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t task, int *claimed);
/* One 60 Hz tick: every task with a nonzero vblCount counts down and runs when it reaches zero (the task may reload it) */
void classic_tb_vbl_tick(struct classic_tb *tb, const struct classic_tb_env *env, classic_tb_vbl_run_fn run, void *run_ctx);

/* Window Manager */
const char *classic_tb_window_list(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t *list);
const char *classic_tb_calc_vis(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t window);
const char *classic_tb_calc_vis_behind(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t start, uint32_t clobbered);
const char *classic_tb_paint_one(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t window, uint32_t clobbered);
const char *classic_tb_paint_behind(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t start, uint32_t clobbered);
const char *classic_tb_get_wmgr_port(struct classic_tb *tb, const struct classic_tb_env *env, uint32_t port_out);

/* MIDI Manager: there is no MIDI Manager driver and no MIDI hardware. Signing in and adding a port fail with unimpErr, the
   routine that has no function behind it; the two calls that return nothing do nothing. GUESS TB5. */
int32_t classic_tb_midi_sign_in(void);
int32_t classic_tb_midi_add_port(void);

#endif
