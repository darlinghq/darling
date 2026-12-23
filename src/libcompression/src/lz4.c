// Copyright (C) 2026 Lubos Dolezel
// The LZ4 stream layout of libcompression (COMPRESSION_LZ4): a sequence of blocks, each introduced by a four byte tag.
//   "bv41", uint32 uncompressed size, uint32 compressed size, an LZ4 block of that many bytes
//   "bv4-", uint32 size, that many bytes stored as they are
//   "bv4$"  the end of the stream
// All sizes are little endian. The layout was found by looking at streams written by macOS (black-box observation of
// compression_encode_buffer, probe data1.m of batch11b: 64 KiB blocks, an incompressible block stored with "bv4-",
// the end tag alone for empty input). The LZ4 block coding itself is the public format description
// (https://github.com/lz4/lz4/blob/dev/doc/lz4_Block_format.md): sequences of a token (high nibble the literal count,
// low nibble the match length minus four, a nibble of 15 continues in following bytes of 255 that add up), the
// literals, a two byte little endian offset and the continued match length; the last sequence holds literals only.
// COMPRESSION_LZ4_RAW is one such block without the tags and sizes.
// This file is an original implementation of that description.

#include "lz4.h"

#include <stdint.h>
#include <string.h>

#define HASH_BITS 12
#define MIN_MATCH 4
#define MAX_OFFSET 65535
// A format rule of the block coding: the last match starts at least 12 bytes before the end and the last 5 bytes are
// literals.
#define LAST_LITERALS 5
#define MATCH_FLIMIT 12

static void
store32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t) v;
    p[1] = (uint8_t) (v >> 8);
    p[2] = (uint8_t) (v >> 16);
    p[3] = (uint8_t) (v >> 24);
}

static uint32_t
load32(const uint8_t *p) {
    return (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24);
}

static unsigned
hash4(uint32_t sequence) {
    return (sequence * 2654435761u) >> (32 - HASH_BITS);
}

// Writes the extension bytes of a length whose nibble is 15; returns the new output position or 0 when it does not fit.
static uint8_t *
write_length(uint8_t *out, const uint8_t *out_end, size_t length) {
    while (length >= 255) {
        if (out >= out_end)
            return NULL;
        *out++ = 255;
        length -= 255;
    }
    if (out >= out_end)
        return NULL;
    *out++ = (uint8_t) length;
    return out;
}

// Writes a sequence of literals followed by a match (match_length 0: the last sequence, literals only).
static uint8_t *
write_sequence(uint8_t *out, const uint8_t *out_end, const uint8_t *literals, size_t literal_count,
               size_t offset, size_t match_length) {
    if (out >= out_end)
        return NULL;
    uint8_t *token = out++;
    size_t match_code = match_length ? match_length - MIN_MATCH : 0;
    *token = (uint8_t) ((literal_count >= 15 ? 15 : literal_count) << 4);
    if (literal_count >= 15 && !(out = write_length(out, out_end, literal_count - 15)))
        return NULL;
    if ((size_t) (out_end - out) < literal_count)
        return NULL;
    memcpy(out, literals, literal_count);
    out += literal_count;
    if (match_length == 0)
        return out;
    if (out_end - out < 2)
        return NULL;
    *out++ = (uint8_t) offset;
    *out++ = (uint8_t) (offset >> 8);
    *token |= (uint8_t) (match_code >= 15 ? 15 : match_code);
    if (match_code >= 15 && !(out = write_length(out, out_end, match_code - 15)))
        return NULL;
    return out;
}

// Codes one block with a greedy search for matches inside the block. Returns the coded size, 0 when it does not fit.
static size_t
encode_block(uint8_t *out, size_t out_size, const uint8_t *in, size_t in_size) {
    uint8_t *out_pos = out;
    const uint8_t *out_end = out + out_size;
    const uint8_t *anchor = in;
    if (in_size >= MATCH_FLIMIT + 1) {
        uint32_t table[1 << HASH_BITS];
        memset(table, 0, sizeof table);
        // Positions are stored plus one so that 0 means "none".
        size_t limit = in_size - MATCH_FLIMIT;
        size_t pos = 0;
        while (pos < limit) {
            uint32_t sequence = load32(in + pos);
            unsigned h = hash4(sequence);
            size_t candidate = table[h];
            table[h] = (uint32_t) (pos + 1);
            if (candidate == 0 || pos - (candidate - 1) > MAX_OFFSET || load32(in + candidate - 1) != sequence) {
                pos++;
                continue;
            }
            size_t match_start = candidate - 1;
            size_t length = MIN_MATCH;
            size_t max_length = in_size - LAST_LITERALS - pos;
            while (length < max_length && in[match_start + length] == in[pos + length])
                length++;
            if (!(out_pos = write_sequence(out_pos, out_end, anchor, (size_t) (in + pos - anchor), pos - match_start, length)))
                return 0;
            pos += length;
            anchor = in + pos;
        }
    }
    out_pos = write_sequence(out_pos, out_end, anchor, (size_t) (in + in_size - anchor), 0, 0);
    return out_pos ? (size_t) (out_pos - out) : 0;
}

size_t
bv4_encode(uint8_t *dst, size_t dst_size, const uint8_t *src, size_t src_size) {
    uint8_t *out = dst;
    uint8_t *out_end = dst + dst_size;
    while (src_size > 0) {
        size_t block = src_size < BV4_BLOCK_SIZE ? src_size : BV4_BLOCK_SIZE;
        if (out_end - out < 12)
            return 0;
        size_t room = (size_t) (out_end - out) - 12;
        size_t coded = encode_block(out + 12, room < block ? room : block, src, block);
        if (coded != 0 && coded < block) {
            memcpy(out, "bv41", 4);
            store32(out + 4, (uint32_t) block);
            store32(out + 8, (uint32_t) coded);
            out += 12 + coded;
        } else {
            // Not smaller: stored as it is.
            if ((size_t) (out_end - out) < 8 + block)
                return 0;
            memcpy(out, "bv4-", 4);
            store32(out + 4, (uint32_t) block);
            memcpy(out + 8, src, block);
            out += 8 + block;
        }
        src += block;
        src_size -= block;
    }
    if (out_end - out < 4)
        return 0;
    memcpy(out, "bv4$", 4);
    return (size_t) (out + 4 - dst);
}

// Decodes one LZ4 block into dst + *written (dst_size is the whole buffer, earlier output may be referenced by
// matches). Returns 1 when done, 0 when malformed, 2 when the buffer ended first (what fits has been written and
// *written is dst_size).
static int
decode_block(uint8_t *dst, size_t dst_size, size_t *written, const uint8_t *in, size_t in_size) {
    const uint8_t *in_end = in + in_size;
    size_t pos = *written;
    for (;;) {
        // The last sequence holds literals only, so a block that stops after a match is cut off.
        if (in >= in_end)
            return 0;
        uint8_t token = *in++;
        size_t literals = token >> 4;
        if (literals == 15) {
            uint8_t more;
            do {
                if (in >= in_end)
                    return 0;
                more = *in++;
                literals += more;
            } while (more == 255);
        }
        if ((size_t) (in_end - in) < literals)
            return 0;
        size_t room = dst_size - pos;
        if (literals > room) {
            memcpy(dst + pos, in, room);
            *written = dst_size;
            return 2;
        }
        memcpy(dst + pos, in, literals);
        pos += literals;
        in += literals;
        if (in == in_end)
            break;
        if (in_end - in < 2)
            return 0;
        size_t offset = (size_t) in[0] | ((size_t) in[1] << 8);
        in += 2;
        if (offset == 0 || offset > pos)
            return 0;
        size_t match = (size_t) (token & 15);
        if (match == 15) {
            uint8_t more;
            do {
                if (in >= in_end)
                    return 0;
                more = *in++;
                match += more;
            } while (more == 255);
        }
        match += MIN_MATCH;
        size_t copy = match > dst_size - pos ? dst_size - pos : match;
        // The copy is byte by byte: a match may overlap its own output.
        for (size_t i = 0; i < copy; i++)
            dst[pos + i] = dst[pos + i - offset];
        pos += copy;
        if (copy < match) {
            *written = dst_size;
            return 2;
        }
    }
    *written = pos;
    return 1;
}

size_t
bv4_decode(uint8_t *dst, size_t dst_size, const uint8_t *src, size_t src_size) {
    size_t written = 0;
    const uint8_t *in = src;
    const uint8_t *in_end = src + src_size;
    for (;;) {
        if (in_end - in < 4)
            return 0;
        if (memcmp(in, "bv4$", 4) == 0)
            return written;
        if (in_end - in < 8)
            return 0;
        uint32_t usize = load32(in + 4);
        if (memcmp(in, "bv4-", 4) == 0) {
            if ((size_t) (in_end - in) - 8 < usize)
                return 0;
            size_t room = dst_size - written;
            size_t copy = usize > room ? room : usize;
            memcpy(dst + written, in + 8, copy);
            written += copy;
            if (copy < usize)
                return dst_size;
            in += 8 + (size_t) usize;
        } else if (memcmp(in, "bv41", 4) == 0) {
            if (in_end - in < 12)
                return 0;
            uint32_t csize = load32(in + 8);
            if ((size_t) (in_end - in) - 12 < csize)
                return 0;
            size_t start = written;
            int status = decode_block(dst, dst_size, &written, in + 12, csize);
            if (status == 0 || (status == 1 && written - start != usize))
                return 0;
            if (status == 2)
                return dst_size;
            in += 12 + (size_t) csize;
        } else {
            return 0;
        }
    }
}

size_t
lz4_raw_encode(uint8_t *dst, size_t dst_size, const uint8_t *src, size_t src_size) {
    // encode_block remembers positions in 32 bits
    if (src_size >= UINT32_MAX)
        return 0;
    return encode_block(dst, dst_size, src, src_size);
}

size_t
lz4_raw_decode(uint8_t *dst, size_t dst_size, const uint8_t *src, size_t src_size) {
    size_t written = 0;
    int status = decode_block(dst, dst_size, &written, src, src_size);
    return status == 0 ? 0 : written;
}

enum { HEADER, STORED, TOKEN, LITERAL_LENGTH, LITERALS, OFFSET_LOW, OFFSET_HIGH, MATCH_LENGTH, MATCH, FAILED };

// Moves count bytes of the current block from the input to the output and into the window.
static void
copy_through(struct bv4_decoder *d, const uint8_t **src, size_t *src_size, uint8_t **dst, size_t *dst_size, size_t count) {
    memcpy(*dst, *src, count);
    for (size_t done = 0; done < count;) {
        size_t at = (size_t) (d->written % sizeof d->window);
        size_t run = sizeof d->window - at < count - done ? sizeof d->window - at : count - done;
        memcpy(d->window + at, *src + done, run);
        d->written += run;
        done += run;
    }
    *src += count;
    *src_size -= count;
    *dst += count;
    *dst_size -= count;
}

static int
decode_stream(struct bv4_decoder *d, const uint8_t **src, size_t *src_size, uint8_t **dst, size_t *dst_size) {
    for (;;) {
        if (d->phase == HEADER) {
            size_t need = 4;
            if (d->header_size >= 4) {
                if (memcmp(d->header, "bv4$", 4) == 0)
                    return 1;
                if (memcmp(d->header, "bv4-", 4) == 0)
                    need = 8;
                else if (memcmp(d->header, "bv41", 4) == 0)
                    need = 12;
                else
                    return -1;
            }
            if (d->header_size < need) {
                if (*src_size == 0)
                    return 0;
                d->header[d->header_size++] = *(*src)++;
                (*src_size)--;
                continue;
            }
            d->header_size = 0;
            d->out_left = load32(d->header + 4);
            d->in_left = need == 12 ? load32(d->header + 8) : d->out_left;
            d->phase = need == 12 ? TOKEN : STORED;
        } else if (d->phase == STORED || d->phase == LITERALS) {
            size_t left = d->phase == STORED ? d->out_left : d->literals;
            size_t count = left < *src_size ? left : *src_size;
            if (count > *dst_size)
                count = *dst_size;
            if (count > 0) {
                copy_through(d, src, src_size, dst, dst_size, count);
                d->in_left -= (uint32_t) count;
                d->out_left -= (uint32_t) count;
            }
            if (d->phase == LITERALS)
                d->literals -= count;
            if (count < left)
                return 0;
            if (d->phase == STORED) {
                d->phase = HEADER;
            } else if (d->in_left > 0) {
                d->phase = OFFSET_LOW;
            } else {
                if (d->out_left != 0)
                    return -1;
                d->phase = HEADER;
            }
        } else if (d->phase == MATCH) {
            while (d->match > 0) {
                if (*dst_size == 0)
                    return 0;
                uint8_t byte = d->window[(d->written - d->offset) % sizeof d->window];
                d->window[d->written++ % sizeof d->window] = byte;
                *(*dst)++ = byte;
                (*dst_size)--;
                d->match--;
            }
            if (d->in_left == 0)
                return -1;
            d->phase = TOKEN;
        } else {
            // The remaining phases read one byte of the block.
            if (d->in_left == 0)
                return -1;
            if (*src_size == 0)
                return 0;
            uint8_t byte = *(*src)++;
            (*src_size)--;
            d->in_left--;
            switch (d->phase) {
            case TOKEN:
                d->literals = byte >> 4;
                d->match = (size_t) (byte & 15) + MIN_MATCH;
                d->phase = d->literals == 15 ? LITERAL_LENGTH : LITERALS;
                break;
            case LITERAL_LENGTH:
                d->literals += byte;
                if (byte != 255)
                    d->phase = LITERALS;
                break;
            case OFFSET_LOW:
                d->offset = byte;
                d->phase = OFFSET_HIGH;
                break;
            case OFFSET_HIGH:
                d->offset |= (size_t) byte << 8;
                if (d->offset == 0 || d->offset > d->written)
                    return -1;
                d->phase = d->match == 15 + MIN_MATCH ? MATCH_LENGTH : MATCH;
                break;
            default:
                d->match += byte;
                if (byte != 255)
                    d->phase = MATCH;
                break;
            }
            // Lengths past the block's size are malformed; checked as they grow, so they cannot overflow.
            if (((d->phase == LITERAL_LENGTH || d->phase == LITERALS)
                 && (d->literals > d->out_left || d->literals > d->in_left))
                || ((d->phase == MATCH_LENGTH || d->phase == MATCH) && d->match > d->out_left))
                return -1;
            if (d->phase == MATCH)
                d->out_left -= (uint32_t) d->match;
        }
    }
}

int
bv4_decode_stream(struct bv4_decoder *d, const uint8_t **src, size_t *src_size, uint8_t **dst, size_t *dst_size) {
    // decode_stream() stops in the middle of a sequence, so going on after an error would read what follows as its rest
    if (d->phase == FAILED)
        return -1;
    int status = decode_stream(d, src, src_size, dst, dst_size);
    if (status < 0)
        d->phase = FAILED;
    return status;
}
