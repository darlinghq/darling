/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// CCCrypt may be given one buffer for input and output. CBC decryption in
// place must give the same plaintext as with two buffers.
// AES-128 vectors: NIST SP 800-38A, F.2.1 and F.2.2.

#include <CommonCrypto/CommonCryptor.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void expect(const char* what, int ok)
{
	printf("%s %s\n", ok ? "PASS" : "FAIL", what);
	failures += !ok;
}

static const uint8_t aesKey[16] = {
	0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0xd2, 0xa6, 0xab, 0xf7, 0x15, 0x88, 0x09, 0xcf, 0x4f, 0x3c,
};
static const uint8_t aesIV[16] = {
	0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
};
static const uint8_t aesPlain[64] = {
	0x6b, 0xc1, 0xbe, 0xe2, 0x2e, 0x40, 0x9f, 0x96, 0xe9, 0x3d, 0x7e, 0x11, 0x73, 0x93, 0x17, 0x2a,
	0xae, 0x2d, 0x8a, 0x57, 0x1e, 0x03, 0xac, 0x9c, 0x9e, 0xb7, 0x6f, 0xac, 0x45, 0xaf, 0x8e, 0x51,
	0x30, 0xc8, 0x1c, 0x46, 0xa3, 0x5c, 0xe4, 0x11, 0xe5, 0xfb, 0xc1, 0x19, 0x1a, 0x0a, 0x52, 0xef,
	0xf6, 0x9f, 0x24, 0x45, 0xdf, 0x4f, 0x9b, 0x17, 0xad, 0x2b, 0x41, 0x7b, 0xe6, 0x6c, 0x37, 0x10,
};
static const uint8_t aesCipher[64] = {
	0x76, 0x49, 0xab, 0xac, 0x81, 0x19, 0xb2, 0x46, 0xce, 0xe9, 0x8e, 0x9b, 0x12, 0xe9, 0x19, 0x7d,
	0x50, 0x86, 0xcb, 0x9b, 0x50, 0x72, 0x19, 0xee, 0x95, 0xdb, 0x11, 0x3a, 0x91, 0x76, 0x78, 0xb2,
	0x73, 0xbe, 0xd6, 0xb8, 0xe3, 0xc1, 0x74, 0x3b, 0x71, 0x16, 0xe6, 0x9e, 0x22, 0x22, 0x95, 0x16,
	0x3f, 0xf1, 0xca, 0xa1, 0x68, 0x1f, 0xac, 0x09, 0x12, 0x0e, 0xca, 0x30, 0x75, 0x86, 0xe1, 0xa7,
};

static int crypt(CCOperation op, CCAlgorithm algorithm, const uint8_t* key, size_t keySize, const uint8_t* iv,
	const uint8_t* in, uint8_t* out, size_t size)
{
	size_t moved = 0;
	CCCryptorStatus status = CCCrypt(op, algorithm, 0, key, keySize, iv, in, size, out, size, &moved);
	return status == kCCSuccess && moved == size;
}

// Encrypts with two buffers, then decrypts in place.
static void roundTrip(const char* name, CCAlgorithm algorithm, size_t keySize)
{
	uint8_t key[32], iv[16], plain[64], buffer[64], cipher[64];
	for (size_t i = 0; i < sizeof(key); i++)
		key[i] = (uint8_t)(i * 7 + 1);
	for (size_t i = 0; i < sizeof(plain); i++)
		plain[i] = (uint8_t)i;
	memset(iv, 0xa5, sizeof(iv));
	int ok = crypt(kCCEncrypt, algorithm, key, keySize, iv, plain, cipher, sizeof(plain));
	memcpy(buffer, cipher, sizeof(buffer));
	ok = ok && crypt(kCCDecrypt, algorithm, key, keySize, iv, buffer, buffer, sizeof(buffer));
	expect(name, ok && memcmp(buffer, plain, sizeof(plain)) == 0);
}

int main(void)
{
	uint8_t buffer[64];

	memcpy(buffer, aesPlain, sizeof(buffer));
	expect("AES-128 encrypt in place",
		crypt(kCCEncrypt, kCCAlgorithmAES, aesKey, 16, aesIV, buffer, buffer, 64)
		&& memcmp(buffer, aesCipher, 64) == 0);
	expect("AES-128 decrypt in place",
		crypt(kCCDecrypt, kCCAlgorithmAES, aesKey, 16, aesIV, buffer, buffer, 64)
		&& memcmp(buffer, aesPlain, 64) == 0);

	roundTrip("AES-256 in place", kCCAlgorithmAES, kCCKeySizeAES256);
	roundTrip("Triple DES in place", kCCAlgorithm3DES, kCCKeySize3DES);
	roundTrip("DES in place", kCCAlgorithmDES, kCCKeySizeDES);

	printf("%s\n", failures ? "FAIL" : "ALL-PASS");
	return failures != 0;
}
