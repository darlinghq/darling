// CFLAGS: -framework Foundation -framework AppKit -framework CoreServices -fobjc-arc
// ARGS: "$(mktemp -d)/w"
// Copyright (C) 2026 Lubos Dolezel
//
// The application a user chose for a content type (LSSetDefaultRoleHandlerForContentType, the "Change All…" of a Get
// Info window) is the default application of the files of that type: LSCopyDefaultApplicationURLForURL and NSWorkspace
// give it instead of the one the applications' declarations rank first, and LSCopyApplicationURLsForURL still lists
// both. LSCopyDefaultApplicationURLForContentType and LSCopyApplicationForMIMEType give it for the type itself. A chosen application that is not installed any more is ignored. Another type is not affected, and directories
// (folders, packages) keep the application their type has.
// Usage: launchservices_chosen_handler <new directory>. Prints PASS/FAIL lines; exits 1 on a failure. It leaves the
// user's handlers as they were.
#import <AppKit/AppKit.h>
#import <CoreServices/CoreServices.h>
#include <stdio.h>

static int failures;

static void expect(BOOL ok, NSString *what)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", [what UTF8String]);
    if (!ok)
        failures++;
}

static NSURL *registerApplication(NSURL *folder, NSString *name, NSString *type, NSString *extension)
{
    NSFileManager *fm = [NSFileManager defaultManager];
    NSURL *bundle = [folder URLByAppendingPathComponent: [name stringByAppendingString: @".app"] isDirectory: YES];
    NSURL *contents = [bundle URLByAppendingPathComponent: @"Contents" isDirectory: YES];
    [fm createDirectoryAtURL: [contents URLByAppendingPathComponent: @"MacOS" isDirectory: YES] withIntermediateDirectories: YES attributes: nil error: NULL];
    NSDictionary *plist = @{
        @"CFBundleIdentifier" : [@"org.darlinghq.test.chosen." stringByAppendingString: name],
        @"CFBundleName" : name, @"CFBundleExecutable" : name, @"CFBundlePackageType" : @"APPL",
        @"CFBundleDocumentTypes" : @[ @{ @"CFBundleTypeName" : @"Test document", @"CFBundleTypeRole" : @"Viewer",
                                         @"LSItemContentTypes" : @[ type ] } ],
        @"UTExportedTypeDeclarations" : @[ @{ @"UTTypeIdentifier" : type, @"UTTypeDescription" : @"Test document",
                                              @"UTTypeConformsTo" : @[ @"public.data" ],
                                              @"UTTypeTagSpecification" : @{ @"public.filename-extension" : @[ extension ],
                                                                                @"public.mime-type" : @"application/x-darling-chosen" } } ],
    };
    [plist writeToURL: [contents URLByAppendingPathComponent: @"Info.plist"] atomically: YES];
    LSRegisterURL((__bridge CFURLRef) bundle, true);
    return bundle;
}

static NSString *defaultName(NSURL *file)
{
    NSURL *app = CFBridgingRelease(LSCopyDefaultApplicationURLForURL((__bridge CFURLRef) file, kLSRolesAll, NULL));
    return [[app lastPathComponent] stringByDeletingPathExtension];
}

static NSString *defaultNameForType(NSString *type, LSRolesMask role)
{
    NSURL *app = CFBridgingRelease(LSCopyDefaultApplicationURLForContentType((__bridge CFStringRef) type, role, NULL));
    return [[app lastPathComponent] stringByDeletingPathExtension];
}

// Removes the entries of the user's LSHandlers that are for type
static void forgetHandler(NSString *type)
{
    CFStringRef domain = CFSTR("com.apple.LaunchServices");
    NSArray *handlers = CFBridgingRelease(CFPreferencesCopyValue(CFSTR("LSHandlers"), domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost));
    NSMutableArray *kept = [NSMutableArray array];
    for (NSDictionary *entry in handlers)
        if (![[entry[@"LSHandlerContentType"] lowercaseString] isEqual: [type lowercaseString]])
            [kept addObject: entry];
    CFPreferencesSetValue(CFSTR("LSHandlers"), (__bridge CFArrayRef) kept, domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSynchronize(domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        if (argc != 2) {
            fprintf(stderr, "usage: %s <new directory>\n", argv[0]);
            return 2;
        }
        setvbuf(stdout, NULL, _IONBF, 0);
        [NSApplication sharedApplication];
        NSFileManager *fm = [NSFileManager defaultManager];
        NSURL *root = [NSURL fileURLWithPath: [NSString stringWithUTF8String: argv[1]] isDirectory: YES];
        [fm createDirectoryAtURL: root withIntermediateDirectories: YES attributes: nil error: NULL];

        NSString *type = @"org.darlinghq.test.chosen.document";
        NSURL *a = registerApplication(root, @"ChosenA", type, @"chosen-doc");
        NSURL *b = registerApplication(root, @"ChosenB", type, @"chosen-doc");
        NSURL *document = [root URLByAppendingPathComponent: @"x.chosen-doc"];
        NSURL *unrelated = [root URLByAppendingPathComponent: @"y.chosen-other"];
        [[NSData data] writeToURL: document atomically: NO];
        [[NSData data] writeToURL: unrelated atomically: NO];
        forgetHandler(type);

        NSString *declared = defaultName(document);
        expect([declared isEqual: @"ChosenA"] || [declared isEqual: @"ChosenB"], [NSString stringWithFormat: @"before choosing: a declared application (%@)", declared]);
        expect([defaultNameForType(type, kLSRolesAll) isEqual: declared], @"before choosing: the content type has the same application");
        NSString *notDeclared = [declared isEqual: @"ChosenA"] ? @"ChosenB" : @"ChosenA";
        NSURL *notDeclaredURL = [declared isEqual: @"ChosenA"] ? b : a;

        OSStatus status = LSSetDefaultRoleHandlerForContentType((__bridge CFStringRef) type, kLSRolesAll,
                                                                (__bridge CFStringRef) [@"org.darlinghq.test.chosen." stringByAppendingString: notDeclared]);
        expect(status == noErr, @"choosing the other application succeeds");
        expect([defaultName(document) isEqual: notDeclared], [NSString stringWithFormat: @"LSCopyDefaultApplicationURLForURL gives the chosen application (%@)", defaultName(document)]);
        expect([defaultNameForType(type, kLSRolesAll) isEqual: notDeclared], [NSString stringWithFormat: @"LSCopyDefaultApplicationURLForContentType gives it too (%@)", defaultNameForType(type, kLSRolesAll)]);
        CFURLRef viaMIME = NULL;
        LSCopyApplicationForMIMEType(CFSTR("application/x-darling-chosen"), kLSRolesAll, &viaMIME);
        expect([[CFBridgingRelease(viaMIME) lastPathComponent] isEqual: [notDeclared stringByAppendingString: @".app"]], @"LSCopyApplicationForMIMEType gives it too");
        NSURL *workspace = [[NSWorkspace sharedWorkspace] URLForApplicationToOpenURL: document];
        expect([[workspace lastPathComponent] isEqual: [notDeclared stringByAppendingString: @".app"]], @"NSWorkspace gives it too");
        NSArray *offered = CFBridgingRelease(LSCopyApplicationURLsForURL((__bridge CFURLRef) document, kLSRolesAll));
        expect([offered count] == 2, [NSString stringWithFormat: @"both are still offered (%lu)", (unsigned long) [offered count]]);
        FSRef ref;
        CFURLRef viaRef = NULL;
        OSStatus refStatus = LSGetApplicationForURL((__bridge CFURLRef) document, kLSRolesAll, &ref, &viaRef);
        expect(refStatus == noErr && viaRef != NULL && [[(__bridge NSURL *) viaRef lastPathComponent] isEqual: [notDeclared stringByAppendingString: @".app"]],
               @"LSGetApplicationForURL gives it, and an FSRef for it");
        if (viaRef != NULL)
            CFRelease(viaRef);
        expect(![defaultName(unrelated) hasPrefix: @"Chosen"], @"a file of another type is not affected");

        // A role that the choice does not cover: set for viewers only, an editor lookup does not use it
        forgetHandler(type);
        expect([defaultName(document) isEqual: declared], @"forgetting the choice gives the declared application again");
        LSSetDefaultRoleHandlerForContentType((__bridge CFStringRef) type, kLSRolesViewer,
                                              (__bridge CFStringRef) [@"org.darlinghq.test.chosen." stringByAppendingString: notDeclared]);
        NSURL *viewer = CFBridgingRelease(LSCopyDefaultApplicationURLForURL((__bridge CFURLRef) document, kLSRolesViewer, NULL));
        expect([[viewer lastPathComponent] isEqual: [notDeclared stringByAppendingString: @".app"]], @"a choice for viewers applies to a viewer lookup");
        expect([defaultNameForType(type, kLSRolesViewer) isEqual: notDeclared], @"and to a viewer lookup of the content type");
        forgetHandler(type);

        // A chosen application that is gone is ignored
        LSSetDefaultRoleHandlerForContentType((__bridge CFStringRef) type, kLSRolesAll, CFSTR("org.darlinghq.test.chosen.NotInstalled"));
        expect([defaultName(document) isEqual: declared], @"a chosen application that is not installed is ignored");
        expect([defaultNameForType(type, kLSRolesAll) isEqual: declared], @"also for the content type");
        forgetHandler(type);

        // A chosen application whose bundle was deleted is ignored
        LSSetDefaultRoleHandlerForContentType((__bridge CFStringRef) type, kLSRolesAll,
                                              (__bridge CFStringRef) [@"org.darlinghq.test.chosen." stringByAppendingString: notDeclared]);
        [fm removeItemAtURL: notDeclaredURL error: NULL];
        expect([defaultName(document) isEqual: declared], @"a chosen application whose bundle is gone is ignored");
        expect([defaultNameForType(type, kLSRolesAll) isEqual: declared], @"also for the content type");
        forgetHandler(type);

        // A folder keeps the application of its type
        NSURL *folder = [root URLByAppendingPathComponent: @"folder" isDirectory: YES];
        [fm createDirectoryAtURL: folder withIntermediateDirectories: YES attributes: nil error: NULL];
        LSSetDefaultRoleHandlerForContentType(CFSTR("public.folder"), kLSRolesAll, CFSTR("org.darlinghq.test.chosen.ChosenA"));
        NSURL *folderApp = CFBridgingRelease(LSCopyDefaultApplicationURLForURL((__bridge CFURLRef) folder, kLSRolesAll, NULL));
        expect(![[folderApp lastPathComponent] hasPrefix: @"Chosen"], @"a folder keeps the application of its type");
        forgetHandler(@"public.folder");

        LSRegisterURL((__bridge CFURLRef) a, false);
        LSRegisterURL((__bridge CFURLRef) b, false);
        printf(failures ? "FAILED %d\n" : "ALL PASSED\n", failures);
    }
    return failures != 0;
}
