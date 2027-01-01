// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: the records of the LaunchServices database (LSRecord, LSBundleRecord, LSApplicationRecord) for an
// application bundle on disk, and the constants of LaunchServices that Apple's libraries bind to (the quarantine
// types of attachments and the identifiers of the game categories). The classes are looked up by name, as such a client does.
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#import <CoreServices/CoreServices.h>

static int failures;

static void report(const char *name, BOOL ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok)
        failures++;
}

#if !__has_include(<LaunchServices/LSRecord.h>)
@interface LSApplicationRecord : NSObject
- (instancetype)initWithURL:(NSURL *)url allowPlaceholder:(BOOL)allowPlaceholder error:(NSError **)outError;
- (instancetype)initWithBundleIdentifier:(NSString *)bundleIdentifier allowPlaceholder:(BOOL)allowPlaceholder error:(NSError **)outError;
@property (readonly) NSURL *URL;
@property (readonly) NSString *bundleIdentifier;
@property (readonly) NSString *bundleVersion;
@property (readonly) NSString *localizedName;
@property (readonly) BOOL isPlaceholder;
@end
#else
#import <LaunchServices/LSRecord.h>
#endif

int main(void)
{
    @autoreleasepool {
        Class app = objc_getClass("LSApplicationRecord");
        report("LSApplicationRecord descends from LSBundleRecord, and that from LSRecord",
            app && class_getSuperclass(app) == objc_getClass("LSBundleRecord")
                && class_getSuperclass(objc_getClass("LSBundleRecord")) == objc_getClass("LSRecord"));

        NSString *root = [NSTemporaryDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"lsrecord-%d", getpid()]];
        NSString *bundle = [root stringByAppendingPathComponent:@"Probe.app"];
        NSFileManager *fm = [NSFileManager defaultManager];
        [fm createDirectoryAtPath:[bundle stringByAppendingPathComponent:@"Contents"] withIntermediateDirectories:YES attributes:nil error:nil];
        NSDictionary *info = @{ @"CFBundleIdentifier": @"org.darlinghq.test.lsrecord", @"CFBundleVersion": @"42",
            @"CFBundlePackageType": @"APPL", @"CFBundleExecutable": @"Probe" };
        [info writeToFile:[bundle stringByAppendingPathComponent:@"Contents/Info.plist"] atomically:YES];

        NSError *error = nil;
        NSURL *url = [NSURL fileURLWithPath:bundle];
        LSApplicationRecord *record = [[app alloc] initWithURL:url allowPlaceholder:NO error:&error];
        report("a record for an application bundle", record != nil && error == nil);
        report("its identifier, version and name", [record.bundleIdentifier isEqual:@"org.darlinghq.test.lsrecord"]
            && [record.bundleVersion isEqual:@"42"] && [record.localizedName isEqual:@"Probe"] && !record.isPlaceholder);

        error = nil;
        LSApplicationRecord *none = [[app alloc] initWithURL:[NSURL fileURLWithPath:root] allowPlaceholder:NO error:&error];
        report("a folder is no application: nil and kLSNotAnApplicationErr",
            none == nil && [error.domain isEqual:NSOSStatusErrorDomain] && error.code == -10811);
        error = nil;
        none = [[app alloc] initWithBundleIdentifier:@"org.darlinghq.test.no-such-application" allowPlaceholder:NO error:&error];
        report("an unknown identifier: nil and kLSApplicationNotFoundErr",
            none == nil && [error.domain isEqual:NSOSStatusErrorDomain] && error.code == -10814);

        [fm removeItemAtPath:root error:nil];

        report("the quarantine type of an email attachment", [(NSString *) kLSQuarantineTypeEmailAttachment isEqual:@"LSQuarantineTypeEmailAttachment"]);
        report("the game categories", [(NSString *) kUTTypeAppCategoryActionGames isEqual:@"public.app-category.action-games"]
            && [(NSString *) kUTTypeAppCategoryRolePlayingGames isEqual:@"public.app-category.role-playing-games"]
            && [(NSString *) kUTTypeAppCategoryGames isEqual:@"public.app-category.games"]);
    }
    return failures ? 1 : 0;
}
