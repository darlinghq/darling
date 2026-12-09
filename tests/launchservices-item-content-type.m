#import <CoreServices/CoreServices.h>
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures = 0;

static void reportCheck(const char *label, BOOL ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", label);
    if (!ok)
        failures++;
}

static void checkContentType(const char *label, NSString *path, CFStringRef expectedExact, CFStringRef expectedConforms)
{
    // FSPathMakeRef follows a symbolic link on macOS 10.14.4 and 26.7.3; to refer to the link itself the option is needed.
    FSRef ref;
    OSStatus refStatus = FSPathMakeRefWithOptions((const UInt8 *)[path fileSystemRepresentation],
                                                  kFSPathMakeRefDoNotFollowLeafSymlink, &ref, NULL);
    if (refStatus != noErr)
    {
        printf("FAIL: %s (FSPathMakeRefWithOptions failed with %d for %s)\n", label, (int)refStatus, [path UTF8String]);
        failures++;
        return;
    }

    CFTypeRef value = NULL;
    OSStatus status = LSCopyItemAttribute(&ref, kLSRolesAll, kLSItemContentType, &value);
    BOOL isString = (status == noErr && value != NULL && CFGetTypeID(value) == CFStringGetTypeID());
    BOOL matches = NO;
    if (isString)
    {
        if (expectedExact != NULL)
            matches = CFEqual(value, expectedExact);
        else if (expectedConforms != NULL)
            matches = UTTypeConformsTo((CFStringRef)value, expectedConforms);
    }
    printf("%s: %s (status=%d, uti=%s)\n",
        matches ? "PASS" : "FAIL",
        label,
        (int)status,
        isString ? [(__bridge NSString *)value UTF8String] : "<nil>");
    if (!matches)
        failures++;
    if (value)
        CFRelease(value);
}

int main(void)
{
    @autoreleasepool {
        NSFileManager *fm = [NSFileManager defaultManager];
        NSString *root = [NSTemporaryDirectory() stringByAppendingPathComponent:
            [NSString stringWithFormat:@"lsinfo-ct.%d", getpid()]];
        [fm createDirectoryAtPath:root withIntermediateDirectories:YES attributes:nil error:NULL];

        NSString *txtPath = [root stringByAppendingPathComponent:@"note.txt"];
        [@"hello\n" writeToFile:txtPath atomically:YES encoding:NSUTF8StringEncoding error:NULL];

        NSString *plainPath = [root stringByAppendingPathComponent:@"plain"];
        [@"data" writeToFile:plainPath atomically:YES encoding:NSUTF8StringEncoding error:NULL];
        chmod([plainPath fileSystemRepresentation], 0644);

        NSString *execPath = [root stringByAppendingPathComponent:@"tool"];
        [@"#!/bin/sh\n" writeToFile:execPath atomically:YES encoding:NSUTF8StringEncoding error:NULL];
        chmod([execPath fileSystemRepresentation], 0755);

        NSString *dirPath = [root stringByAppendingPathComponent:@"folder"];
        [fm createDirectoryAtPath:dirPath withIntermediateDirectories:YES attributes:nil error:NULL];

        NSString *linkPath = [root stringByAppendingPathComponent:@"link"];
        symlink([txtPath fileSystemRepresentation], [linkPath fileSystemRepresentation]);

        NSString *danglingPath = [root stringByAppendingPathComponent:@"dangling"];
        symlink([[root stringByAppendingPathComponent:@"does-not-exist"] fileSystemRepresentation], [danglingPath fileSystemRepresentation]);

        NSString *upperTxtPath = [root stringByAppendingPathComponent:@"NOTE.TXT"];
        [@"upper\n" writeToFile:upperTxtPath atomically:YES encoding:NSUTF8StringEncoding error:NULL];

        NSString *appDirPath = [root stringByAppendingPathComponent:@"Dummy.app"];
        [fm createDirectoryAtPath:appDirPath withIntermediateDirectories:YES attributes:nil error:NULL];

        NSString *appFilePath = [root stringByAppendingPathComponent:@"fake.app"];
        [@"not-a-bundle" writeToFile:appFilePath atomically:YES encoding:NSUTF8StringEncoding error:NULL];

        NSString *oddDirPath = [root stringByAppendingPathComponent:@"odd.foo"];
        [fm createDirectoryAtPath:oddDirPath withIntermediateDirectories:YES attributes:nil error:NULL];

        NSString *stalePath = [root stringByAppendingPathComponent:@"stale.txt"];
        [@"bye\n" writeToFile:stalePath atomically:YES encoding:NSUTF8StringEncoding error:NULL];

        checkContentType("volume root / is public.volume", @"/", kUTTypeVolume, NULL);
        checkContentType("txt file conforms to public.plain-text", txtPath, NULL, kUTTypePlainText);
        checkContentType("uppercase NOTE.TXT conforms to public.plain-text", upperTxtPath, NULL, kUTTypePlainText);
        // macOS 10.14.4 answers public.data here, 26.7.3 sniffs the content and answers public.plain-text.
        checkContentType("extensionless non-exec file conforms to public.data", plainPath, NULL, kUTTypeData);
        checkContentType("extensionless exec file is public.unix-executable", execPath, kUTTypeUnixExecutable, NULL);
        checkContentType("directory is public.folder", dirPath, kUTTypeFolder, NULL);
        checkContentType(".app directory is com.apple.application-bundle", appDirPath, kUTTypeApplicationBundle, NULL);
        checkContentType("unknown-extension directory odd.foo is public.folder", oddDirPath, kUTTypeFolder, NULL);
        checkContentType("symlink is public.symlink", linkPath, kUTTypeSymLink, NULL);
        checkContentType("dangling symlink is public.symlink", danglingPath, kUTTypeSymLink, NULL);

        FSRef appFileRef;
        if (CFURLGetFSRef((__bridge CFURLRef)[NSURL fileURLWithPath:appFilePath], &appFileRef))
        {
            CFTypeRef appFileVal = NULL;
            OSStatus appFileStatus = LSCopyItemAttribute(&appFileRef, kLSRolesAll, kLSItemContentType, &appFileVal);
            BOOL appFileOk = (appFileStatus == noErr && appFileVal != NULL &&
                CFGetTypeID(appFileVal) == CFStringGetTypeID() &&
                !CFEqual(appFileVal, kUTTypeApplicationBundle) &&
                !UTTypeConformsTo((CFStringRef)appFileVal, kUTTypeDirectory));
            reportCheck(".app regular file is not a bundle or directory UTI", appFileOk);
            if (appFileVal)
                CFRelease(appFileVal);
        }
        else
        {
            reportCheck("CFURLGetFSRef for appFilePath", NO);
        }

        FSRef txtRef;
        if (CFURLGetFSRef((__bridge CFURLRef)[NSURL fileURLWithPath:txtPath], &txtRef))
        {
            CFArrayRef attrs = (__bridge CFArrayRef)@[ (__bridge id)kLSItemContentType, (__bridge id)kLSItemIsInvisible ];
            CFDictionaryRef dict = NULL;
            OSStatus multiStatus = LSCopyItemAttributes(&txtRef, kLSRolesAll, attrs, &dict);
            BOOL multiOk = (multiStatus == noErr && dict != NULL &&
                CFDictionaryGetValue(dict, kLSItemContentType) != NULL &&
                CFDictionaryGetValue(dict, kLSItemIsInvisible) != NULL);
            reportCheck("LSCopyItemAttributes returns both kLSItemContentType and kLSItemIsInvisible", multiOk);
            if (dict)
                CFRelease(dict);

            CFTypeRef bogus = NULL;
            OSStatus bogusStatus = LSCopyItemAttribute(&txtRef, kLSRolesAll, CFSTR("LSItemBogusAttribute"), &bogus);
            reportCheck("unknown attribute still returns paramErr", bogusStatus == paramErr);
            if (bogus)
                CFRelease(bogus);

            CFTypeRef nullTest = NULL;
            reportCheck("inItem == NULL returns paramErr",
                LSCopyItemAttribute(NULL, kLSRolesAll, kLSItemContentType, &nullTest) == paramErr);
            reportCheck("inAttributeName == NULL returns paramErr",
                LSCopyItemAttribute(&txtRef, kLSRolesAll, NULL, &nullTest) == paramErr);
            reportCheck("outValue == NULL returns paramErr",
                LSCopyItemAttribute(&txtRef, kLSRolesAll, kLSItemContentType, NULL) == paramErr);
        }
        else
        {
            reportCheck("CFURLGetFSRef for txtPath", NO);
        }

        FSRef staleRef;
        if (CFURLGetFSRef((__bridge CFURLRef)[NSURL fileURLWithPath:stalePath], &staleRef))
        {
            [fm removeItemAtPath:stalePath error:NULL];
            CFTypeRef staleVal = NULL;
            OSStatus staleStatus = LSCopyItemAttribute(&staleRef, kLSRolesAll, kLSItemContentType, &staleVal);
            // macOS 26.7.3 answers fnfErr, 10.14.4 answers -41; both are errors and neither returns a value.
            reportCheck("deleted/stale FSRef returns an error", staleStatus != noErr);
            if (staleVal)
                CFRelease(staleVal);
        }
        else
        {
            reportCheck("CFURLGetFSRef for stalePath", NO);
        }

        [fm removeItemAtPath:root error:NULL];
    }
    return failures == 0 ? 0 : 1;
}
