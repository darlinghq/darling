// CFLAGS: -framework Foundation -F/System/Library/PrivateFrameworks -framework MobileAsset
// Value observed via clean-room black-box probe (in6-probe7-20261226, p-contactsui-cs) on macOS 26.
#import <Foundation/Foundation.h>
#import <MobileAsset/MobileAsset.h>
#include <stdio.h>

int main(void)
{
    @autoreleasepool {
        if (![ASAttributeContentVersion isKindOfClass:[NSString class]] ||
            ![ASAttributeContentVersion isEqualToString:@"_ContentVersion"]) {
            const char *got = [ASAttributeContentVersion isKindOfClass:[NSString class]]
                ? ([ASAttributeContentVersion UTF8String] ?: "(nil)")
                : "<non-string>";
            fprintf(stderr, "FAIL: ASAttributeContentVersion expected \"_ContentVersion\", got \"%s\"\n", got);
            return 1;
        }
        printf("PASS: mobileasset-constants\n");
        return 0;
    }
}
