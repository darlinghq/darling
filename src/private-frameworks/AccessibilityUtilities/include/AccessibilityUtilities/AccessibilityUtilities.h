// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#ifndef ACCESSIBILITYUTILITIES_H
#define ACCESSIBILITYUTILITIES_H

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef enum AXSVoiceOverBrailleUILiveCaptionsSource : NSInteger {
    AXSVoiceOverBrailleUILiveCaptionsSourceMicrophone = 0,
    AXSVoiceOverBrailleUILiveCaptionsSourceSystemAudio = 1,
} AXSVoiceOverBrailleUILiveCaptionsSource;

typedef enum AXSVoiceOverBrailleUIBrailleNotesSortType : NSInteger {
    AXSVoiceOverBrailleUIBrailleNotesSortTypeDateModified = 0,
    AXSVoiceOverBrailleUIBrailleNotesSortTypeDateCreated = 1,
    AXSVoiceOverBrailleUIBrailleNotesSortTypeTitle = 2,
} AXSVoiceOverBrailleUIBrailleNotesSortType;

typedef enum AXSVoiceOverBrailleUIBrailleNotesSortDirection : NSInteger {
    AXSVoiceOverBrailleUIBrailleNotesSortDirectionDescending = 0,
    AXSVoiceOverBrailleUIBrailleNotesSortDirectionAscending = 1,
} AXSVoiceOverBrailleUIBrailleNotesSortDirection;

__attribute__((visibility("default")))
@interface AXSettings : NSObject
+ (AXSettings *)sharedInstance;
@end

FOUNDATION_EXPORT NSString *AXDurationStringForDurationWithSeconds(NSTimeInterval duration);

NS_ASSUME_NONNULL_END

#endif /* ACCESSIBILITYUTILITIES_H */
