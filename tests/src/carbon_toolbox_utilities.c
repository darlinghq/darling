// Copyright (C) 2026 Lubos Dolezel
//
// Toolbox and operating-system utilities of the 32-bit Carbon API, from Inside Macintosh and the Carbon references:
//   - Enqueue and Dequeue (Operating System Utilities): the order of a queue, qErr for an element that is not in it;
//   - the Notification Manager (Processes, chapter 5): nmTypErr for a request that is not of nmType, qErr when removing one
//     that is not installed, and the response procedure that is called after the notification, from the run loop;
//   - ReadLocation: the offset from GMT of the time zone;
//   - LMSetResLoad and LMGetResLoad, LMGetSysMap;
//   - UnregisterComponent and CallComponentFunctionWithStorage (Component Manager);
//   - CreateNewPort, CreateNewPortForCGDisplayID, DisposePort and GetQDGlobalsThePort, GetCCursor of a cursor that does not exist;
//   - LMGetTheMenu with no menu highlighted, the UPP routines of Navigation Services as functions.
//
//   carbon_toolbox_utilities   prints PASS carbon_toolbox_utilities, or FAIL lines
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("PASS carbon_toolbox_utilities (32-bit only)\n");
	return 0;
}
#else

static void testQueues(void)
{
	QHdr header;
	QElem a, b, c;

	memset(&header, 0, sizeof header);
	Enqueue((QElemPtr) &a, &header);
	Enqueue((QElemPtr) &b, &header);
	Enqueue((QElemPtr) &c, &header);
	CHECK(header.qHead == &a && a.qLink == &b && b.qLink == &c && c.qLink == NULL && header.qTail == &c);
	CHECK(Dequeue((QElemPtr) &b, &header) == noErr);
	CHECK(header.qHead == &a && a.qLink == &c && header.qTail == &c);
	CHECK(Dequeue((QElemPtr) &b, &header) == qErr);
	CHECK(Dequeue((QElemPtr) &c, &header) == noErr && header.qTail == &a && a.qLink == NULL);
	CHECK(Dequeue((QElemPtr) &a, &header) == noErr && header.qHead == NULL && header.qTail == NULL);
}

static int g_responses;
static NMRec g_request;

static void response(NMRecPtr request)
{
	g_responses++;
	CHECK(request == &g_request);
	CHECK(NMRemove(request) == noErr);
}

static void testNotifications(void)
{
	NMRec bad;
	memset(&bad, 0, sizeof bad);
	CHECK(NMInstall(&bad) == nmTypErr);
	CHECK(NMRemove(&bad) == nmTypErr);

	memset(&g_request, 0, sizeof g_request);
	g_request.qType = nmType;
	g_request.nmResp = NewNMUPP(response);
	CHECK(NMRemove(&g_request) == qErr);
	CHECK(NMInstall(&g_request) == noErr);
	// The notification is given later, from the main run loop; NMInstall does not call the response procedure itself
	CHECK(g_responses == 0);
	for (int i = 0; i < 20 && g_responses == 0; i++)
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, true);
	CHECK(g_responses == 1);
	CHECK(NMRemove(&g_request) == qErr);

	// A request removed before it is given is not given
	g_responses = 0;
	CHECK(NMInstall(&g_request) == noErr);
	CHECK(NMRemove(&g_request) == noErr);
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.1, false);
	CHECK(g_responses == 0);
}

static void testLocation(void)
{
	MachineLocation loc;
	memset(&loc, 0x55, sizeof loc);
	ReadLocation(&loc);

	time_t now = time(NULL);
	struct tm local;
	localtime_r(&now, &local);
	long delta = loc.u.gmtDelta & 0x00FFFFFF;
	if (delta & 0x00800000)
		delta -= 0x01000000;
	CHECK(delta == local.tm_gmtoff);
	CHECK(((loc.u.gmtDelta >> 24) & 0x80) == (local.tm_isdst > 0 ? 0x80 : 0));
	CHECK(loc.latitude == 0 && loc.longitude == 0);
}

static void testResources(void)
{
	CHECK(LMGetResLoad());
	LMSetResLoad(false);
	CHECK(!LMGetResLoad());
	LMSetResLoad(true);
	CHECK(LMGetResLoad());
	CHECK(LMGetSysMap() == kSystemResFile);
}

static long g_args[4];

static ComponentResult twoArguments(Handle storage, long first, long second)
{
	g_args[0] = (long) storage;
	g_args[1] = first;
	g_args[2] = second;
	return 42;
}

static ComponentResult noStorage(long first, long second)
{
	g_args[1] = first;
	g_args[2] = second;
	return 43;
}

static ComponentResult entry(ComponentParameters* params, Handle storage)
{
	return noErr;
}

static void testComponents(void)
{
	ComponentDescription description = { 'tEsT', 'tEsT', 'tEsT', 0, 0 };
	Component c = RegisterComponent(&description, NewComponentRoutineUPP(entry), 0, NULL, NULL, NULL);
	CHECK(c != NULL);
	CHECK(UnregisterComponent(c) == noErr);
	CHECK(UnregisterComponent(c) == invalidComponentID);

	// The parameters of a request with two arguments, the last one first (32-bit layout)
	struct { UInt8 flags, paramSize; SInt16 what; long params[3]; } request = { 0, 8, 5, { 222, 111, 0 } };
	CHECK(CallComponentFunctionWithStorage((Handle) 0x77, (ComponentParameters*) &request, (ProcPtr) twoArguments) == 42);
	CHECK(g_args[0] == 0x77 && g_args[1] == 111 && g_args[2] == 222);
	// CallComponentUPP is CallComponentFunction: the routine gets the arguments only, the last one first in the request
	g_args[0] = g_args[1] = g_args[2] = 0;
	CHECK(CallComponentUPP((ComponentParameters*) &request, (ProcPtr) noStorage) == 43);
	CHECK(g_args[1] == 111 && g_args[2] == 222);
	CHECK(CallComponentUPP((ComponentParameters*) &request, NULL) == badComponentSelector);
	CHECK(CallComponentUPP(NULL, (ProcPtr) noStorage) == badComponentSelector);
	CHECK(CallComponentFunctionWithStorageProcInfo((Handle) 0x78, (ComponentParameters*) &request, (ProcPtr) twoArguments, 0)
		== 42 && g_args[0] == 0x78);
}

static void navEvent(NavEventCallbackMessage selector, NavCBRecPtr parms, void* ud)
{
}

static void testQuickDraw(void)
{
	GrafPtr before;
	GetPort(&before);
	CGrafPtr port = CreateNewPort();
	CHECK(port != NULL);
	if (port)
	{
		Rect bounds;
		GetPortBounds(port, &bounds);
		CHECK(!EmptyRect(&bounds));
		SetPort((GrafPtr) port);
		CHECK(GetQDGlobalsThePort() == (GrafPtr) port);
		SetPort(before);
		DisposePort(port);
	}
	DisposePort(NULL);
	CHECK(GetQDGlobalsThePort() == before);

	CGDirectDisplayID display = CGMainDisplayID();
	port = CreateNewPortForCGDisplayID((UInt32) display);
	CHECK(port != NULL);
	if (port)
	{
		Rect bounds;
		CGRect cg = CGDisplayBounds(display);
		GetPortBounds(port, &bounds);
		CHECK(bounds.right - bounds.left == (int) cg.size.width && bounds.bottom - bounds.top == (int) cg.size.height);
		DisposePort(port);
	}
	CHECK(CreateNewPortForCGDisplayID(0) == NULL);

	// No 'crsr' resource of that number
	CHECK(GetCCursor(32123) == NULL);
	DisposeCCursor(NULL);
}

static void testToolbox(void)
{
	CHECK(LMGetTheMenu() == 0);
	NavEventUPP upp = NewNavEventUPP(navEvent);
	CHECK(upp != NULL);
	DisposeNavEventUPP(upp);
}

int main(void)
{
	testQueues();
	testNotifications();
	testLocation();
	testResources();
	testComponents();
	testQuickDraw();
	testToolbox();
	if (g_failures == 0)
		printf("PASS carbon_toolbox_utilities\n");
	return g_failures != 0;
}
#endif
