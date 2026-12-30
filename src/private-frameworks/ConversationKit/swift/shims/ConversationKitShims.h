/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CONVERSATIONKIT_SHIMS_H
#define CONVERSATIONKIT_SHIMS_H

#import <Foundation/Foundation.h>

/* Types named in ConversationKit (and FaceTimeMac) signatures. Only their names
 * and public enum underlying types are declared here. */
@interface TUCallCenter : NSObject
@end

@interface TUHandle : NSObject
- (instancetype)initWithType:(NSInteger)type value:(nonnull NSString *)value;
@property (nonatomic, readonly, nullable) NSString *value;
@property (nonatomic, readonly) NSInteger type;
@end

@interface TUConversation : NSObject
@end

@protocol TUFilteredRequest <NSObject>
@end

@interface TUVideoDeviceController : NSObject
@end

@interface CHRecentCall : NSObject
@end

/* Named C enum (not NS_ENUM) so Swift imports it as a nominal RawRepresentable struct (V). */
typedef enum CHRecentCallMediaType : NSInteger {
	CHRecentCallMediaTypeUnknown = 0,
	CHRecentCallMediaTypeAudio = 1,
	CHRecentCallMediaTypeVideo = 2,
} CHRecentCallMediaType;

typedef enum CNKDeviceOrientation : NSInteger {
	CNKDeviceOrientationUnknown = 0,
} CNKDeviceOrientation;

@interface TPMessageIndicatorViewModel : NSObject
@end

@protocol DFRControllerProtocol <NSObject>
@end

@interface AVCaptureDevice : NSObject
@end

typedef NS_ENUM(NSInteger, AVCaptureDevicePosition) {
	AVCaptureDevicePositionUnspecified = 0,
	AVCaptureDevicePositionBack = 1,
	AVCaptureDevicePositionFront = 2,
};

#endif
