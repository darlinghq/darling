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

// Bytes that are overwritten before their memory is given back.
@interface DAISecret : NSObject
{
    void *_bytes;
    size_t _length;
}
+ (DAISecret *)secretWithLength:(size_t)length; // zeros
+ (DAISecret *)secretWithBytes:(const void *)bytes length:(size_t)length;
- (void *)bytes;
- (size_t)length;
// Makes it shorter. The rest is overwritten.
- (void)truncateToLength:(size_t)length;
// Reads the bytes as a property list. The objects in it are ordinary ones, which are not overwritten.
- (NSDictionary *)dictionaryFromPropertyList;
@end

/*
 The cryptographic operations of the sign-in. They are made of functions of CommonCrypto and, for AES-GCM, libcrypto
 (LibreSSL). All of them return nil on failure.
*/

// Whether both have the same contents. The time it takes does not depend on where they differ.
BOOL DAIEqualBytes(NSData *data, const void *bytes, size_t length);

DAISecret *DAISHA256(DAISecret *data);

// HMAC-SHA-256 of the UTF-8 forms of the strings, one after another.
DAISecret *DAIAuthenticationCode(DAISecret *key, NSArray *strings);

// What takes the place of the password in SRP. The protocol "s2k" is PBKDF2-HMAC-SHA-256 of the password's SHA-256; "s2k_fo"
// uses the hexadecimal form of that hash instead of its bytes.
DAISecret *DAIStretchedPassword(DAISecret *passwordHash, NSString *protocol, NSData *salt, uint32_t iterations);

// The session data ("spd"): AES-256-CBC with PKCS #7 padding, with a key and an initialization vector derived from the SRP
// session key. The protocol has no authentication for it: a change is only noticed if the contents become unusable, so its
// integrity depends on the connection.
DAISecret *DAIDecryptSessionData(DAISecret *sessionKey, NSData *data);

// The token of an application ("et"): "XYZ", 16 bytes of initialization vector, the ciphertext and a tag of 16 bytes, in
// AES-256-GCM. "XYZ" is the additional authenticated data. Returns nil if anything of it was changed.
DAISecret *DAIDecryptApplicationToken(DAISecret *key, NSData *data);
