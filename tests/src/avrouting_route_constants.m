// The AVOutputContext and AVOutputDevice constants that TV and Music import:
// AVRouting exports a string for each and AVFoundation re-exports the same one.
// Their texts are not checked, because ours are guesses.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

static const char *const names[] = {
    "AVOutputContextDestinationChangeCancellationReasonAuthorizationSkipped",
    "AVOutputContextDestinationChangeInitiatedNotification",
    "AVOutputContextOutputDevicesDidChangeNotification",
    "AVOutputContextProvidesControlForAllVolumeFeaturesDidChangeNotification",
    "AVOutputDeviceBatteryLevelCaseKey",
    "AVOutputDeviceBatteryLevelLeftKey",
    "AVOutputDeviceBatteryLevelRightKey",
    "AVOutputDeviceDiscoverySessionAvailableOutputDevicesDidChangeNotification",
    "AVOutputDeviceVolumeDidChangeNotification",
};

int main(void) {
    @autoreleasepool {
        void *routing = dlopen("/System/Library/Frameworks/AVRouting.framework/Versions/A/AVRouting", RTLD_NOW);
        void *foundation = dlopen("/System/Library/Frameworks/AVFoundation.framework/Versions/A/AVFoundation", RTLD_NOW);
        if (!routing || !foundation) {
            fprintf(stderr, "FAIL: dlopen\n");
            return 1;
        }

        int failed = 0;
        NSMutableSet *values = [NSMutableSet set];
        const unsigned count = sizeof(names) / sizeof(names[0]);
        for (unsigned i = 0; i < count; i++) {
            NSString *const *constant = dlsym(routing, names[i]);
            if (!constant || dlsym(foundation, names[i]) != constant ||
                ![*constant isKindOfClass:[NSString class]] || [*constant length] == 0) {
                fprintf(stderr, "FAIL: %s\n", names[i]);
                failed++;
                continue;
            }
            [values addObject:*constant];
        }
        if (!failed && [values count] != count) {
            fprintf(stderr, "FAIL: two constants have the same text\n");
            failed++;
        }
        if (!failed) {
            printf("PASS all\n");
        }
        return failed ? 1 : 0;
    }
}
