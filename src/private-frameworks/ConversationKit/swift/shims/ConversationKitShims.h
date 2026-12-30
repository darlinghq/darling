/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CONVERSATIONKIT_SHIMS_H
#define CONVERSATIONKIT_SHIMS_H

#import <Foundation/Foundation.h>

/* Types named in ConversationKit signatures. Only their names and public enum
 * underlying type are declared here. */
@interface TUCallCenter : NSObject
@end

@interface AVCaptureDevice : NSObject
@end

typedef NS_ENUM(NSInteger, AVCaptureDevicePosition) {
	AVCaptureDevicePositionUnspecified = 0,
	AVCaptureDevicePositionBack = 1,
	AVCaptureDevicePositionFront = 2,
};

#endif
