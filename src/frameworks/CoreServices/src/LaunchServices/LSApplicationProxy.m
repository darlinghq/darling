#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>
#import <LaunchServices/LSRecord.h>
#import "LSBundleProxy.h"

// DUMMY beyond the methods here and in LSBundleProxy: other messages are forwarded to stubs.
// The values follow observations on macOS 26.7.3. Test: tests/launchservices-bundle-proxy.m.

@implementation LSApplicationProxy

- (NSString *)applicationIdentifier
{
    return [self bundleIdentifier];
}

- (NSString *)applicationType
{
    return [self bundleType];
}

- (NSString *)shortVersionString
{
    return [[self _bundle] objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
}

- (LSApplicationRecord *)correspondingApplicationRecord
{
    return [[[LSApplicationRecord alloc] initWithURL:[self bundleURL] allowPlaceholder:NO error:NULL] autorelease];
}

- (BOOL)isInstalled
{
    return [self _bundle] != nil;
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


