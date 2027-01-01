/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef RTCREPORTING_H
#define RTCREPORTING_H

#import <Foundation/Foundation.h>

#ifndef RTCREPORTING_EXPORT
#define RTCREPORTING_EXPORT __attribute__((visibility("default")))
#endif

RTCREPORTING_EXPORT extern NSString * const kRTCReportingBackendAWD;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingBackendDashboard;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingBackendHTTPPost;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingBackendHTTPPost2;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingBackendHTTPPost3;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingBackendLocal;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingBackendPowerlog;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingBackendQRS;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingBackendUploadServer;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingErrorDomain;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingHierarchyTokenLevel;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingHierarchyTokenTokenID;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingLogDataData;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingLogDataEndTime;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingLogDataStartTime;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingMessageParametersCategory;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingMessageParametersFlag;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingMessageParametersPayload;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingMessageParametersType;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingSessionInfoBatchEvent;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingSessionInfoClientBundleID;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingSessionInfoClientType;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingSessionInfoClientVersion;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingSessionInfoContainsRealtimeEvents;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingSessionInfoEnableFlag;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingSessionInfoEphemeralSessionClose;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingSessionInfoEphemeralSessionID;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingSessionInfoHierarchyToken;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingSessionInfoRequireUserInfo;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingSessionInfoSamplingUUIID;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingSessionInfoSessionID;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingUserInfoClientName;
RTCREPORTING_EXPORT extern NSString * const kRTCReportingUserInfoServiceName;

/* GUESS: signatures unknown. */
RTCREPORTING_EXPORT void *RTCReportingCloseEphemeralSessionWithSessionId(void);
RTCREPORTING_EXPORT void *RTCReportingCreateEphemeralSessionWithSessionInfo(void);
RTCREPORTING_EXPORT void *RTCReportingCreateHierarchyTokenFromParentToken(void);
RTCREPORTING_EXPORT void *RTCReportingFetchStatesWithUserInfo(void);
RTCREPORTING_EXPORT void *RTCReportingFlushMessages(void);
RTCREPORTING_EXPORT void *RTCReportingFlushMessagesWithCompletion(void);
RTCREPORTING_EXPORT void *RTCReportingInitWithSessionInfo(void);
RTCREPORTING_EXPORT void *RTCReportingInitWithSessionInfoDict(void);
RTCREPORTING_EXPORT void *RTCReportingSendMessageWithDictionary(void);
RTCREPORTING_EXPORT void *RTCReportingSendMessageWithError(void);
RTCREPORTING_EXPORT void *RTCReportingSendOneMessageWithDictionary(void);
RTCREPORTING_EXPORT void *RTCReportingSetMessageBlock(void);
RTCREPORTING_EXPORT void *RTCReportingStartConfiguration(void);
RTCREPORTING_EXPORT void *RTCReportingUpdateSharedDataForKey(void);
RTCREPORTING_EXPORT void *RTCReportingUpdateSharedDataWithDictionary(void);
RTCREPORTING_EXPORT void *RTCReportingUploadLogWithArray(void);
RTCREPORTING_EXPORT void *RTC_relaxSessions(void);

RTCREPORTING_EXPORT @interface RTCReporting : NSObject @end
RTCREPORTING_EXPORT @interface RTCReportingAVCDeprecatedPeriodic : NSObject @end
RTCREPORTING_EXPORT @interface RTCReportingAVCLegacySupport : NSObject @end
RTCREPORTING_EXPORT @interface RTCSecureHierarchyToken : NSObject @end
RTCREPORTING_EXPORT @interface UpdateAndReportServices : NSObject @end
RTCREPORTING_EXPORT @interface _RTCReportingS : NSObject @end

#endif
