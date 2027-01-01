// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>

// Class hierarchies and protocol conformances observed on macOS 26
// (in6-probe9-20261226, p-intents-ui):
// - IFColor -> NSObject (NSSecureCoding=1, supportsSC=1, NSCopying=1)
// - IFSymbol -> NSObject (NSSecureCoding=1, supportsSC=1, NSCopying=0)
// - IFGraphicSymbolDescriptor -> IFSymbolImageDescriptor -> NSObject
//   (IFGraphicSymbolDescriptor: NSSecureCoding=0, NSCopying=1;
//   IFSymbolImageDescriptor's own NSCopying conformance was not probed separately.)

#define IF_FORWARDING_METHODS \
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

@interface IFColor : NSObject <NSSecureCoding, NSCopying>
@end

@implementation IFColor
+ (BOOL)supportsSecureCoding { return YES; }
- (instancetype)initWithCoder:(NSCoder *)coder { (void)coder; return [super init]; }
- (void)encodeWithCoder:(NSCoder *)coder { (void)coder; }
- (id)copyWithZone:(NSZone *)zone { (void)zone; return self; }
IF_FORWARDING_METHODS
@end

@interface IFSymbol : NSObject <NSSecureCoding>
@end

@implementation IFSymbol
+ (BOOL)supportsSecureCoding { return YES; }
- (instancetype)initWithCoder:(NSCoder *)coder { (void)coder; return [super init]; }
- (void)encodeWithCoder:(NSCoder *)coder { (void)coder; }
IF_FORWARDING_METHODS
@end

@interface IFSymbolImageDescriptor : NSObject
@end

@implementation IFSymbolImageDescriptor
IF_FORWARDING_METHODS
@end

@interface IFGraphicSymbolDescriptor : IFSymbolImageDescriptor <NSCopying>
@end

@implementation IFGraphicSymbolDescriptor
- (id)copyWithZone:(NSZone *)zone { (void)zone; return self; }
@end
