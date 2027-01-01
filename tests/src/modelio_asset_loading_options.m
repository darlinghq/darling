// CFLAGS: -framework Foundation -framework ModelIO -fno-objc-arc
// Copyright (C) 2026 Darling Developers
//
// The loading option key that asks ModelIO to keep the topology of a file.
#import <Foundation/Foundation.h>
#import <ModelIO/ModelIO.h>
#include <stdio.h>

int main(void)
{
    // The string is the one the system library holds (macOS 15.8.4, black-box observation through dlsym).
    if (MDLAssetLoadingOptionPreserveTopology == nil ||
        ![MDLAssetLoadingOptionPreserveTopology isEqualToString:@"kMDLAssetPreserveTopology"])
    {
        printf("FAIL: MDLAssetLoadingOptionPreserveTopology\n");
        return 1;
    }
    printf("PASS\n");
    return 0;
}
