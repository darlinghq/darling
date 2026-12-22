// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests for vImage's conversions between 10-bit RGB and ARGB pixels: arguments, flags, errors, permute maps, buffer
// bounds, in-place use and where this differs from Apple on purpose. The expected values follow guest probe G-XM60
// (Apple's library on arm64).
// Marker: vimage_10bit_c41e.
#include <Accelerate/Accelerate.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static int g_failures;
static const char *g_name = "";

#define CHECK(cond) do { if (!(cond)) { \
        if (g_failures++ < 100) printf("FAIL %s line %d: %s\n", g_name, __LINE__, #cond); } } while (0)

enum { T8, TQ12, T16U, TF, TH };
enum { RGBA, XRGB, ARGB };

static const size_t ELEMENT[] = { 1, 2, 2, 4, 2 };

typedef struct {
    int32_t lo, hi, outMin, outMax;
    const uint8_t *map;
    vImage_Flags flags;
    uint32_t alpha;     // XRGB2101010 sources; the bits of the float for FFFF and 16F
} Args;

typedef vImage_Error (*call_t)(const vImage_Buffer *, const vImage_Buffer *, const Args *);

static float float_of(uint32_t bits) {
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

#define TO_ARGB(n) static vImage_Error call_##n(const vImage_Buffer *s, const vImage_Buffer *d, const Args *a) { \
        return vImageConvert_##n(s, d, a->lo, a->hi, a->map, a->flags); }
#define XRGB_TO_ARGB(n, value) static vImage_Error call_##n(const vImage_Buffer *s, const vImage_Buffer *d, \
                                                           const Args *a) { \
        return vImageConvert_##n(s, value, d, a->lo, a->hi, a->map, a->flags); }
#define FROM_ARGB(n) TO_ARGB(n)
#define FROM_Q12(n) static vImage_Error call_##n(const vImage_Buffer *s, const vImage_Buffer *d, const Args *a) { \
        return vImageConvert_##n(s, d, a->lo, a->hi, a->outMin, a->outMax, a->map, a->flags); }

TO_ARGB(RGBA1010102ToARGB8888)
TO_ARGB(RGBA1010102ToARGB16Q12)
TO_ARGB(RGBA1010102ToARGB16U)
TO_ARGB(ARGB2101010ToARGB8888)
TO_ARGB(ARGB2101010ToARGB16Q12)
TO_ARGB(ARGB2101010ToARGB16U)
TO_ARGB(ARGB2101010ToARGBFFFF)
TO_ARGB(ARGB2101010ToARGB16F)
XRGB_TO_ARGB(XRGB2101010ToARGB8888, (Pixel_8)a->alpha)
XRGB_TO_ARGB(XRGB2101010ToARGB16Q12, (int16_t)a->alpha)
XRGB_TO_ARGB(XRGB2101010ToARGB16U, (uint16_t)a->alpha)
XRGB_TO_ARGB(XRGB2101010ToARGBFFFF, float_of(a->alpha))
XRGB_TO_ARGB(XRGB2101010ToARGB16F, float_of(a->alpha))
FROM_ARGB(ARGB8888ToRGBA1010102)
FROM_ARGB(ARGB8888ToXRGB2101010)
FROM_ARGB(ARGB8888ToARGB2101010)
FROM_ARGB(ARGB16UToRGBA1010102)
FROM_ARGB(ARGB16UToXRGB2101010)
FROM_ARGB(ARGB16UToARGB2101010)
FROM_ARGB(ARGBFFFFToXRGB2101010)
FROM_ARGB(ARGBFFFFToARGB2101010)
FROM_Q12(ARGB16Q12ToRGBA1010102)
FROM_Q12(ARGB16Q12ToXRGB2101010)
FROM_Q12(ARGB16Q12ToARGB2101010)

typedef struct {
    const char *name;
    call_t call;
    int packed, type, toARGB;
} Function;

static const Function FUNCTIONS[] = {
    { "RGBA1010102ToARGB8888", call_RGBA1010102ToARGB8888, RGBA, T8, 1 },
    { "ARGB8888ToRGBA1010102", call_ARGB8888ToRGBA1010102, RGBA, T8, 0 },
    { "RGBA1010102ToARGB16Q12", call_RGBA1010102ToARGB16Q12, RGBA, TQ12, 1 },
    { "ARGB16Q12ToRGBA1010102", call_ARGB16Q12ToRGBA1010102, RGBA, TQ12, 0 },
    { "RGBA1010102ToARGB16U", call_RGBA1010102ToARGB16U, RGBA, T16U, 1 },
    { "ARGB16UToRGBA1010102", call_ARGB16UToRGBA1010102, RGBA, T16U, 0 },
    { "XRGB2101010ToARGB8888", call_XRGB2101010ToARGB8888, XRGB, T8, 1 },
    { "ARGB8888ToXRGB2101010", call_ARGB8888ToXRGB2101010, XRGB, T8, 0 },
    { "XRGB2101010ToARGB16Q12", call_XRGB2101010ToARGB16Q12, XRGB, TQ12, 1 },
    { "ARGB16Q12ToXRGB2101010", call_ARGB16Q12ToXRGB2101010, XRGB, TQ12, 0 },
    { "XRGB2101010ToARGB16U", call_XRGB2101010ToARGB16U, XRGB, T16U, 1 },
    { "ARGB16UToXRGB2101010", call_ARGB16UToXRGB2101010, XRGB, T16U, 0 },
    { "XRGB2101010ToARGBFFFF", call_XRGB2101010ToARGBFFFF, XRGB, TF, 1 },
    { "ARGBFFFFToXRGB2101010", call_ARGBFFFFToXRGB2101010, XRGB, TF, 0 },
    { "XRGB2101010ToARGB16F", call_XRGB2101010ToARGB16F, XRGB, TH, 1 },
    { "ARGB2101010ToARGB8888", call_ARGB2101010ToARGB8888, ARGB, T8, 1 },
    { "ARGB8888ToARGB2101010", call_ARGB8888ToARGB2101010, ARGB, T8, 0 },
    { "ARGB2101010ToARGB16Q12", call_ARGB2101010ToARGB16Q12, ARGB, TQ12, 1 },
    { "ARGB16Q12ToARGB2101010", call_ARGB16Q12ToARGB2101010, ARGB, TQ12, 0 },
    { "ARGB2101010ToARGB16U", call_ARGB2101010ToARGB16U, ARGB, T16U, 1 },
    { "ARGB16UToARGB2101010", call_ARGB16UToARGB2101010, ARGB, T16U, 0 },
    { "ARGB2101010ToARGBFFFF", call_ARGB2101010ToARGBFFFF, ARGB, TF, 1 },
    { "ARGBFFFFToARGB2101010", call_ARGBFFFFToARGB2101010, ARGB, TF, 0 },
    { "ARGB2101010ToARGB16F", call_ARGB2101010ToARGB16F, ARGB, TH, 1 },
};

#define COUNT (sizeof(FUNCTIONS) / sizeof(FUNCTIONS[0]))

// ---- the probe's random number generator ----
static uint64_t g_state;

static void seed(uint64_t s) {
    g_state = 0x9e3779b97f4a7c15ULL ^ (s * 0x2545f4914f6cdd1dULL);
}

static uint32_t random32(void) {
    g_state ^= g_state << 13;
    g_state ^= g_state >> 7;
    g_state ^= g_state << 17;
    return (uint32_t)(g_state >> 16);
}

static size_t pixel_size(const Function *f, int source) {
    return source == f->toARGB ? 4 : 4 * ELEMENT[f->type];
}

static Args default_args(const Function *f) {
    static const uint32_t ALPHA[] = { 200, 3000, 40000, 0x3e800000, 0x3e800000 };
    Args a = { 0, 1023, 0, 1023, NULL, kvImageDoNotTile, ALPHA[f->type] };
    return a;
}

// ---- small buffers ----
#define SLOT 4096

static void small_source(const Function *f, uint8_t *src) {
    seed(65);
    for (size_t o = 0; o < SLOT; o++)
        src[o] = (uint8_t)random32();
    if (f->type == TF && !f->toARGB)
        for (size_t o = 0; o + 4 <= SLOT; o += 4) {
            float v = (float)(random32() & 1023) / 1023.0f;
            memcpy(src + o, &v, 4);
        }
}

// Buffers that end at an inaccessible page: nothing may be read or written past the last pixel.
static void test_bounds(const Function *f) {
    const size_t page = (size_t)sysconf(_SC_PAGESIZE);
    uint8_t *map = mmap(NULL, 4 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    CHECK(map != MAP_FAILED);
    if (map == MAP_FAILED)
        return;
    CHECK(mprotect(map + page, page, PROT_NONE) == 0);
    CHECK(mprotect(map + 3 * page, page, PROT_NONE) == 0);
    const size_t in = pixel_size(f, 1), out = pixel_size(f, 0);
    const Args a = default_args(f);
    for (size_t width = 1; width <= 17; width++) {
        vImage_Buffer s = { map + page - 2 * width * in, 2, width, width * in };
        vImage_Buffer d = { map + 3 * page - 2 * width * out, 2, width, width * out };
        CHECK(f->call(&s, &d, &a) == kvImageNoError);
    }
    munmap(map, 4 * page);
}

// All 256 permute maps against the result without one: to ARGB out[c] = result[map[c]], else in[c] = src[map[c]].
static void test_permute(const Function *f) {
    enum { W = 8, H = 2, BYTES = W * H * 16 };
    uint8_t src[BYTES], moved[BYTES], plain[BYTES], dst[BYTES], want[BYTES];
    const size_t in = pixel_size(f, 1), out = pixel_size(f, 0), element = ELEMENT[f->type];
    seed(63);
    for (size_t o = 0; o < BYTES; o++)
        src[o] = (uint8_t)random32();
    if (f->type == TF && !f->toARGB)
        for (size_t o = 0; o + 4 <= BYTES; o += 4) {
            float v = (float)(random32() & 1023) / 1023.0f;
            memcpy(src + o, &v, 4);
        }
    vImage_Buffer s = { src, H, W, W * in }, d = { plain, H, W, W * out };
    Args a = default_args(f);
    CHECK(f->call(&s, &d, &a) == kvImageNoError);
    for (int m = 0; m < 256; m++) {
        const uint8_t map[4] = { m >> 6, (m >> 4) & 3, (m >> 2) & 3, m & 3 };
        a.map = map;
        s.data = src, d.data = dst;
        CHECK(f->call(&s, &d, &a) == kvImageNoError);
        if (f->toARGB) {
            for (size_t p = 0; p < W * H; p++)
                for (int c = 0; c < 4; c++)
                    memcpy(want + (p * 4 + c) * element, plain + (p * 4 + map[c]) * element, element);
        } else {
            for (size_t p = 0; p < W * H; p++)
                for (int c = 0; c < 4; c++)
                    memcpy(moved + (p * 4 + c) * element, src + (p * 4 + map[c]) * element, element);
            a.map = NULL;
            s.data = moved, d.data = want;
            CHECK(f->call(&s, &d, &a) == kvImageNoError);
        }
        CHECK(memcmp(dst, want, W * H * out) == 0);
    }
}

// Which flags are known, and which errors win.
static void test_errors(const Function *f) {
    static uint8_t src[SLOT], dst[SLOT], clean[SLOT];
    const size_t in = pixel_size(f, 1), out = pixel_size(f, 0);
    const int rgba8 = f->packed == RGBA && f->type == T8;
    const int anyRange = rgba8 || (f->type == TQ12 && (f->packed == RGBA || !f->toARGB));
    vImage_Flags known = kvImageDoNotTile | kvImageGetTempBufferSize;
    if ((f->type == T8 && (f->toARGB || f->packed == RGBA)) || (f->type == T16U && f->toARGB && f->packed == RGBA))
        known |= kvImagePrintDiagnosticsToConsole;
    if (f->type >= TF)
        known |= kvImageDoNotClamp;
    small_source(f, src);
    memset(clean, 0xaa, SLOT);
    memset(dst, 0xaa, SLOT);

    const vImage_Buffer s = { src, 4, 12, 12 * in }, d = { dst, 4, 12, 12 * out };
    vImage_Buffer taller = d, larger = d, empty = d, noData = d, noSource = s;
    larger.width = 13;
    taller.height = 5;
    empty.width = 0;
    noData.data = NULL;
    noSource.data = NULL;
    const Args good = default_args(f);
    Args a = good;
#define UNTOUCHED(call, error) do { CHECK((call) == (error)); CHECK(memcmp(dst, clean, SLOT) == 0); } while (0)

    for (int bit = 0; bit < 32; bit++) {
        a.flags = (vImage_Flags)1 << bit;
        if (known & a.flags) {
            CHECK(f->call(&s, &d, &a) == kvImageNoError);
            memset(dst, 0xaa, SLOT);
        } else {
            UNTOUCHED(f->call(&s, &d, &a), kvImageUnknownFlagsBit);
        }
    }

    // NULL pointers first, then the size, the flags, the arguments, the flag that asks for a size, the empty image
    a = good;
    UNTOUCHED(f->call(NULL, &d, &a), kvImageNullPointerArgument);
    UNTOUCHED(f->call(&s, NULL, &a), kvImageNullPointerArgument);
    a.flags = 0x40000000;
    a.lo = a.hi = 500;
    UNTOUCHED(f->call(&s, &larger, &a), kvImageRoiLargerThanInputBuffer);
    UNTOUCHED(f->call(&s, &taller, &a), kvImageRoiLargerThanInputBuffer);
    UNTOUCHED(f->call(&s, &d, &a), kvImageUnknownFlagsBit);
    a.flags = kvImageGetTempBufferSize;
    UNTOUCHED(f->call(&s, &d, &a), kvImageInvalidParameter);
    UNTOUCHED(f->call(&s, &empty, &a), kvImageInvalidParameter);
    a = good;
    a.flags |= kvImageGetTempBufferSize;
    UNTOUCHED(f->call(&s, &noData, &a), 0);
    UNTOUCHED(f->call(&noSource, &d, &a), 0);
    a = good;
    UNTOUCHED(f->call(&noSource, &empty, &a), kvImageNoError);
    UNTOUCHED(f->call(&noSource, &d, &a), kvImageNullPointerArgument);
    UNTOUCHED(f->call(&s, &noData, &a), kvImageNullPointerArgument);

    a.lo = 940, a.hi = 64;
    UNTOUCHED(f->call(&s, &d, &a), kvImageInvalidParameter);
    a = good;
    a.lo = INT32_MIN, a.hi = INT32_MAX;
    CHECK(f->call(&s, &d, &a) == (anyRange ? kvImageNoError : kvImageInvalidParameter));
    a.lo = INT32_MAX - 1;
    CHECK(f->call(&s, &d, &a) == (anyRange && !rgba8 ? kvImageNoError : kvImageInvalidParameter));
    // nothing is left of these once limited to 0...1023; not probed
    a.lo = 1023, a.hi = 2000;
    CHECK(f->call(&s, &d, &a) == (anyRange && !rgba8 ? kvImageNoError : kvImageInvalidParameter));
    a.lo = -2000, a.hi = 0;
    CHECK(f->call(&s, &d, &a) == (anyRange && !rgba8 ? kvImageNoError : kvImageInvalidParameter));
    a = good;
    a.outMin = 800, a.outMax = 200;
    CHECK(f->call(&s, &d, &a) == (f->type == TQ12 && !f->toARGB ? kvImageInvalidParameter : kvImageNoError));
    memset(dst, 0xaa, SLOT);

    static const uint8_t bad[4][4] = { { 4, 1, 2, 3 }, { 0, 1, 2, 255 }, { 1, 1, 1, 4 }, { 128, 0, 0, 0 } };
    for (int i = 0; i < 4; i++) {
        a = good;
        a.map = bad[i];
        UNTOUCHED(f->call(&s, &d, &a), kvImageInvalidParameter);
        // the two 8-bit RGBA1010102 functions look at the map after these returns
        UNTOUCHED(f->call(&s, &empty, &a), rgba8 ? kvImageNoError : kvImageInvalidParameter);
        a.flags |= kvImageGetTempBufferSize;
        UNTOUCHED(f->call(&s, &d, &a), rgba8 ? kvImageNoError : kvImageInvalidParameter);
    }
#undef UNTOUCHED
}

// The conversions that keep the pixel size work in place.
static void test_in_place(const Function *f) {
    static uint8_t src[SLOT], separate[SLOT], buffer[SLOT];
    if (f->type != T8)
        return;
    small_source(f, src);
    const Args a = default_args(f);
    for (size_t rowBytes = 48; rowBytes <= 56; rowBytes += 8) {
        vImage_Buffer s = { src, 4, 12, 56 }, d = { separate, 4, 12, 56 };
        CHECK(f->call(&s, &d, &a) == kvImageNoError);
        memcpy(buffer, src, SLOT);
        s.data = d.data = buffer;
        d.rowBytes = rowBytes;
        CHECK(f->call(&s, &d, &a) == kvImageNoError);
        for (size_t y = 0; y < 4; y++)
            CHECK(memcmp(buffer + y * rowBytes, separate + y * 56, 48) == 0);
    }
}

// The alpha argument of the XRGB2101010 sources.
static void test_alpha_argument(void) {
    g_name = "alpha argument";
    const uint32_t word = 0;
    const vImage_Buffer s = { (void *)&word, 1, 1, 4 };
    uint32_t pixel[4];
    const vImage_Buffer d = { pixel, 1, 1, 16 };

    static const uint32_t given[] = { 0, 0xbf800000, 0x40000000, 0x3f000000, 0x7fc00000, 0x7f800000, 0xff800000 };
    static const uint32_t asFloat[] = { 0, 0, 0x3f800000, 0x3f000000, 0x7fc00000, 0x3f800000, 0 };
    static const uint16_t asHalf[] = { 0, 0, 0x3c00, 0x3800, 0x7e00, 0x3c00, 0 };
    for (int i = 0; i < 7; i++) {
        CHECK(vImageConvert_XRGB2101010ToARGBFFFF(&s, float_of(given[i]), &d, 0, 1023, NULL, 0) == kvImageNoError);
        CHECK(pixel[0] == asFloat[i]);
        CHECK(vImageConvert_XRGB2101010ToARGB16F(&s, float_of(given[i]), &d, 0, 1023, NULL, 0) == kvImageNoError);
        CHECK((uint16_t)pixel[0] == asHalf[i]);
    }
    // not probed: the header says kvImageDoNotClamp stops the clamping
    CHECK(vImageConvert_XRGB2101010ToARGBFFFF(&s, 2.0f, &d, 0, 1023, NULL, kvImageDoNotClamp) == kvImageNoError);
    CHECK(pixel[0] == 0x40000000);
    CHECK(vImageConvert_XRGB2101010ToARGB16F(&s, 2.0f, &d, 0, 1023, NULL, kvImageDoNotClamp) == kvImageNoError);
    CHECK((uint16_t)pixel[0] == 0x4000);

    CHECK(vImageConvert_XRGB2101010ToARGB8888(&s, 254, &d, 0, 1023, NULL, 0) == kvImageNoError);
    CHECK((uint8_t)pixel[0] == 254);
    CHECK(vImageConvert_XRGB2101010ToARGB16Q12(&s, -32768, &d, 0, 1023, NULL, 0) == kvImageNoError);
    CHECK((uint16_t)pixel[0] == 0x8000);
    CHECK(vImageConvert_XRGB2101010ToARGB16U(&s, 65534, &d, 0, 1023, NULL, 0) == kvImageNoError);
    CHECK((uint16_t)pixel[0] == 65534);
}

// Where Apple's results are not copied.
static void test_differences(void) {
    g_name = "differences";
    // opaque alpha with the video range: Apple gives 4095
    const uint32_t opaque = 3u << 30;
    const vImage_Buffer s = { (void *)&opaque, 1, 1, 4 };
    int16_t q[4];
    const vImage_Buffer qd = { q, 1, 1, 8 };
    CHECK(vImageConvert_ARGB2101010ToARGB16Q12(&s, &qd, 64, 940, NULL, 0) == kvImageNoError);
    CHECK(q[0] == 4096);

    // limits outside the field: Apple ORs the excess into the neighbouring fields
    const int16_t extremes[4] = { 0, 32767, -32768, 0 };
    const vImage_Buffer es = { (void *)extremes, 1, 1, 8 };
    uint32_t word;
    const vImage_Buffer wd = { &word, 1, 1, 4 };
    CHECK(vImageConvert_ARGB16Q12ToARGB2101010(&es, &wd, 0, 1023, -5, 5000, NULL, 0) == kvImageNoError);
    CHECK(word == 1023u << 20);

    // floats beyond int32 once rangeMin is added, +inf included: Apple wraps them to rangeMin, or 0 unclamped
    const float special[4] = { INFINITY, INFINITY, -INFINITY, NAN };
    const vImage_Buffer fs = { (void *)special, 1, 1, 16 };
    for (int noClamp = 0; noClamp < 2; noClamp++) {
        const vImage_Flags flags = noClamp ? kvImageDoNotClamp : 0;
        CHECK(vImageConvert_ARGBFFFFToARGB2101010(&fs, &wd, 64, 940, NULL, flags) == kvImageNoError);
        const uint32_t low = noClamp ? 0 : 64, high = noClamp ? 1023 : 940;
        CHECK(word == (3u << 30 | high << 20 | low << 10 | 64));
    }
    const float huge[4] = { 1e30f, 1e30f, -1e30f, 0.5f };
    const vImage_Buffer hs = { (void *)huge, 1, 1, 16 };
    CHECK(vImageConvert_ARGBFFFFToARGB2101010(&hs, &wd, 64, 940, NULL, 0) == kvImageNoError);
    CHECK(word == (3u << 30 | 940u << 20 | 64u << 10 | 502));
}

int main(void) {
    for (size_t i = 0; i < COUNT; i++) {
        const Function *f = &FUNCTIONS[i];
        g_name = f->name;
        test_bounds(f);
        test_permute(f);
        test_errors(f);
        test_in_place(f);
    }
    test_alpha_argument();
    test_differences();
    printf("vimage_10bit_c41e: %s (%d failures)\n", g_failures ? "FAILED" : "PASS", g_failures);
    return g_failures ? 1 : 0;
}
