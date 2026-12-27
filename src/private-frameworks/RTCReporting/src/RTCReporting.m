/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <RTCReporting/RTCReporting.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "RTCReporting.m must be compiled with MRC (-fno-objc-arc)"
#endif

RTCREPORTING_EXPORT NSString * const kRTCReportingBackendAWD = @"awd";
RTCREPORTING_EXPORT NSString * const kRTCReportingBackendDashboard = @"dashboard";
RTCREPORTING_EXPORT NSString * const kRTCReportingBackendHTTPPost = @"splunk";
RTCREPORTING_EXPORT NSString * const kRTCReportingBackendHTTPPost2 = @"gonzo";
RTCREPORTING_EXPORT NSString * const kRTCReportingBackendHTTPPost3 = @"aurora";
RTCREPORTING_EXPORT NSString * const kRTCReportingBackendLocal = @"local";
RTCREPORTING_EXPORT NSString * const kRTCReportingBackendPowerlog = @"power";
RTCREPORTING_EXPORT NSString * const kRTCReportingBackendQRS = @"qrs";
RTCREPORTING_EXPORT NSString * const kRTCReportingBackendUploadServer = @"upload_server";
RTCREPORTING_EXPORT NSString * const kRTCReportingErrorDomain = @"RTCReportingErrorDomain";
RTCREPORTING_EXPORT NSString * const kRTCReportingHierarchyTokenLevel = @"level";
RTCREPORTING_EXPORT NSString * const kRTCReportingHierarchyTokenTokenID = @"token";
RTCREPORTING_EXPORT NSString * const kRTCReportingLogDataData = @"LogData";
RTCREPORTING_EXPORT NSString * const kRTCReportingLogDataEndTime = @"EndTime";
RTCREPORTING_EXPORT NSString * const kRTCReportingLogDataStartTime = @"StartTime";
RTCREPORTING_EXPORT NSString * const kRTCReportingMessageParametersCategory = @"ParametersCategory";
RTCREPORTING_EXPORT NSString * const kRTCReportingMessageParametersFlag = @"ParametersFlag";
RTCREPORTING_EXPORT NSString * const kRTCReportingMessageParametersPayload = @"ParametersPayload";
RTCREPORTING_EXPORT NSString * const kRTCReportingMessageParametersType = @"ParametersType";
RTCREPORTING_EXPORT NSString * const kRTCReportingSessionInfoBatchEvent = @"BatchEvents";
RTCREPORTING_EXPORT NSString * const kRTCReportingSessionInfoClientBundleID = @"ClientBundleID";
RTCREPORTING_EXPORT NSString * const kRTCReportingSessionInfoClientType = @"ComponentType";
RTCREPORTING_EXPORT NSString * const kRTCReportingSessionInfoClientVersion = @"ClientVersion";
RTCREPORTING_EXPORT NSString * const kRTCReportingSessionInfoContainsRealtimeEvents = @"RealTimeEvents";
RTCREPORTING_EXPORT NSString * const kRTCReportingSessionInfoEnableFlag = @"EnableFlag";
RTCREPORTING_EXPORT NSString * const kRTCReportingSessionInfoEphemeralSessionClose = @"CloseEphmeral";
RTCREPORTING_EXPORT NSString * const kRTCReportingSessionInfoEphemeralSessionID = @"EphemeralSessionID";
RTCREPORTING_EXPORT NSString * const kRTCReportingSessionInfoHierarchyToken = @"HierarchyToken";
RTCREPORTING_EXPORT NSString * const kRTCReportingSessionInfoRequireUserInfo = @"RequireUserDict";
RTCREPORTING_EXPORT NSString * const kRTCReportingSessionInfoSamplingUUIID = @"SamplingUUID";
RTCREPORTING_EXPORT NSString * const kRTCReportingSessionInfoSessionID = @"SessionID";
RTCREPORTING_EXPORT NSString * const kRTCReportingUserInfoClientName = @"_clientName";
RTCREPORTING_EXPORT NSString * const kRTCReportingUserInfoServiceName = @"_serviceName";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define RTCREPORTING_STUB_FN(fn) RTCREPORTING_EXPORT void *fn(void) { return NULL; }
RTCREPORTING_STUB_FN(RTCReportingCloseEphemeralSessionWithSessionId)
RTCREPORTING_STUB_FN(RTCReportingCreateEphemeralSessionWithSessionInfo)
RTCREPORTING_STUB_FN(RTCReportingCreateHierarchyTokenFromParentToken)
RTCREPORTING_STUB_FN(RTCReportingFetchStatesWithUserInfo)
RTCREPORTING_STUB_FN(RTCReportingFlushMessages)
RTCREPORTING_STUB_FN(RTCReportingFlushMessagesWithCompletion)
RTCREPORTING_STUB_FN(RTCReportingInitWithSessionInfo)
RTCREPORTING_STUB_FN(RTCReportingInitWithSessionInfoDict)
RTCREPORTING_STUB_FN(RTCReportingSendMessageWithDictionary)
RTCREPORTING_STUB_FN(RTCReportingSendMessageWithError)
RTCREPORTING_STUB_FN(RTCReportingSendOneMessageWithDictionary)
RTCREPORTING_STUB_FN(RTCReportingSetMessageBlock)
RTCREPORTING_STUB_FN(RTCReportingStartConfiguration)
RTCREPORTING_STUB_FN(RTCReportingUpdateSharedDataForKey)
RTCREPORTING_STUB_FN(RTCReportingUpdateSharedDataWithDictionary)
RTCREPORTING_STUB_FN(RTCReportingUploadLogWithArray)
RTCREPORTING_STUB_FN(RTC_relaxSessions)
#undef RTCREPORTING_STUB_FN

static inline void RTCReportingForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define RTCREPORTING_FWD_CLASS(Cls) \
	RTCREPORTING_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { RTCReportingForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { RTCReportingForwardInvocation(self, inv); } \
	@end

RTCREPORTING_FWD_CLASS(RTCReporting)
RTCREPORTING_FWD_CLASS(RTCReportingAVCDeprecatedPeriodic)
RTCREPORTING_FWD_CLASS(RTCReportingAVCLegacySupport)
RTCREPORTING_FWD_CLASS(RTCSecureHierarchyToken)
RTCREPORTING_FWD_CLASS(UpdateAndReportServices)
RTCREPORTING_FWD_CLASS(_RTCReportingS)

#undef RTCREPORTING_FWD_CLASS
