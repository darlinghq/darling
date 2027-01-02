/* SPDX-License-Identifier: GPL-3.0-only */
/* The seam between the classic layer's low-memory mirror and heap accounting and the Carbon calls under them. The ppc slice
   fills it with Darling's functions; the host tests fill it with mocks, so none of the logic needs a Darling build.

   What exists on origin/master (src/frameworks/CoreServices, CarbonCore):
     mem_error        MemError (MacMemory.cpp)
     set_mem_error    LMSetMemErr (MacMemory.cpp)
     res_error        ResError (Resources.cpp)
     set_res_error    LMSetResErr, added with the mirror (Resources.cpp)
     cur_res_file     CurResFile (Resources.cpp)
     use_res_file     UseResFile (Resources.cpp)
     set_res_load     SetResLoad (Resources.cpp)
     new_handle       NewHandle, NewHandleClear (MacMemory.cpp)
     new_ptr          NewPtr, NewPtrClear (MacMemory.cpp)
     dispose_handle   DisposeHandle (MacMemory.cpp)
     dispose_ptr      DisposePtr (MacMemory.cpp)
     set_handle_size  SetHandleSize (MacMemory.cpp)
     handle_size      GetHandleSize (MacMemory.cpp)
     release_resource ReleaseResource (Resources.cpp)
     res_load         LMGetResLoad, added with the mirror (Resources.cpp)
   What does not exist: every other LMGet/LMSet, and the zone functions (the classic layer keeps TheZone itself, classic_mem.h).
   res_load may be NULL for a Carbon without the getter: the mirror then takes Carbon's ResLoad to change only through
   set_res_load. Handles and pointers are host pointers. */
#ifndef CLASSIC_CARBON_H
#define CLASSIC_CARBON_H

#include <stdint.h>

struct classic_carbon {
	void *ctx;
	int16_t (*mem_error)(void *ctx);
	void (*set_mem_error)(void *ctx, int16_t err);
	int16_t (*res_error)(void *ctx);
	void (*set_res_error)(void *ctx, int16_t err);
	int16_t (*cur_res_file)(void *ctx);
	void (*use_res_file)(void *ctx, int16_t ref);
	int (*res_load)(void *ctx);  /* may be NULL */
	void (*set_res_load)(void *ctx, int load);
	void *(*new_handle)(void *ctx, int32_t size, int clear);
	void *(*new_ptr)(void *ctx, int32_t size, int clear);
	void (*dispose_handle)(void *ctx, void *h);
	void (*dispose_ptr)(void *ctx, void *p);
	void (*set_handle_size)(void *ctx, void *h, int32_t size);
	int32_t (*handle_size)(void *ctx, void *h);
	void (*release_resource)(void *ctx, void *h);
	/* optional (NULL: the purge bit is all the classic layer keeps): HGetState and HSetState of CarbonCore, whose flags are the lock bit
	   0x80 and the resource bit 0x20 (the purgeable bit 0x40 is not kept there) */
	int8_t (*h_get_state)(void *ctx, void *h);
	void (*h_set_state)(void *ctx, void *h, int8_t flags);
	/* optional (NULL: the trap says unimpErr): ReallocateHandle and EmptyHandle of CarbonCore */
	void (*reallocate_handle)(void *ctx, void *h, int32_t size);
	void (*empty_handle)(void *ctx, void *h);
	/* optional (NULL: the trap says unimpErr): SetPtrSize and NewEmptyHandle of CarbonCore */
	void (*set_ptr_size)(void *ctx, void *p, int32_t size);
	void *(*new_empty_handle)(void *ctx);
};

#endif
