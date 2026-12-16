/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Known-answer test of the DES_set_key/DES_encrypt interface that XADMaster.framework provides on
 * CommonCrypto (used by its PackIt parser). Vectors:
 *  - FIPS PUB 81 (DES modes of operation, 1980), the ECB example: key 0123456789abcdef, plaintext
 *    "Now is t" gives 3fa40e8a984d4815;
 *  - NBS Special Publication 500-20, variable plaintext known answers: key 0101010101010101,
 *    plaintext 8000000000000000 gives 95f8a5e5dd31d900, and 4000000000000000 gives dd7f121ca5015619.
 * Usage: unar-des (links the framework: -framework XADMaster, from /System/Library/PrivateFrameworks)
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct { uint32_t words[32]; } DES_key_schedule; // the size of the one in XADMaster's Crypto/des.h
void DES_set_key(const uint8_t key[8], DES_key_schedule *ks);
void DES_encrypt(uint8_t block[8], int decrypt, DES_key_schedule *ks);

static int fails;

static void check(const char *name, const uint8_t key[8], const uint8_t plain[8], const uint8_t cipher[8])
{
	DES_key_schedule ks;
	uint8_t block[8];

	memcpy(block, plain, 8);
	DES_set_key(key, &ks);
	DES_encrypt(block, 0, &ks);
	if (memcmp(block, cipher, 8) != 0) {
		printf("FAIL %s: encrypt\n", name);
		fails++;
	} else {
		printf("PASS %s: encrypt\n", name);
	}

	// decrypt = 1 undoes it
	DES_encrypt(block, 1, &ks);
	if (memcmp(block, plain, 8) != 0) {
		printf("FAIL %s: decrypt\n", name);
		fails++;
	} else {
		printf("PASS %s: decrypt\n", name);
	}
}

int main(void)
{
	static const uint8_t key1[8] = { 0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef };
	static const uint8_t plain1[8] = { 'N', 'o', 'w', ' ', 'i', 's', ' ', 't' };
	static const uint8_t cipher1[8] = { 0x3f, 0xa4, 0x0e, 0x8a, 0x98, 0x4d, 0x48, 0x15 };
	static const uint8_t key2[8] = { 1, 1, 1, 1, 1, 1, 1, 1 };
	static const uint8_t plain2[8] = { 0x80, 0, 0, 0, 0, 0, 0, 0 };
	static const uint8_t cipher2[8] = { 0x95, 0xf8, 0xa5, 0xe5, 0xdd, 0x31, 0xd9, 0x00 };
	static const uint8_t plain3[8] = { 0x40, 0, 0, 0, 0, 0, 0, 0 };
	static const uint8_t cipher3[8] = { 0xdd, 0x7f, 0x12, 0x1c, 0xa5, 0x01, 0x56, 0x19 };

	check("FIPS 81 ECB example", key1, plain1, cipher1);
	check("SP 500-20 plaintext 8000...", key2, plain2, cipher2);
	check("SP 500-20 plaintext 4000...", key2, plain3, cipher3);
	return fails ? 1 : 0;
}
