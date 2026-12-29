// CFLAGS: -framework Foundation -framework AVFoundation
// Values observed via clean-room black-box probe (in6-probe7-20261226) on macOS 26.
#import <AVFoundation/AVFoundation.h>
#import <AVFoundation/AVFoundationPriv.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int check_str(const char *name, NSString *actual, NSString *expected)
{
    if (![actual isKindOfClass:[NSString class]] || ![actual isEqualToString:expected]) {
        fprintf(stderr, "FAIL: %s expected \"%s\", got \"%s\"\n",
                name, [expected UTF8String],
                [actual isKindOfClass:[NSString class]] ? [actual UTF8String] : "<non-string>");
        return 1;
    }
    return 0;
}

int main(void)
{
    @autoreleasepool {
        int fails = 0;
        fails += check_str("AVApplicationAuthorizationChallengeProviderFairPlay",
                           AVApplicationAuthorizationChallengeProviderFairPlay,
                           @"8AA5E026-6533-437C-9751-B1E738A9929E");
        fails += check_str("AVAssetChapterListTrackReferencesKey",
                           AVAssetChapterListTrackReferencesKey,
                           @"chap");
        fails += check_str("AVAssetExportPresetAVCHD",
                           AVAssetExportPresetAVCHD,
                           @"AVAssetExportPresetAVCHD");
        fails += check_str("AVPlayerMultichannelAudioStrategyMatchMultichannelTrackPreferenceToAudioDevice",
                           AVPlayerMultichannelAudioStrategyMatchMultichannelTrackPreferenceToAudioDevice,
                           @"MatchMultichannelTrackPreferenceToAudioDevice");
        fails += check_str("AVPlayerMultichannelAudioStrategyPreferExclusivePassthrough",
                           AVPlayerMultichannelAudioStrategyPreferExclusivePassthrough,
                           @"PreferExclusivePassthrough");
        fails += check_str("AVURLAssetShouldPrepareToOptimizeForExclusivePlaybackKey",
                           AVURLAssetShouldPrepareToOptimizeForExclusivePlaybackKey,
                           @"AVURLAssetShouldPrepareToOptimizeForExclusivePlaybackKey");
        fails += check_str("AVVideoTransferFunction_ITU_R_2020",
                           AVVideoTransferFunction_ITU_R_2020,
                           @"ITU_R_2020");
        if (fails)
            return 1;
        printf("PASS: avfoundation-quicktime-constants\n");
        return 0;
    }
}
