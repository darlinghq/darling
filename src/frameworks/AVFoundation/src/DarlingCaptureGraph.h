// Copyright (C) 2026 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef DARLING_CAPTURE_GRAPH_H
#define DARLING_CAPTURE_GRAPH_H

#import <AVFoundation/AVCaptureSession.h>

// The fragile runtime emits a separate class marker even for hidden classes.
#if defined(__MACH__) && !__OBJC2__
#define DARLING_PRIVATE_CAPTURE_CLASS(name) __asm__(".private_extern .objc_class_name_" #name)
#else
#define DARLING_PRIVATE_CAPTURE_CLASS(name)
#endif

__attribute__((visibility("hidden"))) extern const char kDarlingCaptureUniqueIDKey;
__attribute__((visibility("hidden"))) extern const char kDarlingCaptureDeviceTypeKey;
__attribute__((visibility("hidden"))) extern const char kDarlingCaptureNameKey;
__attribute__((visibility("hidden"))) extern const char kDarlingCaptureFormatsKey;
__attribute__((visibility("hidden"))) extern const char kDarlingCaptureActiveFormatKey;
__attribute__((visibility("hidden"))) extern const char kDarlingCapturePortsKey;
__attribute__((visibility("hidden"))) extern const char kDarlingCaptureConnectionsKey;
__attribute__((visibility("hidden"))) extern const char kDarlingCaptureEnabledKey;
__attribute__((visibility("hidden"))) extern const char kDarlingCaptureDeviceInputDeviceKey;
__attribute__((visibility("hidden"))) extern const char kDarlingCaptureMediaTypeKey;

__attribute__((visibility("hidden"))) void DarlingCaptureSetWeakLink(id owner, const void *key, id value);
__attribute__((visibility("hidden"))) id DarlingCaptureWeakLink(id owner, const void *key);

@interface AVCaptureInputPort (DarlingCaptureGraph)
- (AVMediaType)darling_mediaType;
+ (instancetype)darling_portWithInput:(AVCaptureInput *)input mediaType:(AVMediaType)mediaType;
- (void)darling_setSession:(AVCaptureSession *)session;
@end

@interface AVCaptureConnection (DarlingCaptureGraph)
- (void)darling_setSession:(AVCaptureSession *)session;
- (void)darling_commitEnabled;
- (void)darling_setActive:(BOOL)active;
- (BOOL)darling_deliveryEnabled;
@end

@interface AVCaptureSession (DarlingCaptureGraph)
- (void)darling_captureEnabledChanged;
@end

#endif
