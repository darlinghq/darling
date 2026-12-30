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

#import <AVFAudio/AVAudioUnitMIDIInstrument.h>
#import <AudioToolbox/AUAudioUnit.h>

#import "AVAudioUnitInternal.h"

@implementation AVAudioUnitMIDIInstrument

- (instancetype)initWithAudioComponentDescription:(AudioComponentDescription)description
{
    return [super _initWithDescription:description];
}

- (void)_sendMIDIBytes:(const uint8_t *)bytes length:(NSInteger)length
{
#ifdef __OBJC2__ // AUAudioUnit is not in the 32-bit runtime
    AUScheduleMIDIEventBlock blk = [self.AUAudioUnit scheduleMIDIEventBlock];
    if (blk) {
        blk(AUEventSampleTimeImmediate, 0, length, bytes);
    }
#endif
}

- (void)startNote:(uint8_t)note withVelocity:(uint8_t)velocity onChannel:(uint8_t)channel
{
    uint8_t msg[3] = { (uint8_t)(0x90 | (channel & 0x0F)), (uint8_t)(note & 0x7F), (uint8_t)(velocity & 0x7F) };
    [self _sendMIDIBytes:msg length:3];
}

- (void)stopNote:(uint8_t)note onChannel:(uint8_t)channel
{
    uint8_t msg[3] = { (uint8_t)(0x80 | (channel & 0x0F)), (uint8_t)(note & 0x7F), 0 };
    [self _sendMIDIBytes:msg length:3];
}

- (void)sendController:(uint8_t)controller withValue:(uint8_t)value onChannel:(uint8_t)channel
{
    uint8_t msg[3] = { (uint8_t)(0xB0 | (channel & 0x0F)), (uint8_t)(controller & 0x7F), (uint8_t)(value & 0x7F) };
    [self _sendMIDIBytes:msg length:3];
}

- (void)sendPitchBend:(uint16_t)pitchbend onChannel:(uint8_t)channel
{
    uint8_t msg[3] = { (uint8_t)(0xE0 | (channel & 0x0F)), (uint8_t)(pitchbend & 0x7F), (uint8_t)((pitchbend >> 7) & 0x7F) };
    [self _sendMIDIBytes:msg length:3];
}

- (void)sendPressure:(uint8_t)pressure onChannel:(uint8_t)channel
{
    uint8_t msg[2] = { (uint8_t)(0xD0 | (channel & 0x0F)), (uint8_t)(pressure & 0x7F) };
    [self _sendMIDIBytes:msg length:2];
}

- (void)sendPressureForKey:(uint8_t)key withValue:(uint8_t)value onChannel:(uint8_t)channel
{
    uint8_t msg[3] = { (uint8_t)(0xA0 | (channel & 0x0F)), (uint8_t)(key & 0x7F), (uint8_t)(value & 0x7F) };
    [self _sendMIDIBytes:msg length:3];
}

- (void)sendProgramChange:(uint8_t)program onChannel:(uint8_t)channel
{
    uint8_t msg[2] = { (uint8_t)(0xC0 | (channel & 0x0F)), (uint8_t)(program & 0x7F) };
    [self _sendMIDIBytes:msg length:2];
}

- (void)sendProgramChange:(uint8_t)program bankMSB:(uint8_t)bankMSB bankLSB:(uint8_t)bankLSB onChannel:(uint8_t)channel
{
    [self sendController:0 withValue:bankMSB onChannel:channel];
    [self sendController:32 withValue:bankLSB onChannel:channel];
    [self sendProgramChange:program onChannel:channel];
}

- (void)sendMIDISysExEvent:(NSData *)midiData
{
    [self _sendMIDIBytes:midiData.bytes length:midiData.length];
}

- (void)sendMIDIEvent:(uint8_t)midiStatus data1:(uint8_t)data1 data2:(uint8_t)data2
{
    uint8_t msg[3] = { midiStatus, data1, data2 };
    [self _sendMIDIBytes:msg length:3];
}

- (void)sendMIDIEvent:(uint8_t)midiStatus data1:(uint8_t)data1
{
    uint8_t msg[2] = { midiStatus, data1 };
    [self _sendMIDIBytes:msg length:2];
}

@end
