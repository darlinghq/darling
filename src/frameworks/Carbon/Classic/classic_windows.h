/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* A window in the application's own storage. NewWindow and GetNewWindow take a pointer to the storage of the window record (wStorage) and
   return it as the window (Macintosh Toolbox Essentials, "The Window Manager": a NIL wStorage has the Window Manager allocate the record
   in the heap); the application keeps the pointer, passes it to every call that takes a window, and gets it back in events. Darling's window
   is a record of its own, so the classic layer keeps a table from the application's storage to Darling's window (classic_glue.h): a pointer that the
   application passes is Darling's window where it is a storage (cg_ptr), the calls that give a window back give the
   storage, and the first 156 bytes of the window (the WindowRecord; 170, the DialogRecord, for a dialog in dStorage) are copied to the storage after
   each trap, for the application that reads the fields from its storage (GUESS WS1 and CD1 say which of the fields that the application wrote into the
   storage are written back). A PowerPC program of InterfaceLib has the same table through the wrappers of its imports (LaunchCFMApp, cfm_records.c). */
#ifndef CLASSIC_WINDOWS_H
#define CLASSIC_WINDOWS_H

#include <stdint.h>

struct classic_glue_env;

void *classic_NewWindow(void *storage, void *bounds, void *title, uint8_t visible, int16_t proc, void *behind, uint8_t go_away, int32_t ref_con);
void *classic_GetNewWindow(int16_t id, void *storage, void *behind);
void classic_SetWinColor(void *window, void *color_table);
void classic_SetControlColor(void *control, void *color_table);
/* GetAuxWin: FALSE, and the default auxiliary window record in the VAR argument (classic_windows.c) */
uint8_t classic_GetAuxWin(void *window, void *handle_out);
void *classic_NewCWindow(void *storage, void *bounds, void *title, uint8_t visible, int16_t proc, void *behind, uint8_t go_away, int32_t ref_con);
void *classic_GetNewCWindow(int16_t id, void *storage, void *behind);
void classic_CloseWindow(void *window);
void classic_DisposeWindow(void *window);
/* Disposes of the storage of a window or dialog that DisposeWindow or DisposeDialog ended, if it is a block that the program made with NewPtr: for
   a program whose heap is not classic_mem.h's (NULL: none) */
extern void (*classic_window_release_storage)(void *storage);
/* Dialogs in the application's own storage (dStorage), a DialogRecord of 170 bytes */
void *classic_NewDialog(void *storage, void *bounds, void *title, uint8_t visible, int16_t proc, void *behind, uint8_t go_away, int32_t ref_con,
	void *items);
void *classic_NewColorDialog(void *storage, void *bounds, void *title, uint8_t visible, int16_t proc, void *behind, uint8_t go_away, int32_t ref_con,
	void *items);
void *classic_NewFeaturesDialog(void *storage, void *bounds, void *title, uint8_t visible, int16_t proc, void *behind, uint8_t go_away,
	int32_t ref_con, void *items, uint32_t flags);
void *classic_GetNewDialog(int16_t id, void *storage, void *behind);
void classic_CloseDialog(void *dialog);
void classic_DisposeDialog(void *dialog);
/* The routine above that serves the routine of InterfaceLib called name for the PowerPC code of a program, or NULL for any other name */
void (*classic_window_cfm_routine(const char *name))(void);
/* The front of the window list (as the program knows the window, 0 for none), now and at each change, for a program whose low memory
   classic_windows_bind was not given */
void classic_windows_observe_front(void (*observer)(uint32_t front));
/* The environment of the trap that the window layer was last given (classic_windows_set_environment), NULL before that */
struct classic_glue_env;
const struct classic_glue_env *classic_windows_env(void);
/* The Dialog Manager calls that also take a dialog record the program made itself in its window's storage */
void classic_GetDialogItem(void *dialog, int16_t item, void *type, void *handle, void *box);
/* GetStdFilterProc: the 68k program gets the address of a stub that the run loop serves with Darling's StdFilterProc, which the program
   may hand to ModalDialog or call from a filter procedure of its own. The address is set by classic_run. */
void classic_dialogs_set_std_filter(uint32_t address);
int16_t classic_GetStdFilterProc(void *proc);
uint8_t classic_StdFilterProc(void *dialog, void *event, void *hit);
void classic_UpdateDialog(void *dialog, void *region);
void classic_SetDialogItem(void *dialog, int16_t number, int16_t type, void *item, void *box, uint32_t raw_item);
void classic_HideDialogItem(void *dialog, int16_t number);
void classic_ShowDialogItem(void *dialog, int16_t number);
void classic_SelectDialogItemText(void *dialog, int16_t number, int16_t start, int16_t end);
void classic_DrawDialog(void *dialog);
uint8_t classic_IsDialogEvent(const void *event);
uint8_t classic_DialogSelect(const void *event, void *dialog, void *hit);
int16_t classic_FindDialogItem(void *dialog, uint32_t point);
uint8_t classic_GetNextEvent(int16_t mask, void *event);
uint8_t classic_WaitNextEvent(int16_t mask, void *event, int32_t sleep, void *mouse_rgn);
/* The built-in desk host performs the application's SystemEvent/SystemClick sequence itself. */
uint8_t classic_WaitNextEventRaw(int16_t mask, void *event, int32_t sleep, void *mouse_rgn);
void *classic_FrontWindow(void);
int16_t classic_FindWindow(uint32_t where, void *window);
/* The two sides of the WindowRecord alias table. Unknown windows are returned unchanged. */
void *classic_window_native(const void *window);
void *classic_window_guest(const void *window);
void classic_GetGWorld(void *port, void *gdh);
/* Gives HIToolbox the window definition functions of the application's resource chain (the 'WDEF' resources), called through env; low is
   the 64 KiB block of low memory */
void classic_windows_bind(const struct classic_glue_env *env, uint8_t *low);
/* GetWMgrPort: the Window Manager port, which the low-memory global WMgrPort names as well */
void classic_GetWMgrPort(void *port_out);
/* GetCWMgrPort: the same port, as the colour port the Window Manager has */
void classic_GetCWMgrPort(void *port_out);
/* Around each trap on the classic screen: the screen's block and the windows' buffers follow each other (classic_windows.c) */
/* The run loop tells what the application's thread did between two polls for events: the instructions its engine ran, and that it ran a
   trap that is not idle_neutral (classic_glue.h) */
void classic_program_ran(uint32_t instructions);
void classic_program_worked(void);
/* Around each run of the application's thread on the engine: a second one inside the first is a callback, in which no call waits */
void classic_program_enter(void);
void classic_program_leave(void);
/* Button and its siblings (trap-status.tsv fn=): classic_events.h's calls, with the wait of a program that only asks */
uint8_t classic_Button(void);
uint8_t classic_StillDown(void);
uint8_t classic_WaitMouseUp(void);
void classic_GetMouse(void *where);
void classic_GetKeys(void *keys);
uint8_t classic_EventAvail(int16_t mask, void *event);
uint8_t classic_GetOSEvent(int16_t mask, void *event);
uint8_t classic_OSEventAvail(int16_t mask, void *event);
void classic_screen_before(void);
void classic_screen_after(void);
/* InitWindows: sets the low-memory global GrayRgn (the desktop region) */
void classic_windows_init(void);

#endif
