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

#import "DAIAppleServices.h"

@class DarlingAnisetteClient;

/*
 Creates ("provisions") a machine identity with an anisette server.

 Sources: the client in isideload (https://github.com/nab138/isideload, MIT licence), from which the protocol was learned;
 this is an independent implementation.

 The server knows how to make an identity but does not talk to Apple itself: it asks for what it needs in a WebSocket
 session, and the client passes data between it and Apple's services midStartProvisioning and midFinishProvisioning.
 The messages are JSON objects, those of the server with the type in "result":

   GiveIdentifier                      <- {"identifier": base64 of 16 random bytes}
   GiveStartProvisioningData           <- {"spim": ...}             from midStartProvisioning
   GiveEndProvisioningData ("cpim")    <- {"ptm": ..., "tk": ...}   from midFinishProvisioning, which gets the cpim
   ProvisioningSuccess ("adi_pb")
   or Timeout, InvalidIdentifier, StartProvisioningError and EndProvisioningError ("message")

 Each message is accepted only once and only in this order, so a server cannot make the client send more requests to Apple.
*/
@interface DAIProvisioner : NSObject <NSURLSessionTaskDelegate>
{
    NSString *_server;
    DarlingAnisetteClient *_client;
    DAIAppleServices *_services;
    NSURLSessionWebSocketTask *_task;
    NSDate *_deadline;
}

// The server is what +[DarlingAnisetteClient serverFromSetting:] returns.
- (id)initWithServer:(NSString *)server transport:(id<DAITransport>)transport;

// Returns a new identity as it is described in README.md. It is not stored yet.
- (NSDictionary *)createIdentityWithError:(NSError **)error;

@end
