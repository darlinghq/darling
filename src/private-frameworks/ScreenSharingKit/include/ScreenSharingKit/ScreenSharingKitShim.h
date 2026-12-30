/*
 * SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Darling Developers
 */

#ifndef SCREENSHARINGKIT_SHIM_H
#define SCREENSHARINGKIT_SHIM_H

#import <Foundation/Foundation.h>
#import <LocalAuthentication/LAContext.h>

NS_ASSUME_NONNULL_BEGIN

// Forward ObjC interfaces for QuartzCore/RemoteTextInput private classes imported as __C types.
@interface CAState : NSObject
@property (nonatomic, copy, nullable) NSString *name;
@end

@interface RTIDataPayload : NSObject
@property (nonatomic, readonly) NSUInteger version;
@property (nonatomic, strong, readonly, nullable) NSData *data;
@end

NS_ASSUME_NONNULL_END

#endif /* SCREENSHARINGKIT_SHIM_H */
