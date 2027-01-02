/*
 Copyright (C) 2026 Lubos Dolezel

 This file is part of Darling.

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

#include "../include/CoreUtils/CryptoHashDescriptor.h"
#include <CommonCrypto/CommonDigest.h>

// SHA-512 as specified by FIPS 180-4, through CommonCrypto's public CC_SHA512 functions.

static int sha512Init(void* context)
{
    return CC_SHA512_Init((CC_SHA512_CTX*) context) == 1 ? 0 : -1;
}

static int sha512Update(void* context, const void* data, size_t length)
{
    // CC_LONG is 32 bits wide: feed longer inputs in pieces.
    const unsigned char* bytes = (const unsigned char*) data;
    while (length > 0)
    {
        CC_LONG chunk = length > 0x40000000 ? 0x40000000 : (CC_LONG) length;
        if (CC_SHA512_Update((CC_SHA512_CTX*) context, bytes, chunk) != 1)
            return -1;
        bytes += chunk;
        length -= chunk;
    }
    return 0;
}

static int sha512Final(void* context, unsigned char* digest)
{
    return CC_SHA512_Final(digest, (CC_SHA512_CTX*) context) == 1 ? 0 : -1;
}

const CryptoHashDescriptor kCryptoHashDescriptor_SHA512 = {
    .name = "SHA-512",
    .digestLength = CC_SHA512_DIGEST_LENGTH,
    .blockLength = CC_SHA512_BLOCK_BYTES,
    .contextSize = sizeof(CC_SHA512_CTX),
    .init = sha512Init,
    .update = sha512Update,
    .final = sha512Final,
};
