// CFLAGS: -framework Accelerate
// vImagePNGDecompressionFilter undoes the filters of the PNG standard (www.w3.org/TR/PNG-Filters.html). The filtered
// images are made here with the standard's formulas for the encoder.
#include <Accelerate/Accelerate.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { HEIGHT = 7, WIDTH = 11, PADDING = 5, MAX_ROW = WIDTH * 16 + PADDING };
static int failures;
#define CHECK(condition, ...) \
    do { if (!(condition)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static int predict(int type, int a, int b, int c) { // a is left, b above, c above and left
    if (type == 0) return 0;
    if (type == 1) return a;
    if (type == 2) return b;
    if (type == 3) return (a + b) / 2;
    int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
    return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}

static void test_filter(uint32_t bits, uint32_t type, size_t first, size_t count) {
    static uint8_t raw[HEIGHT * MAX_ROW], image[HEIGHT * MAX_ROW];
    const size_t length = (WIDTH * bits + 7) / 8, row = length + PADDING, step = (bits + 7) / 8;
    uint32_t random = bits;
    for (size_t i = 0; i < HEIGHT * row; i++)
        raw[i] = image[i] = (random = random * 1664525u + 1013904223u) >> 24;
    for (size_t y = first; y < first + count; y++)
        for (size_t i = 0; i < length; i++) {
            const uint8_t *p = raw + y * row + i;
            int a = i >= step ? p[-(ptrdiff_t)step] : 0, b = y ? p[-(ptrdiff_t)row] : 0;
            int c = y && i >= step ? p[-(ptrdiff_t)(row + step)] : 0;
            image[y * row + i] = (uint8_t)(*p - predict((int)type, a, b, c));
        }
    vImage_Buffer buffer = { image, HEIGHT, WIDTH, row };
    vImage_Error rc = vImagePNGDecompressionFilter(&buffer, first, count, bits, 0, type, kvImageNoFlags);
    CHECK(rc == kvImageNoError, "%u bits, type %u: %zd", bits, type, rc);
    CHECK(!memcmp(raw, image, HEIGHT * row), "%u bits, type %u, lines %zu+%zu: wrong image", bits, type, first, count);
}

static void test_errors(void) { // the codes are Darling's choice; the image must stay as it is
    uint8_t image[2 * 8], before[2 * 8];
    memset(image, 7, sizeof(image));
    memcpy(before, image, sizeof(image));
    vImage_Buffer good = { image, 2, 2, 8 }, none = { NULL, 2, 2, 8 }, narrow = { image, 2, 2, 7 };
    vImage_Buffer wide = { image, 2, SIZE_MAX / 8, 8 };
#define FILTER(buffer, first, count, bits, method, type) \
    vImagePNGDecompressionFilter(buffer, first, count, bits, method, type, kvImageNoFlags)
    CHECK(FILTER(NULL, 0, 2, 32, 0, 1) == kvImageNullPointerArgument, "no buffer");
    CHECK(FILTER(&none, 0, 2, 32, 0, 1) == kvImageNullPointerArgument, "no data");
    CHECK(FILTER(&good, 0, 2, 32, 1, 1) == kvImageInvalidParameter, "filter method 1");
    CHECK(FILTER(&good, 0, 2, 32, 0, 5) == kvImageInvalidParameter, "filter type 5");
    CHECK(FILTER(&good, 0, 2, 0, 0, 1) == kvImageInvalidParameter, "no bits");
    CHECK(FILTER(&wide, 0, 2, 32, 0, 1) == kvImageInvalidParameter, "size overflow");
    CHECK(FILTER(&good, 3, 0, 32, 0, 1) == kvImageRoiLargerThanInputBuffer, "start after the end");
    CHECK(FILTER(&good, 1, 2, 32, 0, 1) == kvImageRoiLargerThanInputBuffer, "too many lines");
    CHECK(FILTER(&narrow, 0, 2, 32, 0, 1) == kvImageInvalidRowBytes, "short rows");
    CHECK(!memcmp(image, before, sizeof(image)), "image changed by a refused call");
}

int main(void) {
    static const uint32_t bits[] = { 1, 2, 4, 8, 16, 24, 32, 48, 64, 128 };
    for (size_t b = 0; b < sizeof(bits) / sizeof(*bits); b++)
        for (uint32_t type = kvImage_PNG_FILTER_VALUE_NONE; type <= kvImage_PNG_FILTER_VALUE_PAETH; type++) {
            test_filter(bits[b], type, 0, HEIGHT);
            test_filter(bits[b], type, 3, 2);
            test_filter(bits[b], type, HEIGHT - 1, 1);
        }
    test_errors();
    printf(failures ? "%d checks failed\n" : "all checks passed\n", failures);
    return failures != 0;
}
