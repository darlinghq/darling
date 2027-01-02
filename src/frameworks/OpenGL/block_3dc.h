// Copyright (C) 2027 Lubos Dolezel
#ifndef BLOCK_3DC_H
#define BLOCK_3DC_H

#include <stdint.h>
#include <string.h>

#define APPLE_3DC_FORMAT 0x8837

// QUIRK: the first half of a 3Dc block is alpha, the second luminance; host drivers read 0x8837, as the LATC2 format,
// the other way round. There is no published text of the extension. Evidence: black-box observation of blocks with one
// value per half on macOS 10.14.4, 26.7.3 and 27.3 (tier 2). Test: opengl_ati_3dc.
static inline void exchange3DcBlocks(void *destination, const void *source, size_t size) {
    unsigned char *out = destination;
    const unsigned char *in = source;
    for (size_t offset = 0; offset + 16 <= size; offset += 16) {
        uint64_t first, second;
        memcpy(&first, in + offset, sizeof(first));
        memcpy(&second, in + offset + 8, sizeof(second));
        memcpy(out + offset, &second, sizeof(second));
        memcpy(out + offset + 8, &first, sizeof(first));
    }
}

#endif
