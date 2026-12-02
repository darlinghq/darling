// Copyright (C) 2026 Lubos Dolezel
//
// Open Transport Internet services (name resolution, interface information, address helpers) and the
// AppleTalk and name-registry entry points, which report that no such provider can be opened.
// macOS 10.14.4 only has stubs of these calls, so the test prints SKIP when it does not find the whole API.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <dlfcn.h>
#include <pthread.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("SKIP open_transport_inet (32-bit only)\n");
	return 0;
}
#else
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static OTEventCode g_code;
static OTResult g_result;
static void* g_cookie;
static volatile int g_got;
static void notifier(void* ctx, OTEventCode code, OTResult result, void* cookie)
{
	(void) ctx;
	pthread_mutex_lock(&g_lock);
	g_code = code;
	g_result = result;
	g_cookie = cookie;
	g_got = 1;
	pthread_mutex_unlock(&g_lock);
}

static int waitNotify(void)
{
	for (int i = 0; i < 500 && !g_got; i++)
		usleep(10000);
	return g_got;
}

int main(void)
{
	alarm(60);
	setbuf(stdout, NULL);
	if (dlsym(RTLD_DEFAULT, "OTLIFOStealList") == NULL)
	{
		printf("SKIP open_transport_inet (this system has only stubs of Open Transport)\n");
		return 0;
	}
	OTClientContextPtr ctx = NULL;
	CHECK(InitOpenTransportInContext(kInitOTForApplicationMask, &ctx) == kOTNoError);

	OSStatus err = 99;
	InetSvcRef svc = OTOpenInternetServicesInContext(kDefaultInternetServicesPath, 0, &err, ctx);
	CHECK(svc != NULL && err == kOTNoError);
	CHECK(OTIsSynchronous(svc));

	InetHostInfo hinfo;
	memset(&hinfo, 0xee, sizeof(hinfo));
	CHECK(OTInetStringToAddress(svc, "localhost", &hinfo) == kOTNoError);
	CHECK(hinfo.addrs[0] == 0x7f000001 && hinfo.name[0] != 0);
	CHECK(OTInetStringToAddress(svc, "no-such-host.invalid", &hinfo) == kOTBadNameErr);
	char name[256];
	CHECK(OTInetAddressToName(svc, 0x7f000001, name) == kOTNoError && name[0] != 0);
	InetSysInfo sys;
	CHECK(OTInetSysInfo(svc, "", &sys) == kOTNoError && sys.osType[0] != 0);
	CHECK(OTInetStringToAddress((InetSvcRef) 0x10, "localhost", &hinfo) == kOTBadReferenceErr);

	// interfaces: the first is the primary one, the loopback interface exists somewhere in the list
	InetInterfaceInfo ii;
	int found = 0, count = 0;
	for (SInt32 i = 0; i < 16; i++)
	{
		memset(&ii, 0xee, sizeof(ii));
		if (OTInetGetInterfaceInfo(&ii, i) != kOTNoError)
			break;
		count++;
		if (ii.fAddress == 0x7f000001)
		{
			found = 1;
			CHECK(ii.fNetmask == 0xff000000);
		}
		CHECK(ii.fIfMTU > 0);
	}
	CHECK(count >= 1 && found);
	CHECK(OTInetGetInterfaceInfo(&ii, kDefaultInetInterface) == kOTNoError && ii.fAddress != 0);
	CHECK(OTInetGetInterfaceInfo(&ii, 1000) == kOTNoAddressErr);
	UInt32 secondaries = 8;
	InetHost secondary[8];
	CHECK(OTInetGetSecondaryAddresses(secondary, &secondaries, kDefaultInetInterface) == kOTNoError && secondaries <= 8);
	CHECK(OTCloseProvider(svc) == kOTNoError);

	// asynchronous mode: the lookup completes in a notification
	g_got = 0;
	CHECK(OTAsyncOpenInternetServicesInContext(kDefaultInternetServicesPath, 0, notifier, NULL, ctx) == kOTNoError);
	CHECK(waitNotify() && g_code == T_OPENCOMPLETE && g_result == kOTNoError && g_cookie != NULL);
	svc = g_cookie;
	g_got = 0;
	memset(&hinfo, 0, sizeof(hinfo));
	CHECK(OTInetStringToAddress(svc, "localhost", &hinfo) == kOTNoError);
	CHECK(waitNotify() && g_code == T_DNRSTRINGTOADDRCOMPLETE && g_result == kOTNoError && g_cookie == &hinfo);
	CHECK(hinfo.addrs[0] == 0x7f000001);
	g_got = 0;
	CHECK(OTInetAddressToName(svc, 0x7f000001, name) == kOTNoError);
	CHECK(waitNotify() && g_code == T_DNRADDRTONAMECOMPLETE && g_result == kOTNoError);
	CHECK(OTCloseProvider(svc) == kOTNoError);

	// the domain name resolver as a mapper: names resolve, nothing registers
	MapperRef mapper = OTOpenMapperInContext(OTCreateConfiguration(kDNRName), 0, &err, ctx);
	CHECK(mapper != NULL && err == kOTNoError);
	TLookupRequest lookup;
	TLookupReply reply;
	UInt8 lookupBuf[128];
	memset(&lookup, 0, sizeof(lookup));
	memset(&reply, 0, sizeof(reply));
	lookup.name.buf = (UInt8*) "localhost:25";
	lookup.name.len = 12;
	lookup.maxcnt = 1;
	reply.names.buf = lookupBuf;
	reply.names.maxlen = sizeof(lookupBuf);
	CHECK(OTLookupName(mapper, &lookup, &reply) == kOTNoError && reply.rspcount == 1);
	TLookupBuffer* entry = (TLookupBuffer*) lookupBuf;
	CHECK(entry->fAddressLength == sizeof(InetAddress) && entry->fNameLength == 9);
	InetAddress hostAddr;
	memcpy(&hostAddr, entry->fAddressBuffer, sizeof(hostAddr));
	CHECK(hostAddr.fAddressType == AF_INET && hostAddr.fPort == 25 && hostAddr.fHost == 0x7f000001);
	CHECK(OTRegisterName(mapper, NULL, NULL) == kOTNotSupportedErr && OTDeleteNameByID(mapper, 1) == kOTNotSupportedErr);
	CHECK(OTCloseProvider(mapper) == kOTNoError);

	// AppleTalk and the name registry cannot be opened
	CHECK(OTOpenAppleTalkServicesInContext(kDefaultAppleTalkServicesPath, 0, &err, ctx) == NULL && err == kOTBadConfigurationErr);
	CHECK(OTOpenMapperInContext(OTCreateConfiguration("nbp"), 0, &err, ctx) == NULL && err == kOTBadConfigurationErr);
	CHECK(OTOpenInternetServicesInContext(OTCreateConfiguration("tcp"), 0, &err, ctx) == NULL && err == kOTBadConfigurationErr);
	TNetbuf nb = { 0 };
	CHECK(OTATalkGetMyZone(NULL, &nb) == kOTBadReferenceErr);
	CHECK(OTRegisterName(NULL, NULL, NULL) == kOTBadReferenceErr && OTLookupName(NULL, NULL, NULL) == kOTBadReferenceErr);
	CHECK(OTDeleteNameByID(NULL, 1) == kOTBadReferenceErr);
	NBPAddress nbp;
	CHECK(OTInitNBPAddress(&nbp, "Name:Type@Zone") == sizeof(OTAddressType) + strlen("Name:Type@Zone") && nbp.fAddressType == AF_ATALK_NBP);
	CHECK(kNBPEntityBufferSize == 105);
	DDPAddress ddp;
	OTInitDDPAddress(&ddp, 3, 4, 5, 6);
	CHECK(ddp.fAddressType == AF_ATALK_DDP && ddp.fNetwork == 3 && ddp.fNodeID == 4 && ddp.fSocket == 5 && ddp.fDDPType == 6);

	// option buffers
	UInt8 optbuf[64];
	memset(optbuf, 0, sizeof(optbuf));
	TOption* o1 = (TOption*) optbuf;
	o1->len = kOTOptionHeaderSize + 4;
	o1->level = INET_IP;
	o1->name = kIP_TTL;
	TOption* o2 = (TOption*) (optbuf + 20);
	o2->len = kOTOptionHeaderSize + 4;
	o2->level = INET_TCP;
	o2->name = TCP_NODELAY;
	TOption* cur = NULL;
	CHECK(OTNextOption(optbuf, 40, &cur) == kOTNoError && cur == o1);
	CHECK(OTNextOption(optbuf, 40, &cur) == kOTNoError && cur == o2);
	CHECK(OTNextOption(optbuf, 40, &cur) == kOTNoError && cur == NULL);
	CHECK(OTFindOption(optbuf, 40, INET_TCP, TCP_NODELAY) == o2 && OTFindOption(optbuf, 40, INET_UDP, 1) == NULL);

	CloseOpenTransportInContext(ctx);
	printf(g_failures ? "FAILED %d checks\n" : "PASS open_transport_inet\n", g_failures);
	return g_failures != 0;
}
#endif
