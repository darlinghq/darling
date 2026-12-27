// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: +[LSBundleProxy bundleProxyWithAuditToken:error:] and +bundleProxyForCurrentProcess.
// Observed on macOS 26.7.3 (x86_64) with the same calls:
// - LSBundleProxy descends from LSResourceProxy, which descends from
//   _LSQueryResult;
// - for a process whose executable is not an application's, nil and
//   NSOSStatusErrorDomain paramErr (-50);
// - for a token naming no process (all zero), nil and procNotFound (-600);
// - for a process running the executable of a .app, an LSApplicationProxy with the bundle's
//   identifier, and as its name the bundle's file name without the
//   extension (not CFBundleName or CFBundleDisplayName). The test runs a copy of itself from bundles it
//   makes in a temporary directory to check this;
// - for a program started directly from another bundle, the same as outside a bundle, but
//   kLSApplicationNotFoundErr (-10814) from an .xpc or .appex.
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <bsm/libbsm.h>
#include <mach/mach.h>
#include <spawn.h>
#include <sys/wait.h>

@interface LSBundleProxy : NSObject
+ (instancetype)bundleProxyWithAuditToken:(audit_token_t)auditToken error:(NSError **)outError;
+ (instancetype)bundleProxyForCurrentProcess;
@property (nonatomic, readonly) NSString *bundleIdentifier, *localizedName, *localizedShortName, *bundleVersion, *bundleType;
@property (nonatomic, readonly) NSString *bundleExecutable, *canonicalExecutablePath;
// LSApplicationProxy
@property (nonatomic, readonly) NSString *applicationIdentifier, *applicationType, *shortVersionString;
@property (nonatomic, readonly) id correspondingApplicationRecord;
@property (nonatomic, readonly, getter=isInstalled) BOOL installed;
@end

extern char **environ;

static int failures;

static void report(const char *name, BOOL ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok)
        failures++;
}

static audit_token_t ownToken(void)
{
    audit_token_t token;
    mach_msg_type_number_t count = TASK_AUDIT_TOKEN_COUNT;
    task_info(mach_task_self(), TASK_AUDIT_TOKEN, (task_info_t) &token, &count);
    return token;
}

static const char *text(NSString *string)
{
    return string.UTF8String ?: "(none)";
}

// Runs in the bundle.
static void describeSelf(void)
{
    Class class = objc_getClass("LSBundleProxy");
    NSError *error = nil;
    LSBundleProxy *proxy = [class bundleProxyWithAuditToken: ownToken() error: &error], *current = [class bundleProxyForCurrentProcess];
    if (proxy == nil) {
        printf("no proxy, error %ld, current process %d\n", (long) error.code, current == nil);
        return;
    }
    NSString *executable = [[[NSBundle mainBundle] executablePath] stringByResolvingSymlinksInPath];
    printf("%s|%s|%s|%s|%s|%s|", object_getClassName(proxy), text(proxy.bundleIdentifier), text(proxy.localizedName), text(proxy.localizedShortName),
           text(proxy.shortVersionString), text(proxy.bundleVersion));
    printf("%s|%s|%s|%s|%d|%d|%s|%d\n", text(proxy.applicationIdentifier), text(proxy.bundleType), text(proxy.applicationType), text(proxy.bundleExecutable),
           [[proxy.canonicalExecutablePath stringByResolvingSymlinksInPath] isEqualToString: executable], proxy.isInstalled,
           object_getClassName(proxy.correspondingApplicationRecord), [current isEqual: proxy] && [current class] == [proxy class]);
}

// Makes a bundle with a copy of this program, runs it and compares what it says about itself.
static void reportBundle(NSString *root, NSString *name, NSString *type, NSDictionary *versions, NSString *expected)
{
    NSFileManager *files = [NSFileManager defaultManager];
    NSString *contents = [[root stringByAppendingPathComponent: name] stringByAppendingPathComponent: @"Contents"];
    NSString *executable = [contents stringByAppendingPathComponent: @"MacOS/ProxyTest"];
    [files createDirectoryAtPath: [executable stringByDeletingLastPathComponent] withIntermediateDirectories: YES attributes: nil error: NULL];
    NSMutableDictionary *info = [NSMutableDictionary dictionaryWithDictionary: versions];
    [info addEntriesFromDictionary: @{ @"CFBundleIdentifier": @"org.darlinghq.test.bundle-proxy", @"CFBundleName": @"Other Name", @"CFBundleDisplayName": @"Shown Name",
                                       @"CFBundleExecutable": @"ProxyTest" }];
    if (type != nil)
        info[@"CFBundlePackageType"] = type;
    [info writeToFile: [contents stringByAppendingPathComponent: @"Info.plist"] atomically: YES];
    [files copyItemAtPath: [[NSBundle mainBundle] executablePath] toPath: executable error: NULL];

    int fds[2];
    pipe(fds);
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, fds[1], 1);
    posix_spawn_file_actions_addclose(&actions, fds[0]);
    char *childArgs[] = { (char *) executable.fileSystemRepresentation, "--in-bundle", NULL };
    pid_t child;
    int spawned = posix_spawn(&child, childArgs[0], &actions, NULL, childArgs, environ);
    close(fds[1]);
    NSFileHandle *reader = [[[NSFileHandle alloc] initWithFileDescriptor: fds[0] closeOnDealloc: YES] autorelease];
    NSString *output = [[[NSString alloc] initWithData: [reader readDataToEndOfFile] encoding: NSUTF8StringEncoding] autorelease];
    int status = 0;
    if (spawned == 0)
        waitpid(child, &status, 0);
    output = [output stringByTrimmingCharactersInSet: [NSCharacterSet newlineCharacterSet]];
    printf("%s: %s\n", name.UTF8String, output.UTF8String);
    report(name.UTF8String, [output isEqualToString: expected]);
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        if (argc > 1 && strcmp(argv[1], "--in-bundle") == 0) {
            describeSelf();
            return 0;
        }

        Class bundleProxy = objc_getClass("LSBundleProxy");
        report("LSBundleProxy descends from LSResourceProxy", class_getSuperclass(bundleProxy) == objc_getClass("LSResourceProxy"));
        report("LSResourceProxy descends from _LSQueryResult", class_getSuperclass(objc_getClass("LSResourceProxy")) == objc_getClass("_LSQueryResult"));

        NSError *error = nil;
        id proxy = [bundleProxy bundleProxyWithAuditToken: ownToken() error: &error];
        report("not a bundle: nil, paramErr", proxy == nil && [error.domain isEqualToString: NSOSStatusErrorDomain] && error.code == -50);

        audit_token_t zero;
        memset(&zero, 0, sizeof zero);
        error = nil;
        proxy = [bundleProxy bundleProxyWithAuditToken: zero error: &error];
        report("no process: nil, procNotFound", proxy == nil && [error.domain isEqualToString: NSOSStatusErrorDomain] && error.code == -600);

        NSFileManager *files = [NSFileManager defaultManager];
        NSString *root = [NSTemporaryDirectory() stringByAppendingPathComponent: [NSString stringWithFormat: @"bundle-proxy-%d", getpid()]];
        NSDictionary *versions = @{ @"CFBundleShortVersionString": @"11.5", @"CFBundleVersion": @"5890" };
        reportBundle(root, @"Proxy Test.app", @"APPL", versions, @"LSApplicationProxy|org.darlinghq.test.bundle-proxy|Proxy Test|Proxy Test|11.5|5890|"
                     "org.darlinghq.test.bundle-proxy|User|User|Contents/MacOS/ProxyTest|1|1|LSApplicationRecord|1");
        // Without versions, and with an empty one.
        reportBundle(root, @"Plain.app", nil, @{}, @"LSApplicationProxy|org.darlinghq.test.bundle-proxy|Plain|Plain|(none)|(none)|"
                     "org.darlinghq.test.bundle-proxy|User|User|Contents/MacOS/ProxyTest|1|1|LSApplicationRecord|1");
        reportBundle(root, @"Empty.app", @"BNDL", @{ @"CFBundleShortVersionString": @"" }, @"LSApplicationProxy|org.darlinghq.test.bundle-proxy|Empty|Empty||(none)|"
                     "org.darlinghq.test.bundle-proxy|User|User|Contents/MacOS/ProxyTest|1|1|LSApplicationRecord|1");
        // The name of the bundle decides, not its package type.
        reportBundle(root, @"Upper.APP", @"APPL", versions, @"LSApplicationProxy|org.darlinghq.test.bundle-proxy|Upper|Upper|11.5|5890|"
                     "org.darlinghq.test.bundle-proxy|User|User|Contents/MacOS/ProxyTest|1|1|LSApplicationRecord|1");
        reportBundle(root, @"Proxy.bundle", @"APPL", versions, @"no proxy, error -50, current process 1");
        reportBundle(root, @"Proxy.xpc", @"XPC!", versions, @"no proxy, error -10814, current process 1");
        reportBundle(root, @"Proxy.appex", @"APPL", versions, @"no proxy, error -10814, current process 1");
        [files removeItemAtPath: root error: NULL];
    }
    return failures != 0;
}
