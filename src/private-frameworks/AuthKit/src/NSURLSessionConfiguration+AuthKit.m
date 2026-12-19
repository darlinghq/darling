// Copyright (C) 2026 Lubos Dolezel
//
// AuthKit's addition to NSURLSessionConfiguration: the session configuration carries the Apple ID authentication
// context that AKAppleIDSession is meant to use for the session's requests.
//
// Stub: the property only stores and returns the value assigned to it; applying the context to the requests of a
// session is not implemented and its behaviour is not established. The type of the value is not established either.

#import <AuthKit/AuthKit.h>
#import <objc/runtime.h>

static const char appleIDContextKey;

@implementation NSURLSessionConfiguration (AuthKit)

- (id)_appleIDContext
{
    return objc_getAssociatedObject(self, &appleIDContextKey);
}

- (void)set_appleIDContext:(id)context
{
    objc_setAssociatedObject(self, &appleIDContextKey, context, OBJC_ASSOCIATION_RETAIN);
}

@end
