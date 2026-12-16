/* Copyright (C) 2026 Lubos Dolezel */
#include <DiskArbitration/DiskArbitration.h>
#include <dlfcn.h>
#include <stdio.h>
#include <unistd.h>

struct counters {
    int appeared;
    int primary;
    int late;
    int removed;
    int appearedAtFirstIdle;
};

static void diskAppeared(DADiskRef disk, void *context)
{
    (void)disk;
    ((struct counters *)context)->appeared++;
}

static void primaryIdle(void *context)
{
    struct counters *counts = context;
    counts->primary++;
    if (counts->primary == 1) counts->appearedAtFirstIdle = counts->appeared;
}

static void lateIdle(void *context) { ((struct counters *)context)->late++; }
static void removedIdle(void *context) { ((struct counters *)context)->removed++; }

int main(void)
{
    alarm(12);
    setvbuf(stdout, NULL, _IONBF, 0);
    DASessionRef session = DASessionCreate(NULL);
    void (*idle)(DASessionRef, void (*)(void *), void *) = dlsym(RTLD_DEFAULT, "DARegisterIdleCallback");
    if (!session || !idle) return 2;
    struct counters counts = {0};
    DARegisterDiskAppearedCallback(session, NULL, diskAppeared, &counts);
    idle(session, primaryIdle, &counts);
    idle(session, removedIdle, &counts);
    DAUnregisterCallback(session, (void *)removedIdle, &counts);
    DASessionScheduleWithRunLoop(session, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 2.0, false);
    printf("initial idle=%d after appeared=%d appeared total=%d removed=%d\n",
        counts.primary, counts.appearedAtFirstIdle, counts.appeared, counts.removed);
    if (counts.primary == 0 || counts.appeared == 0 || counts.removed != 0 ||
            counts.appearedAtFirstIdle != counts.appeared) return 3;
    int primaryAfterInitial = counts.primary;
    idle(session, lateIdle, &counts);
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1.0, false);
    printf("late idle=%d primary after late registration=%d\n", counts.late, counts.primary);
    if (counts.late != 1 || counts.primary != primaryAfterInitial) return 4;
    int appearedBeforeReplay = counts.appeared;
    DARegisterDiskAppearedCallback(session, NULL, diskAppeared, &counts);
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1.0, false);
    printf("after appeared registration appeared=%d primary=%d late=%d\n", counts.appeared, counts.primary, counts.late);
    if (counts.appeared <= appearedBeforeReplay || counts.primary != primaryAfterInitial + 1 ||
            counts.late != 2 || counts.removed != 0) return 5;
    puts("Disk Arbitration idle delivery checks passed");
    DASessionUnscheduleFromRunLoop(session, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
    CFRelease(session);
}
