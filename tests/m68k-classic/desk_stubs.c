/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* What classic_run.c calls of the Desk Manager and the Dialog Manager, for the run loop's tests, which have no Toolbox to build it on: no desk accessory is ever
   open. check_driver.c tests the Desk Manager; the goodBye calls of a run's end are counted here. */
#include "classic_driver.h"
#include "classic_files.h"

#include <stddef.h>

#include "classic_windows.h"

int classic_test_goodbyes;
uint32_t classic_test_insns;
unsigned classic_test_worked;

void classic_program_ran(uint32_t instructions) { classic_test_insns += instructions; }
void classic_program_worked(void) { classic_test_worked++; }
int classic_test_depth;
void classic_program_enter(void) { classic_test_depth++; }
void classic_program_leave(void) { classic_test_depth--; }

void classic_driver_goodbye(void) { classic_test_goodbyes++; }
int16_t classic_desk_open(const uint8_t *name) { (void)name; return 0; }
int16_t classic_desk_open_index(int16_t index, uint8_t *name) { (void)index; (void)name; return 0; }
void classic_desk_close(int16_t ref_num) { (void)ref_num; }
int classic_desk_window(void *window, int16_t *ref_num) { (void)window; (void)ref_num; return 0; }
int classic_desk_any_open(void) { return 0; }
int classic_desk_any_window(void) { return 0; }
uint8_t classic_WaitNextEventRaw(int16_t mask, void *event, int32_t sleep, void *mouse_rgn)
{
	(void)mask; (void)event; (void)sleep; (void)mouse_rgn;
	return 0;
}

/* the standard filter procedure: these tests run no dialog */
void classic_dialogs_set_std_filter(uint32_t address) { (void)address; }
uint8_t classic_StdFilterProc(void *dialog, void *event, void *hit) { (void)dialog; (void)event; (void)hit; return 0; }

/* the resource files a quit updates: these tests have no Resource Manager, the updates are counted here */
int classic_test_resource_updates;
void classic_update_resource_files(void) { classic_test_resource_updates++; }
