// Copyright (C) 2026 Lubos Dolezel
// CommonCrypto and corecrypto on 32-bit PowerPC (Mac OS X 10.5), a big-endian target: the digests, HMAC, key derivation and
// block ciphers of the public interface, checked against published vectors, entered through libSystem (which re-exports
// libcommonCrypto) and, for the layering, through corecrypto itself. Prints a line for each failed check and, at the end,
// "PASS, 0 failures".
//
// Vectors: RFC 1319 and RFC 1320 (MD2, MD4), RFC 1321 appendix A.5 (MD5), FIPS 180-4 examples (SHA-1, SHA-256, SHA-512), RFC 2202 test cases 1 and 2
// (HMAC-SHA1), RFC 6070 (PBKDF2-HMAC-SHA1), FIPS 197 appendix C.1 (AES-128), and NIST SP 800-17 (the DES known-answer
// vector from the weak-key-free table: key 0123456789ABCDEF, "Now is t").
#include <CommonCrypto/CommonCryptor.h>
#include <CommonCrypto/CommonDigest.h>
#include <CommonCrypto/CommonHMAC.h>
#include <CommonCrypto/CommonKeyDerivation.h>
#include <corecrypto/ccdigest.h>
#include <corecrypto/ccmd5.h>
#include <corecrypto/ccsha1.h>
#include <corecrypto/ccsha2.h>
#include <stdio.h>
#include <string.h>

static int fails;

static void hex(const unsigned char *p, size_t n, char *out)
{
	static const char digits[] = "0123456789abcdef";
	size_t i;
	for (i = 0; i < n; i++) {
		out[2 * i] = digits[p[i] >> 4];
		out[2 * i + 1] = digits[p[i] & 15];
	}
	out[2 * n] = 0;
}

static void check_hex(const char *what, const unsigned char *got, size_t n, const char *want)
{
	char text[256];
	hex(got, n, text);
	if (strcmp(text, want) != 0) {
		printf("FAIL: %s: got %s, want %s\n", what, text, want);
		fails++;
	}
}

static void check(int ok, const char *what)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		fails++;
	}
}

// the same digest through corecrypto's interface (ccdigest), which libcommonCrypto sits on
static void core_digest(const struct ccdigest_info *di, const void *data, size_t len, unsigned char *out)
{
	ccdigest(di, len, data, out);
}

int main(void)
{
	unsigned char out[64], core[64];
	CC_MD5_CTX md5;
	CC_SHA1_CTX sha1;

	// MD5, RFC 1321 A.5: the empty string, "abc", "message digest", and the 80-digit string
	CC_MD5("", 0, out);
	check_hex("MD5 of the empty string", out, 16, "d41d8cd98f00b204e9800998ecf8427e");
	CC_MD5("abc", 3, out);
	check_hex("MD5 of abc", out, 16, "900150983cd24fb0d6963f7d28e17f72");
	CC_MD5("message digest", 14, out);
	check_hex("MD5 of message digest", out, 16, "f96b697d7cb7938d525a2f31aaf161d0");
	CC_MD5("12345678901234567890123456789012345678901234567890123456789012345678901234567890", 80, out);
	check_hex("MD5 of the 80 digits", out, 16, "57edf4a22be3c955ac49da2e2107b67a");
	// the incremental interface (what ColorSync uses), with chunks that do not fall on the block size
	CC_MD5_Init(&md5);
	CC_MD5_Update(&md5, "1234567890123456789012345678901234567890", 40);
	CC_MD5_Update(&md5, "1234567890123456789012345678901234567890", 40);
	CC_MD5_Final(out, &md5);
	check_hex("MD5 of the 80 digits, incrementally", out, 16, "57edf4a22be3c955ac49da2e2107b67a");
	core_digest(ccmd5_di(), "abc", 3, core);
	check_hex("MD5 of abc through corecrypto", core, 16, "900150983cd24fb0d6963f7d28e17f72");

	// MD2 (RFC 1319) and MD4 (RFC 1320): "abc"
	CC_MD2("abc", 3, out);
	check_hex("MD2 of abc", out, 16, "da853b0d3f88d99b30283a69e6ded6bb");
	CC_MD4("abc", 3, out);
	check_hex("MD4 of abc", out, 16, "a448017aaf21d8525fc10ae87aa6729d");

	// SHA-1 and SHA-2, FIPS 180-4 examples
	CC_SHA1("abc", 3, out);
	check_hex("SHA-1 of abc", out, 20, "a9993e364706816aba3e25717850c26c9cd0d89d");
	CC_SHA1_Init(&sha1);
	CC_SHA1_Update(&sha1, "abcdbcdecdefdefgefghfghighijhijk", 32);
	CC_SHA1_Update(&sha1, "ijkljklmklmnlmnomnopnopq", 24);
	CC_SHA1_Final(out, &sha1);
	check_hex("SHA-1 of the 448-bit message", out, 20, "84983e441c3bd26ebaae4aa1f95129e5e54670f1");
	core_digest(ccsha1_di(), "abc", 3, core);
	check_hex("SHA-1 of abc through corecrypto", core, 20, "a9993e364706816aba3e25717850c26c9cd0d89d");
	CC_SHA256("abc", 3, out);
	check_hex("SHA-256 of abc", out, 32, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
	core_digest(ccsha256_di(), "abc", 3, core);
	check_hex("SHA-256 of abc through corecrypto", core, 32, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
	CC_SHA512("abc", 3, out);
	check_hex("SHA-512 of abc", out, 64,
		"ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f");
	core_digest(ccsha512_di(), "abc", 3, core);
	check_hex("SHA-512 of abc through corecrypto", core, 64,
		"ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f");

	// HMAC-SHA1, RFC 2202 test cases 1 and 2
	{
		unsigned char key[20];
		memset(key, 0x0b, sizeof key);
		CCHmac(kCCHmacAlgSHA1, key, 20, "Hi There", 8, out);
		check_hex("HMAC-SHA1, RFC 2202 case 1", out, 20, "b617318655057264e28bc0b6fb378c8ef146be00");
		CCHmac(kCCHmacAlgSHA1, "Jefe", 4, "what do ya want for nothing?", 28, out);
		check_hex("HMAC-SHA1, RFC 2202 case 2", out, 20, "effcdf6ae5eb2fa2d27416d5f184df9c259a7c79");
	}

	// PBKDF2-HMAC-SHA1, RFC 6070: 1 and 2 iterations
	check(CCKeyDerivationPBKDF(kCCPBKDF2, "password", 8, (const uint8_t *)"salt", 4, kCCPRFHmacAlgSHA1, 1, out, 20) == 0,
		"PBKDF2 with 1 iteration");
	check_hex("PBKDF2, RFC 6070 case 1", out, 20, "0c60c80f961f0e71f3a9b524af6012062fe037a6");
	check(CCKeyDerivationPBKDF(kCCPBKDF2, "password", 8, (const uint8_t *)"salt", 4, kCCPRFHmacAlgSHA1, 2, out, 20) == 0,
		"PBKDF2 with 2 iterations");
	check_hex("PBKDF2, RFC 6070 case 2", out, 20, "ea6c014dc72d6f8ccd1ed92ace1d41f0d8de8957");

	// AES-128, FIPS 197 appendix C.1, one block in each direction (ECB; the key and block are in order of the standard)
	{
		static const unsigned char key[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
		static const unsigned char plain[16] = { 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff };
		unsigned char back[16];
		size_t moved = 0;
		check(CCCrypt(kCCEncrypt, kCCAlgorithmAES128, kCCOptionECBMode, key, 16, NULL, plain, 16, out, 16, &moved) == kCCSuccess
			&& moved == 16, "AES-128 encryption");
		check_hex("AES-128, FIPS 197 C.1", out, 16, "69c4e0d86a7b0430d8cdb78070b4c55a");
		check(CCCrypt(kCCDecrypt, kCCAlgorithmAES128, kCCOptionECBMode, key, 16, NULL, out, 16, back, 16, &moved) == kCCSuccess
			&& moved == 16, "AES-128 decryption");
		check(memcmp(back, plain, 16) == 0, "AES-128 decrypts what it encrypted");
	}

	// DES, a known-answer vector (FIPS 81 appendix: key 0123456789abcdef, "Now is t")
	{
		static const unsigned char key[8] = { 0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef };
		size_t moved = 0;
		check(CCCrypt(kCCEncrypt, kCCAlgorithmDES, kCCOptionECBMode, key, 8, NULL, "Now is t", 8, out, 8, &moved) == kCCSuccess
			&& moved == 8, "DES encryption");
		check_hex("DES, FIPS 81 vector", out, 8, "3fa40e8a984d4815");
	}

	if (fails == 0)
		printf("PASS, 0 failures\n");
	else
		printf("FAIL, %d failures\n", fails);
	return fails != 0;
}
