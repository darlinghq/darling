/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <AVFAudio/AVAudioApplication.h>

NSNotificationName const AVAudioApplicationInputMuteStateChangeNotification = @"AVAudioApplicationInputMuteStateChangeNotification";
NSString * const AVAudioApplicationMuteStateKey = @"AVAudioApplicationMuteStateKey";

@implementation AVAudioApplication

+ (AVAudioApplication *)sharedInstance
{
    static AVAudioApplication *instance;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ instance = [AVAudioApplication new]; });
    return instance;
}

// Darling asks no permission for audio input: the host decides what a program can record.
- (AVAudioApplicationRecordPermission)recordPermission
{
    return AVAudioApplicationRecordPermissionGranted;
}

+ (void)requestRecordPermissionWithCompletionHandler:(void (^)(BOOL))response
{
    void (^handler)(BOOL) = [[response copy] autorelease];
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        handler(YES);
    });
}

- (BOOL)isInputMuted
{
    return _inputMuted;
}

- (BOOL)setInputMuted:(BOOL)muted error:(NSError **)outError
{
    BOOL changed;
    @synchronized (self) {
        changed = muted != _inputMuted;
        _inputMuted = muted;
    }
    if (changed) {
        [[NSNotificationCenter defaultCenter] postNotificationName:AVAudioApplicationInputMuteStateChangeNotification
                                                            object:self
                                                          userInfo:@{AVAudioApplicationMuteStateKey: @(muted)}];
    }
    return YES;
}

@end
