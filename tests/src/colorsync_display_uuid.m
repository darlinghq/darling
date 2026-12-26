// Copyright (C) 2026 Lubos Dolezel
// CGDisplayCreateUUIDFromDisplayID() and CGDisplayGetDisplayIDFromUUID() (ColorSyncDevice.h): one UUID per display,
// the same in another process, the two functions inverse of each other, NULL or 0 for what is no display. The display
// ID 0 gives the main display's UUID (observed on macOS 26.7.3 and 27.3). The second half checks how the UUID is made
// (CGDisplayUUID.h), with monitors the machine need not have. Takes "print" to list the UUIDs of the displays.
#include <ColorSync/ColorSync.h>
#include <CoreGraphics/CoreGraphics.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../../src/external/cocotron/CoreGraphics/CGDisplayUUID.h"

extern char **environ;

static int failures;
#define CHECK(cond)                                      \
    do {                                                 \
        if (!(cond)) {                                   \
            printf("FAIL line %d: %s\n", __LINE__, #cond); \
            failures++;                                  \
        }                                                \
    } while (0)

// "id uuid" lines for the displays
static void listUUIDs(char *out, size_t size)
{
    CGDirectDisplayID ids[16];
    uint32_t count = 0;
    CGGetOnlineDisplayList(16, ids, &count);
    out[0] = '\0';
    for (uint32_t i = 0; i < count; i++) {
        CFUUIDRef uuid = CGDisplayCreateUUIDFromDisplayID(ids[i]);
        char string[64] = "NULL";
        if (uuid != NULL) {
            CFStringRef s = CFUUIDCreateString(NULL, uuid);
            CFStringGetCString(s, string, sizeof string, kCFStringEncodingASCII);
            CFRelease(s);
            CFRelease(uuid);
        }
        size_t used = strlen(out);
        snprintf(out + used, size - used, "%u %s\n", (unsigned) ids[i], string);
    }
}

static int checkOtherProcess(const char *program, const char *expected)
{
    int fds[2];
    if (pipe(fds) != 0)
        return 0;
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, fds[1], 1);
    posix_spawn_file_actions_addclose(&actions, fds[0]);
    char *arguments[] = {(char *) program, "print", NULL};
    pid_t pid;
    int error = posix_spawn(&pid, program, &actions, NULL, arguments, environ);
    posix_spawn_file_actions_destroy(&actions);
    close(fds[1]);
    char got[2048] = "";
    size_t length = 0;
    ssize_t n;
    while (error == 0 && length < sizeof got - 1 && (n = read(fds[0], got + length, sizeof got - 1 - length)) > 0)
        length += (size_t) n;
    got[length] = '\0';
    close(fds[0]);
    int status = -1;
    if (error == 0)
        waitpid(pid, &status, 0);
    if (error != 0 || status != 0 || strcmp(got, expected) != 0) {
        printf("spawn error %d, status %d, the other process has:\n%shere:\n%s", error, status, got, expected);
        return 0;
    }
    return 1;
}

static int sameUUID(const CGDisplayIdentity *a, size_t countA, size_t i, const CGDisplayIdentity *b, size_t countB,
                    size_t j)
{
    uint8_t x[16], y[16];
    CGDisplayIdentityUUIDBytes(a, countA, i, x);
    CGDisplayIdentityUUIDBytes(b, countB, j, y);
    return memcmp(x, y, 16) == 0;
}

static void checkIdentities(void)
{
    const CGDisplayIdentity noSerial[] = {{true, 0x10ac, 1, 0, "DP-1", 0}, {true, 0x10ac, 1, 0, "DP-2", 1}};
    CHECK(!sameUUID(noSerial, 2, 0, noSerial, 2, 1));

    const CGDisplayIdentity sameSerial[] = {{true, 0x10ac, 1, 7, "DP-1", 0}, {true, 0x10ac, 1, 7, "DP-2", 1}};
    CHECK(!sameUUID(sameSerial, 2, 0, sameSerial, 2, 1));

    // a monitor with a serial number of its own keeps its UUID on another output
    const CGDisplayIdentity here[] = {{true, 0x10ac, 1, 1234, "DP-1", 0}};
    const CGDisplayIdentity there[] = {{true, 0x10ac, 1, 5678, "DP-1", 0}, {true, 0x10ac, 1, 1234, "HDMI-1", 1}};
    CHECK(sameUUID(here, 1, 0, there, 2, 1));
    CHECK(!sameUUID(here, 1, 0, there, 2, 0));

    // without EDID the output name tells the displays apart, and without a name the unit number
    const CGDisplayIdentity named[] = {{false, 0, 0, 0, "HEADLESS-1", 0}, {false, 0, 0, 0, "HEADLESS-2", 1}};
    const CGDisplayIdentity moved[] = {{false, 0, 0, 0, "HEADLESS-2", 0}};
    CHECK(!sameUUID(named, 2, 0, named, 2, 1));
    CHECK(sameUUID(named, 2, 1, moved, 1, 0));
    const CGDisplayIdentity unnamed[] = {{false, 0, 0, 0, NULL, 0}, {false, 0, 0, 0, NULL, 1}};
    CHECK(!sameUUID(unnamed, 2, 0, unnamed, 2, 1));

    uint8_t bytes[16];
    CGDisplayIdentityUUIDBytes(here, 1, 0, bytes);
    CHECK((bytes[6] >> 4) == 5 && (bytes[8] >> 6) == 2);
}

int main(int argc, char **argv)
{
    static char list[2048];
    listUUIDs(list, sizeof list);
    if (argc > 1 && strcmp(argv[1], "print") == 0) {
        fputs(list, stdout);
        return 0;
    }

    CGDirectDisplayID ids[16];
    uint32_t count = 0;
    CHECK(CGGetOnlineDisplayList(16, ids, &count) == kCGErrorSuccess);
    CHECK(count > 0);
    printf("%u display(s)\n", (unsigned) count);

    CFUUIDRef uuids[16];
    for (uint32_t i = 0; i < count; i++) {
        uuids[i] = CGDisplayCreateUUIDFromDisplayID(ids[i]);
        CHECK(uuids[i] != NULL);
        if (uuids[i] == NULL)
            continue;
        CFUUIDRef again = CGDisplayCreateUUIDFromDisplayID(ids[i]);
        CHECK(again != NULL && CFEqual(again, uuids[i]));
        CHECK(CGDisplayGetDisplayIDFromUUID(uuids[i]) == ids[i]);
        for (uint32_t j = 0; j < i; j++)
            CHECK(uuids[j] == NULL || !CFEqual(uuids[i], uuids[j]));
        if (again != NULL)
            CFRelease(again);
    }

    CFUUIDRef mainUUID = CGDisplayCreateUUIDFromDisplayID(CGMainDisplayID());
    CFUUIDRef zeroUUID = CGDisplayCreateUUIDFromDisplayID(kCGNullDirectDisplay);
    CHECK(mainUUID != NULL && zeroUUID != NULL && CFEqual(mainUUID, zeroUUID));

    CHECK(CGDisplayCreateUUIDFromDisplayID(0xdeadbeef) == NULL);
    CHECK(CGDisplayCreateUUIDFromDisplayID(0xffffffff) == NULL);
    CFUUIDRef other = CFUUIDCreate(NULL);
    CHECK(CGDisplayGetDisplayIDFromUUID(other) == kCGNullDirectDisplay);
    CHECK(CGDisplayGetDisplayIDFromUUID(NULL) == kCGNullDirectDisplay);

    CHECK(checkOtherProcess(argv[0], list));
    checkIdentities();

    if (failures == 0)
        printf("PASS\n");
    return failures != 0;
}
