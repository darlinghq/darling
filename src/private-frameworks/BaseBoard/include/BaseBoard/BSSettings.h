/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef BS_SETTINGS_H
#define BS_SETTINGS_H

#import <Foundation/Foundation.h>

// Declarations: WebKit Source/WebKit/Platform/spi/ios/BaseBoardSPI.h @ 2db97d61d769 (BSD-2). See PROVENANCE.
// Settings are keyed by an NSUInteger; the store is a dictionary of NSNumber keys.
// -copyWithZone: is implemented because BSAction's declared `copy` info property needs it (copy is
// immutable); NSCopying conformance itself is not declared by the source. Anything else is listed in PROVENANCE under probe data.
@interface BSSettings : NSObject {
@protected
	NSMutableDictionary *_darlingSettings;
}
- (id)objectForSetting:(NSUInteger)setting;
@end

@interface BSMutableSettings : BSSettings
- (void)setObject:(id)object forSetting:(NSUInteger)setting;
@end

#endif
