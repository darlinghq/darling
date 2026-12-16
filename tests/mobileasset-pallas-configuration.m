/* Copyright (C) 2026 Lubos Dolezel */

#import <CoreFoundation/CoreFoundation.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    @autoreleasepool {
        if (argc != 3)
            return 2;
        const char *phase = argv[1];
        NSString *assetType = @(argv[2]);
        NSString *otherType = [assetType stringByAppendingString:@".other"];
        void *library = dlopen("/System/Library/PrivateFrameworks/MobileAsset.framework/MobileAsset", RTLD_NOW);
        if (!library)
            return 3;
        void (*getEnabled)(NSString *, BOOL *) = dlsym(library, "MAGetPallasEnabled");
        void (*setEnabled)(NSString *, BOOL) = dlsym(library, "MASetPallasEnabled");
        NSString *(*getAudience)(NSString *) = dlsym(library, "MAGetPallasAudience");
        void (*setAudience)(NSString *, NSString *) = dlsym(library, "MASetPallasAudienceForType");
        NSString *(*getURL)(NSString *) = dlsym(library, "MAGetPallasUrlForType");
        void (*setURL)(id, NSString *) = dlsym(library, "MASetPallasUrlForType");
        if (!getEnabled || !setEnabled || !getAudience || !setAudience || !getURL || !setURL)
            return 4;

        BOOL enabled = YES;
        BOOL otherEnabled = YES;
        getEnabled(assetType, &enabled);
        getEnabled(otherType, &otherEnabled);
        if (otherEnabled || getAudience(otherType) || getURL(otherType))
            return 5;

        if (strcmp(phase, "set") == 0) {
            if (enabled || getAudience(assetType) || getURL(assetType))
                return 6;
            setEnabled(assetType, YES);
            setAudience(@"darling-audience", assetType);
            setURL([NSURL URLWithString:@"https://example.invalid/catalog"], assetType);
        } else if (strcmp(phase, "verify") == 0) {
            if (!enabled || ![getAudience(assetType) isEqualToString:@"darling-audience"] ||
                ![getURL(assetType) isEqualToString:@"https://example.invalid/catalog"])
                return 7;
            setEnabled(assetType, NO);
            setAudience(nil, assetType);
            setURL(nil, assetType);
        } else if (strcmp(phase, "reset") == 0) {
            if (enabled || getAudience(assetType) || getURL(assetType))
                return 8;
            NSString *key = [@"EnableLiveAssetServerV2-" stringByAppendingString:assetType];
            CFPreferencesSetAppValue((CFStringRef)key, NULL, CFSTR("com.apple.MobileAsset"));
            CFPreferencesAppSynchronize(CFSTR("com.apple.MobileAsset"));
        } else {
            return 2;
        }
        printf("PASS MobileAsset Pallas %s\n", phase);
        return 0;
    }
}
