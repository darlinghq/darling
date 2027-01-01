/* Copyright (C) 2026 Lubos Dolezel */

#include <CoreServices/CoreServices.h>
#include <AudioToolbox/AudioServices.h>
#include <OSServices/OSServices.h>
#undef NDEBUG
#include <assert.h>
#include <Security/SecKeychain.h>
#include <Security/SecKeychainItem.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <SecurityHI/KeychainHI.h>

#if !__LP64__

static OSStatus kcCallback(KCEvent event, KCCallbackInfo* info, void* context)
{
	assert(event == kLockKCEvent && info == context);
	return noErr;
}

static OSStatus recordKeychainEvent(KCEvent event, KCCallbackInfo* info, void* context)
{
	assert(info);
	if (event == kAddKCEvent)
		__sync_add_and_fetch((unsigned*) context, 1);
	return noErr;
}

static OSStatus recordSecurityEvent(SecKeychainEvent event, SecKeychainCallbackInfo* info, void* context)
{
	if (event == kSecAddEvent)
		__sync_add_and_fetch((unsigned*) context, 1);
	return noErr;
}

#ifdef DARLING
// The keychain calls run on a keychain file of the test's own. Security keeps the default keychain and the search
// list below $HOME, so HOME is a temporary folder from before the first Security call: the keychains and settings
// the test was started with are neither read nor written.
static char keychainHome[] = "/tmp/cb-services-home-XXXXXX";
static char keychainPath[128];
static SecKeychainRef ownKeychain;
static SecKeychainRef previousDefault;
static CFArrayRef previousSearchList;

static void setUpKeychain(void)
{
	assert(mkdtemp(keychainHome));
	assert(setenv("HOME", keychainHome, 1) == 0);
	const char* folders[] = { "Library", "Library/Preferences", "Library/Keychains" };
	for (unsigned i = 0; i < 3; ++i) {
		char folder[128];
		snprintf(folder, sizeof(folder), "%s/%s", keychainHome, folders[i]);
		assert(mkdir(folder, 0700) == 0);
	}
	snprintf(keychainPath, sizeof(keychainPath), "%s/Library/Keychains/cb-services.keychain", keychainHome);
	(void) SecKeychainCopyDefault(&previousDefault);
	assert(SecKeychainCopySearchList(&previousSearchList) == noErr);
	assert(SecKeychainCreate(keychainPath, 1, "x", false, NULL, &ownKeychain) == noErr);
	CFArrayRef list = CFArrayCreate(NULL, (const void**) &ownKeychain, 1, &kCFTypeArrayCallBacks);
	assert(SecKeychainSetSearchList(list) == noErr);
	CFRelease(list);
	assert(SecKeychainSetDefault(ownKeychain) == noErr);

	// Nothing below may run against another keychain.
	SecKeychainRef current = NULL;
	char path[1024];
	UInt32 length = sizeof(path);
	assert(SecKeychainCopyDefault(&current) == noErr);
	assert(SecKeychainGetPath(current, &length, path) == noErr);
	assert(strstr(path, keychainHome + strlen("/tmp/")));
	CFRelease(current);
}

static void tearDownKeychain(void)
{
	if (previousDefault) {
		(void) SecKeychainSetDefault(previousDefault);
		CFRelease(previousDefault);
	}
	assert(SecKeychainSetSearchList(previousSearchList) == noErr);
	CFRelease(previousSearchList);
	assert(SecKeychainDelete(ownKeychain) == noErr);
	CFRelease(ownKeychain);
	const char* left[] = { "Library/Preferences/com.apple.security.plist", "Library/Preferences",
		"Library/Keychains", "Library", "" };
	for (unsigned i = 0; i < 5; ++i) {
		char path[128];
		snprintf(path, sizeof(path), "%s/%s", keychainHome, left[i]);
		(void) remove(path);
	}
}

static void testKeychain(void)
{
	assert(KCLock(ownKeychain) == noErr);
	Str255 password = { 1, 'x' };
	assert(KCUnlock(ownKeychain, password) == noErr);
	assert(KCLock(ownKeychain) == noErr);
	assert(kcunlock(ownKeychain, "x") == noErr);
	KCCallbackInfo info = { 0 };
	KCCallbackUPP callback = NewKCCallbackUPP(kcCallback);
	assert(InvokeKCCallbackUPP(kLockKCEvent, &info, &info, callback) == noErr);
	DisposeKCCallbackUPP(callback);
	Boolean previous = KCIsInteractionAllowed();
	if (KCSetInteractionAllowed(false) == noErr) {
		assert(!KCIsInteractionAllowed());
		const unsigned char account[] = { 10, 'n', 'o', '-', 's', 'u', 'c', 'h', '-', 'i', 'd' };
		(void) KCFindGenericPassword(account, account, 0, NULL, NULL, NULL);
		(void) kcfindgenericpassword("no-such-service", "no-such-account", 0, NULL, NULL, NULL);
		(void) KCFindInternetPassword(account, NULL, account, 0, 0, 0, 0, NULL, NULL, NULL);
		(void) KCFindInternetPasswordWithPath(account, NULL, account, account, 0, 0, 0, 0, NULL, NULL, NULL);
		(void) kcfindinternetpassword("no-such-host.invalid", NULL, "no-such-account", 0, 0, 0, 0, NULL, NULL, NULL);
		(void) kcfindinternetpasswordwithpath("no-such-host.invalid", NULL, "no-such-account",
			"/", 0, 0, 0, 0, NULL, NULL, NULL);
		(void) KCFindAppleSharePassword(NULL, account, account, account, account, 0, NULL, NULL, NULL);
		(void) kcfindapplesharepassword(NULL, "no-such-host.invalid", "no-such-host", "no-such-volume",
			"no-such-account", 0, NULL, NULL, NULL);
		assert(KCSetInteractionAllowed(previous) == noErr);
	}
	assert(KCCountKeychains() >= 1);
	KCRef keychain = NULL;
	assert(KCGetIndKeychain(1, &keychain) == noErr);
	assert(KCReleaseKeychain(&keychain) == noErr);
	assert(KCGetDefaultKeychain(&keychain) == noErr);
	UInt32 state;
	Str255 name;
	char cname[256];
	assert(KCGetStatus(keychain, &state) == noErr);
	assert(KCGetKeychainName(keychain, name) == noErr);
	assert(kcgetkeychainname(keychain, cname) == noErr);
	AliasHandle alias;
	if (KCMakeAliasFromKCRef(keychain, &alias) == noErr) {
		KCRef resolved;
		assert(KCMakeKCRefFromAlias(alias, &resolved) == noErr);
		KCReleaseKeychain(&resolved);
		DisposeHandle((Handle) alias);
	}
	KCReleaseKeychain(&keychain);
	assert(KCMakeKCRefFromFSSpec(NULL, &keychain) != noErr);
	assert(KCSetDefaultKeychain((KCRef) CFSTR("Wrong type")) != noErr);
	assert(KCGetKeychain(NULL, &keychain) != noErr);
	assert(KCAddCallback(NULL, 0, NULL) != noErr);
	assert(KCRemoveCallback(NULL) != noErr);
	KCItemRef item;
	KCSearchRef search;
	assert(KCFindFirstItem(NULL, NULL, &search, &item) != noErr);
	assert(KCFindNextItem(NULL, &item) != noErr);
	assert(KCReleaseSearch(NULL) != noErr);
	assert(KCNewItem(kGenericPasswordKCItemClass, 0, 0, NULL, &item) == noErr && item);
	assert(KCReleaseItem(&item) == noErr && !item);
	assert(KCSetAttribute(NULL, NULL) != noErr);
	assert(KCGetAttribute(NULL, NULL, NULL) != noErr);
	assert(KCSetData(NULL, 0, NULL) != noErr);
	assert(KCUpdateItem(NULL) != noErr);
	assert(KCReleaseItem(NULL) != noErr);
	assert(KCCopyItem(NULL, NULL, NULL) != noErr);
	assert(KCDeleteItem(NULL) != noErr);
	assert(KCGetData(NULL, 0, NULL, NULL) != noErr);
}

static void testKeychainEdits(void)
{
	KCItemRef item = NULL;
	char service[64];
	snprintf(service, sizeof(service), "cb-service-%ld", (long) getpid());
	const char account[] = "account";
	const char first[] = "initial";
	const char second[] = "replacement";
	assert(KCNewItem('test', 0, 0, NULL, &item) != noErr && !item);
	assert(KCNewItem(kGenericPasswordKCItemClass, 0, sizeof(first), first, &item) == noErr && item);
	// Updating an item that was never added writes nothing to a keychain.
	assert(KCUpdateItem(item) == errKCInvalidItemRef);

	KCAttribute attr = { kServiceKCItemAttr, strlen(service), service };
	assert(KCSetAttribute(item, &attr) == noErr);
	attr = (KCAttribute) { kAccountKCItemAttr, sizeof(account) - 1, (void*) account };
	assert(KCSetAttribute(item, &attr) == noErr);
	assert(KCSetData(item, sizeof(second), second) == noErr);
	OSType creator = 'test';
	KCAttribute badSize = { kCreatorKCItemAttr, sizeof(creator) - 1, &creator };
	assert(KCSetAttribute(item, &badSize) == paramErr);
	assert(KCSetAttribute((KCItemRef) CFSTR("Wrong type"), &attr) == errKCInvalidItemRef);
	UInt32 length = 99;
	char result[sizeof(second) + 1];
	memset(result, 0x7f, sizeof(result));
	attr = (KCAttribute) { kAccountKCItemAttr, sizeof(account) - 2, result };
	assert(KCGetAttribute(item, &attr, &length) == errKCBufferTooSmall);
	assert(length == sizeof(account) - 1 && result[0] == 0x7f);
	attr.length = length;
	assert(KCGetAttribute(item, &attr, &length) == noErr);
	assert(memcmp(result, account, length) == 0 && result[length] == 0x7f);

	assert(KCGetData(item, sizeof(result), result, &length) == errKCDataNotAvailable && !length);
	KCCallbackUPP callback = NewKCCallbackUPP(recordKeychainEvent);
	unsigned events = 0, securityEvents = 0;
	OSStatus nativeCallback = SecKeychainAddCallback(recordSecurityEvent, kSecAddEventMask, &securityEvents);
	OSStatus callbackStatus = KCAddCallback(callback, kAddKCEventMask, &events);
	if (callbackStatus == noErr)
		assert(KCAddCallback(callback, kAddKCEventMask, &events) == errKCDuplicateCallback);

	Boolean allowed = KCIsInteractionAllowed();
	if (KCSetInteractionAllowed(false) == noErr) {
		KCRef keychain = NULL;
		assert(KCGetDefaultKeychain(&keychain) == noErr);
		UInt32 keychainState = 0;
		assert(KCGetStatus(keychain, &keychainState) == noErr);
		assert((keychainState & (kUnlockStateKCStatus | kWrPermKCStatus)) ==
			(kUnlockStateKCStatus | kWrPermKCStatus));
		assert(KCAddItem(item) == noErr);
		if (nativeCallback == noErr && callbackStatus == noErr) {
			for (unsigned i = 0; i < 20; ++i) {
				if (__sync_fetch_and_add(&events, 0) && __sync_fetch_and_add(&securityEvents, 0))
					break;
				CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.1, false);
			}
			if (__sync_fetch_and_add(&securityEvents, 0))
				assert(__sync_fetch_and_add(&events, 0) > 0);
		}
		assert(KCGetData(item, sizeof(second) - 1, result, &length) == errKCBufferTooSmall);
		assert(length == sizeof(second));
		assert(KCGetData(item, sizeof(result), result, &length) == noErr);
		assert(length == sizeof(second) && memcmp(result, second, length) == 0);
		assert(KCSetData(item, sizeof(first), first) == noErr);
		assert(KCGetData(item, sizeof(result), result, &length) == noErr);
		assert(length == sizeof(second) && memcmp(result, second, length) == 0);
		assert(KCUpdateItem(item) == noErr);
		SecKeychainItemRef native = NULL;
		assert(SecKeychainFindGenericPassword(keychain, strlen(service), service,
			sizeof(account) - 1, account, NULL, NULL, &native) == noErr);
		UInt32 bytes;
		void* data;
		assert(SecKeychainItemCopyContent(native, NULL, NULL, &bytes, &data) == noErr);
		assert(bytes == sizeof(first) && memcmp(data, first, bytes) == 0);
		SecKeychainItemFreeContent(NULL, data);
		CFRelease(native);
		assert(KCDeleteItem(item) == noErr);
		assert(KCReleaseKeychain(&keychain) == noErr);
		assert(KCSetInteractionAllowed(allowed) == noErr);
	}
	if (callbackStatus == noErr) {
		assert(KCRemoveCallback(callback) == noErr);
		assert(KCRemoveCallback(callback) == errKCInvalidCallback);
	}
	if (nativeCallback == noErr)
		assert(SecKeychainRemoveCallback(recordSecurityEvent) == noErr);
	DisposeKCCallbackUPP(callback);
	assert(KCReleaseItem(&item) == noErr && !item);
}

#endif

static void mgrNotify(NSLPluginAsyncInfo* info) { info->searchResult = 1; }
static void clientNotify(NSLClientAsyncInfo* info) { info->totalItems = 2; }
static void* threadEntry(void* context) { return context; }

#ifdef DARLING
static void testNSLErrorResource(void)
{
	char path[] = "/tmp/cb-services-strings-XXXXXX";
	int fd = mkstemp(path);
	assert(fd >= 0);
	assert(close(fd) == 0);
	FSRef ref;
	FSSpec spec;
	assert(FSPathMakeRef((const UInt8*) path, &ref, NULL) == noErr);
	assert(FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, &spec, NULL) == noErr);
	FSpCreateResFile(&spec, 'test', 'rsrc', 0);
	assert(ResError() == noErr);
	ResFileRefNum file = FSpOpenResFile(&spec, fsRdWrPerm);
	assert(file != -1);
	const UInt8 data[] = { 0, 3, 5, '-', '4', '1', '8', '1', 4, 'N', 'o', 'n', 'e', 0 };
	Handle strings;
	assert(PtrToHand(data, &strings, sizeof(data)) == noErr);
	AddResource(strings, 'STR#', 128, (ConstStr255Param) "");
	assert(ResError() == noErr);
	CloseResFile(file);

	char error[256], solution[256];
	assert(NSLGetErrorStringsFromResource(kNSLNoPluginsFound, &spec, 128, error, solution) == noErr);
	assert(!strcmp(error, "None") && !solution[0]);
	assert(NSLGetErrorStringsFromResource(kNSLNoPluginsFound, &spec, 129, error, solution) == resNotFound);
	assert(!error[0] && !solution[0]);
	assert(unlink(path) == 0);
}
#endif

static void testKeychainHI(void)
{
#ifdef DARLING
	Str255 name = { 4, 't', 'e', 's', 't' };
	KCItemRef item = NULL;
	assert(KCAddItem(NULL) == errKCInvalidItemRef);
	assert(KCAddGenericPassword(name, name, 1, NULL, &item) == paramErr && !item);
	assert(kcaddgenericpassword("test", "test", 1, NULL, &item) == paramErr && !item);
	assert(KCAddInternetPassword(name, NULL, name, 0, 0, 0, 1, NULL, &item) == paramErr && !item);
	assert(kcaddinternetpassword("test", NULL, "test", 0, 0, 0, 1, NULL, &item) == paramErr && !item);
	assert(KCAddInternetPasswordWithPath(name, NULL, name, name, 0, 0, 0, 1, NULL, &item) == paramErr && !item);
	assert(kcaddinternetpasswordwithpath("test", NULL, "test", "/", 0, 0, 0, 1, NULL, &item) == paramErr && !item);
	assert(KCAddAppleSharePassword(NULL, name, name, name, name, 1, NULL, &item) == paramErr && !item);
	assert(kcaddapplesharepassword(NULL, "test", "test", "test", "test", 1, NULL, &item) == paramErr && !item);
	KCRef keychain = NULL;
	assert(KCCreateKeychain(name, &keychain) == errKCNotAvailable && !keychain);
	assert(kccreatekeychain("test", &keychain) == errKCNotAvailable && !keychain);
	assert(KCChangeSettings(NULL) == errKCNotAvailable);
#endif
}

static void testNSL(void)
{
	NSLMgrNotifyUPP manager = NewNSLMgrNotifyUPP(mgrNotify);
	NSLClientNotifyUPP client = NewNSLClientNotifyUPP(clientNotify);
	NSLPluginAsyncInfo plugin = { 0 };
	NSLClientAsyncInfo info = { 0 };
	InvokeNSLMgrNotifyUPP(&plugin, manager);
	InvokeNSLClientNotifyUPP(&info, client);
	assert(plugin.searchResult == 1 && info.totalItems == 2);
	DisposeNSLMgrNotifyUPP(manager);
	DisposeNSLClientNotifyUPP(client);
	(void) NSLLibraryVersion();
	char encoded[8];
	UInt16 length = sizeof(encoded);
	Boolean changed;
	assert(NSLHexEncodeText("a b", 3, encoded, &length, &changed) == noErr);
	assert(changed && length == 5 && memcmp(encoded, "a%20b", 5) == 0);
	char decoded[4];
	UInt16 decodedLength = sizeof(decoded);
	assert(NSLHexDecodeText(encoded, length, decoded, &decodedLength, &changed) == noErr);
	assert(changed && decodedLength == 3 && memcmp(decoded, "a b", 3) == 0);
	decodedLength = 1;
	assert(NSLHexDecodeText(encoded, length, decoded, &decodedLength, &changed) != noErr);
	NSLServicesList list = NSLMakeNewServicesList("http");
	assert(list && NSLServiceIsInServiceList(list, "http"));
	assert(NSLAddServiceToServicesList(list, "ftp").theErr == noErr);
	assert(NSLServiceIsInServiceList(list, "ftp"));
	NSLTypedDataPtr data;
	assert(NSLMakeServicesRequestPB(list, &data) == noErr);
	char* text;
	assert(NSLParseServicesRequestPB(data, &text, &length) == noErr);
	assert(length && text);
	assert(NSLFreeTypedDataPtr(data) == NULL);
	NSLDisposeServicesList(list);
	NSLNeighborhood region = NSLMakeNewNeighborhood("Region", "DNS");
	assert(region && NSLGetNeighborhoodLength(region) > 0);
	NSLNeighborhood copy = NSLCopyNeighborhood(region);
	assert(copy);
	long nameLength;
	NSLGetNameFromNeighborhood(copy, &text, &nameLength);
	assert(nameLength == 6 && memcmp(text, "Region", 6) == 0);
	assert(NSLFreeNeighborhood(copy) == NULL);
	assert(NSLFreeNeighborhood(region) == NULL);
	char url[] = "http://host.invalid/";
	assert(NSLGetServiceFromURL(url, &text, &length) == noErr && length == 4 && memcmp(text, "http", 4) == 0);
#ifdef DARLING
	NSLClientRef clientRef = 0;
	NSLRequestRef request = 0;
	NSLClientAsyncInfoPtr asyncInfo = NULL;
	assert(NSLOpenNavigationAPI(&clientRef) == kNSLNoPluginsFound);
	assert(NSLStandardRegisterURL(url, NULL).theErr == kNSLNoPluginsFound);
	assert(NSLStandardDeregisterURL(url, NULL).theErr == kNSLNoPluginsFound);
	assert(NSLPrepareRequest(NULL, NULL, clientRef, &request, decoded, sizeof(decoded), &asyncInfo).theErr != noErr);
	assert(NSLStartNeighborhoodLookup(request, NULL, asyncInfo).theErr != noErr);
	assert(NSLStartServicesLookup(request, NULL, NULL, asyncInfo).theErr != noErr);
	assert(NSLContinueLookup(asyncInfo).theErr != noErr);
	assert(NSLCancelRequest(request).theErr != noErr);
	assert(NSLDeleteRequest(request).theErr != noErr);
	assert(!NSLGetNextUrl(&info, &text, &nameLength));
	assert(!NSLGetNextNeighborhood(&info, &copy, &nameLength));
	char error[256], solution[256];
	assert(NSLErrorToString((NSLError) { kNSLNoPluginsFound, 0 }, error, solution) == noErr && error[0]);
	assert(NSLGetErrorStringsFromResource(kNSLNoPluginsFound, NULL, 0, error, solution) != noErr);
	assert(NSLParseServiceRegistrationPB(NULL, &copy, &length, &text, &decodedLength) != noErr);
	const char registration[] = "Region\0http\0http://example.invalid/";
	NSLTypedDataPtr block = malloc(sizeof(*block) + sizeof(registration));
	assert(block);
	*block = (NSLTypedData) { kNSLDataType, sizeof(registration) };
	memcpy(block + 1, registration, sizeof(registration));
	assert(NSLParseServiceRegistrationPB(block, &copy, &length, &text, &decodedLength) == noErr);
	assert(length == sizeof("Region") + sizeof("http") && decodedLength == strlen("http://example.invalid/"));
	assert(strcmp(text, "http://example.invalid/") == 0 && copy == (NSLNeighborhood) (block + 1));
	--block->lengthOfData;
	assert(NSLParseServiceRegistrationPB(block, &copy, &length, &text, &decodedLength) == kNSLBadDataTypeErr);
	assert(!copy && !length && !text && !decodedLength);
	assert(NSLFreeTypedDataPtr(block) == NULL);
	NSLCloseNavigationAPI(clientRef);
	ThreadID thread;
	OSErr status = NSLNewThread(kCooperativeThread, threadEntry, NULL, 0, 0, NULL, &thread);
	if (status == noErr)
		assert(NSLDisposeThread(thread, NULL, false) == noErr);
#endif
}

static void notifyOT(void* context, OTEventCode code, OTResult result, void* cookie) {}

static void testTransport(void)
{
	OTClientContextPtr context = NULL;
	assert(InitOpenTransportInContext(kInitOTForApplicationMask, &context) == noErr);
	unsigned char client[] = { 4, 'T', 'e', 's', 't' };
	OTNotifyUPP notifier = NewOTNotifyUPP(notifyOT);
	assert(OTRegisterAsClientInContext(client, notifier, context) == noErr);
	OSStatus status;
	EndpointRef endpoint = OTOpenEndpointInContext(OTCreateConfiguration("udp"), 0, NULL, &status, context);
	assert(endpoint && status == noErr);
	TBind* bind = OTAllocInContext(endpoint, T_BIND, T_ADDR, &status, context);
	assert(bind && status == noErr && bind->addr.maxlen >= sizeof(InetAddress) && bind->addr.buf);
#ifdef DARLING
	assert(OTFree(bind, T_CALL) != noErr);
#endif
	assert(OTFree(bind, T_BIND) == noErr);
	assert(OTCloseProvider(endpoint) == noErr);
	assert(OTUnregisterAsClientInContext(context) == noErr);
	DisposeOTNotifyUPP(notifier);
	CloseOpenTransportInContext(context);

	OTPortRef port = OTCreatePortRef(kOTPCIBus, kOTEthernetDevice, 44, 75);
	UInt16 other;
	assert(OTGetBusTypeFromPortRef(port) == kOTPCIBus);
	assert(OTGetSlotFromPortRef(port, &other) == 44 && other == 75);
	port = OTSetDeviceTypeInPortRef(port, 9);
	assert(OTGetDeviceTypeFromPortRef(port) == 9);
	port = OTSetBusTypeInPortRef(port, kOTNuBus);
	assert(OTGetBusTypeFromPortRef(port) == kOTNuBus);
	OTPortRecord record;
#ifdef DARLING
	assert(!OTFindPort(&record, "No port") && !OTFindPortByRef(&record, port));
#endif

	UInt8 bits[2] = { 0, 0 };
	assert(!OTTestBit(bits, 9));
	(void) OTSetBit(bits, 9);
	assert(OTTestBit(bits, 9));
	(void) OTClearBit(bits, 9);
	assert(!OTTestBit(bits, 9));
	assert(OTSetFirstClearBit(bits, 8, 16) == 8);
	assert(OTTestBit(bits, 8));

	UInt8 data1[] = { 1, 2 }, data2[] = { 3, 4 };
	OTBuffer second = { .fData = data2, .fLen = sizeof(data2) };
	OTBuffer first = { .fNext = &second, .fData = data1, .fLen = sizeof(data1) };
	assert(OTBufferDataSize(&first) == 4);
	OTBufferInfo info;
	OTInitBufferInfo(&info, &first);
	UInt8 bytes[5] = { 0 };
	OTByteCount length = 3;
	(void) OTReadBuffer(&info, bytes, &length);
	assert(length == 3 && bytes[0] == 1 && bytes[2] == 3 && bytes[3] == 0);
#ifdef DARLING
	OTReleaseBuffer(NULL);
#endif
}

static void testAppleTalk(void)
{
	NBPEntity entity, copy;
	OTInitNBPEntity(&entity);
	assert(OTSetNBPName(&entity, "Node"));
	assert(OTSetNBPType(&entity, "Service"));
	assert(OTSetNBPZone(&entity, "Local"));
	UInt8 address[kNBPEntityBufferSize];
	OTByteCount length = OTSetAddressFromNBPEntity(address, &entity);
	assert(length && length == OTGetNBPEntityLengthAsAddress(&entity));
	assert(OTSetNBPEntityFromAddress(&copy, address, length));
	char part[33];
	OTExtractNBPName(&copy, part);
	assert(strcmp(part, "Node") == 0);
	OTExtractNBPType(&copy, part);
	assert(strcmp(part, "Service") == 0);
	OTExtractNBPZone(&copy, part);
	assert(strcmp(part, "Local") == 0);
	assert(OTSetAddressFromNBPString(address, "Node:Service@Local", 18) == length);
	DDPNBPAddress extended;
	assert(OTInitDDPNBPAddress(&extended, "Node:Service@Local", 19, 20, 21, 22) > 8);
	DDPAddress a, b;
	OTInitDDPAddress(&a, 19, 20, 21, 22);
	b = a;
	b.fPad = 1;
	assert(OTCompareDDPAddresses(&a, &b));
	b.fSocket = 2;
	assert(!OTCompareDDPAddresses(&a, &b));
}

static long sleepCallback(long message, SleepQRecPtr record)
{
	return message + record->sleepQFlags;
}

static void diskCallback(HDQueueElement* element) { element->hdUser++; }
static void powerCallback(PMgrQueueElement* element, long bits) { element->pmUser = bits; }

static void testPower(void)
{
	SleepQRec sleep = { .sleepQFlags = 3 };
	HDQueueElement disk = { 0 };
	PMgrQueueElement power = { 0 };
	SleepQUPP sleepUPP = NewSleepQUPP(sleepCallback);
	HDSpindownUPP diskUPP = NewHDSpindownUPP(diskCallback);
	PMgrStateChangeUPP powerUPP = NewPMgrStateChangeUPP(powerCallback);
	assert(InvokeSleepQUPP(5, &sleep, sleepUPP) == 8);
	InvokeHDSpindownUPP(&disk, diskUPP);
	InvokePMgrStateChangeUPP(&power, 0x80, powerUPP);
	assert(disk.hdUser == 1 && power.pmUser == 0x80);
	DisposeSleepQUPP(sleepUPP);
	DisposeHDSpindownUPP(diskUPP);
	DisposePMgrStateChangeUPP(powerUPP);

	UInt32 features = PMFeatures();
	short batteries = BatteryCount();
	assert(batteries >= 0);
#ifdef DARLING
	assert(features == 0);
	long wake;
	Byte enabled, level;
	assert(DisableWUTime() == noErr);
	assert(GetWUTime(&wake, &enabled) == noErr && !enabled);
	assert(SetWUTime(12345) == noErr);
	assert(GetWUTime(&wake, &enabled) == noErr && wake == 12345 && enabled);
	assert(BatteryStatus(&enabled, &level) == noErr);
	if (!batteries)
		assert((enabled & chargerConnMask) && !level);
	assert(ModemStatus(&enabled) == noErr && !enabled);
	assert(GetCPUSpeed() >= 0);
	DisableIdle();
	assert(IdleUpdate() == 0);
	EnableIdle();
	SleepQRec second = { .sleepQType = slpQType };
	sleep.sleepQType = slpQType;
	SleepQInstall(&sleep);
	SleepQInstall(&second);
	assert(sleep.sleepQLink == &second);
	SleepQRemove(&sleep);
	assert(!sleep.sleepQLink);
	SleepQRemove(&second);
	AOn();
	AOnIgnoreModem();
	BOn();
	AOff();
	BOff();
	assert(GetSleepTimeout() == 0);
	SetSleepTimeout(255);
	assert(GetSleepTimeout() == 255);
	SetSleepTimeout(0);
	assert(GetHardDiskTimeout() == 0);
	SetHardDiskTimeout(42);
	assert(GetHardDiskTimeout() == 42);
	SetHardDiskTimeout(0);
	assert(!HardDiskPowered());
	SpinDownHardDisk();
	assert(IsSpindownDisabled());
	SetSpindownDisable(false);
	assert(!IsSpindownDisabled());
	assert(HardDiskQInstall(&disk) == paramErr && HardDiskQRemove(&disk) == paramErr);
	disk.hdQType = HDPwrQType;
	assert(HardDiskQInstall(&disk) == noErr && HardDiskQInstall(&disk) == qErr);
	assert(HardDiskQRemove(&disk) == noErr && HardDiskQRemove(&disk) == qErr);
	BatteryInfo battery;
	GetScaledBatteryInfo(0, &battery);
	if (!batteries)
		assert(battery.flags == (1 << chargerConnected) && battery.batteryLevel == 0);
	assert(GetIntModemInfo() == 0);
	SetIntModemState(0);
	assert(MaximumProcessorSpeed() >= MinimumProcessorSpeed());
	assert(CurrentProcessorSpeed() >= MinimumProcessorSpeed());
	assert(FullProcessorSpeed());
	assert(!SetProcessorSpeed(false));
	assert(GetSCSIDiskModeAddress() == -1);
	SetSCSIDiskModeAddress(1);
	WakeupTime timer;
	GetWakeupTimer(&timer);
	assert(timer.wakeEnabled && timer.wakeTime == 12345);
	timer.wakeTime = 54321;
	SetWakeupTimer(&timer);
	assert(GetWUTime(&wake, &enabled) == noErr && enabled && wake == 54321);
	assert(DisableWUTime() == noErr);
	GetWakeupTimer(&timer);
	assert(!timer.wakeEnabled && timer.wakeTime == 54321);
	assert(!IsProcessorCyclingEnabled());
	EnableProcessorCycling(true);
	BatteryTimeRec times;
	GetBatteryTimes(0, &times);
	if (!batteries)
		assert(GetBatteryVoltage(0) == 0 && times.expectedBatteryTime == (unsigned long) -1);
	assert(GetDimmingTimeout() == 0);
	SetDimmingTimeout(19);
	assert(GetDimmingTimeout() == 19);
	DimmingControl(true);
	assert(!IsDimmingControlDisabled());
	DimmingControl(false);
	assert(IsDimmingControlDisabled());
	AutoSleepControl(false);
	assert(IsAutoSlpControlDisabled());
	AutoSleepControl(true);
	assert(!IsAutoSlpControlDisabled());
	assert(PMgrStateQInstall(&power) == paramErr && PMgrStateQRemove(&power) == paramErr);
	power.pmQType = PMgrStateQType;
	assert(PMgrStateQInstall(&power) == noErr && PMgrStateQInstall(&power) == qErr);
	assert(PMgrStateQRemove(&power) == noErr && PMgrStateQRemove(&power) == qErr);
	assert(DelaySystemIdle() == noErr);
	StartupTime startup = { 123456, true, 0 };
	assert(SetStartupTimer(&startup) == noErr);
	memset(&startup, 0, sizeof(startup));
	assert(GetStartupTimer(&startup) == noErr && startup.startTime == 123456 && startup.startEnabled);
	ActivityInfo activity = { .ActivityType = IdleActivity };
	assert(GetLastActivity(&activity) == noErr);
	assert((UInt32) (TickCount() - activity.ActivityTime) < 60);
	activity.ActivityType = 255;
	assert(GetLastActivity(&activity) == paramErr && activity.ActivityTime == 0);
	SoundMixerByte mixer = 0;
	assert(GetSoundMixerState(&mixer) != noErr && SetSoundMixerState(&mixer) != noErr);
	assert(!GetDimSuspendState());
	SetDimSuspendState(true);
	assert(GetDimSuspendState());
	SetDimSuspendState(false);
#endif
}

static void scsiCallback(void* parameterBlock)
{
	SCSI_PB* block = parameterBlock;
	block->scsiResult = 19;
}

static OSStatus soundCompleted(SystemSoundActionID actionID, void* context)
{
	*(SystemSoundActionID*) context = actionID;
	return noErr;
}

static void testHardwareServices(void)
{
	SCSICallbackUPP scsi = NewSCSICallbackUPP(scsiCallback);
	SCSI_PB request = { 0 };
	InvokeSCSICallbackUPP(&request, scsi);
	assert(request.scsiResult == 19);
	DisposeSCSICallbackUPP(scsi);
	SystemSoundCompletionUPP sound = NewSystemSoundCompletionUPP(soundCompleted);
	SystemSoundActionID action = 0;
	assert(InvokeSystemSoundCompletionUPP(8, &action, sound) == noErr && action == 8);
#ifdef DARLING
	assert(SCSIAction(&request) == scsiPBLengthError);
	request.scsiPBLength = sizeof(request);
	request.scsiFunctionCode = SCSIBusInquiry;
	assert(SCSIAction(&request) == scsiNoHBA);
	action = 0;
	assert(SystemSoundGetActionID(NULL, &action) != noErr);
	assert(SystemSoundRemoveActionID(action) != noErr);
	assert(SystemSoundSetCompletionRoutine(action, NULL, NULL, sound, &action) != noErr);
	SystemSoundRemoveCompletionRoutine(action);
	SystemSoundPlay(action);
	AlertSoundPlayCustomSound(action);
	AlertSoundPlay();
#endif
	DisposeSystemSoundCompletionUPP(sound);
}

typedef struct Playback {
	SystemSoundActionID action;
	unsigned completions;
	CFRunLoopRef loop;
} Playback;

static OSStatus playbackFinished(SystemSoundActionID action, void* context)
{
	Playback* playback = context;
	assert(playback->action == action && playback->loop == CFRunLoopGetCurrent());
	++playback->completions;
	if (playback->completions == 2)
		SystemSoundRemoveCompletionRoutine(action);
	CFRunLoopStop(playback->loop);
	return noErr;
}

static void testSystemSound(void)
{
	// A 100 ms mono WAVE, with a square wave at 400 Hz.
	static const UInt8 header[] = {
		'R', 'I', 'F', 'F', 0x64, 0x06, 0, 0, 'W', 'A', 'V', 'E',
		'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 1, 0,
		0x40, 0x1f, 0, 0, 0x80, 0x3e, 0, 0, 2, 0, 16, 0,
		'd', 'a', 't', 'a', 0x40, 0x06, 0, 0
	};
	UInt8 samples[1600] = { 0 };
	for (unsigned i = 0; i < sizeof(samples) / 2; ++i)
		samples[i * 2 + 1] = i % 20 < 10 ? 16 : 240;
	char path[] = "/tmp/cb-services-sound-XXXXXX";
	int fd = mkstemp(path);
	assert(fd >= 0);
	assert(write(fd, header, sizeof(header)) == sizeof(header));
	assert(write(fd, samples, sizeof(samples)) == sizeof(samples));
	assert(close(fd) == 0);
	FSRef file;
	assert(FSPathMakeRef((const UInt8*) path, &file, NULL) == noErr);
	Playback playback = { .loop = CFRunLoopGetCurrent() };
	assert(SystemSoundGetActionID(&file, &playback.action) == noErr && playback.action);
	CFStringRef mode = CFSTR("CBServicesPlaybackMode");
	SystemSoundCompletionUPP callback = NewSystemSoundCompletionUPP(playbackFinished);
	assert(SystemSoundSetCompletionRoutine(playback.action, playback.loop, mode, callback, &playback) == noErr);
	assert(SystemSoundSetCompletionRoutine(playback.action, playback.loop, mode, callback, &playback) ==
		kSystemSoundUnspecifiedError);
	SystemSoundActionID again = 0;
	assert(SystemSoundGetActionID(&file, &again) == noErr && again != playback.action);
	assert(SystemSoundRemoveActionID(again) == noErr);
	SystemSoundPlay(playback.action);
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.3, false);
	assert(!playback.completions);
	CFRunLoopRunInMode(mode, 5, false);
	assert(playback.completions == 1);
#ifdef DARLING
	AudioServicesPlaySystemSound(playback.action);
#else
	AlertSoundPlayCustomSound(playback.action);
#endif
	CFRunLoopRunInMode(mode, 5, false);
	assert(playback.completions == 2);
	AlertSoundPlayCustomSound(playback.action);
	CFRunLoopRunInMode(mode, 0.3, false);
	assert(playback.completions == 2);
	assert(SystemSoundRemoveActionID(playback.action) == noErr);
	assert(SystemSoundRemoveActionID(playback.action) != noErr);
	DisposeSystemSoundCompletionUPP(callback);
	assert(unlink(path) == 0);

	static const UInt8 aiff[] = {
		'F', 'O', 'R', 'M', 0, 0, 0, 0x4e, 'A', 'I', 'F', 'F',
		'C', 'O', 'M', 'M', 0, 0, 0, 18, 0, 1, 0, 0, 0, 16, 0, 16,
		0x40, 0x0b, 0xfa, 0, 0, 0, 0, 0, 0, 0,
		'S', 'S', 'N', 'D', 0, 0, 0, 0x28, 0, 0, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 1, 0, 2, 0, 3, 0, 4, 0, 5, 0, 6, 0, 7,
		0, 8, 0, 7, 0, 6, 0, 5, 0, 4, 0, 3, 0, 2, 0, 1
	};
	char aiffPath[] = "/tmp/cb-services-aiff-XXXXXX";
	fd = mkstemp(aiffPath);
	assert(fd >= 0);
	assert(write(fd, aiff, sizeof(aiff)) == sizeof(aiff));
	assert(FSPathMakeRef((const UInt8*) aiffPath, &file, NULL) == noErr);
	SystemSoundActionID second = 0;
	assert(SystemSoundGetActionID(&file, &second) == noErr && second);
	assert(SystemSoundRemoveActionID(second) == noErr);
	assert(ftruncate(fd, 1) == 0 && close(fd) == 0);
	second = 0;
	assert(SystemSoundGetActionID(&file, &second) == 'typ?' && !second);
	assert(unlink(aiffPath) == 0);
}

int main(void)
{
#ifdef DARLING
	setUpKeychain();
	testKeychain();
	testKeychainEdits();
	testKeychainHI();
	tearDownKeychain();
#endif
	testNSL();
#ifdef DARLING
	testNSLErrorResource();
#endif
	testTransport();
	testAppleTalk();
	testPower();
	testHardwareServices();
	testSystemSound();
	assert(LSInit(kLSInitializeDefaults) == noErr);
	assert(LSTerm() == noErr);
	return 0;
}

#endif
