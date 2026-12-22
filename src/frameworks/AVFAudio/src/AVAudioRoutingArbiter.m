/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#import <AVFAudio/AVAudioRoutingArbiter.h>
#import <CoreAudio/CoreAudioTypes.h>
#import <dispatch/dispatch.h>

@implementation AVAudioRoutingArbiter

// -init is unavailable to callers, so the shared arbiter has its own initializer.
- (instancetype)initShared
{
	return [super init];
}

+ (AVAudioRoutingArbiter *)sharedRoutingArbiter
{
	static AVAudioRoutingArbiter *arbiter;
	static dispatch_once_t onceToken;
	dispatch_once(&onceToken, ^{
		arbiter = [[AVAudioRoutingArbiter alloc] initShared];
	});
	return arbiter;
}

- (void)beginArbitrationWithCategory:(AVAudioRoutingArbitrationCategory)category
                   completionHandler:(void (^)(BOOL, NSError *))handler
{
	// GUESS: the documentation does not say what a Mac without automatic switching answers. An error is
	// reported because nothing was arbitrated; the domain and code are Darling's choice.
	dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
		handler(NO, [NSError errorWithDomain:NSOSStatusErrorDomain code:kAudio_UnimplementedError userInfo:nil]);
	});
}

- (void)leaveArbitration
{
}

@end
