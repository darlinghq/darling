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

#ifndef _COREUTILS_CRYPTOHASHDESCRIPTOR_H_
#define _COREUTILS_CRYPTOHASHDESCRIPTOR_H_

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Stub: Darling's own layout. Other private frameworks import the descriptor symbols, but the layout of the
// original descriptor is private and was not established; this one carries what a caller needs to run a hash
// through it. Every operation is done by CommonCrypto's public CC_SHA* functions.
typedef struct CryptoHashDescriptor
{
    const char* name;
    size_t digestLength;
    size_t blockLength;
    size_t contextSize;
    int (*init)(void* context);
    int (*update)(void* context, const void* data, size_t length);
    int (*final)(void* context, unsigned char* digest);
} CryptoHashDescriptor;

extern const CryptoHashDescriptor kCryptoHashDescriptor_SHA512;

#ifdef __cplusplus
}
#endif

#endif
