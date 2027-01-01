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

#import <AVFAudio/AVAudioSession.h>
#import <CoreAudio/CoreAudio.h>
#import "AVAudioSessionInternal.h"

// The route is made from the default input and output devices of the system (Core Audio). A device's transport
// gives the port type. Data sources and channel descriptions are not reported.

@interface AVAudioSessionPortDescription ()
- (instancetype)initWithDevice:(AudioObjectID)device input:(BOOL)input;
@end

static NSString *deviceString(AudioObjectID device, AudioObjectPropertySelector selector)
{
    AudioObjectPropertyAddress address = { selector, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
    CFStringRef value = NULL;
    UInt32 size = sizeof(value);
    if (AudioObjectGetPropertyData(device, &address, 0, NULL, &size, &value) != noErr || value == NULL)
        return nil;
    return [(NSString *)value autorelease];
}

static NSString *portTypeForDevice(AudioObjectID device, BOOL input)
{
    AudioObjectPropertyAddress address = { kAudioDevicePropertyTransportType, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
    UInt32 transport = kAudioDeviceTransportTypeUnknown;
    UInt32 size = sizeof(transport);
    AudioObjectGetPropertyData(device, &address, 0, NULL, &size, &transport);

    switch (transport) {
    case kAudioDeviceTransportTypeUSB:
        return AVAudioSessionPortUSBAudio;
    case kAudioDeviceTransportTypePCI:
        return AVAudioSessionPortPCI;
    case kAudioDeviceTransportTypeFireWire:
        return AVAudioSessionPortFireWire;
    case kAudioDeviceTransportTypeVirtual:
    case kAudioDeviceTransportTypeAggregate:
        return AVAudioSessionPortVirtual;
    case kAudioDeviceTransportTypeBluetooth:
        return input ? AVAudioSessionPortBluetoothHFP : AVAudioSessionPortBluetoothA2DP;
    case kAudioDeviceTransportTypeBluetoothLE:
        return AVAudioSessionPortBluetoothLE;
    case kAudioDeviceTransportTypeHDMI:
        return AVAudioSessionPortHDMI;
    case kAudioDeviceTransportTypeDisplayPort:
        return AVAudioSessionPortDisplayPort;
    case kAudioDeviceTransportTypeAirPlay:
        return AVAudioSessionPortAirPlay;
    case kAudioDeviceTransportTypeAVB:
        return AVAudioSessionPortAVB;
    case kAudioDeviceTransportTypeThunderbolt:
        return AVAudioSessionPortThunderbolt;
    default:
        return input ? AVAudioSessionPortBuiltInMic : AVAudioSessionPortBuiltInSpeaker;
    }
}

AudioObjectID DarlingAudioSessionDefaultDevice(BOOL input)
{
    AudioObjectPropertyAddress address = {
        input ? kAudioHardwarePropertyDefaultInputDevice : kAudioHardwarePropertyDefaultOutputDevice,
        kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain
    };
    AudioObjectID device = kAudioObjectUnknown;
    UInt32 size = sizeof(device);
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, NULL, &size, &device) != noErr)
        return kAudioObjectUnknown;
    return device;
}

static NSArray *portsForDefaultDevice(BOOL input)
{
    AudioObjectID device = DarlingAudioSessionDefaultDevice(input);
    if (device == kAudioObjectUnknown)
        return @[];
    AVAudioSessionPortDescription *port = [[AVAudioSessionPortDescription alloc] initWithDevice: device input: input];
    return @[ [port autorelease] ];
}

@implementation AVAudioSessionPortDescription

- (instancetype)initWithDevice:(AudioObjectID)device input:(BOOL)input
{
    if (!(self = [super init]))
        return nil;
    _portType = [portTypeForDevice(device, input) copy];
    _portName = [(deviceString(device, kAudioObjectPropertyName) ?: @"") copy];
    _UID = [(deviceString(device, kAudioDevicePropertyDeviceUID) ?: [NSString stringWithFormat: @"%u", (unsigned int)device]) copy];
    return self;
}

- (void)dealloc
{
    [_portType release];
    [_portName release];
    [_UID release];
    [super dealloc];
}

- (NSString *)portType { return _portType; }
- (NSString *)portName { return _portName; }
- (NSString *)UID { return _UID; }
- (BOOL)hasHardwareVoiceCallProcessing { return NO; }
- (BOOL)isSpatialAudioEnabled { return NO; }
- (NSArray *)channels { return nil; }

// Core Audio does not expose a Bluetooth microphone extension for the port.
- (AVAudioSessionPortExtensionBluetoothMicrophone *)bluetoothMicrophoneExtension { return nil; }
// GUESS: a port has no data sources, so this list and the ones of the session are empty.
- (NSArray *)dataSources { return nil; }
- (AVAudioSessionDataSourceDescription *)selectedDataSource { return nil; }
- (AVAudioSessionDataSourceDescription *)preferredDataSource { return nil; }

// A port without data sources accepts only none.
- (BOOL)setPreferredDataSource:(AVAudioSessionDataSourceDescription *)dataSource error:(NSError **)outError
{
    if (dataSource == nil)
        return YES;
    if (outError)
        *outError = [NSError errorWithDomain: NSOSStatusErrorDomain code: kAudioHardwareIllegalOperationError userInfo: nil];
    return NO;
}

- (BOOL)isEqual:(id)other
{
    return [other isKindOfClass: [AVAudioSessionPortDescription class]]
        && [_UID isEqualToString: [(AVAudioSessionPortDescription *)other UID]];
}

- (NSUInteger)hash
{
    return [_UID hash];
}

@end

// GUESS: there are no data sources, so nothing hands out an instance; the values of an application's own are empty.
@implementation AVAudioSessionDataSourceDescription

- (NSNumber *)dataSourceID { return @(0); }
- (NSString *)dataSourceName { return @""; }
- (NSString *)location { return nil; }
- (NSString *)orientation { return nil; }
- (NSArray<NSString *> *)supportedPolarPatterns { return nil; }
- (NSString *)selectedPolarPattern { return nil; }
- (NSString *)preferredPolarPattern { return nil; }

- (BOOL)setPreferredPolarPattern:(NSString *)pattern error:(NSError **)outError
{
    (void)pattern;
    if (outError) *outError = nil;
    return YES;
}

@end

@implementation AVAudioSessionRouteDescription

- (instancetype)init
{
    if (!(self = [super init]))
        return nil;
    _inputs = [portsForDefaultDevice(YES) retain];
    _outputs = [portsForDefaultDevice(NO) retain];
    return self;
}

- (void)dealloc
{
    [_inputs release];
    [_outputs release];
    [super dealloc];
}

- (NSArray *)inputs { return _inputs; }
- (NSArray *)outputs { return _outputs; }

@end

static AVAudioSessionPortDescription *g_preferredInput;

@implementation AVAudioSession (AVAudioSessionRoute)

- (AVAudioSessionRouteDescription *)currentRoute
{
    return [[[AVAudioSessionRouteDescription alloc] init] autorelease];
}

- (NSArray *)availableInputs
{
    return portsForDefaultDevice(YES);
}

- (BOOL)isInputAvailable
{
    return DarlingAudioSessionDefaultDevice(YES) != kAudioObjectUnknown;
}

- (AVAudioSessionPortDescription *)preferredInput
{
    @synchronized ([AVAudioSession class]) {
        return [[g_preferredInput retain] autorelease];
    }
}

// The documentation requires the port to be one of the available inputs, or nil to clear the preference.
- (BOOL)setPreferredInput:(AVAudioSessionPortDescription *)inPort error:(NSError **)outError
{
    if (inPort != nil && ![[self availableInputs] containsObject: inPort]) {
        if (outError)
            *outError = [NSError errorWithDomain: NSOSStatusErrorDomain code: kAudioHardwareIllegalOperationError userInfo: nil];
        return NO;
    }
    @synchronized ([AVAudioSession class]) {
        [g_preferredInput release];
        g_preferredInput = [inPort retain];
    }
    return YES;
}

@end
