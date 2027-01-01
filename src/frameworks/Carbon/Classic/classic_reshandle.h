/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The resource handles of a 68K application that runs with 24-bit addressing (classic_addressing.h).

   Darling's Resource Manager hands out Carbon handles, whose master pointers and data lie above 16 MiB where a 24-bit 68K
   program cannot reach them. The program therefore gets a handle of the application zone (classic_zone.h) that holds a copy of
   the resource, with the resource bit set; the Carbon handle stays behind it and the pair is remembered. The two are kept
   coherent where the Resource Manager's contract says the program's changes reach the resource: ChangedResource and
   WriteResource copy the zone handle's bytes (and size) into the Carbon handle first, DetachResource does so and then gives the
   handle to the program as an ordinary one, ReleaseResource and RemoveResource let both go, and LoadResource of a purged handle
   loads the Carbon handle again and copies it (Inside Macintosh volume I, "The Resource Manager"; More Macintosh Toolbox,
   "Resource Manager"). Carbon never changes a resource's bytes by itself, so nothing is copied back.

   The functions are the traps' own for a 24-bit application (trap-status.tsv fn24=); the 32-bit applications' traps call the
   Resource Manager directly, handles and all. The Carbon calls go through the table classic_res_ops, which the launcher binds to
   CarbonCore's routines and a test to its own. */
#ifndef CLASSIC_RESHANDLE_H
#define CLASSIC_RESHANDLE_H

#include <stddef.h>
#include <stdint.h>

enum classic_res_get {
	CLASSIC_RES_GET, CLASSIC_RES_GET1, CLASSIC_RES_GET_NAMED, CLASSIC_RES_GET1_NAMED, CLASSIC_RES_GET_IND, CLASSIC_RES_GET1_IND,
	CLASSIC_RES_GET_STRING, CLASSIC_RES_GET_CURSOR, CLASSIC_RES_GET_PICTURE, CLASSIC_RES_GET_ICON, CLASSIC_RES_GET_PATTERN,
};

/* CarbonCore's Resource Manager on Carbon handles (host pointers). get: type, and the ID or the index in arg, or the name (a Pascal
   string) for the named kinds; for the GetString family only arg is used. new_handle makes a Carbon handle that stays behind a 24-bit
   program's zone handle, so it is not restricted to the program's address range. Any entry may be NULL. */
struct classic_res_ops {
	void *ctx;
	void *(*get)(void *ctx, enum classic_res_get which, uint32_t type, int32_t arg, const uint8_t *name);
	void (*changed)(void *ctx, void *h);
	void (*write)(void *ctx, void *h);
	void (*detach)(void *ctx, void *h);
	void (*load)(void *ctx, void *h);
	void (*add)(void *ctx, void *h, uint32_t type, int16_t id, const uint8_t *name);
	void (*remove)(void *ctx, void *h);
	void (*get_info)(void *ctx, void *h, int16_t *id, uint32_t *type, uint8_t *name);
	void (*set_info)(void *ctx, void *h, int16_t id, const uint8_t *name);
	int16_t (*get_attrs)(void *ctx, void *h);
	void (*set_attrs)(void *ctx, void *h, int16_t attrs);
	int16_t (*home_file)(void *ctx, void *h);
	int32_t (*size_on_disk)(void *ctx, void *h);
	void *(*new_handle)(void *ctx, int32_t size);
	int32_t (*map_entry)(void *ctx, void *h);
	/* the Resource Manager's own lock, which its thread may take again */
	void (*lock)(void *ctx);
	void (*unlock)(void *ctx);
};

struct classic_res_pair {
	uint32_t z;  /* the zone handle (a guest address) */
	void *h;     /* the Carbon handle */
	int changed; /* ChangedResource since the last WriteResource */
	uint32_t serial; /* tells the pair from a later one of the same zone handle */
};

struct classic_reshandles {
	const struct classic_res_ops *ops;
	struct classic_res_pair *pairs;
	size_t count, cap;
};

/* The Carbon handle of a zone handle that is a resource, NULL if it is not */
void *classic_reshandles_carbon(const struct classic_reshandles *r, uint32_t z);
/* The handle goes (DisposeHandle of a zone handle that was a resource): the pair is forgotten, nothing is released */
void classic_reshandles_forget(struct classic_reshandles *r, uint32_t z);
void classic_reshandles_free(struct classic_reshandles *r);
/* Gives the purge warnings that are queued (classic_zone_take_warning), those of other threads too. To be called before the resources
   are looked at, with no lock of the zone held. */
struct classic_mem;
void classic_reshandles_run_warnings(struct classic_mem *m);

/* The bytes of each changed resource of a 24-bit program go to its Carbon handle, as they are now */
void classic_reshandles_write_back(void);

/* For the routine a program put in $A0FC: the zone handle of a Carbon handle that the Resource Manager is loading. *made says that the
   program had none, so that it is taken back once the routine has run (the Toolbox's own loads hand the program no handle). */
void *classic_reshandles_lend(void *h, int *made);
void classic_reshandles_take_back(void *zh);

/* The traps of a 24-bit application (the types are the glue's: handles are host pointers, ResType an int32_t) */
void *classic24_GetResource(int32_t type, int16_t id);
void *classic24_Get1Resource(int32_t type, int16_t id);
void *classic24_GetNamedResource(int32_t type, void *name);
void *classic24_Get1NamedResource(int32_t type, void *name);
void *classic24_GetIndResource(int32_t type, int16_t index);
void *classic24_Get1IndResource(int32_t type, int16_t index);
void *classic24_GetString(int16_t id);
void *classic24_GetCursor(int16_t id);
void *classic24_GetPicture(int16_t id);
void *classic24_GetIcon(int16_t id);
void *classic24_GetPattern(int16_t id);
void classic24_LoadResource(void *h);
void classic24_ReleaseResource(void *h);
void classic24_ChangedResource(void *h);
void classic24_WriteResource(void *h);
void classic24_DetachResource(void *h);
void classic24_AddResource(void *h, int32_t type, int16_t id, void *name);
void classic24_RemoveResource(void *h);
int16_t classic24_GetResAttrs(void *h);
void classic24_SetResAttrs(void *h, int16_t attrs);
void classic24_GetResInfo(void *h, void *id, void *type, void *name);
void classic24_SetResInfo(void *h, int16_t id, void *name);
int16_t classic24_HomeResFile(void *h);
int32_t classic24_GetResourceSizeOnDisk(void *h);
int32_t classic24_RsrcMapEntry(void *h);

/* SetResPurge (Inside Macintosh: More Macintosh Toolbox, Resource Manager): while installed, a changed purgeable resource is written to its
   file before the Memory Manager purges it. Only the zone of the classic layer purges; Carbon's heap never does. */
void classic_SetResPurge(uint8_t install);
/* InitResources returns the reference number of the System resource file and RsrcZoneInit does nothing: the launcher has set up the
   resource files already (GUESS RM2). */
int16_t classic_InitResources(void);
void classic_RsrcZoneInit(void);

#endif
