// Copyright (C) 2026 Lubos Dolezel
//
// A PackageKit install request installs a package through the installer engine. The calls are the ones a
// stock macOS installer front end makes (PKPackage, PKPackageSpecifier, PKInstallRequest, PKInstallClient with
// a delegate); the expected values are those of the package built by tests/installer-engine.sh (owned.pkg
// installs owned.txt, "owned\n"). Usage: packagekit_install_request OWNED-PACKAGE
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

@interface NSObject (PackageKitUnderTest)
+ (id)packageWithPath:(NSString *)path;
- (NSString *)packageIdentifier;
- (id)initWithPackage:(id)package;
- (void)setPrefixPath:(NSString *)path;
+ (id)requestWithPackages:(NSArray *)packages destination:(id)destination;
- (void)setMinimumRequiredTrustLevel:(NSInteger)level;
- (BOOL)authorizeForRight:(NSString *)right allowingInteraction:(BOOL)allow;
- (BOOL)performPreflightCheckReturningError:(NSError **)error;
- (BOOL)evaluateTrustReturningError:(NSError **)error;
- (id)initWithRequest:(id)request delegate:(id)delegate options:(NSUInteger)options error:(NSError **)error;
@end

// The instance variables are declared and the properties synthesized explicitly: the 32-bit runtime has no
// automatic synthesis.
@interface ProgressDelegate : NSObject {
    int _reports;
    BOOL _began, _finished, _failed;
}
@property (atomic) int reports;
@property (atomic) BOOL began, finished, failed;
@end

@implementation ProgressDelegate
@synthesize reports = _reports, began = _began, finished = _finished, failed = _failed;
- (void)installClientDidBegin:(id)client
{
    self.began = YES;
}

- (void)installClient:(id)client currentState:(NSInteger)state package:(id)package progress:(double)progress timeRemaining:(double)timeRemaining
{
    self.reports++;
}

- (void)installClientDidFinish:(id)client
{
    self.finished = YES;
}

- (void)installClient:(id)client didFailWithError:(NSError *)error
{
    self.failed = YES;
}
@end

static int failures;

static void expect(BOOL condition, const char *what)
{
    printf("%s: %s\n", condition ? "PASS" : "FAIL", what);
    if (!condition)
        failures++;
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        if (argc != 2 || !dlopen("/System/Library/PrivateFrameworks/PackageKit.framework/Versions/A/PackageKit", RTLD_NOW)) {
            fputs("usage: packagekit_install_request OWNED-PACKAGE\n", stderr);
            return 2;
        }
        id PKPackage = NSClassFromString(@"PKPackage"), Specifier = NSClassFromString(@"PKPackageSpecifier"),
           Request = NSClassFromString(@"PKInstallRequest"), Client = NSClassFromString(@"PKInstallClient");
        NSString *destination = [NSTemporaryDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"pkinstall.%d", getpid()]];
        NSError *error = nil;

        [[NSFileManager defaultManager] createDirectoryAtPath:destination withIntermediateDirectories:YES attributes:nil error:nil];

        id package = [PKPackage packageWithPath:[NSString stringWithUTF8String:argv[1]]];
        expect(package != nil && [[package packageIdentifier] isEqual:@"org.darling.test.owned"], "the package is read");
        id specifier = [[Specifier alloc] initWithPackage:package];
        [specifier setPrefixPath:nil];
        id request = [Request requestWithPackages:@[specifier] destination:destination];
        [request setMinimumRequiredTrustLevel:0];
        expect([request authorizeForRight:@"system.install.apple-software" allowingInteraction:NO], "the request is authorized");
        expect([request performPreflightCheckReturningError:&error] && error == nil, "the preflight check passes");
        expect([request evaluateTrustReturningError:&error], "the trust evaluation passes");

        id badRequest = [Request requestWithPackages:@[specifier] destination:@"/nonexistent-destination"];
        error = nil;
        expect(![badRequest performPreflightCheckReturningError:&error] && error != nil, "a missing destination fails the preflight check");

        ProgressDelegate *delegate = [ProgressDelegate new];
        id client = [[Client alloc] initWithRequest:request delegate:delegate options:0 error:&error];
        expect(client != nil, "the install client starts");
        NSString *installed = [destination stringByAppendingPathComponent:@"owned.txt"];
        for (int i = 0; i < 200 && !(delegate.finished && [[NSFileManager defaultManager] fileExistsAtPath:installed]); i++)
            [[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.1]];
        expect([[NSString stringWithContentsOfFile:installed encoding:NSUTF8StringEncoding error:nil] isEqual:@"owned\n"], "the package was installed");
        expect(delegate.began && delegate.reports > 0 && delegate.finished && !delegate.failed, "the delegate was told about the start, the progress and the end");

        [[NSFileManager defaultManager] removeItemAtPath:destination error:nil];
    }
    printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
