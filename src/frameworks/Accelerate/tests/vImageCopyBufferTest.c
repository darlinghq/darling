/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */

#include <Accelerate/Accelerate.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while (0)

int main(void)
{
    vImage_Error (*copy)(const vImage_Buffer *, const vImage_Buffer *, size_t, vImage_Flags) =
        dlsym(RTLD_DEFAULT, "vImageCopyBuffer");
    CHECK(copy);

    uint8_t input[36], output[30];
    for (size_t i = 0; i < sizeof(input); ++i)
        input[i] = i + 1;
    memset(output, 0xee, sizeof(output));
    vImage_Buffer src = {input, 3, 3, 12};
    vImage_Buffer dst = {output, 2, 2, 10};
    CHECK(copy(&src, &dst, 3, kvImageDoNotTile) == kvImageNoError);
    CHECK(memcmp(output, input, 6) == 0);
    CHECK(memcmp(output + 10, input + 12, 6) == 0);
    for (size_t i = 6; i < 10; ++i)
        CHECK(output[i] == 0xee && output[i + 10] == 0xee);
    CHECK(output[20] == 0xee);

    dst.width = 4;
    CHECK(copy(&src, &dst, 3, kvImageNoFlags) == kvImageBufferSizeMismatch);
    dst.width = 2;
    dst.height = 4;
    CHECK(copy(&src, &dst, 3, kvImageNoFlags) == kvImageBufferSizeMismatch);

    dst.height = 2;
    dst.rowBytes = 5;
    memset(output, 0xee, sizeof(output));
    CHECK(copy(&src, &dst, 3, kvImageNoFlags) == kvImageNoError);
    CHECK(memcmp(output, input, 5) == 0 && memcmp(output + 5, input + 12, 5) == 0);
    CHECK(output[10] == 0xee);

    memset(output, 0xee, sizeof(output));
    CHECK(copy(&src, &dst, 0, kvImageNoFlags) == kvImageNoError);
    CHECK(output[0] == 0xee && output[5] == 0xee);
    dst.height = 0;
    CHECK(copy(&src, &dst, 3, kvImageNoFlags) == kvImageNoError);
    CHECK(output[0] == 0xee && output[5] == 0xee);

    puts("PASS vImage buffer copy");
    return 0;
}
