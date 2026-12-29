/* Copyright (C) 2026 Lubos Dolezel */

#include <CoreServices/CoreServices.h>
#include <OSServices/OSServices.h>
#undef NDEBUG
#include <assert.h>
#include <Security/SecKeychain.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>

#if !__LP64__

static OSStatus kcCallback(KCEvent event, KCCallbackInfo* info, void* context)
{
	assert(event == kLockKCEvent && info == context);
	return noErr;
}

static void testKeychain(void)
{
#ifdef DARLING
	// A temporary private keychain tests both entry points without touching the keychain search list.
	char path[] = "/tmp/cb-services-keychain-XXXXXX";
	int fd = mkstemp(path);
	assert(fd >= 0);
	close(fd);
	assert(unlink(path) == 0);
	SecKeychainRef temporary = NULL;
	if (SecKeychainCreate(path, 1, "x", false, NULL, &temporary) == noErr) {
		assert(KCLock(temporary) == noErr);
		assert(SecKeychainDelete(temporary) == noErr);
		CFRelease(temporary);
	}
#endif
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
	(void) KCCountKeychains();
	KCRef keychain = NULL;
	if (KCGetIndKeychain(1, &keychain) == noErr)
		assert(KCReleaseKeychain(&keychain) == noErr);
	if (KCGetDefaultKeychain(&keychain) == noErr) {
		UInt32 state;
		Str255 name;
		char cname[256];
		assert(KCGetStatus(keychain, &state) == noErr);
		assert(KCGetKeychainName(keychain, name) == noErr);
		assert(kcgetkeychainname(keychain, cname) == noErr);
#ifdef DARLING
		AliasHandle alias;
		if (KCMakeAliasFromKCRef(keychain, &alias) == noErr) {
			KCRef resolved;
			assert(KCMakeKCRefFromAlias(alias, &resolved) == noErr);
			KCReleaseKeychain(&resolved);
			DisposeHandle((Handle) alias);
		}
#endif
		KCReleaseKeychain(&keychain);
	}
#ifdef DARLING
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
	assert(KCNewItem(kGenericPasswordKCItemClass, 0, 0, NULL, &item) == errKCNotAvailable);
	assert(KCSetAttribute(NULL, NULL) != noErr);
	assert(KCGetAttribute(NULL, NULL, NULL) != noErr);
	assert(KCSetData(NULL, 0, NULL) != noErr);
	assert(KCUpdateItem(NULL) != noErr);
	assert(KCReleaseItem(NULL) != noErr);
	assert(KCCopyItem(NULL, NULL, NULL) != noErr);
	assert(KCDeleteItem(NULL) != noErr);
	assert(KCGetData(NULL, 0, NULL, NULL) != noErr);
#endif
}

static void mgrNotify(NSLPluginAsyncInfo* info) { info->searchResult = 1; }
static void clientNotify(NSLClientAsyncInfo* info) { info->totalItems = 2; }
static void* threadEntry(void* context) { return context; }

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
	assert(features == 0 && batteries == 0);
	long wake;
	Byte enabled, level;
	assert(DisableWUTime() != noErr);
	assert(SetWUTime(0) != noErr);
	assert(GetWUTime(&wake, &enabled) != noErr);
	assert(BatteryStatus(&enabled, &level) != noErr);
	assert(ModemStatus(&enabled) != noErr);
	assert(GetCPUSpeed() >= 0);
	assert(IdleUpdate() == 0);
	EnableIdle();
	DisableIdle();
	SleepQInstall(&sleep);
	SleepQRemove(&sleep);
	AOn();
	AOnIgnoreModem();
	BOn();
	AOff();
	BOff();
	assert(GetSleepTimeout() == 0);
	SetSleepTimeout(1);
	assert(GetHardDiskTimeout() == 0);
	SetHardDiskTimeout(1);
	assert(!HardDiskPowered());
	SpinDownHardDisk();
	assert(IsSpindownDisabled());
	SetSpindownDisable(false);
	assert(HardDiskQInstall(&disk) != noErr && HardDiskQRemove(&disk) != noErr);
	BatteryInfo battery;
	GetScaledBatteryInfo(0, &battery);
	assert(battery.flags == 0);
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
	assert(!timer.wakeEnabled);
	SetWakeupTimer(&timer);
	assert(!IsProcessorCyclingEnabled());
	EnableProcessorCycling(true);
	assert(GetBatteryVoltage(0) == 0);
	BatteryTimeRec times;
	GetBatteryTimes(0, &times);
	assert(times.expectedBatteryTime == (unsigned long) -1);
	assert(GetDimmingTimeout() == 0);
	SetDimmingTimeout(1);
	DimmingControl(true);
	assert(IsDimmingControlDisabled());
	assert(IsAutoSlpControlDisabled());
	assert(PMgrStateQInstall(&power) != noErr && PMgrStateQRemove(&power) != noErr);
	assert(DelaySystemIdle() != noErr);
	StartupTime startup = { 0 };
	assert(GetStartupTimer(&startup) != noErr && SetStartupTimer(&startup) != noErr);
	ActivityInfo activity = { 0 };
	assert(GetLastActivity(&activity) != noErr);
	SoundMixerByte mixer = 0;
	assert(GetSoundMixerState(&mixer) != noErr && SetSoundMixerState(&mixer) != noErr);
	assert(!GetDimSuspendState());
	SetDimSuspendState(true);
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

int main(void)
{
	testKeychain();
	testNSL();
	testTransport();
	testAppleTalk();
	testPower();
	testHardwareServices();
	assert(LSInit(kLSInitializeDefaults) == noErr);
	assert(LSTerm() == noErr);
	return 0;
}

#endif
