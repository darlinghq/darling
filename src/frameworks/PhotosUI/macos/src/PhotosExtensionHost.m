/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#import <AppKit/AppKit.h>
#import <darling-stub-forwarding.h>

// The host side of Photos extensions. These classes are private on macOS and stubs here: extensions are not
// started, so a controller has an empty view, and a method that is not implemented is logged and returns 0.
// On macOS the controllers derive from NSRemoteViewController. The one here is a stub that is not a view controller,
// so they derive from NSViewController.

NSString *const PUErrorDomain = @"com.apple.PhotosUI";
NSString *const PUProjectExtensionPointIdentifier = @"com.apple.photo-project";
NSString *const PUEditingInitialPayloadTypeIdentifier = @"PUEditingInitialPayloadTypeIdentifier";

#define FORWARD_TO_STUB \
    - (NSMethodSignature *)methodSignatureForSelector:(SEL)selector \
    { \
        return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector); \
    } \
    - (void)forwardInvocation:(NSInvocation *)invocation \
    { \
        DarlingStubForwardInvocation(self, invocation); \
    } \
    + (NSMethodSignature *)methodSignatureForSelector:(SEL)selector \
    { \
        return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector); \
    } \
    + (void)forwardInvocation:(NSInvocation *)invocation \
    { \
        DarlingStubForwardInvocation(self, invocation); \
    }

@interface PHExtensionRemoteViewController : NSViewController
@end

@implementation PHExtensionRemoteViewController

- (void)loadView
{
    self.view = [[NSView alloc] initWithFrame:NSZeroRect];
}

FORWARD_TO_STUB

@end

@interface PHEditingRemoteViewController : PHExtensionRemoteViewController
@end

@implementation PHEditingRemoteViewController
@end

@interface PHProjectExtensionRemoteViewController : PHExtensionRemoteViewController
@end

@implementation PHProjectExtensionRemoteViewController
@end

@interface PHProjectTypeDescriptionSourceClient : NSObject
@end

@implementation PHProjectTypeDescriptionSourceClient

FORWARD_TO_STUB

@end

@interface PUEditingInitialPayload : NSObject <NSSecureCoding>
@end

@implementation PUEditingInitialPayload

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    return [super init];
}

// The contents are not known, so nothing is archived.
- (void)encodeWithCoder:(NSCoder *)coder
{
    NSLog(@"Stub called: %@ in %@", NSStringFromSelector(_cmd), self.class);
}

FORWARD_TO_STUB

@end
