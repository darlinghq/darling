/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef INCOMINGCALLFILTER_H
#define INCOMINGCALLFILTER_H

#import <Foundation/Foundation.h>

#ifndef INCOMINGCALLFILTER_EXPORT
#define INCOMINGCALLFILTER_EXPORT __attribute__((visibility("default")))
#endif

/* GUESS: exact declared pointer type (NSString * const vs CFStringRef) unrecorded; literal values from Rung 4 Darling guest probe. */
extern INCOMINGCALLFILTER_EXPORT NSString * const ICFServiceIdentifierFaceTime;
extern INCOMINGCALLFILTER_EXPORT NSString * const ICFServiceIdentifierFaceTimeAudio;
extern INCOMINGCALLFILTER_EXPORT NSString * const ICFServiceIdentifierTelephony;
extern INCOMINGCALLFILTER_EXPORT NSString * const ICFServiceIdentifierTelephonyRelay;
extern INCOMINGCALLFILTER_EXPORT NSString * const ICFUnknownID;

INCOMINGCALLFILTER_EXPORT
@interface ICFCallServer : NSObject
@end

#endif
