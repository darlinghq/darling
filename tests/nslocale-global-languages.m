// CFLAGS: -framework Cocoa
// Guest test: +[NSLocale _globalPreferredLanguages], which News calls. On macOS 26.7.3 the method comes
// from InternationalSupport, which AppKit brings in. It gives the user's global AppleLanguages unchanged,
// not the process's own -AppleLanguages, and "en" when there is no list or an empty one.
// Changes the user's global AppleLanguages while it runs. The checks run in child processes, so the old
// value comes back even when one of them crashes.
#import <Cocoa/Cocoa.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

@interface NSLocale (InternationalSupportSPI)
+ (NSArray *)_globalPreferredLanguages;
@end

extern char **environ;
static int failures;

static id globalValue(void)
{
    return CFBridgingRelease(CFPreferencesCopyValue(CFSTR("AppleLanguages"), kCFPreferencesAnyApplication,
                                                    kCFPreferencesCurrentUser, kCFPreferencesAnyHost));
}

static void setGlobalValue(id value)
{
    // Forget the cached value: another process may have changed the setting
    CFPreferencesSynchronize(kCFPreferencesAnyApplication, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSetValue(CFSTR("AppleLanguages"), (__bridge CFTypeRef)value, kCFPreferencesAnyApplication,
                          kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSynchronize(kCFPreferencesAnyApplication, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
}

static void expect(const char *label, NSArray *expected)
{
    NSArray *result = [NSLocale _globalPreferredLanguages];
    BOOL ok = [result isEqual:expected];
    printf("%s %s: (%s)\n", ok ? "PASS" : "FAIL", label, [[result componentsJoinedByString:@","] UTF8String]);
    failures += !ok;
}

// Runs this program again with arguments and waits for it.
static void runChild(char *const arguments[])
{
    posix_spawnattr_t attributes;
    sigset_t interrupts;
    pid_t pid;
    int status = -1;
    sigemptyset(&interrupts);
    sigaddset(&interrupts, SIGINT);
    sigaddset(&interrupts, SIGTERM);
    posix_spawnattr_init(&attributes);
    posix_spawnattr_setsigdefault(&attributes, &interrupts);
    posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSIGDEF);
    fflush(stdout);
    if (posix_spawn(&pid, arguments[0], NULL, &attributes, arguments, environ) != 0 || waitpid(pid, &status, 0) != pid || status != 0) {
        printf("FAIL %s: status %d\n", arguments[1], status);
        failures++;
    }
    posix_spawnattr_destroy(&attributes);
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        if (![NSLocale respondsToSelector:@selector(_globalPreferredLanguages)]) {
            printf("FAIL the method is missing in a process that links AppKit\n");
            return 1;
        }
        NSArray *list = @[ @"zh_Hans_CN", @"pt" ];
        if (argc > 1) {
            alarm(20);
            if (strcmp(argv[1], "changes") != 0) {
                expect("a process with its own -AppleLanguages", list);
                return failures != 0;
            }
            setGlobalValue(list);
            expect("the global list, unchanged", list);
            runChild((char *[]){ argv[0], "-AppleLanguages", "(xx-YY)", NULL });
            setGlobalValue(@[]);
            expect("an empty list", @[ @"en" ]);
            setGlobalValue(nil);
            expect("no list", @[ @"en" ]);
            return failures != 0;
        }

        // An interrupt ends the child; this process stays to restore the setting
        signal(SIGINT, SIG_IGN);
        signal(SIGTERM, SIG_IGN);
        id saved = globalValue();
        runChild((char *[]){ argv[0], "changes", NULL });
        setGlobalValue(saved);
        BOOL restored = saved == globalValue() || [saved isEqual:globalValue()];
        printf("%s the old setting is back\n", restored ? "PASS" : "FAIL");
        failures += !restored;
    }
    printf("%d failures\n", failures);
    return failures != 0;
}
