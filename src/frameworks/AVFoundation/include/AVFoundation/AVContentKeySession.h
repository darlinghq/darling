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

#include <Foundation/Foundation.h>

typedef NSString * AVContentKeySessionServerPlaybackContextOption;
typedef NSString * AVContentKeySystem;

extern AVContentKeySessionServerPlaybackContextOption const AVContentKeySessionServerPlaybackContextOptionProtocolVersions API_AVAILABLE(macos(10.15));
extern AVContentKeySessionServerPlaybackContextOption const AVContentKeySessionServerPlaybackContextOptionServerChallenge API_AVAILABLE(macos(10.15));
extern AVContentKeySystem const AVContentKeySystemAuthorizationToken API_AVAILABLE(macos(10.15));
extern AVContentKeySystem const AVContentKeySystemClearKey API_AVAILABLE(macos(10.13));
extern AVContentKeySystem const AVContentKeySystemFairPlayStreaming API_AVAILABLE(macos(10.12.4));

@interface AVContentKeySession : NSObject

@end

// As in the macOS SDK, this header also declares the content key requests,
// responses and recipients.
#import <AVFoundation/AVContentKeyRecipient.h>
#import <AVFoundation/AVContentKeyRequest.h>
#import <AVFoundation/AVContentKeyResponse.h>
