/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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
#import <AE/AE.h>
#import <AE/AppleEvents.h>
#include <arpa/inet.h>
#include <errno.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach/machine.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static NSFileManager *files;
static unsigned failures, ran;

static BOOL Check(BOOL condition, NSString *name, const char *description)
{
    if (!condition) {
        fprintf(stderr, "FAIL %s: %s\n", [name UTF8String], description);
        ++failures;
    }
    return condition;
}

static NSString *MakeApp(NSString *directory, NSString *executable, NSString *identifier)
{
    NSString *app = [directory stringByAppendingPathComponent:@"System Preferences.app"];
    NSString *macos = [app stringByAppendingPathComponent:@"Contents/MacOS"];
    NSString *path = [macos stringByAppendingPathComponent:@"System Preferences"];
    NSDictionary *info = [NSDictionary dictionaryWithObjectsAndKeys:
        identifier, @"CFBundleIdentifier", @"APPL", @"CFBundlePackageType",
        @"System Preferences", @"CFBundleExecutable", @"System Preferences", @"CFBundleName", nil];
    if (![files createDirectoryAtPath:macos withIntermediateDirectories:YES attributes:nil error:NULL] ||
        ![files copyItemAtPath:executable toPath:path error:NULL] ||
        ![info writeToFile:[app stringByAppendingPathComponent:@"Contents/Info.plist"] atomically:YES])
        return nil;
    return path;
}

// These metadata-only bundles exercise Foundation's CPU type reporting on
// both byte orders and with multiple PowerPC subtypes in one fat table.
static NSData *MachHeader(cpu_type_t cpu, cpu_subtype_t subtype)
{
    BOOL wide = (cpu & CPU_ARCH_ABI64) != 0;
    BOOL powerPC = (cpu & ~CPU_ARCH_ABI64) == CPU_TYPE_POWERPC;
    struct mach_header_64 header = {0};
    header.magic = wide ? MH_MAGIC_64 : MH_MAGIC;
    header.cputype = cpu;
    header.cpusubtype = subtype;
    header.filetype = MH_BUNDLE;
    if (powerPC) {
        header.magic = CFSwapInt32HostToBig(header.magic);
        header.cputype = CFSwapInt32HostToBig(header.cputype);
        header.cpusubtype = CFSwapInt32HostToBig(header.cpusubtype);
        header.filetype = CFSwapInt32HostToBig(header.filetype);
    } else {
        header.magic = CFSwapInt32HostToLittle(header.magic);
        header.cputype = CFSwapInt32HostToLittle(header.cputype);
        header.cpusubtype = CFSwapInt32HostToLittle(header.cpusubtype);
        header.filetype = CFSwapInt32HostToLittle(header.filetype);
    }
    return [NSData dataWithBytes:&header length:sizeof(header)];
}

static BOOL MakePane(NSString *path, NSString *fixture, NSString *identifier, NSString *log,
                     NSString *role, NSString *answer, NSString *leave, BOOL showGrid)
{
    NSString *macos = [path stringByAppendingPathComponent:@"Contents/MacOS"];
    NSString *binary = [macos stringByAppendingPathComponent:@"RelaunchPane"];
    NSMutableDictionary *info = [NSMutableDictionary dictionaryWithObjectsAndKeys:
        identifier, @"CFBundleIdentifier", role, @"CFBundleName", @"BNDL", @"CFBundlePackageType",
        @"RelaunchPane", @"CFBundleExecutable", @"RelaunchPane", @"NSPrincipalClass",
        role, @"TestRole", log, @"TestLog", [NSNumber numberWithBool:showGrid], @"TestShowGrid", nil];
    if (answer != nil)
        [info setObject:answer forKey:@"TestAnswer"];
    if (leave != nil)
        [info setObject:leave forKey:@"TestLeave"];
    if (![files createDirectoryAtPath:macos withIntermediateDirectories:YES attributes:nil error:NULL] ||
        ![info writeToFile:[path stringByAppendingPathComponent:@"Contents/Info.plist"] atomically:YES])
        return NO;
    if (fixture != nil)
        return [files copyItemAtPath:fixture toPath:binary error:NULL];

    // A Mach-O header is sufficient for NSBundle to report the CPU of the
    // negative fixture. Darling has no PowerPC64 slice on any host.
    return [MachHeader(CPU_TYPE_POWERPC64, CPU_SUBTYPE_POWERPC_ALL) writeToFile:binary atomically:YES];
}

static BOOL CheckArchitectures(NSString *directory, NSString *name, NSData *bytes, NSSet *expected)
{
    NSString *bundle = [directory stringByAppendingPathComponent:[name stringByAppendingString:@".prefPane"]];
    NSString *identifier = [@"org.darlinghq.test.architecture." stringByAppendingString:name];
    NSString *binary = [bundle stringByAppendingPathComponent:@"Contents/MacOS/RelaunchPane"];
    if (!Check(MakePane(bundle, nil, identifier, directory, @"probe", nil, nil, NO) &&
               [bytes writeToFile:binary atomically:YES], name, "write Mach-O fixture"))
        return NO;
    NSArray *actual = [[NSBundle bundleWithPath:bundle] executableArchitectures];
    return Check([actual count] == [expected count] && [[NSSet setWithArray:actual] isEqualToSet:expected],
        name, "NSBundle reported the exact CPU types");
}

static void ProbeFoundation(NSString *directory)
{
    static const struct { cpu_type_t cpu; cpu_subtype_t subtype; } slices[] = {
        { CPU_TYPE_X86_64, CPU_SUBTYPE_X86_64_ALL },
        { CPU_TYPE_I386, CPU_SUBTYPE_I386_ALL },
        { CPU_TYPE_ARM64, CPU_SUBTYPE_ARM64_ALL },
        { CPU_TYPE_POWERPC, CPU_SUBTYPE_POWERPC_ALL },
        { CPU_TYPE_POWERPC, CPU_SUBTYPE_POWERPC_750 },
        { CPU_TYPE_POWERPC, CPU_SUBTYPE_POWERPC_7400 },
    };
    const unsigned count = sizeof(slices) / sizeof(slices[0]);
    struct fat_header fat = { htonl(FAT_MAGIC), htonl(count) };
    NSMutableData *fatFile = [NSMutableData dataWithLength:(count + 1) * 4096];
    [fatFile replaceBytesInRange:NSMakeRange(0, sizeof(fat)) withBytes:&fat];
    NSMutableSet *expected = [NSMutableSet set];
    for (unsigned i = 0; i < count; ++i) {
        NSNumber *cpu = [NSNumber numberWithInt:slices[i].cpu];
        NSData *bytes = MachHeader(slices[i].cpu, slices[i].subtype);
        NSString *name = [NSString stringWithFormat:@"thin-%u", i];
        CheckArchitectures(directory, name, bytes, [NSSet setWithObject:cpu]);
        [expected addObject:cpu];

        uint32_t offset = (i + 1) * 4096;
        struct fat_arch arch = {
            htonl(slices[i].cpu), htonl(slices[i].subtype), htonl(offset), htonl((uint32_t)[bytes length]), htonl(12)
        };
        [fatFile replaceBytesInRange:NSMakeRange(sizeof(fat) + i * sizeof(arch), sizeof(arch)) withBytes:&arch];
        [fatFile replaceBytesInRange:NSMakeRange(offset, [bytes length]) withBytes:[bytes bytes]];
    }
    if (CheckArchitectures(directory, @"fat", fatFile, expected))
        puts("PASS Foundation Mach-O architecture reporting");
}

static int Start(NSString *path, cpu_type_t cpu, pid_t *pid)
{
    posix_spawnattr_t attr;
    int error = posix_spawnattr_init(&attr);
    if (error != 0)
        return error;

    // Keep the first app and any replacement in a group we can clean up on failure.
    error = posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP);
    if (error == 0)
        error = posix_spawnattr_setpgroup(&attr, 0);
    if (error == 0 && cpu != 0) {
        size_t used = 0;
        error = posix_spawnattr_setbinpref_np(&attr, 1, &cpu, &used);
        if (error == 0 && used != 1)
            error = EINVAL;
    }
    const char *exe = [path fileSystemRepresentation];
    char *args[] = { (char *)exe, NULL };
    if (error == 0)
        error = posix_spawn(pid, exe, NULL, &attr, args, environ);
    posix_spawnattr_destroy(&attr);
    return error;
}

static OSStatus SendOpen(pid_t pid, NSURL *url)
{
    BOOL document = [url isFileURL];
    const char *value = [[url absoluteString] UTF8String];
    AEDesc destination = {typeNull, NULL}, list = {typeNull, NULL};
    AppleEvent event = {typeNull, NULL};
    OSStatus status = AECreateDesc(typeKernelProcessID, &pid, sizeof(pid), &destination);
    if (status == noErr)
        status = AECreateAppleEvent(document ? kCoreEventClass : kInternetEventClass,
            document ? kAEOpenDocuments : kAEGetURL, &destination, kAutoGenerateReturnID,
            kAnyTransactionID, &event);
    if (status == noErr && document) {
        status = AECreateList(NULL, 0, false, &list);
        if (status == noErr)
            status = AEPutPtr(&list, 0, typeFileURL, value, strlen(value));
        if (status == noErr)
            status = AEPutParamDesc(&event, keyDirectObject, &list);
    } else if (status == noErr) {
        status = AEPutParamPtr(&event, keyDirectObject, typeUTF8Text, value, strlen(value));
    }
    if (status == noErr)
        status = AESendMessage(&event, NULL, kAENoReply, kAEDefaultTimeout);
    AEDisposeDesc(&event);
    AEDisposeDesc(&list);
    AEDisposeDesc(&destination);
    return status;
}

static BOOL OpenWhenReady(pid_t pid, NSURL *url)
{
    for (unsigned attempt = 0; attempt < 100; ++attempt) {
        if (SendOpen(pid, url) == noErr)
            return YES;
        if (kill(pid, 0) != 0)
            return NO;
        usleep(100000);
    }
    return NO;
}

static NSString *ReadLog(NSString *path)
{
    NSString *log = [NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:NULL];
    return log != nil ? log : @"";
}

static NSString *WaitForRecord(NSString *path, NSString *text)
{
    for (unsigned attempt = 0; attempt < 150; ++attempt) {
        NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
        NSString *record = nil;
        for (NSString *line in [ReadLog(path) componentsSeparatedByString:@"\n"]) {
            if ([line rangeOfString:text].location != NSNotFound) {
                record = [line retain];
                break;
            }
        }
        [pool drain];
        if (record != nil)
            return [record autorelease];
        usleep(100000);
    }
    return nil;
}

static BOOL WaitForExit(pid_t pid)
{
    for (unsigned attempt = 0; attempt < 100; ++attempt) {
        int status = 0;
        pid_t ended = waitpid(pid, &status, WNOHANG);
        if (ended == pid)
            return WIFEXITED(status) && WEXITSTATUS(status) == 0;
        if (ended == -1 && errno != EINTR)
            return NO;
        usleep(100000);
    }
    return NO;
}

typedef enum { Accept, Cancel, Refuse, Unavailable } Action;

static void Exercise(NSString *directory, NSString *name, NSString *appBinary, NSDictionary *fixtures,
                     NSString *from, cpu_type_t startCPU, NSString *to, Action action, BOOL anchor, BOOL later)
{
    NSString *controlBinary = [fixtures objectForKey:from];
    NSString *targetBinary = [fixtures objectForKey:to];
    if (controlBinary == nil || (action != Unavailable && targetBinary == nil)) {
        printf("SKIP %s: %s or %s slice was not built\n", [name UTF8String], [from UTF8String], [to UTF8String]);
        return;
    }

    ++ran;
    NSString *root = [directory stringByAppendingPathComponent:name];
    NSString *identifier = [NSString stringWithFormat:@"org.darlinghq.test.%@.%@", [directory lastPathComponent], name];
    NSString *control = [root stringByAppendingPathComponent:@"Control.prefPane"];
    NSString *targetID = [identifier stringByAppendingString:@".target"];
    NSString *targetDirectory = anchor ? [NSHomeDirectory() stringByAppendingPathComponent:@"Library/PreferencePanes"] : root;
    NSString *target = [targetDirectory stringByAppendingPathComponent:[targetID stringByAppendingString:@".prefPane"]];
    NSString *log = [root stringByAppendingPathComponent:@"events.log"];
    NSString *app = MakeApp(root, appBinary, identifier);
    pid_t first = -1;
    pid_t second = -1;
    BOOL passed = NO;
    if (!Check(app != nil &&
               MakePane(control, controlBinary, [identifier stringByAppendingString:@".control"], log, @"control",
                   action == Cancel ? @"cancel" : @"accept", action == Refuse ? @"refuse" : later ? @"later" : nil,
                   action == Unavailable) &&
               MakePane(target, targetBinary, targetID, log, @"target", nil, nil, NO), name, "create the fixtures"))
        goto cleanup;

    if (!Check(Start(app, startCPU, &first) == 0, name, "start System Preferences") ||
        !Check(OpenWhenReady(first, [NSURL fileURLWithPath:control]), name, "send the initial document") ||
        !Check(WaitForRecord(log, [NSString stringWithFormat:@"%d %@ control selected", first, from]) != nil,
               name, "initial pane selected in the expected slice"))
        goto cleanup;
    if (action == Unavailable && !Check(WaitForRecord(log, @"control didUnselect") != nil, name, "return to the grid"))
        goto cleanup;

    NSURL *url = anchor ? [NSURL URLWithString:[NSString stringWithFormat:@"x-apple.systempreferences:%@?Page%%20One", targetID]]
                       : [NSURL fileURLWithPath:target];
    if (!Check(SendOpen(first, url) == noErr, name, "send the requested pane"))
        goto cleanup;

    NSString *alertText = action == Unavailable ? @"64-bit PowerPC (ppc64). This installation cannot run it."
                                                : @"Quit and reopen System Preferences?";
    NSString *alertRecord = WaitForRecord(log, alertText);
    if (!Check(alertRecord != nil && [alertRecord rangeOfString:@"control alert "].location != NSNotFound,
               name, "show the expected alert"))
        goto cleanup;

    if (action == Accept) {
        NSString *record = WaitForRecord(log, [NSString stringWithFormat:@" %@ target selected", to]);
        second = (pid_t)[record intValue];
        passed = Check(second > 0 && second != first, name, "target selected in a replacement of the expected architecture");
        passed &= Check(WaitForExit(first), name, "original process exited successfully");
        passed &= Check([ReadLog(log) rangeOfString:@"control didUnselect"].location != NSNotFound,
            name, "original pane ended selection");
        if (anchor) {
            NSString *expected = [NSString stringWithFormat:@"%d %@ target anchor Page One", second, to];
            passed &= Check(WaitForRecord(log, expected) != nil, name, "replacement received the decoded URL anchor");
        }
        if (later)
            passed &= Check([ReadLog(log) rangeOfString:@"control replyToShouldUnselect"].location != NSNotFound,
                name, "restart waited for the pane's deferred reply");
    } else {
        passed = Check(WaitForRecord(log, @"control dismissed") != nil, name, "alert dismissed through its key binding");
        if (action == Refuse)
            passed &= Check(WaitForRecord(log, @"control shouldUnselect") != nil, name, "current pane was consulted");
        passed &= Check(kill(first, 0) == 0, name, "original process is still running");
        NSString *events = ReadLog(log);
        passed &= Check([events rangeOfString:@"target selected"].location == NSNotFound, name, "no replacement selected the pane");
        if (action != Unavailable)
            passed &= Check([events rangeOfString:@"control didUnselect"].location == NSNotFound, name, "current pane stayed selected");
        if (action == Cancel)
            passed &= Check([events rangeOfString:@"control shouldUnselect"].location == NSNotFound, name, "Cancel did not ask the current pane to leave");
    }

cleanup:
    if (first > 0) {
        kill(-first, SIGKILL);
        while (waitpid(first, NULL, 0) < 0 && errno == EINTR) {}
    }
    if (!passed)
        fprintf(stderr, "%s\n", [ReadLog(log) UTF8String]);
    else
        printf("PASS %s\n", [name UTF8String]);
    [files removeItemAtPath:target error:NULL];
    [files removeItemAtPath:root error:NULL];
    CFPreferencesSetAppValue(CFSTR("LastSelectedPane"), NULL, (CFStringRef)identifier);
    CFPreferencesAppSynchronize((CFStringRef)identifier);
}

int main(int argc, char **argv)
{
    if (argc != 6) {
        fprintf(stderr, "Usage: %s application x86_64-fixture i386-fixture arm64-fixture ppc-fixture\n", argv[0]);
        return 1;
    }
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    files = [NSFileManager defaultManager];
    NSString *app = [NSString stringWithUTF8String:argv[1]];
    NSArray *names = [NSArray arrayWithObjects:@"x86_64", @"i386", @"arm64", @"ppc", nil];
    NSMutableDictionary *fixtures = [NSMutableDictionary dictionary];
    for (int i = 0; i < 4; ++i) {
        NSString *name = [names objectAtIndex:i];
        if (strcmp(argv[i + 2], "-") != 0)
            [fixtures setObject:[NSString stringWithUTF8String:argv[i + 2]] forKey:name];
        else
            printf("SKIP %s fixture: slice was not built\n", [name UTF8String]);
    }
    NSString *pattern = [NSTemporaryDirectory() stringByAppendingPathComponent:@"preferences-relaunch.XXXXXX"];
    char *buffer = strdup([pattern fileSystemRepresentation]);
    char *path = buffer != NULL ? mkdtemp(buffer) : NULL;
    if (path == NULL) {
        perror("mkdtemp");
        free(buffer);
        [pool drain];
        return 1;
    }
    NSString *directory = [files stringWithFileSystemRepresentation:path length:strlen(path)];
    free(buffer);
    ProbeFoundation(directory);

    // With no preference the fat app starts in the native 64-bit slice.
#if defined(__x86_64__)
    cpu_type_t startX64 = 0;
#else
    cpu_type_t startX64 = CPU_TYPE_X86_64;
#endif
    Exercise(directory, @"x64-i386-outside", app, fixtures, @"x86_64", startX64, @"i386", Accept, NO, NO);
    Exercise(directory, @"x64-ppc", app, fixtures, @"x86_64", startX64, @"ppc", Accept, NO, NO);
    Exercise(directory, @"i386-x64", app, fixtures, @"i386", CPU_TYPE_I386, @"x86_64", Accept, NO, YES);
    Exercise(directory, @"ppc-x64", app, fixtures, @"ppc", CPU_TYPE_POWERPC, @"x86_64", Accept, NO, NO);
    Exercise(directory, @"url-anchor", app, fixtures, @"x86_64", startX64, @"i386", Accept, YES, NO);
    Exercise(directory, @"cancel", app, fixtures, @"x86_64", startX64, @"i386", Cancel, NO, NO);
    Exercise(directory, @"refuse", app, fixtures, @"x86_64", startX64, @"i386", Refuse, NO, NO);

#if defined(__x86_64__)
    NSString *native = @"x86_64";
#elif defined(__i386__)
    NSString *native = @"i386";
#else
    NSString *native = @"arm64";
#endif
    Exercise(directory, @"unavailable", app, fixtures, native, 0, @"ppc64", Unavailable, NO, NO);
    [files removeItemAtPath:directory error:NULL];
    [pool drain];
    return failures != 0 ? 1 : ran != 0 ? 0 : 77;
}
