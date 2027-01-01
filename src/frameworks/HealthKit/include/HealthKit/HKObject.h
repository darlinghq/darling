// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@interface HKObject : NSObject <NSSecureCoding>

@property(readonly, strong) NSUUID *UUID;
@property(readonly, copy, nullable) NSDictionary<NSString *, id> *metadata;

- (instancetype)init NS_UNAVAILABLE;

@end

NS_ASSUME_NONNULL_END
