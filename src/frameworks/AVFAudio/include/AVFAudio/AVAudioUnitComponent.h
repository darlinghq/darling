/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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
#import <AudioToolbox/AudioToolbox.h>

NS_ASSUME_NONNULL_BEGIN

extern NSString *const AVAudioUnitTypeOutput;
extern NSString *const AVAudioUnitTypeMusicDevice;
extern NSString *const AVAudioUnitTypeMusicEffect;
extern NSString *const AVAudioUnitTypeFormatConverter;
extern NSString *const AVAudioUnitTypeEffect;
extern NSString *const AVAudioUnitTypeMixer;
extern NSString *const AVAudioUnitTypePanner;
extern NSString *const AVAudioUnitTypeGenerator;
extern NSString *const AVAudioUnitTypeOfflineEffect;
extern NSString *const AVAudioUnitTypeMIDIProcessor;

extern NSString *const AVAudioUnitManufacturerNameApple;

@interface AVAudioUnitComponent : NSObject

@property (nonatomic, readonly) NSString *name;
@property (nonatomic, readonly) NSString *typeName;
@property (nonatomic, readonly) NSString *localizedTypeName;
@property (nonatomic, readonly) NSString *manufacturerName;
@property (nonatomic, readonly) NSUInteger version;
@property (nonatomic, readonly) NSString *versionString;
@property (nonatomic, readonly) AudioComponent audioComponent;
@property (nonatomic, readonly) AudioComponentDescription audioComponentDescription;
@property (nonatomic, readonly) BOOL hasCustomView;
@property (nonatomic, readonly) BOOL hasMIDIInput;
@property (nonatomic, readonly) BOOL hasMIDIOutput;
@property (nonatomic, readonly) BOOL passesAUVal;
@property (nonatomic, readonly, getter=isSandboxSafe) BOOL sandboxSafe;
@property (nonatomic, readonly) NSArray<NSString *> *allTagNames;
@property (nonatomic, copy) NSArray<NSString *> *userTagNames;
@property (nonatomic, readonly, nullable) NSURL *componentURL;
@property (nonatomic, readonly, nullable) NSURL *iconURL;
@property (nonatomic, readonly) NSDictionary<NSString *, id> *configurationDictionary;

- (BOOL)supportsNumberInputChannels:(NSInteger)numInputChannels outputChannels:(NSInteger)numOutputChannels;

@end

NS_ASSUME_NONNULL_END
