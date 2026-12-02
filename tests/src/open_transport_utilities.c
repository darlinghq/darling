// Copyright (C) 2026 Lubos Dolezel
//
// Open Transport utilities: atomic operations, time stamps, address string parsing, lists, memory and tasks.
// The first half uses only what macOS 10.14.4 (i386) still exports and its expected values come from black-box
// probes there (vd-upstream/mac-probes/rl1203-ot-utils.c); the second half is the rest of the documented API
// and runs where the whole Open Transport API exists (Darling), printing SKIP elsewhere.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <dlfcn.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("SKIP open_transport_utilities (32-bit only)\n");
	return 0;
}
#else
static volatile int g_taskRuns;
static void taskProc(void* arg) { g_taskRuns += arg ? *(int*) arg : 1; }
static Boolean matchValue(const void* ref, OTLink* link) { return link == (OTLink*) ref; }

int main(void)
{
	alarm(60);
	setbuf(stdout, NULL);
	OTClientContextPtr ctx = NULL;
	CHECK(InitOpenTransportInContext(kInitOTForApplicationMask, &ctx) == kOTNoError);

	// OTAtomicSetBit/OTAtomicClearBit return the previous value of the bit (Open Transport Reference, Utilities);
	// bit 0 is the least significant bit (observed). QUIRK: a bit number above 7, undefined in the
	// reference, changes nothing and reports false (macOS 10.14.4).
	UInt8 bits = 0;
	CHECK(OTAtomicSetBit(&bits, 0) == false && bits == 0x01);
	CHECK(OTAtomicSetBit(&bits, 0) == true && bits == 0x01);
	CHECK(OTAtomicSetBit(&bits, 7) == false && bits == 0x81);
	CHECK(OTAtomicTestBit(&bits, 7) == true && OTAtomicTestBit(&bits, 3) == false);
	CHECK(OTAtomicClearBit(&bits, 0) == true && bits == 0x80);
	CHECK(OTAtomicClearBit(&bits, 0) == false);
	UInt8 two[2] = { 0, 0 };
	CHECK(OTAtomicSetBit(two, 8) == false && two[0] == 0 && two[1] == 0);
	CHECK(OTAtomicTestBit(two, 8) == false);

	SInt32 v32 = 5;
	CHECK(OTAtomicAdd32(3, &v32) == 8 && v32 == 8);
	SInt8 v8 = 100;
	CHECK(OTAtomicAdd8(10, &v8) == 110 && v8 == 110);
	SInt32 big = 0x7fffffff;
	CHECK(OTAtomicAdd32(1, &big) == (SInt32) 0x80000000);
	UInt32 u32 = 1;
	CHECK(OTCompareAndSwap32(1, 2, &u32) == true && u32 == 2);
	CHECK(OTCompareAndSwap32(1, 3, &u32) == false && u32 == 2);
	UInt8 u8 = 9;
	CHECK(OTCompareAndSwap8(9, 10, &u8) == true && u8 == 10);
	CHECK(OTCompareAndSwap8(9, 11, &u8) == false && u8 == 10);

	OTLIFO lifo = { NULL };
	OTLink l1 = { NULL }, l2 = { NULL };
	OTLIFOEnqueue(&lifo, &l1);
	OTLIFOEnqueue(&lifo, &l2);
	CHECK(lifo.fHead == &l2 && l2.fNext == &l1 && l1.fNext == NULL);

	char fill[4] = { 0, 0, 0, 0 };
	OTMemset(fill, 0x11, 3);
	CHECK(fill[0] == 0x11 && fill[2] == 0x11 && fill[3] == 0);
	CHECK(OTStrLength("hello") == 5 && OTStrLength("") == 0);

	// time stamps are nanoseconds of uptime (observed, macOS 10.14.4); OTSubtractTimeStamps(result, start, end)
	// stores end - start, and a difference that does not fit 32 bits of milliseconds converts to 0xFFFFFFFF
	// (Open Transport Reference, Utilities).
	OTTimeStamp a, b, d;
	OTGetTimeStamp(&a);
	usleep(120000);
	OTGetTimeStamp(&b);
	OTSubtractTimeStamps(&d, &a, &b);
	UInt32 ms = OTTimeStampInMilliseconds(&d);
	CHECK(ms >= 100 && ms < 1000);
	OTSubtractTimeStamps(&d, &b, &a);
	CHECK(OTTimeStampInMilliseconds(&d) == 0xFFFFFFFFu);
	CHECK(OTSubtractTimeStamps(&d, &a, &b) == &d);

	// OTInetStringToHost: strictly four decimal fields of 0 to 255, no other text (macOS 10.14.4)
	InetHost host = 0xabcd;
	CHECK(OTInetStringToHost("127.0.0.1", &host) == kOTNoError && host == 0x7f000001);
	CHECK(OTInetStringToHost("0.0.0.0", &host) == kOTNoError && host == 0);
	CHECK(OTInetStringToHost("255.255.255.255", &host) == kOTNoError && host == 0xffffffffu);
	CHECK(OTInetStringToHost("01.02.03.04", &host) == kOTNoError && host == 0x01020304);
	CHECK(OTInetStringToHost("192.168.1.1", &host) == kOTNoError && host == 0xc0a80101);
	const char* bad[] = { "256.1.1.1", "1.2.3.4.5", "1.2.3.4 ", "1.2.3.4x", " 1.2.3.4", "", "...", "1..2.3", "1.2.3.", "a.b.c.d", "1.2.3", "1234", "localhost", NULL };
	for (int i = 0; bad[i]; i++)
	{
		host = 0xabcd;
		CHECK(OTInetStringToHost((char*) bad[i], &host) == kOTBadAddressErr);
	}

	// QUIRK: the Open Transport of macOS 10.14.4 has no hardware ports
	OTPortRecord record;
	memset(&record, 0xee, sizeof(record));
	CHECK(OTGetIndexedPort(&record, 0) == false);
	CHECK(OTGetDeviceTypeFromPortRef(0x200000) == 0);

	if (dlsym(RTLD_DEFAULT, "OTLIFOStealList") == NULL)
	{
		printf("PASS open_transport_utilities (subset of macOS 10.14.4; the rest is SKIP)\n");
		return g_failures != 0;
	}

	// ---- the rest of the documented utilities ----
	SInt16 v16 = 30000;
	CHECK(OTAtomicAdd16(1000, &v16) == 31000 && v16 == 31000);
	UInt16 u16 = 7;
	CHECK(OTCompareAndSwap16(7, 8, &u16) == true && u16 == 8);
	CHECK(OTCompareAndSwap16(7, 9, &u16) == false && u16 == 8);
	void* ptr = (void*) 5;
	CHECK(OTCompareAndSwapPtr((void*) 5, (void*) 6, &ptr) == true && ptr == (void*) 6);
	CHECK(OTCompareAndSwapPtr((void*) 5, (void*) 7, &ptr) == false);

	void* mem = OTAllocMemInContext(100, ctx);
	CHECK(mem != NULL);
	if (mem)
	{
		OTMemzero(mem, 100);
		CHECK(((UInt8*) mem)[99] == 0);
		OTMemset(mem, 0x5a, 100);
		CHECK(((UInt8*) mem)[0] == 0x5a && ((UInt8*) mem)[99] == 0x5a);
		char other[8];
		OTMemcpy(other, mem, 8);
		CHECK(OTMemcmp(other, mem, 8) == true);
		other[3] ^= 1;
		CHECK(OTMemcmp(other, mem, 8) == false);
		OTFreeMem(mem);
	}
	char s[16] = "ab";
	OTStrCat(s, "cd");
	CHECK(OTStrEqual(s, "abcd") && !OTStrEqual(s, "abc"));
	OTStrCopy(s, "xyz");
	CHECK(OTStrEqual(s, "xyz"));

	OTTimeStamp t0;
	OTGetTimeStamp(&t0);
	usleep(60000);
	UInt32 em = OTElapsedMilliseconds(&t0), eu = OTElapsedMicroseconds(&t0);
	CHECK(em >= 50 && em < 1000 && eu >= 50000);

	// lists
	OTLink* stolen = OTLIFOStealList(&lifo);
	CHECK(stolen == &l2 && lifo.fHead == NULL);
	OTLink* rev = OTReverseList(stolen);
	CHECK(rev == &l1 && l1.fNext == &l2 && l2.fNext == NULL);
	OTListSearchUPP matcher2 = NewOTListSearchUPP(matchValue);
	OTList list = { NULL };
	OTLink x[3] = { { NULL }, { NULL }, { NULL } };
	CHECK(OTIsEmpty(&list));
	OTAddLast(&list, &x[0]);
	OTAddLast(&list, &x[1]);
	OTAddFirst(&list, &x[2]);
	CHECK(OTGetFirst(&list) == &x[2] && OTIsInList(&list, &x[1]) && !OTIsInList(&list, &l1));
	CHECK(OTFindLink(&list, matcher2, &x[0]) == &x[0] && OTFindLink(&list, matcher2, &l1) == NULL);
	CHECK(OTRemoveLink(&list, &x[1]) == true && OTRemoveLink(&list, &x[1]) == false);
	CHECK(OTRemoveLast(&list) == &x[0] && OTRemoveFirst(&list) == &x[2] && OTRemoveFirst(&list) == NULL);
	// OTEnqueue puts the object in the list head and the previous head at linkOffset in the object
	typedef struct Item { int tag; OTLink link; } Item;
	void* head = NULL;
	Item i1 = { 1, { NULL } }, i2 = { 2, { NULL } }, i3 = { 3, { NULL } };
	OTEnqueue(&head, &i1, offsetof(Item, link));
	OTEnqueue(&head, &i2, offsetof(Item, link));
	OTEnqueue(&head, &i3, offsetof(Item, link));
	CHECK(head == &i3 && i3.link.fNext == (OTLink*) &i2);
	CHECK(OTDequeue(&head, offsetof(Item, link)) == &i3);
	CHECK(OTDequeue(&head, offsetof(Item, link)) == &i2 && OTDequeue(&head, offsetof(Item, link)) == &i1);
	CHECK(OTDequeue(&head, offsetof(Item, link)) == NULL);
	OTLIFO stack = { NULL };
	OTLink s1 = { NULL }, s2 = { NULL };
	OTLIFOEnqueue(&stack, &s1);
	OTLIFOEnqueue(&stack, &s2);
	CHECK(OTLIFODequeue(&stack) == &s2 && OTLIFODequeue(&stack) == &s1 && OTLIFODequeue(&stack) == NULL);
	CHECK(OTGetLinkObject(&i2.link, Item, link) == &i2);
	OTList fifo = { NULL };
	OTLink f[3] = { { NULL }, { NULL }, { NULL } };
	OTAddLast(&fifo, &f[0]);
	OTAddLast(&fifo, &f[1]);
	OTAddLast(&fifo, &f[2]);
	CHECK(OTGetFirst(&fifo) == &f[0] && OTGetLast(&fifo) == &f[2] && OTGetIndexedLink(&fifo, 1) == &f[1] && OTGetIndexedLink(&fifo, 3) == NULL);
	OTListSearchUPP matcher = NewOTListSearchUPP(matchValue);
	CHECK(OTFindAndRemoveLink(&fifo, matcher, &f[1]) == &f[1] && OTGetIndexedLink(&fifo, 1) == &f[2]);
	DisposeOTListSearchUPP(matcher);
	OTLock lock = 0;
	CHECK(OTAcquireLock(&lock) == true && OTAcquireLock(&lock) == false);
	OTClearLock(&lock);
	CHECK(OTAcquireLock(&lock) == true);
	CHECK(OTCanMakeSyncCall() && !OTIsAtInterruptLevel());
	UInt32 secs = OTGetClockTimeInSecs();
	CHECK(secs < 3600); // seconds since Open Transport was initialized

	// UPPs
	OTProcessUPP upp = NewOTProcessUPP(taskProc);
	int one = 1, ten = 10;
	InvokeOTProcessUPP(&ten, upp);
	CHECK(g_taskRuns == 10);
	g_taskRuns = 0;

	// deferred and timer tasks
	long dt = OTCreateDeferredTaskInContext(upp, &one, ctx);
	CHECK(dt != 0);
	CHECK(OTScheduleDeferredTask(dt) == true);
	for (int i = 0; i < 100 && g_taskRuns == 0; i++)
		usleep(10000);
	CHECK(g_taskRuns == 1);
	CHECK(OTDestroyDeferredTask(dt) == kOTNoError);
	long tt = OTCreateTimerTaskInContext(upp, &one, ctx);
	g_taskRuns = 0;
	OTTimeStamp t1;
	OTGetTimeStamp(&t1);
	CHECK(OTScheduleTimerTask(tt, 100) == true);
	usleep(30000);
	CHECK(g_taskRuns == 0);
	for (int i = 0; i < 100 && g_taskRuns == 0; i++)
		usleep(10000);
	CHECK(g_taskRuns == 1 && OTElapsedMilliseconds(&t1) >= 90);
	CHECK(OTScheduleTimerTask(tt, 200) == true);
	CHECK(OTCancelTimerTask(tt) == true && OTCancelTimerTask(tt) == false);
	usleep(300000);
	CHECK(g_taskRuns == 1);
	OTDestroyTimerTask(tt);
	DisposeOTProcessUPP(upp);

	// addresses
	InetAddress ia;
	OTInitInetAddress(&ia, 8080, 0x7f000001);
	CHECK(ia.fAddressType == AF_INET && ia.fPort == 8080 && ia.fHost == 0x7f000001);
	DNSAddress da;
	size_t n = OTInitDNSAddress(&da, "example.com:80");
	CHECK(da.fAddressType == AF_DNS && strcmp(da.fName, "example.com:80") == 0 && n == 2 + strlen("example.com:80") + 1);
	char text[32];
	OTInetHostToString(0xc0a80102, text);
	CHECK(strcmp(text, "192.168.1.2") == 0);
	CloseOpenTransportInContext(ctx);
	printf(g_failures ? "FAILED %d checks\n" : "PASS open_transport_utilities\n", g_failures);
	return g_failures != 0;
}
#endif
