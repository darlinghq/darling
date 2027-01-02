/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The control definition functions of the application's resource chain (classic_controls.h), for the launcher, which links no framework
   (classic_late.h).

   A control definition ID (NewControl's procID) is 16 times the ID of the 'CDEF' resource that holds the definition function, plus a
   variation code (Macintosh Toolbox Essentials, Control Manager, "Control Definition IDs"). The System has the definitions of the standard
   controls; any other ID names a definition of the application's resource chain, whose 68k code the Control Manager calls with the messages
   of "Defining Your Own Controls" (drawCntl, testCntl, calcCRgns, initCntl, dispCntl, posCntl). HIToolbox has the standard controls and
   asks the resolver below (_HISetClassicControlDefinitions) for the others: it loads the resource and gives a native function that calls the
   68k code with the control as a ControlHandle. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "classic_be.h"
#include "classic_controls.h"
#include "classic_glue.h"
#include "classic_grafport.h"
#include "classic_grafport_internal.h"
#include "classic_internal.h"
#include "classic_late.h"
#include "classic_mem.h"
#include "classic_reshandle.h"

CLASSIC_LATE(void *, GetResource, (uint32_t type, int16_t id), (type, id))
CLASSIC_LATE_VOID(HLock, (void *h), (h))
CLASSIC_LATE_VOID(HNoPurge, (void *h), (h))
CLASSIC_LATE_VOID(_HISetClassicControlDefinitions, (void *loader), (loader))
CLASSIC_LATE_VOID(_HISetClassicResourceLoader, (void *loader), (loader))
CLASSIC_LATE(int32_t, _HIStandardControlDefinition, (int16_t var_code, void *control, int16_t message, void *param),
	(var_code, control, message, param))
/* the public registration of a control definition function (HIToolbox Controls.h): kControlDefProcPtr is 0 */
CLASSIC_LATE(int32_t, RegisterControlDefinition, (int16_t id, const void *spec, void *conversion), (id, spec, conversion))

enum { CDEF_TYPE = 0x43444546, CDEF_POOL = 16, CDEF_PROC_INFO = 0x3BB0 };
/* (the procInfo of a control definition function, by the rules of Inside Macintosh: PowerPC System Software, Mixed Mode Manager,
   "Procedure Information": Pascal stack, a 4-byte result, then 2-, 4-, 2- and 4-byte parameters: the variation code, the control, the
   message and the parameter) */

static const struct classic_glue_env *cdef_env;
/* the loaded definitions: the 68k address of the function of each, 0 for an unused entry */
static uint32_t cdef_code[CDEF_POOL];

static int32_t cdef_call(unsigned n, int16_t var_code, void *control, int16_t message, int32_t param)
{
	uint32_t args[4], result = 0, port_was = 0, code = cdef_code[n];
	const char *why;
	struct classic_grafport *gp;
	uint8_t *slot;

	if (!cdef_env || !cdef_env->call68k || code == 0)
		return 0;
	args[0] = (uint32_t)(uint16_t)var_code;
	args[1] = cg_guest(cdef_env, control);
	args[2] = (uint32_t)(uint16_t)message;
	args[3] = (uint32_t)param;
	/* thePort is the port the Control Manager made current for the definition: the control's window (of a 68k application, whose
	   qd.thePort slot the shadow port keeps; a PowerPC application's ports are Carbon's), and what it was again afterwards */
	gp = classic_grafport_installed();
	slot = gp ? gp->the_port_slot : NULL;
	if (slot) {
		port_was = classic_get32(slot);
		classic_grafport_update_slot(gp);
	}
	why = cdef_env->call68k(cdef_env->call_ctx, code, CDEF_PROC_INFO, args, NULL, 0, &result);
	if (slot)
		classic_put32(slot, port_was);
	if (why)
		fprintf(stderr, "classic: the control definition function at 0x%08x did not run: %s\n", (unsigned)code, why);
	return (int32_t)result;
}

#define CDEF_THUNK(n) \
	static int32_t cdef_thunk_##n(int16_t var_code, void *control, int16_t message, int32_t param) \
	{ \
		return cdef_call(n, var_code, control, message, param); \
	}
CDEF_THUNK(0) CDEF_THUNK(1) CDEF_THUNK(2) CDEF_THUNK(3) CDEF_THUNK(4) CDEF_THUNK(5) CDEF_THUNK(6) CDEF_THUNK(7)
CDEF_THUNK(8) CDEF_THUNK(9) CDEF_THUNK(10) CDEF_THUNK(11) CDEF_THUNK(12) CDEF_THUNK(13) CDEF_THUNK(14) CDEF_THUNK(15)
static void *const cdef_thunks[CDEF_POOL] = { (void *)cdef_thunk_0, (void *)cdef_thunk_1, (void *)cdef_thunk_2, (void *)cdef_thunk_3,
	(void *)cdef_thunk_4, (void *)cdef_thunk_5, (void *)cdef_thunk_6, (void *)cdef_thunk_7, (void *)cdef_thunk_8, (void *)cdef_thunk_9,
	(void *)cdef_thunk_10, (void *)cdef_thunk_11, (void *)cdef_thunk_12, (void *)cdef_thunk_13, (void *)cdef_thunk_14, (void *)cdef_thunk_15 };

static uint8_t cdef_load(int16_t id)
{
	void *h;
	uint32_t code, checked_handle;
	unsigned i;

	if (!cdef_env)
		return 0;
	/* a program that keeps its resources packed has the routine in the Resource Manager's check-load vector unpack the code (classic_glue.h) */
	if (!classic_checked_code(cdef_env, CDEF_TYPE, id, &code, &checked_handle)) {
		/* the code stays where it is while controls use it (a locked block is neither moved nor purged). With 24-bit addressing, or over a base, it is the
		   copy in the application zone that the 68k code can reach (classic_reshandle.h). */
		if (classic_code_from_zone(cdef_env)) {
			if ((h = classic24_GetResource((int32_t)CDEF_TYPE, id)) == NULL)
				return 0;
			classic24_HLock(h);
		} else {
			if ((h = GetResource(CDEF_TYPE, id)) == NULL)
				return 0;
			HNoPurge(h);
			HLock(h);
		}
		code = classic_get32(h);  /* the master pointer, as the 68k code sees it */
		if (cdef_env->addr_mask)
			code &= cdef_env->addr_mask;
	}
	if (code == 0)
		return 0;
	for (i = 0; i < CDEF_POOL && cdef_code[i] != code; i++)
		;
	if (i == CDEF_POOL)
		for (i = 0; i < CDEF_POOL && cdef_code[i] != 0; i++)
			;
	if (i == CDEF_POOL) {  /* more different definition functions than the table has entries */
		fprintf(stderr, "classic: more than %d control definition functions\n", CDEF_POOL);
		return 0;
	}
	cdef_code[i] = code;
	/* the definition is registered as a Carbon application registers one: kControlDefProcPtr and the function */
	{
		struct { uint32_t def_type; void *proc; } spec = { 0, cdef_thunks[i] };

		return RegisterControlDefinition(id, &spec, NULL) == 0;
	}
}

/* The resources that the Control and Dialog Managers read ('CNTL', 'DLOG', 'DITL', 'ALRT', 'PICT', 'ICON'), as the program that keeps its resources
   packed gets them: its check-load routine unpacks them, whoever loads them (classic_glue.h, _HISetClassicResourceLoader). A malloc'ed copy of the
   bytes, or NULL where there is no routine in the vector or the resource is not in the program's file (the manager reads it itself). */
static uint8_t *resource_loader(uint32_t type, int16_t id, int32_t *size)
{
	const uint8_t *bytes;
	uint32_t length;
	uint8_t *copy;

	if (cdef_env == NULL || cdef_env->checked_resource == NULL || !cdef_env->checked_resource(cdef_env->call_ctx, type, id, &bytes, &length, NULL))
		return NULL;
	if ((copy = malloc(length ? length : 1)) == NULL)
		return NULL;
	memcpy(copy, bytes, length);
	*size = (int32_t)length;
	return copy;
}

int32_t classic_standard_cdef(int16_t var_code, void *control, int16_t message, void *param)
{
	return _HIStandardControlDefinition(var_code, control, message, param);
}

void classic_controls_bind(const struct classic_glue_env *env)
{
	cdef_env = env;
	_HISetClassicControlDefinitions((void *)cdef_load);
	_HISetClassicResourceLoader((void *)resource_loader);
}
