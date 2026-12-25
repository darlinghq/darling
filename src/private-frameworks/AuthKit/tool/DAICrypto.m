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
#import <CommonCrypto/CommonCrypto.h>
#import <openssl/evp.h>
#include <string.h>

@implementation DAISecret

+ (DAISecret *)secretWithLength:(size_t)length
{
    DAISecret *secret = [[[self alloc] init] autorelease];

    secret->_bytes = calloc(1, length ?: 1);
    if (secret->_bytes == NULL) {
        return nil;
    }
    secret->_length = length;
    return secret;
}

+ (DAISecret *)secretWithBytes:(const void *)bytes length:(size_t)length
{
    DAISecret *secret = [self secretWithLength:length];

    if (length != 0) {
        memcpy([secret bytes], bytes, length);
    }
    return secret;
}

- (void)dealloc
{
    [self truncateToLength:0];
    free(_bytes);
    [super dealloc];
}

- (void *)bytes
{
    return _bytes;
}

- (size_t)length
{
    return _length;
}

- (void)truncateToLength:(size_t)length
{
    if (length < _length) {
        memset_s((char *)_bytes + length, _length - length, 0, _length - length);
        _length = length;
    }
}

- (NSDictionary *)dictionaryFromPropertyList
{
    NSData *data = [[[NSData alloc] initWithBytesNoCopy:_bytes length:_length freeWhenDone:NO] autorelease];
    id value = _length == 0 ? nil
        : [NSPropertyListSerialization propertyListWithData:data options:NSPropertyListImmutable format:NULL error:NULL];

    return [value isKindOfClass:[NSDictionary class]] ? value : nil;
}

@end

BOOL DAIEqualBytes(NSData *data, const void *bytes, size_t length)
{
    return [data length] == length && timingsafe_bcmp([data bytes], bytes, length) == 0;
}

DAISecret *DAISHA256(DAISecret *data)
{
    DAISecret *digest = [DAISecret secretWithLength:CC_SHA256_DIGEST_LENGTH];

    CC_SHA256([data bytes], (CC_LONG)[data length], [digest bytes]);
    return digest;
}

DAISecret *DAIAuthenticationCode(DAISecret *key, NSArray *strings)
{
    DAISecret *code = [DAISecret secretWithLength:CC_SHA256_DIGEST_LENGTH];
    CCHmacContext context;

    CCHmacInit(&context, kCCHmacAlgSHA256, [key bytes], [key length]);
    for (NSString *string in strings) {
        NSData *data = [string dataUsingEncoding:NSUTF8StringEncoding];

        CCHmacUpdate(&context, [data bytes], [data length]);
    }
    CCHmacFinal(&context, [code bytes]);
    memset_s(&context, sizeof context, 0, sizeof context);
    return code;
}

DAISecret *DAIStretchedPassword(DAISecret *passwordHash, NSString *protocol, NSData *salt, uint32_t iterations)
{
    DAISecret *input = passwordHash;
    DAISecret *output = [DAISecret secretWithLength:32];

    if ([protocol isEqual:@"s2k_fo"]) {
        static const char digits[] = "0123456789abcdef";
        const unsigned char *hash = [passwordHash bytes];

        input = [DAISecret secretWithLength:2 * [passwordHash length]];
        for (size_t i = 0; i < [passwordHash length]; i++) {
            ((char *)[input bytes])[2 * i] = digits[hash[i] >> 4];
            ((char *)[input bytes])[2 * i + 1] = digits[hash[i] & 15];
        }
    } else if (![protocol isEqual:@"s2k"]) {
        return nil;
    }
    return CCKeyDerivationPBKDF(kCCPBKDF2, [input bytes], [input length], [salt bytes], [salt length], kCCPRFHmacAlgSHA256,
        iterations, [output bytes], [output length]) == kCCSuccess ? output : nil;
}

DAISecret *DAIDecryptSessionData(DAISecret *sessionKey, NSData *data)
{
    DAISecret *key = DAIAuthenticationCode(sessionKey, [NSArray arrayWithObject:@"extra data key:"]);
    DAISecret *vector = DAIAuthenticationCode(sessionKey, [NSArray arrayWithObject:@"extra data iv:"]);
    DAISecret *plain = [DAISecret secretWithLength:[data length]];
    size_t length = 0;

    // The vector is the first 16 bytes of the code.
    if ([data length] == 0 || [data length] % kCCBlockSizeAES128 != 0
        || CCCrypt(kCCDecrypt, kCCAlgorithmAES, kCCOptionPKCS7Padding, [key bytes], [key length], [vector bytes],
            [data bytes], [data length], [plain bytes], [plain length], &length) != kCCSuccess) {
        return nil;
    }
    [plain truncateToLength:length];
    return plain;
}

DAISecret *DAIDecryptApplicationToken(DAISecret *key, NSData *data)
{
    static const char header[] = { 'X', 'Y', 'Z' };
    enum { kVectorLength = 16, kTagLength = 16, kStart = sizeof header + kVectorLength };
    const unsigned char *bytes = [data bytes];

    if ([key length] != 32 || [data length] < kStart + kTagLength || [data length] > INT_MAX
        || memcmp(bytes, header, sizeof header) != 0) {
        return nil;
    }

    int length = (int)([data length] - kStart - kTagLength), count = 0, rest = 0;
    DAISecret *plain = [DAISecret secretWithLength:length + 16];
    EVP_CIPHER_CTX *context = EVP_CIPHER_CTX_new();
    // The result is only valid if the last step, which compares the tag, succeeds.
    BOOL valid = context != NULL
        && EVP_DecryptInit_ex(context, EVP_aes_256_gcm(), NULL, NULL, NULL) == 1
        && EVP_CIPHER_CTX_ctrl(context, EVP_CTRL_GCM_SET_IVLEN, kVectorLength, NULL) == 1
        && EVP_DecryptInit_ex(context, NULL, NULL, [key bytes], bytes + sizeof header) == 1
        && EVP_DecryptUpdate(context, NULL, &count, bytes, sizeof header) == 1
        && EVP_DecryptUpdate(context, [plain bytes], &count, bytes + kStart, length) == 1
        && count == length
        && EVP_CIPHER_CTX_ctrl(context, EVP_CTRL_GCM_SET_TAG, kTagLength, (void *)(bytes + kStart + length)) == 1
        && EVP_DecryptFinal_ex(context, (unsigned char *)[plain bytes] + length, &rest) == 1;

    EVP_CIPHER_CTX_free(context);
    if (!valid) {
        return nil;
    }
    [plain truncateToLength:length];
    return plain;
}
