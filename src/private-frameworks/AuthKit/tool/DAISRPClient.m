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

#import "DAISRPClient.h"
#import <CommonCrypto/CommonRandom.h>
#import <openssl/bn.h>

// RFC 5054, appendix A, the 2048-bit group. The generator is 2.
static const char kPrime[] =
    "AC6BDB41324A9A9BF166DE5E1389582FAF72B6651987EE07FC3192943DB56050A37329CBB4A099ED8193E0757767A13DD52312AB4B03310D"
    "CD7F48A9DA04FD50E8083969EDB767B0CF6095179A163AB3661A05FBD5FAAAE82918A9962F0B93B855F97993EC975EEAA80D740ADBF4FF74"
    "7359D041D5C33EA71D281E446B14773BCA97B43A23FB801676BD207A436C6481F1D2B9078717461A5B9D32E688F87748544523B524B0D57D"
    "5EA77A2775D2ECFA032CFBDBF52FB3786160279004E57AE6AF874E7303CE53299CCC041C7BC308D82A5698F3A8D0C38271AE35F8E9DBFBB6"
    "94B5C803D89F7AE435DE236D525F54759B65E372FCD68EF20FA7111F9E4AFF73";

// RFC 5054 asks for at least 256 bits.
enum { kSecretLength = 32 };

@implementation DAISRPClient

// Takes over the numbers.
- (id)initWithN:(BIGNUM *)N g:(BIGNUM *)g a:(BIGNUM *)a digest:(DAIDigest)digest digestLength:(size_t)digestLength
{
    self = [super init];
    if (self == nil) {
        BN_free(N);
        BN_free(g);
        BN_clear_free(a);
        return nil;
    }
    _N = N;
    _g = g;
    _a = a;
    _A = BN_new();
    _context = BN_CTX_new();
    _digest = digest;
    _digestLength = digestLength;
    if (!N || !g || !a || !_A || !_context || BN_is_zero(a) || !BN_mod_exp_mont_consttime(_A, _g, _a, _N, _context, NULL)) {
        [self release];
        return nil;
    }
    return self;
}

- (id)init
{
    BIGNUM *N = NULL, *g = BN_new(), *a = NULL;
    unsigned char secret[kSecretLength];

    if (CCRandomGenerateBytes(secret, sizeof secret) == kCCSuccess) {
        a = BN_bin2bn(secret, sizeof secret, NULL);
    }
    memset_s(secret, sizeof secret, 0, sizeof secret);
    BN_hex2bn(&N, kPrime);
    if (g) {
        BN_set_word(g, 2);
    }
    return [self initWithN:N g:g a:a digest:CC_SHA256 digestLength:CC_SHA256_DIGEST_LENGTH];
}

- (id)initWithPrime:(NSData *)N generator:(NSData *)g digest:(DAIDigest)digest digestLength:(size_t)digestLength
             secret:(DAISecret *)a
{
    return [self initWithN:BN_bin2bn([N bytes], (int)[N length], NULL) g:BN_bin2bn([g bytes], (int)[g length], NULL)
                         a:BN_bin2bn([a bytes], (int)[a length], NULL) digest:digest digestLength:digestLength];
}

- (void)dealloc
{
    BN_free(_N);
    BN_free(_g);
    BN_clear_free(_a);
    BN_free(_A);
    BN_CTX_free(_context);
    [_K release];
    [_M1 release];
    [_M2 release];
    [super dealloc];
}

// The number without leading zeros, or with as many as it takes to have the length of N. Secret, as S is one of them.
- (DAISecret *)bytesOfNumber:(const BIGNUM *)number padded:(BOOL)padded
{
    size_t length = BN_num_bytes(number), total = padded ? (size_t)BN_num_bytes(_N) : length;

    if (length > total) {
        return nil;
    }

    DAISecret *bytes = [DAISecret secretWithLength:total];

    BN_bn2bin(number, (unsigned char *)[bytes bytes] + total - length);
    return bytes;
}

- (DAISecret *)digestOf:(NSArray *)parts
{
    size_t length = 0;

    for (id part in parts) {
        length += [part length];
    }

    DAISecret *input = [DAISecret secretWithLength:length], *output = [DAISecret secretWithLength:_digestLength];
    char *position = [input bytes];

    for (id part in parts) {
        if ([part length] != 0) {
            memcpy(position, [part bytes], [part length]);
        }
        position += [part length];
    }
    _digest([input bytes], (CC_LONG)length, [output bytes]);
    return output;
}

- (NSData *)publicValue
{
    DAISecret *bytes = [self bytesOfNumber:_A padded:NO];

    return [NSData dataWithBytes:[bytes bytes] length:[bytes length]];
}

- (BOOL)takeServerValue:(NSData *)B salt:(NSData *)salt userName:(NSString *)userName password:(DAISecret *)password
{
    DAISecret *inner = [self digestOf:[NSArray arrayWithObjects:[NSData dataWithBytes:":" length:1], password, nil]];

    return [self takeServerValue:B salt:salt userName:userName
                      privateKey:[self digestOf:[NSArray arrayWithObjects:salt, inner, nil]]];
}

- (BOOL)takeServerValue:(NSData *)serverValue salt:(NSData *)salt userName:(NSString *)userName privateKey:(DAISecret *)privateKey
{
    if ([serverValue length] == 0 || [serverValue length] > (size_t)BN_num_bytes(_N)) {
        return NO;
    }

    BIGNUM *B = BN_bin2bn([serverValue bytes], (int)[serverValue length], NULL);
    BIGNUM *x = BN_bin2bn([privateKey bytes], (int)[privateKey length], NULL);
    BIGNUM *k = BN_new(), *u = BN_new(), *base = BN_new(), *exponent = BN_new(), *S = BN_new();
    BOOL valid = B && x && k && u && base && exponent && S;

    // RFC 5054, section 2.5.3: B must not be a multiple of N. A correct server sends a remainder, so nothing above N either.
    valid = valid && !BN_is_zero(B) && BN_cmp(B, _N) < 0;
    if (valid) {
        DAISecret *hash = [self digestOf:[NSArray arrayWithObjects:[self bytesOfNumber:_N padded:NO],
            [self bytesOfNumber:_g padded:YES], nil]];

        valid = BN_bin2bn([hash bytes], (int)[hash length], k) != NULL;
        hash = [self digestOf:[NSArray arrayWithObjects:[self bytesOfNumber:_A padded:YES], [self bytesOfNumber:B padded:YES], nil]];
        valid = valid && BN_bin2bn([hash bytes], (int)[hash length], u) != NULL && !BN_is_zero(u);
    }
    // S = (B - k * g^x) ^ (a + u * x) mod N
    valid = valid
        && BN_mod_exp_mont_consttime(base, _g, x, _N, _context, NULL)
        && BN_mod_mul(base, base, k, _N, _context)
        && BN_mod_sub(base, B, base, _N, _context)
        && BN_mul(exponent, u, x, _context)
        && BN_add(exponent, exponent, _a)
        && BN_mod_exp_mont_consttime(S, base, exponent, _N, _context, NULL);
    if (valid) {
        DAISecret *mixed = [self digestOf:[NSArray arrayWithObject:[self bytesOfNumber:_N padded:NO]]];
        DAISecret *hash = [self digestOf:[NSArray arrayWithObject:[self bytesOfNumber:_g padded:YES]]];
        DAISecret *A = [self bytesOfNumber:_A padded:NO];

        for (size_t i = 0; i < _digestLength; i++) {
            ((unsigned char *)[mixed bytes])[i] ^= ((unsigned char *)[hash bytes])[i];
        }
        [_K release];
        _K = [[self digestOf:[NSArray arrayWithObject:[self bytesOfNumber:S padded:NO]]] retain];

        DAISecret *proof = [self digestOf:[NSArray arrayWithObjects:mixed,
            [self digestOf:[NSArray arrayWithObject:[userName dataUsingEncoding:NSUTF8StringEncoding]]], salt, A,
            [self bytesOfNumber:B padded:NO], _K, nil]];
        DAISecret *expected = [self digestOf:[NSArray arrayWithObjects:A, proof, _K, nil]];

        [_M1 release];
        _M1 = [[NSData alloc] initWithBytes:[proof bytes] length:[proof length]];
        [_M2 release];
        _M2 = [[NSData alloc] initWithBytes:[expected bytes] length:[expected length]];
    }
    BN_free(B);
    BN_free(k);
    BN_free(u);
    BN_clear_free(x);
    BN_clear_free(base);
    BN_clear_free(exponent);
    BN_clear_free(S);
    return valid;
}

- (NSData *)proof
{
    return _M1;
}

- (DAISecret *)sessionKeyForServerProof:(NSData *)proof
{
    return _M2 && DAIEqualBytes(proof, [_M2 bytes], [_M2 length]) ? _K : nil;
}

@end
