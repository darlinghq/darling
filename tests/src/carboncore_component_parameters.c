// The Component Manager's parameter block (CarbonCore, Components.h): paramSize counts the bytes of a request's parameters without
// the component instance (Inside Macintosh: More Macintosh Toolbox, chapter 6). On 32-bit machines the parameters are stored last
// first and the instance follows them; on 64-bit ones the instance comes first and the parameters follow in order. Build and run it
// for i386 as well as x86_64.
#include <CoreServices/CoreServices.h>
#include <alloca.h>
#include <stdio.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL: %s\n", #cond); failures++; } else printf("PASS: %s\n", #cond); } while (0)

enum { kTestType = 'cppT', kTestSubType = 'cppS', kThreeSelect = 1, kStorageValue = 0x5a5a };

static long openParam, closeParam;
static Handle seenStorage;
static long seenA, seenB, seenC;

static ComponentResult three(Handle storage, long a, long b, long c)
{
	seenStorage = storage;
	seenA = a;
	seenB = b;
	seenC = c;
	return noErr;
}

static ComponentResult canDo(Handle storage, long selector)
{
	return selector == kThreeSelect || selector == kComponentCanDoSelect;
}

static ComponentResult entry(ComponentParameters* params, Handle storage)
{
	switch (params->what) {
	case kComponentOpenSelect:
		// the open request's one parameter is the new instance
		openParam = params->params[0];
		SetComponentInstanceStorage((ComponentInstance) openParam, (Handle) (long) kStorageValue);
		return noErr;
	case kComponentCloseSelect:
		closeParam = params->params[0];
		return noErr;
	case kComponentCanDoSelect:
		return CallComponentFunctionWithStorage(storage, params, (ProcPtr) canDo);
	case kThreeSelect:
		return CallComponentFunctionWithStorage(storage, params, (ProcPtr) three);
	default:
		return badComponentSelector;
	}
}

// A request built as a client's glue builds it
static ComponentResult request3(ComponentInstance ci, SInt16 what, long a, long b, long c)
{
	ComponentParameters* p = (ComponentParameters*) alloca(sizeof(ComponentParameters) + 3 * sizeof(long));
	p->flags = 0;
	p->what = what;
	p->paramSize = 3 * sizeof(long);
#if __LP64__
	p->params[0] = (long) ci;
	p->params[1] = a;
	p->params[2] = b;
	p->params[3] = c;
#else
	p->params[0] = c;
	p->params[1] = b;
	p->params[2] = a;
	p->params[3] = (long) ci;
#endif
	return CallComponentDispatch(p);
}

int main(void)
{
	ComponentDescription cd = { kTestType, kTestSubType, 'test', 0, 0 };
	Component c = RegisterComponent(&cd, NewComponentRoutineUPP(entry), 0, NULL, NULL, NULL);
	CHECK(c != NULL);

	ComponentInstance ci = OpenComponent(c);
	CHECK(ci != NULL);
	CHECK(openParam == (long) ci);

	CHECK(request3(ci, kThreeSelect, 11, 22, 33) == noErr);
	CHECK(seenA == 11 && seenB == 22 && seenC == 33);
	CHECK(seenStorage == (Handle) (long) kStorageValue);
	printf("  arguments %ld %ld %ld\n", seenA, seenB, seenC);

	CHECK(CallComponentCanDo(ci, kThreeSelect) == 1);
	CHECK(CallComponentCanDo(ci, 99) == 0);

	// a block whose instance the Component Manager does not know
	CHECK(request3((ComponentInstance) (long) 0x7fff0000, kThreeSelect, 1, 2, 3) == badComponentInstance);

	CHECK(CloseComponent(ci) == noErr);
	CHECK(closeParam == (long) ci);
	CHECK(UnregisterComponent(c) == noErr);

	printf("%s\n", failures ? "FAILED" : "ALL PASSED");
	return failures != 0;
}
