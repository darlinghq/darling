// Copyright (C) 2026 Lubos Dolezel
//
// CoreUtils exports kCryptoHashDescriptor_SHA512, and running SHA-512 through it, in one piece or in many,
// gives the digests of the FIPS 180-4 examples (NIST "SHA-512" example values, "abc", the 448-bit and the
// 896-bit messages, and the million-'a' message; plus the empty message from the same document set). The
// descriptor layout is Darling's own (see CoreUtils/CryptoHashDescriptor.h), so the test only uses it
// through dlsym.
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char* name;
    size_t digestLength, blockLength, contextSize;
    int (*init)(void*);
    int (*update)(void*, const void*, size_t);
    int (*final)(void*, unsigned char*);
} Descriptor;

static int failures;

static void check(const Descriptor* d, const char* label, const char* message, size_t repeat, size_t piece, const char* expected)
{
    void* ctx = calloc(1, d->contextSize);
    unsigned char digest[64];
    char text[129];
    size_t len = strlen(message);

    d->init(ctx);
    for (size_t r = 0; r < repeat; r++)
        for (size_t o = 0; o < len; o += piece)
            d->update(ctx, message + o, len - o < piece ? len - o : piece);
    if (d->final(ctx, digest) != 0) {
        printf("FAIL: %s: final failed\n", label);
        failures++;
    }
    for (size_t i = 0; i < d->digestLength; i++)
        sprintf(text + 2 * i, "%02x", digest[i]);
    if (strcmp(text, expected)) {
        printf("FAIL: %s: %s\n", label, text);
        failures++;
    }
    free(ctx);
}

int main(void)
{
    void* lib = dlopen("/System/Library/PrivateFrameworks/CoreUtils.framework/CoreUtils", RTLD_NOW);
    if (!lib) {
        printf("FAIL: %s\n", dlerror());
        return 1;
    }
    const Descriptor* d = dlsym(lib, "kCryptoHashDescriptor_SHA512");
    if (!d) {
        printf("FAIL: kCryptoHashDescriptor_SHA512 is not exported\n");
        return 1;
    }
    if (d->digestLength != 64 || d->blockLength != 128) {
        printf("FAIL: the descriptor reports a wrong digest or block length\n");
        return 1;
    }

    check(d, "abc", "abc", 1, 3,
        "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f");
    check(d, "abc, byte by byte", "abc", 1, 1,
        "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f");
    check(d, "empty message", "", 1, 1,
        "cf83e1357eefb8bdf1542850d66d8007d620e4050b5715dc83f4a921d36ce9ce47d0d13c5d85f2b0ff8318d2877eec2f63b931bd47417a81a538327af927da3e");
    check(d, "448 bits", "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 1, 5,
        "204a8fc6dda82f0a0ced7beb8e08a41657c16ef468b228a8279be331a703c33596fd15c13b1b07f9aa1d3bea57789ca031ad85c7a71dd70354ec631238ca3445");
    check(d, "896 bits", "abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmnoijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu", 1, 7,
        "8e959b75dae313da8cf4f72814fc143f8f7779c6eb9f7fa17299aeadb6889018501d289e4900f7e4331b99dec4b5433ac7d329eeb6dd26545e96e55b874be909");
    {
        char* a = malloc(1000001);
        memset(a, 'a', 1000000);
        a[1000000] = 0;
        check(d, "one million 'a'", a, 1, 1000000,
            "e718483d0ce769644e2e42c7bc15b4638e1f98b13b2044285632a803afa973ebde0ff244877ea60a4cb0432ce577c31beb009c5c2c49aa2e4eadb217ad8cc09b");
        free(a);
    }
    return failures ? 1 : (printf("PASS: kCryptoHashDescriptor_SHA512\n"), 0);
}
