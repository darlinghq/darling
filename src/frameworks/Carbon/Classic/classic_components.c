/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#include "classic_components.h"

#include <string.h>

#include "classic_be.h"
#include "classic_late.h"
#include "classic_mem.h"
#include "classic_zone.h"

/* CarbonCore's types: identifiers are pointer-sized, OSType and long are 32 bits in the 32-bit program that runs this */
struct native_description {
	uint32_t type, subtype, manufacturer, flags, flags_mask;
};

/* CarbonCore's 32-bit ComponentParameters, with room for the largest paramSize and the instance */
struct native_parameters {
	uint8_t flags, param_size;
	int16_t what;
	uint32_t params[64 + 1];
};

enum {
	CAN_DO_REQUEST = -3,                   /* kComponentCanDoSelect */
	BAD_COMPONENT_SELECTOR = (int32_t)0x80008002
};

#ifdef CLASSIC_LATE_BIND
CLASSIC_LATE(void *, FindNextComponent, (void *previous, struct native_description *looking), (previous, looking))
CLASSIC_LATE(int32_t, CountComponents, (struct native_description *looking), (looking))
CLASSIC_LATE(int16_t, GetComponentInfo, (void *component, struct native_description *cd, void *name, void *info, void *icon),
	(component, cd, name, info, icon))
CLASSIC_LATE(int16_t, UnregisterComponent, (void *component), (component))
CLASSIC_LATE(int16_t, OpenAComponent, (void *component, void **instance), (component, instance))
CLASSIC_LATE(int16_t, OpenADefaultComponent, (uint32_t type, uint32_t subtype, void **instance), (type, subtype, instance))
CLASSIC_LATE(int16_t, CloseComponent, (void *instance), (instance))
CLASSIC_LATE(void *, GetComponentInstanceStorage, (void *instance), (instance))
CLASSIC_LATE_VOID(SetComponentInstanceStorage, (void *instance, void *storage), (instance, storage))
CLASSIC_LATE(int32_t, GetComponentRefcon, (void *component), (component))
CLASSIC_LATE_VOID(SetComponentRefcon, (void *component, int32_t refcon), (component, refcon))
CLASSIC_LATE(int32_t, CountComponentInstances, (void *component), (component))
CLASSIC_LATE(int32_t, CallComponentDispatch, (struct native_parameters *params), (params))
CLASSIC_LATE(void *, GetComponentIDFromComponentInstance, (void *instance), (instance))
CLASSIC_LATE(void *, NewHandle, (int32_t size), (size))
CLASSIC_LATE(int32_t, GetHandleSize, (void *h), (h))
CLASSIC_LATE_VOID(DisposeHandle, (void *h), (h))
#else
void *FindNextComponent(void *previous, struct native_description *looking);
int32_t CountComponents(struct native_description *looking);
int16_t GetComponentInfo(void *component, struct native_description *cd, void *name, void *info, void *icon);
int16_t UnregisterComponent(void *component);
int16_t OpenAComponent(void *component, void **instance);
int16_t OpenADefaultComponent(uint32_t type, uint32_t subtype, void **instance);
int16_t CloseComponent(void *instance);
void *GetComponentInstanceStorage(void *instance);
void SetComponentInstanceStorage(void *instance, void *storage);
int32_t GetComponentRefcon(void *component);
void SetComponentRefcon(void *component, int32_t refcon);
int32_t CountComponentInstances(void *component);
int32_t CallComponentDispatch(struct native_parameters *params);
void *GetComponentIDFromComponentInstance(void *instance);
void *NewHandle(int32_t size);
int32_t GetHandleSize(void *h);
void DisposeHandle(void *h);
#endif

static void *identifier(int32_t value)
{
	return (void *)(uintptr_t)(uint32_t)value;
}

static int32_t value_of(const void *identifier_)
{
	return (int32_t)(uint32_t)(uintptr_t)identifier_;
}

static struct native_description description_in(const void *record)
{
	const uint8_t *p = record;
	struct native_description d = { classic_get32(p), classic_get32(p + 4), classic_get32(p + 8), classic_get32(p + 12),
		classic_get32(p + 16) };

	return d;
}

/* The Component Manager of the program cannot run a 68k routine as a component (GUESS CD12): 0 is "not registered" */
int32_t classic_RegisterComponent(void *cd, int32_t entry_point, int16_t global, void *name, void *info, void *icon)
{
	(void)cd, (void)entry_point, (void)global, (void)name, (void)info, (void)icon;
	return 0;
}

int32_t classic_RegisterComponentResource(void *resource, int16_t global)
{
	(void)resource, (void)global;
	return 0;
}

/* On Mac OS QuickTime's components are registered when the system starts, so a program can look for one (a movie controller)
   before its first call into QuickTime. Here the framework registers them when it is loaded: load it before a search. */
static void load_component_libraries(void)
{
#ifdef CLASSIC_LATE_BIND
	static int loaded;

	if (!loaded) {
		loaded = 1;
		(void)classic_glue_import("GetMoviesError");
	}
#endif
}

int16_t classic_UnregisterComponent(int32_t component)
{
	return UnregisterComponent(identifier(component));
}

int32_t classic_CountComponents(void *looking)
{
	struct native_description d = description_in(looking);

	load_component_libraries();
	return CountComponents(&d);
}

int32_t classic_FindNextComponent(int32_t previous, void *looking)
{
	struct native_description d = description_in(looking);

	load_component_libraries();
	return value_of(FindNextComponent(identifier(previous), &d));
}

/* Gives the program's handle h the contents of the native handle from */
static void fill_handle(void *h, void *from)
{
	struct classic_mem *m = classic_mem_peek();
	const int32_t size = GetHandleSize(from);
	uint8_t *to;

	classic_SetHandleSize(h, size);
	if (size <= 0)
		return;
	/* a 24-bit zone's master pointer carries flag bytes; the zone knows the block's address */
	if (m != NULL && m->zone != NULL) {
		if (classic24_GetHandleSize(h) != size)
			return;
		to = cg_host(m->env, classic_zone_deref(m->zone, cg_guest(m->env, h)));
	} else {
		if (GetHandleSize(h) != size)
			return;
		to = *(uint8_t **)h;
	}
	memcpy(to, *(uint8_t **)from, (size_t)size);
}

int16_t classic_GetComponentInfo(int32_t component, void *cd, void *name, void *info, void *icon)
{
	struct native_description d;
	void *native_name = name != NULL ? NewHandle(0) : NULL;
	void *native_info = info != NULL ? NewHandle(0) : NULL;
	const int16_t err = GetComponentInfo(identifier(component), &d, native_name, native_info, NULL);

	if (err == 0) {
		if (cd != NULL) {
			uint8_t *p = cd;

			classic_put32(p, d.type);
			classic_put32(p + 4, d.subtype);
			classic_put32(p + 8, d.manufacturer);
			classic_put32(p + 12, d.flags);
			classic_put32(p + 16, d.flags_mask);
		}
		if (native_name != NULL)
			fill_handle(name, native_name);
		if (native_info != NULL)
			fill_handle(info, native_info);
		/* CarbonCore keeps no icon of a component: the handle comes back empty, as from its GetComponentInfo */
		if (icon != NULL)
			classic_EmptyHandle(icon);
	}
	if (native_name != NULL)
		DisposeHandle(native_name);
	if (native_info != NULL)
		DisposeHandle(native_info);
	return err;
}

int16_t classic_OpenAComponent(int32_t component, void *instance)
{
	void *opened = NULL;
	const int16_t err = OpenAComponent(identifier(component), &opened);

	classic_put32(instance, (uint32_t)value_of(opened));
	return err;
}

int32_t classic_OpenComponent(int32_t component)
{
	void *opened = NULL;

	return OpenAComponent(identifier(component), &opened) == 0 ? value_of(opened) : 0;
}

int16_t classic_OpenADefaultComponent(int32_t type, int32_t subtype, void *instance)
{
	void *opened = NULL;
	const int16_t err = OpenADefaultComponent((uint32_t)type, (uint32_t)subtype, &opened);

	load_component_libraries();
	classic_put32(instance, (uint32_t)value_of(opened));
	return err;
}

int32_t classic_OpenDefaultComponent(int32_t type, int32_t subtype)
{
	void *opened = NULL;

	load_component_libraries();
	return OpenADefaultComponent((uint32_t)type, (uint32_t)subtype, &opened) == 0 ? value_of(opened) : 0;
}

int16_t classic_CloseComponent(int32_t instance)
{
	return CloseComponent(identifier(instance));
}

void *classic_GetComponentInstanceStorage(int32_t instance)
{
	return GetComponentInstanceStorage(identifier(instance));
}

void classic_SetComponentInstanceStorage(int32_t instance, void *storage)
{
	SetComponentInstanceStorage(identifier(instance), storage);
}

int32_t classic_GetComponentRefcon(int32_t component)
{
	return GetComponentRefcon(identifier(component));
}

void classic_SetComponentRefcon(int32_t component, int32_t refcon)
{
	SetComponentRefcon(identifier(component), refcon);
}

int32_t classic_CountComponentInstances(int32_t component)
{
	return CountComponentInstances(identifier(component));
}

/* The host address a pointer of the program stands for, as a value of the program's address space */
static uint32_t pointer_argument(const struct classic_glue_env *e, uint32_t guest)
{
	return cg_guest(e, cg_ptr(e, guest));
}

/* The mcAction values whose parameter is an address (Universal Interfaces Movies.h says so of each); the others take a value
   in it, or nothing */
static int action_takes_pointer(int16_t action)
{
	switch (action) {
	case 2: case 5: case 6: case 12: case 15: case 22: case 24: case 25: case 29: case 30: case 33: case 35: case 37: case 39:
	case 41: case 42: case 43: case 44: case 45: case 49: case 51: case 53: case 54: case 56: case 65: case 90: case 91:
	case 92:
		return 1;
	default:
		return 0;
	}
}

static int is_movie_controller(uint32_t instance)
{
	struct native_description d;
	void *component = GetComponentIDFromComponentInstance(identifier((int32_t)instance));

	return component != NULL && GetComponentInfo(component, &d, NULL, NULL, NULL) == 0 && d.type == 0x706C6179u /* 'play' */;
}

/* The event MCIsPlayerEvent is given. The window of an update or activate event is, to the program, the address of its own window
   storage; the component gets Darling's window (classic_windows.h). The record is laid out the same for both (big-endian, 16 bytes). */
static uint32_t player_event(const struct classic_glue_env *e, uint32_t event)
{
	static uint8_t copy[16];
	const uint8_t *from = cg_host(e, event);
	const uint16_t what = classic_get16(from);

	if (what != 6 /* updateEvt */ && what != 8 /* activateEvt */)
		return event;
	memcpy(copy, from, sizeof copy);
	classic_put32(copy + 2, cg_guest(e, cg_ptr(e, classic_get32(from + 2))));
	return cg_guest(e, copy);
}

/* The parameters of the Movie Controller requests after the controller (Inside Macintosh: QuickTime Components, chapter 2, "Movie
   Controller Components Reference"), in the order of the declaration: L a long or a value the program only passes on (a Movie), P an
   address, Y a Point, S a short, B a Boolean (a word with the value in its high byte), C a SignedByte (the same, as in the Toolbox glue),
   A the parameter of mcAction..., an address for some actions. NULL: not a request that needs more than the generic handling. */
static const char *movie_controller_signature(int16_t what)
{
	switch (what) {
	case 2: case 23: return "LPY";  /* MCSetMovie, MCNewAttachedController */
	case 7: case 12: case 16: case 17: case 19: case 22: case 24: case 37: return "P";
	case 8: return "P";  /* MCSetActionFilter(NULL) */
	case 9: return "SA";  /* MCDoAction */
	case 10: case 15: case 29: return "B";
	case 25: return "PB";  /* MCActivate */
	case 27: return "CL";  /* MCKey */
	case 28: return "PYLL";  /* MCClick */
	case 36: return "PPL";  /* MCPositionController */
	case 40: return "PP";  /* MCSetClip */
	case 45: return "PL";  /* MCSetActionFilterWithRefCon(NULL) */
	default: return NULL;
	}
}

static unsigned signature_size(const char *signature)
{
	unsigned size = 0;

	for (; *signature != 0; signature++)
		size += strchr("SBC", *signature) != NULL ? 2 : 4;
	return size;
}

static int movie_controller_parameters(const struct classic_glue_env *e, int16_t what, const uint8_t *from, unsigned size,
	uint32_t instance, struct native_parameters *p)
{
	const char *signature;
	unsigned i, words;
	int16_t action = 0;

	/* the action filter procedures are 68k code, which the component cannot call (GUESS CD12); removing the filter is passed on.
	   The procedure is the first argument, so the farthest from the top of the stack */
	if (is_movie_controller(instance) && ((what == 8 && size == 4 && classic_get32(from) != 0)
		|| (what == 45 && size == 8 && classic_get32(from + 4) != 0)))
		return -1;
	signature = movie_controller_signature(what);
	if (signature == NULL || size != signature_size(signature) || !is_movie_controller(instance))
		return 0;
	words = (unsigned)strlen(signature);
	/* the last argument is nearest the top of the stack, and first in the parameter block */
	for (i = 0; i < words; i++) {
		const char kind = signature[words - 1 - i];

		if (kind == 'S' || kind == 'B' || kind == 'C') {
			const uint16_t word = classic_get16(from);

			if (kind == 'B')
				p->params[i] = word >> 8 != 0;
			else if (kind == 'C')
				p->params[i] = (uint32_t)(int32_t)(int8_t)(word >> 8);
			else
				p->params[i] = (uint32_t)(int32_t)(int16_t)word;
			from += 2;
		} else {
			p->params[i] = classic_get32(from);
			if (kind == 'P')
				p->params[i] = pointer_argument(e, p->params[i]);
			from += 4;
		}
	}
	for (i = 0; i < words; i++)
		if (signature[words - 1 - i] == 'S')
			action = (int16_t)p->params[i];
	for (i = 0; i < words; i++)
		if (signature[words - 1 - i] == 'A' && action_takes_pointer(action))
			p->params[i] = pointer_argument(e, p->params[i]);
	if (what == 7 && p->params[0] != 0)
		p->params[0] = player_event(e, p->params[0]);
	p->params[words] = instance;
	p->param_size = (uint8_t)(words * 4);
	return 1;
}

static int generic_parameters(const uint8_t *from, unsigned size, uint32_t instance, struct native_parameters *p)
{
	unsigned i, words;

	if (size == 2) {
		const int16_t value = (int16_t)classic_get16(from);

		/* CarbonCore's CallComponentCanDo puts the request number of a 'can do' in the high half on PowerPC */
		p->params[0] = p->what == CAN_DO_REQUEST ? (uint32_t)(uint16_t)value << 16 : (uint32_t)(int32_t)value;
		words = 1;
	} else {
		if (size % 4 != 0)
			return 0;
		words = size / 4;
		for (i = 0; i < words; i++)
			p->params[i] = classic_get32(from + 4 * i);
	}
	p->params[words] = instance;
	p->param_size = (uint8_t)(words * 4);
	return 1;
}

void classic_ComponentCall(const struct classic_glue_env *e, struct classic_regs *r)
{
	uint8_t *sp = cg_stack(e, r);
	const uint8_t *block = sp + 4, *arguments = block + 4;
	const unsigned size = block[1];
	const uint32_t instance = classic_get32(arguments + size);
	struct native_parameters p;
	int32_t result = BAD_COMPONENT_SELECTOR;

	memset(&p, 0, sizeof p);
	p.flags = block[0];
	p.what = (int16_t)classic_get16(block + 2);
	{
		const int movie = movie_controller_parameters(e, p.what, arguments, size, instance, &p);

		if (movie > 0 || (movie == 0 && generic_parameters(arguments, size, instance, &p)))
			result = CallComponentDispatch(&p);
	}
	classic_put32(sp + 12 + size, (uint32_t)result);
	cg_rts(e, r, 8 + size);
}
