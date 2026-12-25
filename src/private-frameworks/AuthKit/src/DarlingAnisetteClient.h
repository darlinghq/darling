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

#import <Foundation/Foundation.h>

/*
 Machine data ("anisette" data) for requests to Apple's account services, from an anisette server that the user chose.

 Private to AuthKit and of Darling's own design; README.md in the framework's directory describes the settings.

 The client only reads an identity that already exists and asks the server for the header fields that belong to it.
 Creating an identity (provisioning) and signing in are not implemented.
*/
@interface DarlingAnisetteClient : NSObject <NSURLSessionTaskDelegate>
{
    NSString *_server;            // base URL without a trailing slash
    NSString *_deviceIdentifier;
    NSString *_localUserIdentifier;
    NSData *_requestBody;
    NSURLSession *_session;
    dispatch_queue_t _queue;      // runs one fetch at a time and guards the variables below
    NSString *_clientDescription;
    NSDate *_clientDescriptionFailure;
    NSDictionary *_headers;
    NSDate *_headersDate;
    NSDate *_headersFailure;
}

// The client for the user's settings, or nil if there are none or they are not usable. The settings are read once per
// process, so that the device identifier and the machine data of one process always belong to the same identity.
+ (DarlingAnisetteClient *)sharedClient;

// Whether a request to this URL may carry machine data.
+ (BOOL)allowsMachineDataForURL:(NSURL *)url;

// The identifier of the device that the identity stands for.
- (NSString *)deviceIdentifier;

// The client description that belongs to the identity, or nil if the server did not tell. May wait for the server.
- (NSString *)clientDescription;

// Header fields with the machine data, or nil if the server did not provide them. May wait for the server.
- (NSDictionary *)machineHeaders;

// The same without waiting; the handler runs on a global queue.
- (void)getMachineHeadersWithCompletionHandler:(void (^)(NSDictionary *headers))handler;

@end
