// The buffer functions for LZFSE (the reference lzfse library), ZLIB (a raw
// DEFLATE stream, RFC 1951, without the zlib header and checksum), LZ4 (the
// "bv4" block stream, see lz4.c), LZMA (an .xz stream without a check,
// through liblzma) and BROTLI (RFC 7932, through the brotli library), and the
// stream functions for LZFSE, ZLIB, LZ4, LZMA and BROTLI. The raw LZ4 variant
// (one LZ4 block without headers) has buffer functions only.

#include <brotli/decode.h>
#include <brotli/encode.h>
#include <compression.h>
#include <limits.h>
#include <lzfse.h>
#include "lzfse_internal.h"
#include "lzvn_decode_base.h"
#include <lzma.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#include "lz4.h"

size_t
compression_encode_scratch_buffer_size(compression_algorithm algorithm) {
    if (algorithm == COMPRESSION_LZFSE)
        return lzfse_encode_scratch_size();
    return 0;
}

size_t
compression_decode_scratch_buffer_size(compression_algorithm algorithm) {
    if (algorithm == COMPRESSION_LZFSE)
        return lzfse_decode_scratch_size();
    return 0;
}

// Returns the number of bytes written, or 0 when the output does not fit.
static size_t
zlib_encode(uint8_t *dst, size_t dst_size, const uint8_t *src, size_t src_size) {
    z_stream stream = { 0 };
    if (deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) != Z_OK)
        return 0;
    stream.next_in = (Bytef *) src;
    stream.avail_in = (uInt) src_size;
    stream.next_out = dst;
    stream.avail_out = (uInt) dst_size;
    int status = deflate(&stream, Z_FINISH);
    size_t written = stream.total_out;
    deflateEnd(&stream);
    return status == Z_STREAM_END ? written : 0;
}

// Returns the number of bytes written: all of the output, or dst_size when it
// does not fit; 0 for invalid or incomplete input.
static size_t
zlib_decode(uint8_t *dst, size_t dst_size, const uint8_t *src, size_t src_size) {
    z_stream stream = { 0 };
    if (inflateInit2(&stream, -15) != Z_OK)
        return 0;
    stream.next_in = (Bytef *) src;
    stream.avail_in = (uInt) src_size;
    stream.next_out = dst;
    stream.avail_out = (uInt) dst_size;
    int status = inflate(&stream, Z_FINISH);
    size_t written = stream.total_out;
    inflateEnd(&stream);
    if (status == Z_STREAM_END || (stream.avail_out == 0 && (status == Z_OK || status == Z_BUF_ERROR)))
        return written;
    return 0;
}

// An .xz stream with one block at preset 6 and no integrity check, the form macOS writes (observed: stream flags 0,
// an LZMA2 filter with an 8 MiB dictionary). Returns the number of bytes written, 0 when the output does not fit.
static size_t
lzma_encode(uint8_t *dst, size_t dst_size, const uint8_t *src, size_t src_size) {
    size_t out_pos = 0;
    if (lzma_easy_buffer_encode(6, LZMA_CHECK_NONE, NULL, src, src_size, dst, &out_pos, dst_size) != LZMA_OK)
        return 0;
    return out_pos;
}

// Returns all of the output, 0 for invalid or incomplete input and also when the output does not fit: unlike the other
// algorithms, LZMA gives nothing for a buffer that is too small (QUIRK, observed on macOS 10.14.4 and 26.7.3, tier 2:
// probe trunc.m of batch11b). Test: tests/src/compression_lz4_lzma.c.
static size_t
lzma_decode(uint8_t *dst, size_t dst_size, const uint8_t *src, size_t src_size) {
    lzma_stream stream = LZMA_STREAM_INIT;
    if (lzma_stream_decoder(&stream, UINT64_MAX, 0) != LZMA_OK)
        return 0;
    stream.next_in = src;
    stream.avail_in = src_size;
    stream.next_out = dst;
    stream.avail_out = dst_size;
    lzma_ret status = lzma_code(&stream, LZMA_FINISH);
    size_t written = dst_size - stream.avail_out;
    lzma_end(&stream);
    return status == LZMA_STREAM_END ? written : 0;
}

// The Brotli encoder settings macOS uses, for the buffer and the stream functions: quality 2 and a 4 MiB window
// (observed on macOS 26.7.3: its output for a 20000-byte text is the one these settings give).
#define BROTLI_QUALITY 2
#define BROTLI_WINDOW_BITS 22

// Returns the number of bytes written, or 0 when the output does not fit.
static size_t
brotli_encode(uint8_t *dst, size_t dst_size, const uint8_t *src, size_t src_size) {
    size_t written = dst_size;
    if (!BrotliEncoderCompress(BROTLI_QUALITY, BROTLI_WINDOW_BITS, BROTLI_MODE_GENERIC, src_size, src, &written, dst))
        return 0;
    return written;
}

// Returns all of the output, 0 for invalid or incomplete input and also when the output does not fit, as for LZMA
// (observed on macOS 26.7.3). Test: tests/src/compression_stream_brotli.c.
static size_t
brotli_decode(uint8_t *dst, size_t dst_size, const uint8_t *src, size_t src_size) {
    size_t written = dst_size;
    if (BrotliDecoderDecompress(src_size, src, &written, dst) != BROTLI_DECODER_RESULT_SUCCESS)
        return 0;
    return written;
}

size_t
compression_encode_buffer(uint8_t * __restrict dst_buffer, size_t dst_size,
                          const uint8_t * __restrict src_buffer, size_t src_size,
                          void * __restrict __nullable scratch_buffer,
                          compression_algorithm algorithm) {
    // Empty input still encodes to a valid (empty) stream.
    if (dst_size == 0)
        return 0;
    switch (algorithm) {
    case COMPRESSION_LZFSE:
        return lzfse_encode_buffer(dst_buffer, dst_size, src_buffer, src_size, scratch_buffer);
    case COMPRESSION_ZLIB:
        return zlib_encode(dst_buffer, dst_size, src_buffer, src_size);
    case COMPRESSION_LZ4:
        return bv4_encode(dst_buffer, dst_size, src_buffer, src_size);
    case COMPRESSION_LZ4_RAW:
        return lz4_raw_encode(dst_buffer, dst_size, src_buffer, src_size);
    case COMPRESSION_LZMA:
        return lzma_encode(dst_buffer, dst_size, src_buffer, src_size);
    case COMPRESSION_BROTLI:
        return brotli_encode(dst_buffer, dst_size, src_buffer, src_size);
    default:
        return 0;
    }
}

size_t
compression_decode_buffer(uint8_t * __restrict dst_buffer, size_t dst_size,
                          const uint8_t * __restrict src_buffer, size_t src_size,
                          void * __restrict __nullable scratch_buffer,
                          compression_algorithm algorithm) {
    if (dst_size == 0 || src_size == 0)
        return 0;
    switch (algorithm) {
    case COMPRESSION_LZFSE:
        return lzfse_decode_buffer(dst_buffer, dst_size, src_buffer, src_size, scratch_buffer);
    case COMPRESSION_ZLIB:
        return zlib_decode(dst_buffer, dst_size, src_buffer, src_size);
    case COMPRESSION_LZ4:
        return bv4_decode(dst_buffer, dst_size, src_buffer, src_size);
    case COMPRESSION_LZ4_RAW:
        return lz4_raw_decode(dst_buffer, dst_size, src_buffer, src_size);
    case COMPRESSION_LZMA:
        return lzma_decode(dst_buffer, dst_size, src_buffer, src_size);
    case COMPRESSION_BROTLI:
        return brotli_decode(dst_buffer, dst_size, src_buffer, src_size);
    default:
        return 0;
    }
}

// LZFSE match distances are bounded by LZFSE_ENCODE_MAX_D_VALUE (262139) and LZVN's by 65535.
// Keeping 256 KiB of decoded history behind the write cursor guarantees every back-reference
// stays inside out_buf across sliding output windows.
#define LZFSE_STREAM_HIST 262144
#define LZFSE_STREAM_OUT_CHUNK 65536
#define LZFSE_STREAM_OUT_CAP (LZFSE_STREAM_HIST + LZFSE_STREAM_OUT_CHUNK)
// V2 packs payload sizes in 20 bits (< 1 MiB); V1 blocks with <= 40000 literals and <= 10000
// matches also fit well inside 1 MiB per payload.
#define LZFSE_STREAM_MAX_PAYLOAD (1u << 20)
// 64-bit fse_in_checked_flush64 reads 8 bytes from end - 7 when accum_nbits == 56 (bits == 0),
// reaching 1 byte past the block payload. Keep 8 zeroed slack bytes past in_len.
#define LZFSE_STREAM_IN_SLACK 8
// Longest single LZVN instruction: lrg_l (2-byte op + 271 literal bytes + 1 next-op lookahead).
#define LZFSE_STREAM_LZVN_LOOKAHEAD 274
#define LZFSE_STREAM_ENC_BLOCK 262144
#define LZFSE_STREAM_ENC_OUT_CAP (LZFSE_STREAM_ENC_BLOCK + 65536)

struct lzfse_stream_decode {
    lzfse_decoder_state *dec;
    uint8_t *in_buf;
    size_t in_pos, in_len, in_cap;
    uint8_t *out_buf;
    size_t out_read, out_write, out_cap;
    uint32_t block;
    uint32_t raw_rem;
    uint32_t payload_rem;
    size_t vblock_need;
    lzvn_decoder_state lzvn;
    bool ended;
};

struct lzfse_stream_encode {
    uint8_t *in_buf;
    size_t in_len, in_cap;
    uint8_t *out_buf;
    size_t out_read, out_write, out_cap;
    void *scratch;
    bool emitted_any;
    bool finished;
};

struct lz4_stream_encode {
    uint8_t in_buf[BV4_BLOCK_SIZE];
    size_t in_len;
    uint8_t out_buf[BV4_BLOCK_BOUND];
    size_t out_read, out_write;
    bool finished;
};

// The state of a stream (compression_stream.state).
struct stream_state {
    compression_algorithm algorithm;
    compression_stream_operation operation;
    bool ended; // the last call returned COMPRESSION_STATUS_END
    union {
        z_stream zlib;
        lzma_stream lzma;
        BrotliEncoderState *brotli_encoder;
        BrotliDecoderState *brotli_decoder;
        struct lzfse_stream_decode lzfse_dec;
        struct lzfse_stream_encode lzfse_enc;
        struct bv4_decoder *lz4_dec;
        struct lz4_stream_encode *lz4_enc;
    };
};

compression_status
compression_stream_init(compression_stream * stream,
                        compression_stream_operation operation,
                        compression_algorithm algorithm) {
    if (operation != COMPRESSION_STREAM_ENCODE && operation != COMPRESSION_STREAM_DECODE)
        return COMPRESSION_STATUS_ERROR;
    struct stream_state *state = calloc(1, sizeof(*state));
    if (state == NULL)
        return COMPRESSION_STATUS_ERROR;
    state->algorithm = algorithm;
    state->operation = operation;
    bool encode = operation == COMPRESSION_STREAM_ENCODE;
    bool ok;

    switch (algorithm) {
    case COMPRESSION_LZFSE:
        if (encode) {
            ok = true;
        } else {
            state->lzfse_dec.dec = calloc(1, sizeof(*state->lzfse_dec.dec));
            ok = state->lzfse_dec.dec != NULL;
        }
        break;
    case COMPRESSION_LZ4:
        if (encode)
            ok = (state->lz4_enc = calloc(1, sizeof(*state->lz4_enc))) != NULL;
        else
            ok = (state->lz4_dec = calloc(1, sizeof(*state->lz4_dec))) != NULL;
        break;
    case COMPRESSION_ZLIB:
        // a raw DEFLATE stream at the default level, as the buffer functions write and read it
        ok = (encode ? deflateInit2(&state->zlib, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY)
                     : inflateInit2(&state->zlib, -15)) == Z_OK;
        break;
    case COMPRESSION_LZMA:
        // an .xz stream at preset 6 without a check; the block header has no sizes, as macOS writes it
        // (observed on macOS 26.7.3), and the decoder reads one stream and stops at its end
        state->lzma = (lzma_stream) LZMA_STREAM_INIT;
        ok = (encode ? lzma_easy_encoder(&state->lzma, 6, LZMA_CHECK_NONE)
                     : lzma_stream_decoder(&state->lzma, UINT64_MAX, 0)) == LZMA_OK;
        break;
    case COMPRESSION_BROTLI:
        if (encode) {
            state->brotli_encoder = BrotliEncoderCreateInstance(NULL, NULL, NULL);
            ok = state->brotli_encoder != NULL
                && BrotliEncoderSetParameter(state->brotli_encoder, BROTLI_PARAM_QUALITY, BROTLI_QUALITY)
                && BrotliEncoderSetParameter(state->brotli_encoder, BROTLI_PARAM_LGWIN, BROTLI_WINDOW_BITS);
            if (!ok && state->brotli_encoder != NULL)
                BrotliEncoderDestroyInstance(state->brotli_encoder);
        } else {
            state->brotli_decoder = BrotliDecoderCreateInstance(NULL, NULL, NULL);
            ok = state->brotli_decoder != NULL;
        }
        break;
    default:
        ok = false;
        break;
    }

    if (!ok) {
        free(state);
        return COMPRESSION_STATUS_ERROR;
    }
    stream->state = state;
    return COMPRESSION_STATUS_OK;
}

// zlib and liblzma count in unsigned int and size_t; a call gives zlib at most UINT_MAX bytes of either buffer and
// the caller calls again for the rest.
static uInt
zlib_size(size_t size) {
    return size > UINT_MAX ? UINT_MAX : (uInt) size;
}

static compression_status
zlib_process(struct stream_state *state, compression_stream *stream, bool finalize) {
    z_stream *z = &state->zlib;
    uInt in_size = zlib_size(stream->src_size), out_size = zlib_size(stream->dst_size);
    z->next_in = (Bytef *) stream->src_ptr;
    z->avail_in = in_size;
    z->next_out = stream->dst_ptr;
    z->avail_out = out_size;
    // the caller's input may be only part of what it has (more than UINT_MAX bytes), so it is finished only when all
    // of it is here
    bool all_input = in_size == stream->src_size;
    int status;
    if (state->operation == COMPRESSION_STREAM_ENCODE)
        status = deflate(z, finalize && all_input ? Z_FINISH : Z_NO_FLUSH);
    else
        status = inflate(z, Z_NO_FLUSH);
    size_t consumed = in_size - z->avail_in, produced = out_size - z->avail_out;
    stream->src_ptr += consumed;
    stream->src_size -= consumed;
    stream->dst_ptr += produced;
    stream->dst_size -= produced;

    if (status == Z_STREAM_END) {
        // QUIRK: at the end of a DEFLATE stream the decoder also takes whatever input follows it, unlike the LZMA
        // and Brotli decoders, which leave it to the caller. Not documented; black-box observation on macOS 26.7.3
        // (tier 2). Test: tests/src/compression_stream_brotli.c ("zlib: the decoder takes the input after the end").
        if (state->operation == COMPRESSION_STREAM_DECODE) {
            stream->src_ptr += stream->src_size;
            stream->src_size = 0;
        }
        return COMPRESSION_STATUS_END;
    }
    if (status != Z_OK && status != Z_BUF_ERROR)
        return COMPRESSION_STATUS_ERROR;
    return COMPRESSION_STATUS_OK;
}

static compression_status
lzma_process(struct stream_state *state, compression_stream *stream, bool finalize) {
    lzma_stream *x = &state->lzma;
    x->next_in = stream->src_ptr;
    x->avail_in = stream->src_size;
    x->next_out = stream->dst_ptr;
    x->avail_out = stream->dst_size;
    bool encode = state->operation == COMPRESSION_STREAM_ENCODE;
    lzma_ret status = lzma_code(x, encode && finalize ? LZMA_FINISH : LZMA_RUN);
    stream->src_ptr = x->next_in;
    stream->src_size = x->avail_in;
    stream->dst_ptr = x->next_out;
    stream->dst_size = x->avail_out;

    if (status == LZMA_STREAM_END)
        return COMPRESSION_STATUS_END;
    if (status != LZMA_OK && status != LZMA_BUF_ERROR)
        return COMPRESSION_STATUS_ERROR;
    return COMPRESSION_STATUS_OK;
}

static compression_status
brotli_process(struct stream_state *state, compression_stream *stream, bool finalize) {
    size_t in_size = stream->src_size, out_size = stream->dst_size;
    const uint8_t *in = stream->src_ptr;
    uint8_t *out = stream->dst_ptr;
    compression_status result;

    if (state->operation == COMPRESSION_STREAM_ENCODE) {
        BrotliEncoderOperation op = finalize ? BROTLI_OPERATION_FINISH : BROTLI_OPERATION_PROCESS;
        if (!BrotliEncoderCompressStream(state->brotli_encoder, op, &in_size, &in, &out_size, &out, NULL))
            result = COMPRESSION_STATUS_ERROR;
        else if (BrotliEncoderIsFinished(state->brotli_encoder))
            result = COMPRESSION_STATUS_END;
        else
            result = COMPRESSION_STATUS_OK;
    } else {
        switch (BrotliDecoderDecompressStream(state->brotli_decoder, &in_size, &in, &out_size, &out, NULL)) {
        case BROTLI_DECODER_RESULT_SUCCESS:
            result = COMPRESSION_STATUS_END;
            break;
        case BROTLI_DECODER_RESULT_NEEDS_MORE_INPUT:
        case BROTLI_DECODER_RESULT_NEEDS_MORE_OUTPUT:
            result = COMPRESSION_STATUS_OK;
            break;
        default:
            result = COMPRESSION_STATUS_ERROR;
            break;
        }
    }

    stream->src_ptr = in;
    stream->src_size = in_size;
    stream->dst_ptr = out;
    stream->dst_size = out_size;
    return result;
}

static bool
lzfse_buf_reserve(uint8_t **buf, size_t *cap, size_t cur_len, size_t extra, size_t max_cap) {
    if (extra > SIZE_MAX - cur_len)
        return false;
    size_t need = cur_len + extra;
    if (max_cap != 0 && need > max_cap)
        return false;
    if (need <= *cap)
        return true;
    size_t next = *cap ? *cap : 4096;
    while (next < need) {
        if (next > SIZE_MAX / 2) {
            next = need;
            break;
        }
        next *= 2;
    }
    if (max_cap != 0 && next > max_cap)
        next = max_cap;
    uint8_t *grown = realloc(*buf, next);
    if (grown == NULL)
        return false;
    *buf = grown;
    *cap = next;
    return true;
}

static void
drain_bytes(const uint8_t *buf, size_t *read_pos, size_t write_pos, compression_stream *stream) {
    size_t avail = write_pos - *read_pos;
    if (avail == 0 || stream->dst_size == 0)
        return;
    size_t take = avail < stream->dst_size ? avail : stream->dst_size;
    memcpy(stream->dst_ptr, buf + *read_pos, take);
    *read_pos += take;
    stream->dst_ptr += take;
    stream->dst_size -= take;
}

static bool
lzfse_ensure_decode_out(struct lzfse_stream_decode *d) {
    if (d->out_cap - d->out_write >= 4096)
        return true;
    if (d->out_cap < LZFSE_STREAM_OUT_CAP) {
        size_t next = d->out_cap ? d->out_cap * 2 : 16384;
        if (next > LZFSE_STREAM_OUT_CAP)
            next = LZFSE_STREAM_OUT_CAP;
        uint8_t *grown = realloc(d->out_buf, next);
        if (grown == NULL)
            return false;
        d->out_buf = grown;
        d->out_cap = next;
        return true;
    }
    if (d->out_write > LZFSE_STREAM_HIST) {
        memmove(d->out_buf, d->out_buf + (d->out_write - LZFSE_STREAM_HIST), LZFSE_STREAM_HIST);
        d->out_read = LZFSE_STREAM_HIST;
        d->out_write = LZFSE_STREAM_HIST;
        return true;
    }
    return d->out_write < d->out_cap;
}

// Fill d->in_buf up to want available bytes from stream, compacting dead prefix first and
// keeping LZFSE_STREAM_IN_SLACK zeroed trailing bytes past d->in_len.
// Returns 1 when >= want bytes are available, 0 when more input is needed, -1 on OOM.
static int
lzfse_fill_in(struct lzfse_stream_decode *d, compression_stream *stream, size_t want) {
    size_t avail = d->in_len - d->in_pos;
    if (avail >= want)
        return 1;
    if (d->in_pos > 0) {
        if (avail > 0)
            memmove(d->in_buf, d->in_buf + d->in_pos, avail);
        d->in_pos = 0;
        d->in_len = avail;
        if (d->in_cap - d->in_len >= LZFSE_STREAM_IN_SLACK)
            memset(d->in_buf + d->in_len, 0, LZFSE_STREAM_IN_SLACK);
    }
    size_t need = want - avail;
    size_t take = stream->src_size < need ? stream->src_size : need;
    if (take > 0) {
        if (!lzfse_buf_reserve(&d->in_buf, &d->in_cap, d->in_len, take + LZFSE_STREAM_IN_SLACK, 0))
            return -1;
        memcpy(d->in_buf + d->in_len, stream->src_ptr, take);
        d->in_len += take;
        stream->src_ptr += take;
        stream->src_size -= take;
        memset(d->in_buf + d->in_len, 0, LZFSE_STREAM_IN_SLACK);
    }
    return (d->in_len - d->in_pos) >= want ? 1 : 0;
}

static compression_status
lzfse_decode_process(struct lzfse_stream_decode *d, compression_stream *stream) {
    lzfse_decoder_state *s = d->dec;

    for (;;) {
        drain_bytes(d->out_buf, &d->out_read, d->out_write, stream);
        if (d->out_read < d->out_write)
            return COMPRESSION_STATUS_OK;
        if (d->ended)
            return COMPRESSION_STATUS_END;

        if (d->block == LZFSE_NO_BLOCK_MAGIC) {
            int got = lzfse_fill_in(d, stream, 4);
            if (got <= 0)
                return got < 0 ? COMPRESSION_STATUS_ERROR : COMPRESSION_STATUS_OK;
            uint32_t magic = load4(d->in_buf);

            if (magic == LZFSE_ENDOFSTREAM_BLOCK_MAGIC) {
                d->in_pos = d->in_len = 0;
                d->ended = true;
                return COMPRESSION_STATUS_END;
            }
            if (magic == LZFSE_UNCOMPRESSED_BLOCK_MAGIC) {
                got = lzfse_fill_in(d, stream, sizeof(uncompressed_block_header));
                if (got <= 0)
                    return got < 0 ? COMPRESSION_STATUS_ERROR : COMPRESSION_STATUS_OK;
                d->raw_rem = load4(d->in_buf + offsetof(uncompressed_block_header, n_raw_bytes));
                d->in_pos = d->in_len = 0;
                if (d->raw_rem > 0)
                    d->block = magic;
                continue;
            }
            if (magic == LZFSE_COMPRESSEDLZVN_BLOCK_MAGIC) {
                got = lzfse_fill_in(d, stream, sizeof(lzvn_compressed_block_header));
                if (got <= 0)
                    return got < 0 ? COMPRESSION_STATUS_ERROR : COMPRESSION_STATUS_OK;
                d->raw_rem = load4(d->in_buf + offsetof(lzvn_compressed_block_header, n_raw_bytes));
                d->payload_rem = load4(d->in_buf + offsetof(lzvn_compressed_block_header, n_payload_bytes));
                d->in_pos = d->in_len = 0;
                if (d->payload_rem < 8)
                    return COMPRESSION_STATUS_ERROR;
                memset(&d->lzvn, 0, sizeof(d->lzvn));
                d->block = magic;
                continue;
            }
            if (magic == LZFSE_COMPRESSEDV1_BLOCK_MAGIC) {
                got = lzfse_fill_in(d, stream, sizeof(lzfse_compressed_block_header_v1));
                if (got <= 0)
                    return got < 0 ? COMPRESSION_STATUS_ERROR : COMPRESSION_STATUS_OK;
                lzfse_compressed_block_header_v1 h1;
                memcpy(&h1, d->in_buf, sizeof(h1));
                if (lzfse_check_block_header_v1(&h1) != 0
                    || h1.n_literal_payload_bytes > LZFSE_STREAM_MAX_PAYLOAD
                    || h1.n_lmd_payload_bytes > LZFSE_STREAM_MAX_PAYLOAD)
                    return COMPRESSION_STATUS_ERROR;
                d->vblock_need = sizeof(h1) + (size_t) h1.n_literal_payload_bytes + (size_t) h1.n_lmd_payload_bytes;
                d->block = magic;
                continue;
            }
            if (magic == LZFSE_COMPRESSEDV2_BLOCK_MAGIC) {
                size_t fixed = offsetof(lzfse_compressed_block_header_v2, freq);
                got = lzfse_fill_in(d, stream, fixed);
                if (got <= 0)
                    return got < 0 ? COMPRESSION_STATUS_ERROR : COMPRESSION_STATUS_OK;
                uint64_t v0 = load8(d->in_buf + 8);
                uint64_t v1 = load8(d->in_buf + 16);
                uint64_t v2 = load8(d->in_buf + 24);
                uint32_t header_size = (uint32_t) v2;
                uint32_t n_literals = (uint32_t) (v0 & 0xfffffu);
                uint32_t n_lit_bytes = (uint32_t) ((v0 >> 20) & 0xfffffu);
                uint32_t n_matches = (uint32_t) ((v0 >> 40) & 0xfffffu);
                uint32_t n_lmd_bytes = (uint32_t) ((v1 >> 40) & 0xfffffu);
                if (header_size < fixed || header_size > sizeof(lzfse_compressed_block_header_v2)
                    || n_literals > LZFSE_LITERALS_PER_BLOCK || n_matches > LZFSE_MATCHES_PER_BLOCK)
                    return COMPRESSION_STATUS_ERROR;
                d->vblock_need = (size_t) header_size + (size_t) n_lit_bytes + (size_t) n_lmd_bytes;
                d->block = magic;
                continue;
            }
            return COMPRESSION_STATUS_ERROR;
        }

        if (d->block == LZFSE_UNCOMPRESSED_BLOCK_MAGIC) {
            if (stream->dst_size == 0 || stream->src_size == 0)
                return COMPRESSION_STATUS_OK;
            if (!lzfse_ensure_decode_out(d))
                return COMPRESSION_STATUS_ERROR;
            size_t avail_out = d->out_cap - d->out_write;
            size_t take = d->raw_rem;
            if (take > stream->src_size)
                take = stream->src_size;
            if (take > avail_out)
                take = avail_out;
            if (take > stream->dst_size)
                take = stream->dst_size;
            memcpy(d->out_buf + d->out_write, stream->src_ptr, take);
            d->out_write += take;
            stream->src_ptr += take;
            stream->src_size -= take;
            d->raw_rem -= (uint32_t) take;
            if (d->raw_rem == 0)
                d->block = LZFSE_NO_BLOCK_MAGIC;
            continue;
        }

        if (d->block == LZFSE_COMPRESSEDLZVN_BLOCK_MAGIC) {
            // Handle LZVN directly with a persistent lzvn_decoder_state so mid-block output
            // pauses preserve L/M/D and corrupt opcodes or distances are diagnosed cleanly.
            if (d->raw_rem == 0) {
                if (d->lzvn.L != 0 || d->lzvn.M != 0)
                    return COMPRESSION_STATUS_ERROR;
                size_t want = d->payload_rem < 64 ? d->payload_rem : 64;
                if (lzfse_fill_in(d, stream, want) < 0)
                    return COMPRESSION_STATUS_ERROR;
                while (d->in_pos < d->in_len && (d->in_buf[d->in_pos] == 0x0e || d->in_buf[d->in_pos] == 0x16)) {
                    d->in_pos++;
                    d->payload_rem--;
                }
                if (d->in_pos == d->in_len) {
                    if (d->payload_rem == 0)
                        return COMPRESSION_STATUS_ERROR;
                    if (stream->src_size > 0)
                        continue;
                    return COMPRESSION_STATUS_OK;
                }
                if (d->in_buf[d->in_pos] != 0x06 || d->payload_rem != 8)
                    return COMPRESSION_STATUS_ERROR;
                int got = lzfse_fill_in(d, stream, 8);
                if (got <= 0)
                    return got < 0 ? COMPRESSION_STATUS_ERROR : COMPRESSION_STATUS_OK;
                d->in_pos = d->in_len = 0;
                d->payload_rem = 0;
                d->block = LZFSE_NO_BLOCK_MAGIC;
                continue;
            }
            if (stream->dst_size == 0)
                return COMPRESSION_STATUS_OK;
            if (!lzfse_ensure_decode_out(d))
                return COMPRESSION_STATUS_ERROR;

            size_t min_look = d->payload_rem < LZFSE_STREAM_LZVN_LOOKAHEAD ? d->payload_rem : LZFSE_STREAM_LZVN_LOOKAHEAD;
            if (d->in_len - d->in_pos < min_look) {
                size_t want = d->payload_rem < 4096 ? d->payload_rem : 4096;
                if (lzfse_fill_in(d, stream, want) < 0)
                    return COMPRESSION_STATUS_ERROR;
                if (d->in_len - d->in_pos < min_look)
                    return COMPRESSION_STATUS_OK;
            }
            size_t src_avail = d->in_len - d->in_pos;
            if (src_avail > d->payload_rem)
                src_avail = d->payload_rem;
            if (d->lzvn.L > 0 && src_avail <= d->lzvn.L)
                return COMPRESSION_STATUS_ERROR;

            const uint8_t *src0 = d->in_buf + d->in_pos;
            uint8_t *dst0 = d->out_buf + d->out_write;
            size_t dst_avail = d->out_cap - d->out_write;
            if (dst_avail > d->raw_rem)
                dst_avail = d->raw_rem;

            d->lzvn.src = src0;
            d->lzvn.src_end = src0 + src_avail;
            d->lzvn.dst_begin = d->out_buf;
            d->lzvn.dst = dst0;
            d->lzvn.dst_end = dst0 + dst_avail;
            d->lzvn.end_of_stream = 0;

            lzvn_decode(&d->lzvn);

            size_t src_used = (size_t) (d->lzvn.src - src0);
            size_t dst_used = (size_t) (d->lzvn.dst - dst0);
            if (src_used > d->payload_rem || dst_used > d->raw_rem)
                return COMPRESSION_STATUS_ERROR;
            d->in_pos += src_used;
            d->payload_rem -= (uint32_t) src_used;
            d->out_write += dst_used;
            d->raw_rem -= (uint32_t) dst_used;

            if (d->lzvn.end_of_stream) {
                if (d->payload_rem != 0 || d->raw_rem != 0 || d->lzvn.L != 0 || d->lzvn.M != 0)
                    return COMPRESSION_STATUS_ERROR;
                d->in_pos = d->in_len = 0;
                d->block = LZFSE_NO_BLOCK_MAGIC;
                continue;
            }
            if ((src_used == 0 && dst_used == 0) || d->payload_rem == 0)
                return COMPRESSION_STATUS_ERROR;
            if (d->raw_rem == 0 && (d->lzvn.L != 0 || d->lzvn.M != 0))
                return COMPRESSION_STATUS_ERROR;
            continue;
        }

        // LZFSE_COMPRESSEDV1_BLOCK_MAGIC or LZFSE_COMPRESSEDV2_BLOCK_MAGIC
        if (d->vblock_need > 0) {
            int got = lzfse_fill_in(d, stream, d->vblock_need);
            if (got <= 0)
                return got < 0 ? COMPRESSION_STATUS_ERROR : COMPRESSION_STATUS_OK;
            d->vblock_need = 0;
        }
        if (stream->dst_size == 0)
            return COMPRESSION_STATUS_OK;
        if (!lzfse_ensure_decode_out(d))
            return COMPRESSION_STATUS_ERROR;

        s->dst_begin = d->out_buf;
        s->dst = d->out_buf + d->out_write;
        s->dst_end = d->out_buf + d->out_cap;
        s->src = d->in_buf + d->in_pos;
        s->src_begin = s->block_magic == LZFSE_NO_BLOCK_MAGIC ? d->in_buf : s->src;
        s->src_end = d->in_buf + d->in_len;

        int rc = lzfse_decode(s);
        d->in_pos = (size_t) (s->src - d->in_buf);
        d->out_write = (size_t) (s->dst - d->out_buf);

        if (rc == LZFSE_STATUS_ERROR)
            return COMPRESSION_STATUS_ERROR;
        if (rc == LZFSE_STATUS_DST_FULL) {
            if (s->compressed_lzfse_block_state.lmd_in_buf > s->compressed_lzfse_block_state.n_lmd_payload_bytes)
                return COMPRESSION_STATUS_ERROR;
            continue;
        }
        if (rc == LZFSE_STATUS_SRC_EMPTY && s->block_magic == LZFSE_NO_BLOCK_MAGIC && s->src == s->src_end) {
            d->in_pos = d->in_len = 0;
            d->block = LZFSE_NO_BLOCK_MAGIC;
            continue;
        }
        return COMPRESSION_STATUS_ERROR;
    }
}

static compression_status
lzfse_encode_process(struct lzfse_stream_encode *e, compression_stream *stream, bool finalize) {
    for (;;) {
        drain_bytes(e->out_buf, &e->out_read, e->out_write, stream);
        if (e->out_read < e->out_write)
            return COMPRESSION_STATUS_OK;
        if (e->finished)
            return COMPRESSION_STATUS_END;
        e->out_read = 0;
        e->out_write = 0;

        if (stream->src_size > 0 && e->in_len < LZFSE_STREAM_ENC_BLOCK) {
            size_t space = LZFSE_STREAM_ENC_BLOCK - e->in_len;
            size_t take = stream->src_size < space ? stream->src_size : space;
            if (!lzfse_buf_reserve(&e->in_buf, &e->in_cap, e->in_len, take, LZFSE_STREAM_ENC_BLOCK))
                return COMPRESSION_STATUS_ERROR;
            memcpy(e->in_buf + e->in_len, stream->src_ptr, take);
            e->in_len += take;
            stream->src_ptr += take;
            stream->src_size -= take;
        }

        bool is_final = finalize && stream->src_size == 0;
        if (!is_final && e->in_len < LZFSE_STREAM_ENC_BLOCK)
            return COMPRESSION_STATUS_OK;

        if (e->out_buf == NULL) {
            e->out_buf = malloc(LZFSE_STREAM_ENC_OUT_CAP);
            if (e->out_buf == NULL)
                return COMPRESSION_STATUS_ERROR;
            e->out_cap = LZFSE_STREAM_ENC_OUT_CAP;
        }
        if (e->scratch == NULL) {
            e->scratch = malloc(lzfse_encode_scratch_size() + 1);
            if (e->scratch == NULL)
                return COMPRESSION_STATUS_ERROR;
        }

        if (is_final && e->in_len == 0 && e->emitted_any) {
            store4(e->out_buf, LZFSE_ENDOFSTREAM_BLOCK_MAGIC);
            e->out_write = 4;
            e->finished = true;
            continue;
        }

        size_t n = lzfse_encode_buffer(e->out_buf, e->out_cap,
                                       e->in_buf != NULL ? e->in_buf : (const uint8_t *) "",
                                       e->in_len, e->scratch);
        if (n < 4)
            return COMPRESSION_STATUS_ERROR;
        e->in_len = 0;
        if (!is_final) {
            if (load4(e->out_buf + n - 4) != LZFSE_ENDOFSTREAM_BLOCK_MAGIC)
                return COMPRESSION_STATUS_ERROR;
            n -= 4;
            e->emitted_any = true;
        } else {
            e->finished = true;
        }
        e->out_write = n;
    }
}

static compression_status
lzfse_process(struct stream_state *state, compression_stream *stream, bool finalize) {
    if (state->operation == COMPRESSION_STREAM_ENCODE)
        return lzfse_encode_process(&state->lzfse_enc, stream, finalize);
    return lzfse_decode_process(&state->lzfse_dec, stream);
}

// Codes the input a block at a time, so the stream is the one the buffer function writes.
static compression_status
lz4_encode_process(struct lz4_stream_encode *e, compression_stream *stream, bool finalize) {
    for (;;) {
        drain_bytes(e->out_buf, &e->out_read, e->out_write, stream);
        if (e->out_read < e->out_write)
            return COMPRESSION_STATUS_OK;
        if (e->finished)
            return COMPRESSION_STATUS_END;

        size_t take = BV4_BLOCK_SIZE - e->in_len;
        if (take > stream->src_size)
            take = stream->src_size;
        if (take > 0) {
            memcpy(e->in_buf + e->in_len, stream->src_ptr, take);
            e->in_len += take;
            stream->src_ptr += take;
            stream->src_size -= take;
        }

        bool is_final = finalize && stream->src_size == 0;
        if (!is_final && e->in_len < BV4_BLOCK_SIZE)
            return COMPRESSION_STATUS_OK;
        size_t n = bv4_encode(e->out_buf, sizeof e->out_buf, e->in_buf, e->in_len);
        if (n == 0)
            return COMPRESSION_STATUS_ERROR;
        e->in_len = 0;
        e->out_read = 0;
        e->out_write = is_final ? n : n - 4; // the end tag only after the last block
        e->finished = is_final;
    }
}

static compression_status
lz4_process(struct stream_state *state, compression_stream *stream, bool finalize) {
    if (state->operation == COMPRESSION_STREAM_ENCODE)
        return lz4_encode_process(state->lz4_enc, stream, finalize);
    int status = bv4_decode_stream(state->lz4_dec, &stream->src_ptr, &stream->src_size,
                                   &stream->dst_ptr, &stream->dst_size);
    return status > 0 ? COMPRESSION_STATUS_END : status < 0 ? COMPRESSION_STATUS_ERROR : COMPRESSION_STATUS_OK;
}

compression_status
compression_stream_process(compression_stream * stream,
                           int flags) {
    struct stream_state *state = stream->state;
    if (state == NULL)
        return COMPRESSION_STATUS_ERROR;
    bool finalize = (flags & COMPRESSION_STREAM_FINALIZE) != 0;

    if (state->ended) {
        // QUIRK: once a ZLIB encoder has ended, a further call is an error, where the LZMA and Brotli encoders answer
        // that the stream has ended again. Not documented; black-box observation on macOS 26.7.3 (tier 2).
        // Test: tests/src/compression_stream_brotli.c ("a call after the end").
        if (state->algorithm == COMPRESSION_ZLIB && state->operation == COMPRESSION_STREAM_ENCODE)
            return COMPRESSION_STATUS_ERROR;
        return COMPRESSION_STATUS_END;
    }

    compression_status status;
    switch (state->algorithm) {
    case COMPRESSION_LZFSE:
        status = lzfse_process(state, stream, finalize);
        break;
    case COMPRESSION_LZ4:
        status = lz4_process(state, stream, finalize);
        break;
    case COMPRESSION_ZLIB:
        status = zlib_process(state, stream, finalize);
        break;
    case COMPRESSION_LZMA:
        status = lzma_process(state, stream, finalize);
        break;
    case COMPRESSION_BROTLI:
        status = brotli_process(state, stream, finalize);
        break;
    default:
        status = COMPRESSION_STATUS_ERROR;
        break;
    }

    // A decoder that was told the input is complete, has used all of it and still has room for output, but has not
    // reached the end of the compressed data, was given truncated data: an error. Without the flag it waits for more.
    if (status == COMPRESSION_STATUS_OK && finalize && state->operation == COMPRESSION_STREAM_DECODE
        && stream->src_size == 0 && stream->dst_size > 0)
        status = COMPRESSION_STATUS_ERROR;

    if (status == COMPRESSION_STATUS_END)
        state->ended = true;
    return status;
}

compression_status
compression_stream_destroy(compression_stream * stream) {
    struct stream_state *state = stream->state;
    if (state == NULL)
        return COMPRESSION_STATUS_ERROR;
    bool encode = state->operation == COMPRESSION_STREAM_ENCODE;
    switch (state->algorithm) {
    case COMPRESSION_LZFSE:
        if (encode) {
            free(state->lzfse_enc.in_buf);
            free(state->lzfse_enc.out_buf);
            free(state->lzfse_enc.scratch);
        } else {
            free(state->lzfse_dec.dec);
            free(state->lzfse_dec.in_buf);
            free(state->lzfse_dec.out_buf);
        }
        break;
    case COMPRESSION_LZ4:
        if (encode)
            free(state->lz4_enc);
        else
            free(state->lz4_dec);
        break;
    case COMPRESSION_ZLIB:
        if (encode)
            deflateEnd(&state->zlib);
        else
            inflateEnd(&state->zlib);
        break;
    case COMPRESSION_LZMA:
        lzma_end(&state->lzma);
        break;
    case COMPRESSION_BROTLI:
        if (encode)
            BrotliEncoderDestroyInstance(state->brotli_encoder);
        else
            BrotliDecoderDestroyInstance(state->brotli_decoder);
        break;
    default:
        break;
    }
    free(state);
    stream->state = NULL;
    return COMPRESSION_STATUS_OK;
}
