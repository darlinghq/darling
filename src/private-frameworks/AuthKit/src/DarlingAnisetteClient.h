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

 Private to AuthKit and of Darling's own design; README.md in the framework's directory describes the settings. The source
 file is also part of the command line tool darling-appleid (../tool), which creates the identities that this class uses.
*/
@interface DarlingAnisetteClient : NSObject <NSURLSessionTaskDelegate>
{
    NSString *_server;            // base URL without a trailing slash
    NSString *_deviceIdentifier;
    NSString *_localUserIdentifier;
    NSData *_requestBody;         // nil without an identity
    NSURLSession *_session;
    BOOL _logsProblems;
    dispatch_queue_t _queue;      // runs one fetch at a time and guards the variables below
    NSString *_problem;
    NSString *_clientDescription;
    NSString *_userAgent;
    NSDate *_clientInformationFailure;
    NSDictionary *_headers;
    NSDate *_headersDate;
    NSDate *_headersFailure;
}

// The client for the user's settings, or nil if there are none or they are not usable. The settings are read once per
// process, so that the device identifier and the machine data of one process always belong to the same identity.
// This client logs its problems, once per cause.
+ (DarlingAnisetteClient *)sharedClient;

// Whether a request to this URL may carry machine data.
+ (BOOL)allowsMachineDataForURL:(NSURL *)url;

// The user's setting for the server as it is, or nil if there is none.
+ (id)serverSetting;

// The base URL without a trailing slash that the setting stands for, or nil if the setting is not usable.
+ (NSString *)serverFromSetting:(id)setting;

// Where the machine identity is stored.
+ (NSString *)identityPath;

// Whether the value is a string of printable ASCII characters, so that it can be the value of a header field.
+ (BOOL)isHeaderValue:(id)value;

// What the protocol derives from the 16 bytes that an identity is created with: the identifier of the device, and the
// value of the header field X-Apple-I-MD-LU.
+ (NSString *)deviceIdentifierForIdentifier:(NSData *)identifier;
+ (NSString *)localUserIdentifierForIdentifier:(NSData *)identifier;

// A client without an identity: it can only be asked for the client description and the user agent.
// The server is what serverFromSetting: returns. A client lives until the process ends, as its session retains it.
- (id)initWithServer:(NSString *)server;

// Returns nil if the identity, the contents of the file at identityPath, is not valid.
- (id)initWithServer:(NSString *)server identity:(NSDictionary *)identity;

// The identifier of the device that the identity stands for.
- (NSString *)deviceIdentifier;

// The client description that belongs to the identity, or nil if the server did not tell. May wait for the server.
- (NSString *)clientDescription;

// The value of the User-Agent field that goes with the client description, under the same conditions.
- (NSString *)userAgent;

// Header fields with the machine data, or nil if the server did not provide them. May wait for the server.
- (NSDictionary *)machineHeaders;

// The same without waiting; the handler runs on a global queue.
- (void)getMachineHeadersWithCompletionHandler:(void (^)(NSDictionary *headers))handler;

// Why the server's last answer was missing or not usable, or nil if there was no such problem.
- (NSString *)problem;

@end
