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

#import "DAICrypto.h"
#import <CommonCrypto/CommonDigest.h>

typedef unsigned char *(*DAIDigest)(const void *data, CC_LONG length, unsigned char *digest);

/*
 The client's side of SRP-6a (RFC 2945, RFC 5054), in the variant that Apple's account service uses. With the notation of
 RFC 5054, where | is concatenation and PAD() adds leading zeros up to the length of N:

   k  = H(N | PAD(g))        u = H(PAD(A) | PAD(B))
   x  = H(s | H(":" | P))    without the user name before the colon, unlike in RFC 5054
   K  = H(S)                 M1 = H((H(N) xor H(PAD(g))) | H(I) | s | A | B | K)        M2 = H(A | M1 | K)

 Numbers that are not padded are without leading zeros. The big numbers are those of libcrypto (LibreSSL), and powers with
 secret exponents use its constant-time function.
*/
@interface DAISRPClient : NSObject
{
    struct bignum_st *_N, *_g, *_a, *_A;
    struct bignum_ctx *_context;
    DAIDigest _digest;
    size_t _digestLength;
    DAISecret *_K;
    NSData *_M1;
    NSData *_M2;
}

// The 2048-bit group of RFC 5054, SHA-256 and a new random secret. Returns nil if there are no random numbers.
- (id)init;

// Any group and hash function, and a given secret (a).
- (id)initWithPrime:(NSData *)N generator:(NSData *)g digest:(DAIDigest)digest digestLength:(size_t)digestLength
             secret:(DAISecret *)a;

// The client's public value (A).
- (NSData *)publicValue;

// Takes the server's values and the password (P). Returns NO if the server's public value (B) is one that a correct server
// cannot send and that would give the session key away.
- (BOOL)takeServerValue:(NSData *)B salt:(NSData *)salt userName:(NSString *)userName password:(DAISecret *)password;

// The same with x itself.
- (BOOL)takeServerValue:(NSData *)B salt:(NSData *)salt userName:(NSString *)userName privateKey:(DAISecret *)x;

// The client's proof (M1), after the server's values were taken.
- (NSData *)proof;

// The session key (K) if the server's proof (M2) is correct, nil if not.
- (DAISecret *)sessionKeyForServerProof:(NSData *)proof;

@end
