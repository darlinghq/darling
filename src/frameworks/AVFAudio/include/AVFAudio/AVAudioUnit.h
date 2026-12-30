/*
 This file is part of Darling.

 Copyright (C) 2025-2026 Darling Developers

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

#ifndef AVFAUDIO_AVAUDIOUNIT_H
#define AVFAUDIO_AVAUDIOUNIT_H

#import <AudioToolbox/AudioToolbox.h>
#import <AVFAudio/AVAudioNode.h>

@class AUAudioUnit;

@interface AVAudioUnit : AVAudioNode
{
@private
    AUAudioUnit *_auAudioUnit;
    AudioComponentDescription _desc;
    AudioUnit _audioUnit;
    NSString *_name;
    NSString *_manufacturerName;
    NSUInteger _version;
}

+ (void)instantiateWithComponentDescription:(AudioComponentDescription)audioComponentDescription
                                    options:(AudioComponentInstantiationOptions)options
                          completionHandler:(void (^)(__kindof AVAudioUnit * _Nullable audioUnit, NSError * _Nullable error))completionHandler;

@property (nonatomic, readonly) AudioComponentDescription audioComponentDescription;
@property (nonatomic, readonly) AudioUnit audioUnit;
@property (nonatomic, readonly) AUAudioUnit *AUAudioUnit;
@property (nonatomic, readonly) NSString *name;
@property (nonatomic, readonly) NSString *manufacturerName;
@property (nonatomic, readonly) NSUInteger version;

- (BOOL)loadAudioUnitPresetAtURL:(NSURL *)url error:(NSError **)outError;

@end

#endif
