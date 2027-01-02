// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers

#import <PreferencePanes/NSPreferencePane.h>
#import <darling-stub-forwarding.h>

// Class hierarchies and protocol conformances observed on macOS 26
// (in6-probe9-20261226, p-appkit-pref):
// - NSPrefPaneBundle -> NSObject (NSSecureCoding=1, NSCopying=0;
//   supportsSecureCoding returning YES follows NSSecureCoding conformance, not probed separately.)
// - NSPrefPanesCenter -> NSObject (NSSecureCoding=0, NSCopying=0)
// - NSVBProxyPreferencePane -> NSProxyPreferencePane -> NSPreferencePane -> NSObject
//   (NSVBProxyPreferencePane: NSSecureCoding=0, NSCopying=0, so neither class conforms.)

#define PREFPANE_FORWARDING_METHODS \
- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
{ \
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
} \
- (void)forwardInvocation:(NSInvocation *)anInvocation \
{ \
	DarlingStubForwardInvocation(self, anInvocation); \
} \
+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
{ \
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
} \
+ (void)forwardInvocation:(NSInvocation *)anInvocation \
{ \
	DarlingStubForwardInvocation(self, anInvocation); \
}

@interface NSPrefPaneBundle : NSObject <NSSecureCoding>
@end

@implementation NSPrefPaneBundle
+ (BOOL)supportsSecureCoding { return YES; }
- (instancetype)initWithCoder:(NSCoder *)coder { (void)coder; return [super init]; }
- (void)encodeWithCoder:(NSCoder *)coder { (void)coder; }
PREFPANE_FORWARDING_METHODS
@end

@interface NSPrefPanesCenter : NSObject
@end

@implementation NSPrefPanesCenter
PREFPANE_FORWARDING_METHODS
@end

@interface NSProxyPreferencePane : NSPreferencePane
@end

@implementation NSProxyPreferencePane
PREFPANE_FORWARDING_METHODS
@end

@interface NSVBProxyPreferencePane : NSProxyPreferencePane
@end

@implementation NSVBProxyPreferencePane
@end
