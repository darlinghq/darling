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
 Errors of darling-appleid. The localized description is complete: it says what happened and, if the user can do something
 about it, what. It never contains a password, a token, a code or the machine identity.
*/
extern NSString *const DAIErrorDomain;

enum {
    DAIErrorGeneral = 1,
    DAIErrorNetwork,          // no reply, or an HTTP status that means failure
    DAIErrorBadReply,         // a reply that is not what the protocol says
    DAIErrorService,          // the service itself answered with an error; see DAIServiceCodeKey
    DAIErrorIdentityExists,
    DAIErrorIdentityRefused,  // Apple does not accept the machine identity; see DAISignIn.h
};

// userInfo: the error code of the service (NSNumber).
extern NSString *const DAIServiceCodeKey;

NSError *DAIMakeError(NSInteger code, NSString *format, ...) NS_FORMAT_FUNCTION(2, 3);

// Stores the error if the caller wants it, and returns nil, so that a method can end with it.
id DAIFail(NSError **error, NSError *value);

// Text that came from the network, made safe for a terminal: printable characters only, and not too long.
NSString *DAIPrintableText(id text);
