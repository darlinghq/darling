// The Mac Catalyst WebKit has WKBrowsingContextController, which applications link,
// and accepts its two class methods.
#import <Foundation/Foundation.h>
#import <WebKit/WKBrowsingContextController.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

int main(void)
{
    @autoreleasepool {
        const char *image = class_getImageName([WKBrowsingContextController class]);
        if (image == NULL || strstr(image, "/System/iOSSupport/") == NULL) {
            printf("FAIL: the class is not in the Catalyst framework\n");
            return 1;
        }
        // an exception from either call ends the test
        [WKBrowsingContextController registerSchemeForCustomProtocol:@"test-protocol"];
        [WKBrowsingContextController unregisterSchemeForCustomProtocol:@"test-protocol"];
        printf("PASS: the class is found and accepts both calls\n");
    }
    return 0;
}
