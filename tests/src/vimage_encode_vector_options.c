// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests for the vImageEncodeVectorOptions functions, which macOS exports without a public declaration. Every expected
// value is what macOS 15.8.4 (arm64 and x86_64) returned to a black-box probe; this pins the QUIRK in
// vImageEncodeVectorOptions.c. The probe's values are used as they are: larger and negative ones were not observed.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#ifdef __APPLE__
#include <malloc/malloc.h>
#endif

extern void *vImageEncodeVectorOptionsCreate(void);
extern void vImageEncodeVectorOptionsSetQuantization(void *options, int quantization);
extern void vImageEncodeVectorOptionsFree(void *options);

enum { OPTIONS_SIZE = 16 };

static int g_failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void testCreate(void) {
    static const uint8_t zero[OPTIONS_SIZE];
    void *first = vImageEncodeVectorOptionsCreate(), *second = vImageEncodeVectorOptionsCreate();
    CHECK(first != NULL && second != NULL && first != second);
    if (first)
        CHECK(memcmp(first, zero, sizeof(zero)) == 0);
#ifdef __APPLE__
    CHECK(malloc_size(first) == OPTIONS_SIZE);
#endif
    vImageEncodeVectorOptionsFree(first);
    vImageEncodeVectorOptionsFree(second);
}

static void testSetQuantization(void) {
    static const struct {
        int value;
        uint8_t bytes[OPTIONS_SIZE];
    } rows[] = {
        { 0, { 0x00 } }, { 1, { 0x01 } }, { 2, { 0x02 } }, { 4, { 0x04 } }, { 8, { 0x08 } },
        { 10, { 0x0a } }, { 16, { 0x10 } }, { 255, { 0xff } }, { 1000, { 0xe8, 0x03 } },
    };
    for (size_t i = 0; i < sizeof(rows) / sizeof(*rows); i++) {
        void *options = vImageEncodeVectorOptionsCreate();
        CHECK(options != NULL);
        if (!options)
            return;
        vImageEncodeVectorOptionsSetQuantization(options, rows[i].value);
        CHECK(memcmp(options, rows[i].bytes, OPTIONS_SIZE) == 0);
        vImageEncodeVectorOptionsFree(options);
    }
}

static void testFree(void) {
    vImageEncodeVectorOptionsFree(NULL);
}

int main(void) {
    testCreate();
    testSetQuantization();
    testFree();
    if (g_failures == 0)
        printf("PASS\n");
    return g_failures != 0;
}
