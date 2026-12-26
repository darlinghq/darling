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

// What the AUAudioUnit source files share.

#ifdef __OBJC2__

#import <AudioToolbox/AUAudioUnitImplementation.h>

@interface AUAudioUnitBus (Internal)
// noErr when the bus may change to the format.
- (OSStatus)statusOfFormat:(AVAudioFormat *)format;
// Stores a format without those checks.
- (void)storeFormat:(AVAudioFormat *)format;
@end

// An error in the OSStatus domain.
__attribute__((visibility("hidden"))) NSError *statusError(OSStatus status);

// Makes -parameterWithID:scope:element: work on a tree made from a version 2 unit.
@interface AUParameterTree (Internal)
- (void)markAsVersion2Tree;
@end

#endif // __OBJC2__
