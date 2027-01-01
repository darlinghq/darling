/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Component Manager of a classic application (_ComponentDispatch, $A82A; the selector is in D0), over CarbonCore's.

   Inside Macintosh: More Macintosh Toolbox, chapter 6, "Component Manager" (the routines, the ComponentDescription and
   ComponentParameters records); the selectors and the parameter sizes are those of the 68K inline definitions of the public
   Universal Interfaces headers Components.h and Movies.h (components-extra.yaml).

   A Component and a ComponentInstance are CarbonCore's own values, passed to the program as they are.

   A call of a component's function (D0 = 0) finds on the stack, above the return address, a long made of the flags byte, the
   paramSize byte and the request code word, then paramSize bytes of parameters, the last one first, then the instance and
   the space of the 4-byte result. The component gets a ComponentParameters block as CarbonCore's components read one: each
   parameter a long, the last one first, then the instance. paramSize alone does not say how the bytes divide into
   parameters, so what is passed on (GUESS CD10) is: any number of 4-byte parameters, as they are (a pointer is not
   translated; the program's addresses are host addresses, except those of low memory and, with 24-bit addressing, the flag
   bits), and a single 2-byte parameter. The pointers of the Movie Controller requests of GUESS CD11 are translated. A request
   of another shape is answered with badComponentSelector. */
#ifndef CLASSIC_COMPONENTS_H
#define CLASSIC_COMPONENTS_H

#include <stdint.h>

#include "classic_glue.h"

/* A call of a component's function: serves the trap and returns from it */
void classic_ComponentCall(const struct classic_glue_env *e, struct classic_regs *r);

/* The Component Manager's routines, with the arguments as the glue gives them: records and result pointers are in the
   program's byte order, identifiers are integers */
int32_t classic_RegisterComponent(void *cd, int32_t entry_point, int16_t global, void *name, void *info, void *icon);
int32_t classic_RegisterComponentResource(void *resource, int16_t global);
int16_t classic_UnregisterComponent(int32_t component);
int32_t classic_CountComponents(void *looking);
int32_t classic_FindNextComponent(int32_t previous, void *looking);
int16_t classic_GetComponentInfo(int32_t component, void *cd, void *name, void *info, void *icon);
int32_t classic_OpenComponent(int32_t component);
int16_t classic_OpenAComponent(int32_t component, void *instance);
int32_t classic_OpenDefaultComponent(int32_t type, int32_t subtype);
int16_t classic_OpenADefaultComponent(int32_t type, int32_t subtype, void *instance);
int16_t classic_CloseComponent(int32_t instance);
void *classic_GetComponentInstanceStorage(int32_t instance);
void classic_SetComponentInstanceStorage(int32_t instance, void *storage);
int32_t classic_GetComponentRefcon(int32_t component);
void classic_SetComponentRefcon(int32_t component, int32_t refcon);
int32_t classic_CountComponentInstances(int32_t component);

#endif
