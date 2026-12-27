/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/
#import <UIKit/UIKit.h>
#import <darling-stub-forwarding.h>

// Private classes of the recipient field that Find My links. There is no such field yet, so unknown messages are logged
// and answered with nil. Superclasses and protocols as on macOS 26.7.3. Test: tests/src/apps_private_catalyst_names.m

#define PLACEHOLDER(name) \
@implementation name \
- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector { return [super methodSignatureForSelector: selector] ?: DarlingStubMethodSignature(selector); } \
- (void)forwardInvocation:(NSInvocation *)invocation { DarlingStubForwardInvocation(self, invocation); } \
+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector { return [super methodSignatureForSelector: selector] ?: DarlingStubMethodSignature(selector); } \
+ (void)forwardInvocation:(NSInvocation *)invocation { DarlingStubForwardInvocation(self, invocation); }

@interface MFComposeHeaderView : UIView
@end
PLACEHOLDER(MFComposeHeaderView)
@end

@interface MFComposeRecipientTextView : MFComposeHeaderView
@end
PLACEHOLDER(MFComposeRecipientTextView)
@end

@interface MFComposeRecipient : NSObject <NSCopying, NSSecureCoding>
@end
PLACEHOLDER(MFComposeRecipient)
- (id)copyWithZone:(NSZone *)zone { return [[[self class] allocWithZone: zone] init]; }
+ (BOOL)supportsSecureCoding { return YES; }
// Nothing is kept: an archive written elsewhere loses its contents here, so reading one is logged.
- (instancetype)initWithCoder:(NSCoder *)coder { NSLog(@"Stub called: contents of an archived %@ are ignored", [self class]); return [self init]; }
- (void)encodeWithCoder:(NSCoder *)coder { }
@end
