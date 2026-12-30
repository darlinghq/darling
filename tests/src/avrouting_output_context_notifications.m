#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

static int passed = 0;
static int failed = 0;

static void expect(int cond, const char *msg) {
    if (cond) {
        passed++;
        printf("PASS %s\n", msg);
    } else {
        failed++;
        fprintf(stderr, "FAIL: %s\n", msg);
    }
}

int main(void) {
    @autoreleasepool {
        void *routing = dlopen("/System/Library/Frameworks/AVRouting.framework/Versions/A/AVRouting", RTLD_NOW);
        void *foundation = dlopen("/System/Library/Frameworks/AVFoundation.framework/Versions/A/AVFoundation", RTLD_NOW);
        expect(routing != NULL, "dlopen AVRouting");
        expect(foundation != NULL, "dlopen AVFoundation");

        static const char *const symNames[3] = {
            "AVOutputContextCanSetVolumeDidChangeNotification",
            "AVOutputContextOutputDeviceDidChangeNotification",
            "AVOutputContextVolumeDidChangeNotification",
        };
        NSString *values[3] = { nil, nil, nil };

        if (routing && foundation) {
            for (int i = 0; i < 3; i++) {
                void *fromRouting = dlsym(routing, symNames[i]);
                void *fromFoundation = dlsym(foundation, symNames[i]);
                char buf[160];

                snprintf(buf, sizeof(buf), "dlsym(AVRouting, %s) != NULL", symNames[i]);
                expect(fromRouting != NULL, buf);

                snprintf(buf, sizeof(buf), "AVFoundation re-exports identical %s", symNames[i]);
                expect(fromFoundation != NULL && fromFoundation == fromRouting, buf);

                if (fromRouting) {
                    NSString *val = *(NSString * const *)fromRouting;
                    int isStr = (val != nil && [val isKindOfClass:[NSString class]] && [val length] > 0);
                    snprintf(buf, sizeof(buf), "%s is non-empty NSString", symNames[i]);
                    expect(isStr, buf);
                    if (isStr) {
                        values[i] = val;
                    }
                }
            }
        }

        expect(values[0] && values[1] && values[2] &&
               ![values[0] isEqualToString:values[1]] &&
               ![values[0] isEqualToString:values[2]] &&
               ![values[1] isEqualToString:values[2]],
               "all 3 notification names are distinct");

        // Verify NSNotificationCenter delivery and isolation across all 3 names
        if (values[0] && values[1] && values[2]) {
            NSNotificationCenter *nc = [NSNotificationCenter defaultCenter];
            typedef struct { int v[3]; } Counts;
            __block Counts counts = {{ 0, 0, 0 }};
            id tokens[3];
            for (int i = 0; i < 3; i++) {
                int idx = i;
                tokens[i] = [nc addObserverForName:values[i]
                                            object:nil
                                             queue:nil
                                        usingBlock:^(__unused NSNotification *note) {
                    counts.v[idx]++;
                }];
            }

            [nc postNotificationName:values[0] object:nil];
            expect(counts.v[0] == 1 && counts.v[1] == 0 && counts.v[2] == 0,
                   "posting CanSetVolumeDidChange triggers only its observer");

            [nc postNotificationName:values[1] object:nil];
            expect(counts.v[0] == 1 && counts.v[1] == 1 && counts.v[2] == 0,
                   "posting OutputDeviceDidChange triggers only its observer");

            [nc postNotificationName:values[2] object:nil];
            expect(counts.v[0] == 1 && counts.v[1] == 1 && counts.v[2] == 1,
                   "posting VolumeDidChange triggers only its observer");

            for (int i = 0; i < 3; i++) {
                [nc removeObserver:tokens[i]];
            }
        }

        if (foundation) {
            dlclose(foundation);
        }
        if (routing) {
            dlclose(routing);
        }

        printf("avrouting_output_context_notifications: %d passed, %d failed\n", passed, failed);
        if (failed == 0) {
            printf("PASS all\n");
        }
        return failed == 0 ? 0 : 1;
    }
}
