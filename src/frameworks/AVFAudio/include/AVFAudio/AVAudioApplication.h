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

#import <Foundation/Foundation.h>

typedef NS_ENUM(NSInteger, AVAudioApplicationRecordPermission) {
    AVAudioApplicationRecordPermissionUndetermined = 'undt',
    AVAudioApplicationRecordPermissionDenied = 'deny',
    AVAudioApplicationRecordPermissionGranted = 'grnt',
};

FOUNDATION_EXPORT NSNotificationName const AVAudioApplicationInputMuteStateChangeNotification;
FOUNDATION_EXPORT NSString * const AVAudioApplicationMuteStateKey;

@interface AVAudioApplication : NSObject {
    BOOL _inputMuted;
}

@property (class, readonly) AVAudioApplication *sharedInstance;
@property (readonly) AVAudioApplicationRecordPermission recordPermission;
@property (readonly, getter=isInputMuted) BOOL inputMuted;

- (BOOL)setInputMuted:(BOOL)muted error:(NSError **)outError;
+ (void)requestRecordPermissionWithCompletionHandler:(void (^)(BOOL granted))response;

@end
