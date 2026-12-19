// Copyright (C) 2026 Lubos Dolezel
//
// An NSUserDefaults that is released without having been initialised (or whose initialiser returned another object
// after releasing it) must deallocate cleanly: an allocated-but-uninitialised Foundation object may always be
// released. A suite-name instance is released as well, as a regression check of the normal path.
#import <Foundation/Foundation.h>
#include <stdio.h>

int main(void)
{
    @autoreleasepool {
        NSUserDefaults *uninitialised = [NSUserDefaults alloc];
        [uninitialised release];
        printf("released an uninitialised NSUserDefaults\n");
        fflush(stdout);

        NSUserDefaults *suite = [[NSUserDefaults alloc] initWithSuiteName:@"org.darlinghq.test.release"];
        if (!suite) {
            fprintf(stderr, "FAIL: initWithSuiteName: returned nil\n");
            return 1;
        }
        [suite release];
    }
    printf("PASS: nsuserdefaults-release-uninitialised\n");
    return 0;
}
