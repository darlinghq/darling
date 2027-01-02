/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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
#import <CoreFoundation/CoreFoundation.h>
#include <pthread.h>
#include "SPRemoteProtocol.h"

@class SPRemoteConnection;
typedef struct SPRPacket SPRPacket;
typedef struct SPRChannel SPRChannel;

@protocol SPRemoteConnectionDelegate <NSObject>
- (void)remoteConnection:(SPRemoteConnection *)connection received:(SPRHeader)header
                 payload:(SPRReader)reader pixels:(const void *)pixels;
- (void)remoteConnectionClosed:(SPRemoteConnection *)connection;
@end

// Owns the descriptor. Main-thread callbacks run in the default, event
// tracking and modal modes. The worker never waits for a delegate callback.
@interface SPRemoteConnection : NSObject {
    SPRChannel *_channel;
    id<SPRemoteConnectionDelegate> _delegate;
}
- (id)initWithSocket:(int)socket direction:(SPRDirection)direction delegate:(id<SPRemoteConnectionDelegate>)delegate;
- (uint32_t)send:(SPRType)type bytes:(const void *)payload length:(size_t)length descriptor:(int)fd;
- (uint32_t)send:(SPRType)type words:(const uint32_t *)words count:(size_t)count;
- (uint32_t)send:(SPRType)type writer:(SPRWriter)writer buffer:(const void *)buffer;
- (void)invalidate;
@end

void SPRWriteString(SPRWriter *writer, NSString *string);
NSString *SPRReadString(SPRReader *reader);
