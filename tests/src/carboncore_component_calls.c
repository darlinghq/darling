// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

static unsigned opened, closed, registered, unregistered, targeted;

static ComponentResult dispatch(ComponentParameters* params, Handle storage)
{
	(void) storage;
	switch (params->what)
	{
		case kComponentOpenSelect: ++opened; return noErr;
		case kComponentCloseSelect: ++closed; return noErr;
		case kComponentRegisterSelect: ++registered; return noErr;
		case kComponentUnregisterSelect: ++unregistered; return noErr;
		case kComponentTargetSelect: ++targeted; return noErr;
		case kComponentVersionSelect: return 0x102;
		default: return badComponentSelector;
	}
}

int main(void)
{
	ComponentRoutineUPP upp = NewComponentRoutineUPP(dispatch);
	ComponentDescription description = {0x74657374, 0x636f6d70, 0, 0, 0};
	long typeSeed = GetComponentTypeModSeed(description.componentType);
	long otherSeed = GetComponentTypeModSeed(description.componentType + 1);
	Component c = RegisterComponent(&description, upp, 0, NULL, NULL, NULL);
	CHECK(c);
	CHECK(GetComponentTypeModSeed(description.componentType) != typeSeed);
	CHECK(GetComponentTypeModSeed(description.componentType + 1) == otherSeed);
	CHECK(ResolveComponentAlias(c) == c);
	ComponentInstance instance = OpenComponent(c);
	CHECK(instance && opened == 1);
	CHECK(GetComponentInstanceA5(instance) == 0);
	CHECK(CallComponentOpen(instance, instance) == noErr && opened == 2);
	CHECK(CallComponentClose(instance, instance) == noErr && closed == 1);
	CHECK(CallComponentVersion(instance) == 0x102);
	CHECK(CallComponentTarget(instance, instance) == noErr && targeted == 1);
	unsigned prior = registered;
	CHECK(CallComponentRegister(instance) == noErr && registered == prior + 1);
	prior = unregistered;
	CHECK(CallComponentUnregister(instance) == noErr && unregistered == prior + 1);
	Str255 out;
	CHECK(GetComponentIndString(c, out, 1, 0) != noErr);
	CHECK(CloseComponent(instance) == noErr && closed == 2);
	CHECK(UnregisterComponent(c) == noErr);
	DisposeComponentRoutineUPP(upp);
	return 0;
}
