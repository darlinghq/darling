// Copyright (C) 2026 Lubos Dolezel
#ifndef LIBCOMPRESSION_LZ4_H
#define LIBCOMPRESSION_LZ4_H

#include <stddef.h>
#include <stdint.h>

// The "bv4" block stream of COMPRESSION_LZ4. Both return the number of bytes written; bv4_encode 0 when the output does
// not fit, bv4_decode 0 for a malformed stream and dst_size when the output is cut off.
size_t bv4_encode(uint8_t *dst, size_t dst_size, const uint8_t *src, size_t src_size);
size_t bv4_decode(uint8_t *dst, size_t dst_size, const uint8_t *src, size_t src_size);

// The raw LZ4 block format (COMPRESSION_LZ4_RAW): one block without any header. Return values as above;
// lz4_raw_encode also returns 0 for an input of 4 GiB - 1 bytes or more.
size_t lz4_raw_encode(uint8_t *dst, size_t dst_size, const uint8_t *src, size_t src_size);
size_t lz4_raw_decode(uint8_t *dst, size_t dst_size, const uint8_t *src, size_t src_size);

#define BV4_BLOCK_SIZE 65536
// The largest stream bv4_encode writes for one block: the block's header, its bytes and the end tag.
#define BV4_BLOCK_BOUND (BV4_BLOCK_SIZE + 16)

// Decoding a "bv4" stream in pieces. Starts zeroed.
struct bv4_decoder {
    int phase;
    uint8_t header[12];
    size_t header_size;
    uint32_t in_left, out_left;     // what remains of the current block
    size_t literals, match, offset;
    uint64_t written;
    uint8_t window[65536];          // the last output, for matches
};

// Decodes as much as the two buffers allow and advances them. Returns 1 at the end of the stream, 0 when it needs more
// input or output room, -1 for a malformed stream.
int bv4_decode_stream(struct bv4_decoder *d, const uint8_t **src, size_t *src_size, uint8_t **dst, size_t *dst_size);

#endif
