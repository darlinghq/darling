/* SPDX-License-Identifier: GPL-3.0-only */

/*
 * Minimal clean-room forwarding stub for libnfshared.dylib.
 *
 * Exports exactly 153 symbols: 31 Objective-C classes, 31 metaclasses,
 * 2 constants, and 89 C function stubs. All Objective-C classes declare
 * 0 ivars and use MRC superclass-first forwarding via
 * <darling-stub-forwarding.h>. Exact signatures, parameter lists, return
 * types, and behaviors of the 89 C functions and the runtime type/value of
 * kNFLOG_DISPATCH_SPECIFIC_KEY are unknown (GUESS placeholders).
 */

#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>
#include <errno.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>

static void nf_log_stub(const char *name)
{
	int saved_errno = errno;
	static const char prefix[] = "libnfshared stub: ";
	static const char suffix[] = "\n";
	char buf[160];
	size_t plen = sizeof(prefix) - 1;
	size_t nlen = strlen(name);
	size_t slen = sizeof(suffix) - 1;
	if (plen + nlen + slen <= sizeof(buf)) {
		memcpy(buf, prefix, plen);
		memcpy(buf + plen, name, nlen);
		memcpy(buf + plen + nlen, suffix, slen);
		size_t total = plen + nlen + slen;
		size_t off = 0;
		while (off < total) {
			ssize_t rc = write(STDERR_FILENO, buf + off, total - off);
			if (rc <= 0) {
				if (rc < 0 && errno == EINTR) {
					continue;
				}
				break;
			}
			off += (size_t)rc;
		}
	}
	errno = saved_errno;
}

#define NF_STUB_FUNC(name) \
	__attribute__((visibility("default"))) \
	void *name(void) \
	{ \
		int saved_errno = errno; \
		nf_log_stub(#name); \
		errno = saved_errno; \
		return NULL; \
	}

#define NF_STUB_CLASS(name, super_name) \
	@interface name : super_name \
	@end \
	@implementation name \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	- (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocation(self, anInvocation); \
	} \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocation(self, anInvocation); \
	} \
	@end

/* Exported constants (2 symbols). */
__attribute__((visibility("default")))
NSString *const NFReaderPurposeStringKey = @"NFCReaderUsageDescription";

/* GUESS: zero-initialized placeholder; runtime probe did not yield an ObjC value. */
__attribute__((visibility("default")))
const void *const kNFLOG_DISPATCH_SPECIFIC_KEY = NULL;

/* Objective-C classes and metaclasses (31 classes, 62 symbols; 0 ivars). */
NF_STUB_CLASS(NFAssertionCALogger, NSObject)
NF_STUB_CLASS(NFAssertionInternal, NSObject)
NF_STUB_CLASS(NFAssertionInternalWrapper, NSObject)
NF_STUB_CLASS(NFCALogger, NSObject)
NF_STUB_CLASS(NFCardSessionConfig, NSObject)
NF_STUB_CLASS(NFCommandAPDU, NSObject)
NF_STUB_CLASS(NFExceptionsCALogger, NSObject)
NF_STUB_CLASS(NFGeneralStatisticsCALogger, NSObject)
NF_STUB_CLASS(NFLPCDStatisticsCALogger, NSObject)
NF_STUB_CLASS(NFLocation, NSObject)
NF_STUB_CLASS(NFMSEIParser, NSObject)
NF_STUB_CLASS(NFNSCheckedDecoder, NSObject)
NF_STUB_CLASS(NFNdefMessageInternal, NSObject)
NF_STUB_CLASS(NFNdefRecordInternal, NSObject)
NF_STUB_CLASS(NFPowerAssertion, NSObject)
NF_STUB_CLASS(NFPowerObserver, NSObject)
NF_STUB_CLASS(NFPreferenceObserver, NSObject)
NF_STUB_CLASS(NFReaderModeCardIngestionCALogger, NSObject)
NF_STUB_CLASS(NFReaderSessionConfig, NSObject)
NF_STUB_CLASS(NFReaderSessionPollConfig, NSObject)
NF_STUB_CLASS(NFCTKPollConfig, NFReaderSessionPollConfig)
NF_STUB_CLASS(NFCoreNFCPollConfig, NFReaderSessionPollConfig)
NF_STUB_CLASS(NFResponseAPDU, NSObject)
NF_STUB_CLASS(NFRunScriptParametersInternal, NSObject)
NF_STUB_CLASS(NFServiceWhitelistChecker, NSObject)
NF_STUB_CLASS(NFTLV, NSObject)
NF_STUB_CLASS(NFTagInternal, NSObject)
NF_STUB_CLASS(NFTimer, NSObject)
NF_STUB_CLASS(NFVASPassConfig, NSObject)
NF_STUB_CLASS(NFXPCConnectionUserInfoDictionary, NSObject)
NF_STUB_CLASS(NFXPCEventPublisher, NSObject)

/* C function stubs (89 symbols; GUESS signatures returning NULL/0). */
NF_STUB_FUNC(GetElapsedTimeInMillisecondsFromMachTime)
NF_STUB_FUNC(NFBuildVersion)
NF_STUB_FUNC(NFCreateWorkLoop)
NF_STUB_FUNC(NFDataAppend)
NF_STUB_FUNC(NFDataAppendBytes)
NF_STUB_FUNC(NFDataAsHexString)
NF_STUB_FUNC(NFDataCreateWithBytes)
NF_STUB_FUNC(NFDataCreateWithBytesNoCopy)
NF_STUB_FUNC(NFDataCreateWithFile)
NF_STUB_FUNC(NFDataCreateWithHexString)
NF_STUB_FUNC(NFDataCreateWithLength)
NF_STUB_FUNC(NFDataPrintAsHexString)
NF_STUB_FUNC(NFDataRelease)
NF_STUB_FUNC(NFDataRelinquishOwnership)
NF_STUB_FUNC(NFDataRetain)
NF_STUB_FUNC(NFDataScannerCreateWithData)
NF_STUB_FUNC(NFDataScannerEOF)
NF_STUB_FUNC(NFDataScannerRead)
NF_STUB_FUNC(NFDataScannerRead16)
NF_STUB_FUNC(NFDataScannerRead32)
NF_STUB_FUNC(NFDataScannerRead8)
NF_STUB_FUNC(NFDataScannerReadData)
NF_STUB_FUNC(NFDataScannerRelease)
NF_STUB_FUNC(NFDataScannerRetain)
NF_STUB_FUNC(NFDataToCFDataCreateOwnership)
NF_STUB_FUNC(NFGetOrCreateRootQueue)
NF_STUB_FUNC(NFGetProductType)
NF_STUB_FUNC(NFGetRootQueue)
NF_STUB_FUNC(NFGetThreadPriority)
NF_STUB_FUNC(NFIsChinaSku)
NF_STUB_FUNC(NFIsDarwinOS)
NF_STUB_FUNC(NFIsEUiccSupported)
NF_STUB_FUNC(NFIsInternalBuild)
NF_STUB_FUNC(NFIsNonRFDeviceWithLPMSupport)
NF_STUB_FUNC(NFIsProductType)
NF_STUB_FUNC(NFIsRestoreOS)
NF_STUB_FUNC(NFIsSEinOFFSupported)
NF_STUB_FUNC(NFIsSeashipSupported)
NF_STUB_FUNC(NFIsSimulator)
NF_STUB_FUNC(NFIsUIBuild)
NF_STUB_FUNC(NFLogGetLogger)
NF_STUB_FUNC(NFLogGetProcessNCIOnly)
NF_STUB_FUNC(NFLogSetLogger)
NF_STUB_FUNC(NFLogSetProcessNCIOnly)
NF_STUB_FUNC(NFPlatformShouldLimitAccessoryReaderTime)
NF_STUB_FUNC(NFPlatformShouldUseLookbackRestrictor)
NF_STUB_FUNC(NFProductAllowsWiredInDLMode)
NF_STUB_FUNC(NFProductCopyName)
NF_STUB_FUNC(NFProductHasB0LPKey)
NF_STUB_FUNC(NFProductHasModuleCal)
NF_STUB_FUNC(NFProductHasNFCRadio)
NF_STUB_FUNC(NFProductHasThermistor)
NF_STUB_FUNC(NFProductIsASMac)
NF_STUB_FUNC(NFProductIsBridge)
NF_STUB_FUNC(NFProductIsDevBoard)
NF_STUB_FUNC(NFProductIsMac)
NF_STUB_FUNC(NFProductIsNED)
NF_STUB_FUNC(NFProductIsPad)
NF_STUB_FUNC(NFProductIsPhone)
NF_STUB_FUNC(NFProductIsSIP)
NF_STUB_FUNC(NFProductIsVM)
NF_STUB_FUNC(NFProductIsVision)
NF_STUB_FUNC(NFProductIsWatch)
NF_STUB_FUNC(NFProductSupportsAC)
NF_STUB_FUNC(NFProductSupportsNFCReader)
NF_STUB_FUNC(NFSetThreadPriority)
NF_STUB_FUNC(NFSharedDumpTransport)
NF_STUB_FUNC(NFSharedLogGetLogger)
NF_STUB_FUNC(NFSharedLogTransport)
NF_STUB_FUNC(NFSharedMiddlewareSignpostLog)
NF_STUB_FUNC(NFSharedSignpostLog)
NF_STUB_FUNC(NFSimulateCrash)
NF_STUB_FUNC(NFThermalMonitorProvidedBySMC)
NF_STUB_FUNC(NF_isFeatureSupported)
NF_STUB_FUNC(TLVCreateWithData)
NF_STUB_FUNC(TLVCreateWithDataMixed)
NF_STUB_FUNC(TLVCreateWithFirstChild)
NF_STUB_FUNC(TLVCreateWithValue)
NF_STUB_FUNC(TLVRelease)
NF_STUB_FUNC(TLVRetain)
NF_STUB_FUNC(ValidateAPDUWithAIDAllowList)
NF_STUB_FUNC(postAnalyticsFlcTrimmingErrorEvent)
NF_STUB_FUNC(postAnalyticsHardwareExceptionEvent)
NF_STUB_FUNC(postAnalyticsMainSERemovedEvent)
NF_STUB_FUNC(postAnalyticsMiddlewareExceptionEvent)
NF_STUB_FUNC(postAnalyticsTxLdoErrorEvent)
NF_STUB_FUNC(postAnalyticsTxLdoOverCurrentErrorEvent)
NF_STUB_FUNC(postCADynamicRFChangedEvent)
NF_STUB_FUNC(resetCALoadStackExceptionCount)
