// Copyright (C) 2026 Lubos Dolezel
//
// QUIRK test: OTOptionManagement with no place for the result (ret NULL) carries the request out and drops the result.
// Not documented; the evidence is of the weakest kind (inference, see the QUIRK comment of OTOptionManagement in
// OTOptions.c). macOS 10.14.4 has no working Open Transport (OTCreateConfiguration gives NULL), so the test prints SKIP
// when it cannot open the endpoint. 32-bit only.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("SKIP ot_option_management_null_result (32-bit only)\n");
	return 0;
}
#else
// The option IP_REUSEADDR of the IP level as a request of one UInt32 value
static void makeRequest(UInt8* buffer, TOptMgmt* req, UInt32 value, OTFlags action)
{
	TOptionHeader* h = (TOptionHeader*) buffer;
	memset(buffer, 0, 64);
	h->len = kOTOptionHeaderSize + sizeof(UInt32);
	h->level = INET_IP;
	h->name = kIP_REUSEADDR;
	*(UInt32*) (buffer + kOTOptionHeaderSize) = value;
	req->opt.maxlen = h->len;
	req->opt.len = h->len;
	req->opt.buf = buffer;
	req->flags = action;
}

static UInt32 currentValue(EndpointRef ep)
{
	UInt8 in[64], out[64];
	TOptMgmt req, ret;
	makeRequest(in, &req, 0, T_CURRENT);
	memset(out, 0, sizeof(out));
	ret.opt.maxlen = sizeof(out);
	ret.opt.len = 0;
	ret.opt.buf = out;
	ret.flags = 0;
	if (OTOptionManagement(ep, &req, &ret) != kOTNoError || ret.opt.len < kOTOptionHeaderSize + sizeof(UInt32))
		return 0xdeadbeef;
	return *(UInt32*) (out + kOTOptionHeaderSize);
}

int main(void)
{
	setbuf(stdout, NULL);
	OTClientContextPtr ctx = NULL;
	if (InitOpenTransportInContext(kInitOTForApplicationMask, &ctx) != noErr) {
		printf("SKIP ot_option_management_null_result (no Open Transport)\n");
		return 0;
	}
	OSStatus err = 0;
	OTConfigurationRef cfg = OTCreateConfiguration("udp");
	EndpointRef ep = cfg ? OTOpenEndpointInContext(cfg, 0, NULL, &err, ctx) : NULL;
	if (!ep) {
		printf("SKIP ot_option_management_null_result (no UDP endpoint)\n");
		return 0;
	}
	CHECK(OTBind(ep, NULL, NULL) == noErr);
	CHECK(currentValue(ep) == 0);

	UInt8 in[64];
	TOptMgmt req;
	// the negotiation is carried out although the result has nowhere to go
	makeRequest(in, &req, 1, T_NEGOTIATE);
	CHECK(OTOptionManagement(ep, &req, NULL) == noErr);
	CHECK(currentValue(ep) == 1);
	makeRequest(in, &req, 0, T_NEGOTIATE);
	CHECK(OTOptionManagement(ep, &req, NULL) == noErr);
	CHECK(currentValue(ep) == 0);
	// a check and a read ask for nothing to keep
	makeRequest(in, &req, 1, T_CHECK);
	CHECK(OTOptionManagement(ep, &req, NULL) == noErr);
	CHECK(currentValue(ep) == 0);
	makeRequest(in, &req, 0, T_CURRENT);
	CHECK(OTOptionManagement(ep, &req, NULL) == noErr);
	// no request is still an error
	CHECK(OTOptionManagement(ep, NULL, NULL) == kOTBadOptionErr);
	// a bad flag is still reported
	makeRequest(in, &req, 1, 0x7777);
	CHECK(OTOptionManagement(ep, &req, NULL) == kOTBadFlagErr);

	OTCloseProvider(ep);
	CloseOpenTransportInContext(ctx);
	if (g_failures) {
		printf("FAILED\n");
		return 1;
	}
	printf("PASS\n");
	return 0;
}
#endif
