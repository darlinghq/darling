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

#import "DAICommand.h"

@class DAIAppleServices, DAISecret, DarlingAnisetteClient;

/*
 Signs in with an Apple ID at Apple's account service and gets the token for the services that Xcode uses.

 Sources: the client in isideload (https://github.com/nab138/isideload, MIT licence), from which the protocol was learned,
 and observations of the service with a consenting account; this is an independent implementation.

 The requests are property lists for the service gsService, each with the machine data ("cpd"):
   o = init       u: user name, A2k: A, ps: known protocols  -> s: salt, B, i: iterations, sp: protocol, c: cookie
   o = complete   u, c, M1                                   -> M2, spd: encrypted session data, Status.au: what is missing
   o = apptokens  u: adsid, app, t: GsIdmsToken, c, checksum -> et: encrypted token
 The password itself is not sent. The session data contains adsid, GsIdmsToken, sk (a key) and c. If a second factor is
 needed, the session data is good for that only, and the sign-in starts again afterwards.
*/
@interface DAISignIn : NSObject
{
    DAIAppleServices *_services;
    DarlingAnisetteClient *_client;
    id<DAIConsole> _console;
    NSString *_userName;
    DAISecret *_passwordHash;
    BOOL _identityAccepted;
    NSString *_missingStep;       // the service's name of what is missing, or nil
    BOOL _codeWasSent;
    NSString *_alternateDSID;
    NSString *_identityToken;
    DAISecret *_applicationKey;
    NSData *_sessionCookie;
}

// Returns nil and an error if the anisette server does not provide what belongs to the identity.
// The password is given as its SHA-256 hash.
- (id)initWithTransport:(id<DAITransport>)transport
                 client:(DarlingAnisetteClient *)client
                console:(id<DAIConsole>)console
               userName:(NSString *)userName
           passwordHash:(DAISecret *)passwordHash
                  error:(NSError **)error;

// Does everything and returns the result as it is described in README.md. An error of the kind DAIErrorIdentityRefused means
// that the machine identity was refused before the password mattered; no other error allows another attempt.
- (NSDictionary *)resultWithError:(NSError **)error;

// Whether the service went on with the sign-in for this machine identity.
- (BOOL)identityAccepted;

@end
