/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import <AVRouting/AVOutputContext.h>
#import <darling-stub-forwarding.h>

// Private notification names, with the texts of macOS 26.7.3.
NSNotificationName const AVOutputContextCanSetVolumeDidChangeNotification =
    @"AVOutputContextCanSetVolumeDidChangeNotification";
NSNotificationName const AVOutputContextOutputDeviceDidChangeNotification =
    @"AVOutputContextOutputDeviceDidChangeNotification";
NSNotificationName const AVOutputContextVolumeDidChangeNotification =
    @"AVOutputContextVolumeDidChangeNotification";

// Private names; each text is a guess (the symbol's own name).
NSString *const AVOutputContextDestinationChangeCancellationReasonAuthorizationSkipped =
    @"AVOutputContextDestinationChangeCancellationReasonAuthorizationSkipped";
NSString *const AVOutputContextDestinationChangeInitiatedNotification =
    @"AVOutputContextDestinationChangeInitiatedNotification";
NSString *const AVOutputContextOutputDevicesDidChangeNotification =
    @"AVOutputContextOutputDevicesDidChangeNotification";
NSString *const AVOutputContextProvidesControlForAllVolumeFeaturesDidChangeNotification =
    @"AVOutputContextProvidesControlForAllVolumeFeaturesDidChangeNotification";

@implementation AVOutputContext

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
