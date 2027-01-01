//
//  main.c
//  pbzx
//
//  Created by PHPdev32 on 6/20/14.
//  Licensed under GPLv3, full text at http://www.gnu.org/licenses/gpl-3.0.txt
//

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <xar/xar.h>
#include <lzma.h>
#define min(A,B) ({ __typeof__(A) __a = (A); __typeof__(B) __b = (B); __a < __b ? __a : __b; })
#define err(c, m) if (c) { fprintf(stderr, m"\n"); exit(__COUNTER__ + 1); }
#define XBSZ 4 * 1024
#define ZBSZ 1024 * XBSZ

// Returns 0 if the stream had already ended, so that nothing was read
static inline int xar_read_or_end(char *buffer, uint32_t size, xar_stream *stream) {
    stream->next_out = buffer;
    stream->avail_out = size;
    while (stream->avail_out) {
        int32_t status = xar_extract_tostream(stream);
        if (status == XAR_STREAM_END && stream->avail_out == size)
            return 0;
        err(status != XAR_STREAM_OK, "XAR extraction failure");
    }
    return 1;
}

static inline void xar_read(char *buffer, uint32_t size, xar_stream *stream) {
    err(!xar_read_or_end(buffer, size, stream), "XAR extraction failure");
}

static inline void cpio_out(char *buffer, size_t size) {
    err(fwrite(buffer, 1, size, stdout) != size, "Write failure");
}

static inline uint64_t xar_read_64(xar_stream *stream) {
    char t[8];
    xar_read(t, 8, stream);
    return __builtin_bswap64(*(uint64_t *)t);
}

int main(int argc, const char * argv[])
{
    char xbuf[XBSZ], *zbuf = malloc(ZBSZ);
    xar_t x;
    err(argc < 2, "No file specified");
    err(!(x = xar_open(argv[1], READ)), "XAR open failure");
    xar_iter_t i = xar_iter_new();
    xar_file_t f = xar_file_first(x, i);
    char *path;
    while (strncmp((path = xar_get_path(f)), "Content", 7) && (f = xar_file_next(i)))
        free(path);
    free(path);
    xar_iter_free(i);
    err(!f, "No payload");
    err(xar_verify(x, f) != XAR_STREAM_OK, "File verification failed");
    xar_stream xs;
    err(xar_extract_tostream_init(x, f, &xs) != XAR_STREAM_OK, "XAR init failed");
    xar_read(xbuf, 4, &xs);
    err(strncmp(xbuf, "pbzx", 4), "Not a pbzx stream");
    uint64_t length = 0, flags = xar_read_64(&xs), chunks = 0;
    lzma_stream zs = LZMA_STREAM_INIT;
    for (; flags & 1 << 24; chunks++) {
        // A full last chunk is followed by nothing but the end of the stream
        char header[8];
        if (!xar_read_or_end(header, 8, &xs))
            break;
        flags = __builtin_bswap64(*(uint64_t *)header);
        length = xar_read_64(&xs);
        // Equal sizes mean stored, so an XZ chunk that did not shrink or grow is copied as it is
        char plain = length == flags;
        uint64_t unpacked = 0;
        if (!plain)
            err(lzma_stream_decoder(&zs, UINT64_MAX, LZMA_CONCATENATED) != LZMA_OK, "LZMA init failed");
        xar_read(xbuf, min(XBSZ, length), &xs);
        err(!plain && strncmp(xbuf, "\xfd""7zXZ\0", 6), "Header is not <FD>7zXZ<00>");
        while (length) {
            if (plain)
                cpio_out(xbuf, min(XBSZ, length));
            else {
                zs.next_in = (typeof(zs.next_in))xbuf;
                zs.avail_in = min(XBSZ, length);
                // With LZMA_FINISH on the last block, the loop below only ends at the end of the XZ stream
                lzma_action action = length > XBSZ ? LZMA_RUN : LZMA_FINISH;
                lzma_ret status;
                do {
                    zs.next_out = (typeof(zs.next_out))zbuf;
                    zs.avail_out = ZBSZ;
                    status = lzma_code(&zs, action);
                    err(status != LZMA_OK && status != LZMA_STREAM_END, "LZMA failure");
                    cpio_out(zbuf, ZBSZ - zs.avail_out);
                    unpacked += ZBSZ - zs.avail_out;
                } while (status != LZMA_STREAM_END && (zs.avail_in || action == LZMA_FINISH));
            }
            length -= min(XBSZ, length);
            xar_read(xbuf, min(XBSZ, length), &xs);
        }
        err(!plain && unpacked != flags, "Incomplete chunk or wrong size");
    }
    err(!chunks, "No chunks");
    // libxar just ends the stream early when it cannot read all of the member
    int32_t status;
    do {
        xs.next_out = xbuf;
        xs.avail_out = sizeof(xbuf);
    } while ((status = xar_extract_tostream(&xs)) == XAR_STREAM_OK);
    err(status != XAR_STREAM_END, "XAR extraction failure");
    const char *size;
    err(xar_prop_get(f, "data/size", &size) || !size || strtoull(size, NULL, 10) != xs.total_out, "Payload size mismatch");
    err(fflush(stdout), "Write failure");
    xar_extract_tostream_end(&xs);
    free(zbuf);
    lzma_end(&zs);
    xar_close(x);
    return 0;
}
