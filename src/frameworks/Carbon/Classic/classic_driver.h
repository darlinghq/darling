/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Device Manager state for 68K DRVR resources and the Desk Manager built on it. */
#ifndef CLASSIC_DRIVER_H
#define CLASSIC_DRIVER_H

#include <stdint.h>

struct classic_glue_env;

enum classic_driver_call {
	CLASSIC_DRIVER_READ,          /* both run the prime routine */
	CLASSIC_DRIVER_WRITE,
	CLASSIC_DRIVER_CONTROL,
	CLASSIC_DRIVER_STATUS,
	CLASSIC_DRIVER_KILL_IO,
};

/* One process has one unit table. The launcher binds it after the classic heap and Resource Manager are ready. */
void classic_driver_bind(const struct classic_glue_env *env, uint8_t *lowmem);
/* Sends goodBye to the drivers that ask for it. The program's quit calls it while the 68k engine still runs. */
void classic_driver_goodbye(void);
/* Releases the drivers. */
void classic_driver_shutdown(void);

/* The Device Manager entry points used by the File Manager traps and by the CFM bridge. */
/* DriverInstall and DriverRemove. */
int16_t classic_driver_install(int16_t ref_num);
int16_t classic_driver_remove(int16_t ref_num);
int classic_driver_open_named(const uint8_t *name, void *pb, int16_t *ref_num, int16_t *result);
int classic_driver_open_id(int16_t id, const uint8_t *display_name, int16_t *ref_num, int16_t *result);
int classic_driver_has_ref(int16_t ref_num);
int16_t classic_driver_close(int16_t ref_num);
int16_t classic_driver_dispatch(void *pb, enum classic_driver_call call);
void *classic_driver_dce(int16_t ref_num);

/* Desk Manager calls. */
int16_t classic_desk_open(const uint8_t *name);
int16_t classic_desk_open_index(int16_t index, uint8_t *name);
void classic_desk_close(int16_t ref_num);
uint8_t classic_desk_event(void *event);
void classic_desk_click(void *event, void *window);
void classic_desk_task(void);
void classic_desk_menu(int32_t selection);
uint8_t classic_desk_edit(int16_t command);
int classic_desk_window(void *window, int16_t *ref_num);
int classic_desk_menu_selection(int32_t selection);
int classic_desk_any_open(void);
int classic_desk_any_window(void);
void classic_desk_close_all(void);

#endif
