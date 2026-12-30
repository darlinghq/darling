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

#import <AVFAudio/AVAudioConnectionPoint.h>
#import <objc/runtime.h>

id objc_initWeak(id *location, id value);
id objc_loadWeak(id *location);
void objc_destroyWeak(id *location);

@implementation AVAudioConnectionPoint {
    id _node; // weak
    AVAudioNodeBus _bus;
}

@synthesize bus = _bus;

- (instancetype)initWithNode:(AVAudioNode *)node bus:(AVAudioNodeBus)bus
{
    if (!(self = [super init]))
        return nil;
    objc_initWeak(&_node, node);
    _bus = bus;
    return self;
}

- (void)dealloc
{
    objc_destroyWeak(&_node);
    [super dealloc];
}

- (AVAudioNode *)node
{
    return objc_loadWeak(&_node);
}

@end
