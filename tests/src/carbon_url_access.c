// Copyright (C) 2026 Lubos Dolezel
//
// Transfers fail with paramErr and leave their outputs alone on macOS 10.14.4 i386.
// Darling also provides the earlier URL reference lifecycle and properties.
#include <Carbon/Carbon.h>
#include <stdio.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static OSStatus notify(void* context, URLEvent event, URLCallbackInfo* info)
{
	return (OSStatus) event;
}

int main(void)
{
	URLReference ref = (URLReference) 0x1234;
	UInt32 version = 77;
	Handle data = NewHandle(0);

#ifdef DARLING
	CHECK(URLNewReference("file:///etc/hosts", &ref) == noErr && ref && ref != (URLReference) 0x1234);
	CHECK(URLDisposeReference(ref) == noErr);
	CHECK(URLNewReference("ftp://host/x", &ref) == noErr && ref);
	CHECK(URLDisposeReference(ref) == noErr);
	CHECK(URLSetProperty(NULL, "URLUserName", "a", 1) == kURLInvalidURLReferenceError);
	CHECK(URLDisposeReference(NULL) == kURLInvalidURLReferenceError);
#else
	CHECK(URLNewReference("file:///etc/hosts", &ref) == paramErr && ref == (URLReference) 0x1234);
	CHECK(URLNewReference("ftp://host/x", &ref) == paramErr);
	CHECK(URLSetProperty(NULL, "URLUserName", "a", 1) == paramErr);
	CHECK(URLDisposeReference(NULL) == paramErr);
#endif
	CHECK(URLNewReference(NULL, NULL) == paramErr);
	CHECK(URLSimpleDownload("file:///etc/hosts", NULL, data, 0, NULL, NULL) == paramErr && GetHandleSize(data) == 0);
	CHECK(URLSimpleUpload("ftp://host/x", NULL, 0, NULL, NULL) == paramErr);
	CHECK(URLUpload(NULL, NULL, 0, NULL, NULL) == paramErr);
	CHECK(URLOpen(NULL, NULL, 0, NULL, 0, NULL) == paramErr);
	CHECK(URLGetURLAccessVersion(&version) == paramErr && version == 77);
	URLNotifyUPP upp = NewURLNotifyUPP(notify);
	CHECK(upp && InvokeURLNotifyUPP(NULL, 5, NULL, upp) == 5);
	DisposeURLNotifyUPP(upp);
	DisposeHandle(data);
	printf(g_failures ? "FAIL carbon_url_access\n" : "PASS carbon_url_access\n");
	return g_failures != 0;
}
