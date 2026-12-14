/*
 This file is part of Darling.

 Copyright (C) 2023 Darling Team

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

#import <CoreSimulator/SimDiskImageManager.h>
#import <darling-stub-forwarding.h>
#import <Block.h>

// The Clang block ABI (public: Block-ABI-Apple) puts the invoke function after the isa, the flags and a reserved word.
// The handler's parameter types are not declared anywhere we may read, so it is called with all-zero arguments (no
// images, no error): an arm64, x86_64 or i386 callee that takes up to four integer or pointer parameters gets zeros, and one
// that takes fewer ignores the rest. A handler with floating-point parameters or a structure result is not supported.
struct SimBlockLayout {
    void *isa;
    int flags;
    int reserved;
    void (*invoke)(void *block, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
};

static void SimCallCompletionHandlerWithNothing(id handler)
{
    ((struct SimBlockLayout *)handler)->invoke(handler, 0, 0, 0, 0);
}

@implementation SimDiskImageManager

@synthesize developerDirectory = _developerDirectory;

- (void)dealloc
{
    [_developerDirectory release];
    [super dealloc];
}

- (void)listDiskImagesOnCompletionQueue:(dispatch_queue_t)queue completionHandler:(id)completionHandler
{
    if (completionHandler == nil) {
        return;
    }
    id handler = Block_copy(completionHandler);
    dispatch_async(queue ?: dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        SimCallCompletionHandlerWithNothing(handler);
        Block_release(handler);
    });
}

// No disk images exist, so the handler is never called: "nothing changed" is a valid state.
// GUESS: the real return type is not in any public source. The stub already answered 0 and Xcode started with it,
// so 0 (no token, nothing to unregister) is kept; pointer-width, so it is also safe if the caller expects an object.
- (unsigned long long)registerDiskImagesUpdatedHandlerOnQueue:(dispatch_queue_t)queue handler:(id)handler
{
    return 0;
}

+ (instancetype)sharedManager
{
    static SimDiskImageManager *shared = nil;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        shared = [[SimDiskImageManager alloc] init];
    });
    return shared;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
