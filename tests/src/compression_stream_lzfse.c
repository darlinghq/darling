// Copyright (C) 2026 Darling Developers
//
// libcompression stream tests for COMPRESSION_LZFSE:
// encode/decode roundtrips (empty, 1500B LZVN, 20 KiB V2, 600 KiB crossing 256 KiB window,
// exact 256 KiB / 512 KiB boundaries, incompressible bvx-, large LZVN crossing DST_FULL),
// truncation, trailing bytes, exact-sized dst (dst_size==0 before bvx$), malformed LZVN,
// crafted V1/V2 headers, 64-bit lmd_bits==0 exact-end buffer, and corrupt V2 LMD underflow.
#include <compression.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void put4(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }
static void put8(uint8_t *p, uint64_t v) { memcpy(p, &v, 8); }
static uint32_t get4(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t get8(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }

static int failures;
#define CHECK(c, what) do { if (!(c)) { printf("FAIL line %d: %s: %s\n", __LINE__, what, #c); failures++; } } while (0)

static size_t stream_encode(const uint8_t *in, size_t in_len, size_t in_step, size_t out_step,
                            uint8_t *out, size_t cap, compression_status *after_end) {
    compression_stream s;
    if (compression_stream_init(&s, COMPRESSION_STREAM_ENCODE, COMPRESSION_LZFSE) != COMPRESSION_STATUS_OK)
        return (size_t) -1;
    size_t fed = 0, got = 0;
    compression_status status = COMPRESSION_STATUS_ERROR;
    for (int calls = 0; calls < 2000000; calls++) {
        size_t chunk = in_len - fed < in_step ? in_len - fed : in_step;
        size_t window = cap - got < out_step ? cap - got : out_step;
        s.src_ptr = in + fed; s.src_size = chunk;
        s.dst_ptr = out + got; s.dst_size = window;
        status = compression_stream_process(&s, fed + chunk == in_len ? COMPRESSION_STREAM_FINALIZE : 0);
        fed += chunk - s.src_size;
        got += window - s.dst_size;
        if (status != COMPRESSION_STATUS_OK)
            break;
    }
    if (after_end) {
        uint8_t junk[16];
        s.src_size = 0; s.dst_ptr = junk; s.dst_size = sizeof junk;
        *after_end = compression_stream_process(&s, COMPRESSION_STREAM_FINALIZE);
        CHECK(s.dst_size == sizeof junk, "lzfse encode: nothing written after end");
    }
    CHECK(compression_stream_destroy(&s) == COMPRESSION_STATUS_OK, "lzfse encode destroy");
    return (status == COMPRESSION_STATUS_END && fed == in_len) ? got : (size_t) -1;
}

struct decoded { compression_status last; size_t out, consumed; int matches; };

static struct decoded stream_decode(const uint8_t *in, size_t in_len, size_t in_step, size_t out_step,
                                    const uint8_t *expect, size_t expect_len, int finalize) {
    struct decoded r = { COMPRESSION_STATUS_ERROR, 0, 0, 0 };
    compression_stream s;
    if (compression_stream_init(&s, COMPRESSION_STREAM_DECODE, COMPRESSION_LZFSE) != COMPRESSION_STATUS_OK)
        return r;
    size_t out_cap = expect_len + 64;
    uint8_t *out = malloc(out_cap);
    if (!out) { compression_stream_destroy(&s); return r; }
    for (int calls = 0; calls < 5000000; calls++) {
        size_t chunk = in_len - r.consumed < in_step ? in_len - r.consumed : in_step;
        size_t window = out_cap - r.out < out_step ? out_cap - r.out : out_step;
        s.src_ptr = in + r.consumed; s.src_size = chunk;
        s.dst_ptr = out + r.out; s.dst_size = window;
        r.last = compression_stream_process(&s, finalize && r.consumed + chunk == in_len ? COMPRESSION_STREAM_FINALIZE : 0);
        size_t consumed = chunk - s.src_size, produced = window - s.dst_size;
        r.consumed += consumed;
        r.out += produced;
        if (r.last != COMPRESSION_STATUS_OK || (consumed == 0 && produced == 0))
            break;
    }
    r.matches = (r.out == expect_len) && (expect_len == 0 || memcmp(out, expect, expect_len) == 0);
    free(out);
    CHECK(compression_stream_destroy(&s) == COMPRESSION_STATUS_OK, "lzfse decode destroy");
    return r;
}

int main(void) {
    // 1. Medium compressible payload (20 KiB, exercises LZFSE V2 block encoding & decoding).
    static uint8_t text[20000];
    for (size_t i = 0; i < sizeof text; i++)
        text[i] = (uint8_t) ("The quick brown fox jumps over the lazy dog. "[i % 45] ^ ((i / 997) & 1 ? 0x20 : 0));

    static uint8_t buf[40000], sbuf[40000];
    compression_status after_end = COMPRESSION_STATUS_ERROR;
    size_t sn = stream_encode(text, sizeof text, 1000, 37, sbuf, sizeof sbuf, &after_end);
    CHECK(sn != (size_t) -1 && sn > 0, "lzfse 20 KiB stream encode");
    size_t bn = compression_encode_buffer(buf, sizeof buf, text, sizeof text, NULL, COMPRESSION_LZFSE);
    CHECK(sn == bn && memcmp(buf, sbuf, bn) == 0, "lzfse stream encode matches buffer encode");
    CHECK(after_end == COMPRESSION_STATUS_END, "lzfse encode call after end");

    struct decoded d = stream_decode(buf, bn, 1, 1, text, sizeof text, 1);
    CHECK(d.last == COMPRESSION_STATUS_END && d.matches && d.consumed == bn, "lzfse decode 1 byte at a time");

    d = stream_decode(buf, bn, 333, 4096, text, sizeof text, 0);
    CHECK(d.last == COMPRESSION_STATUS_END && d.matches && d.consumed == bn, "lzfse decode without FINALIZE");

    d = stream_decode(buf, bn - 5, 333, 4096, text, sizeof text, 1);
    CHECK(d.last == COMPRESSION_STATUS_ERROR && d.consumed == bn - 5, "lzfse truncated with FINALIZE");

    d = stream_decode(buf, bn - 5, 333, 4096, text, sizeof text, 0);
    CHECK(d.last == COMPRESSION_STATUS_OK && d.consumed == bn - 5, "lzfse truncated without FINALIZE");

    uint8_t *more = malloc(bn + 10);
    memcpy(more, buf, bn);
    memset(more + bn, 0x55, 10);
    d = stream_decode(more, bn + 10, bn + 10, sizeof text + 64, text, sizeof text, 1);
    CHECK(d.last == COMPRESSION_STATUS_END && d.matches && d.consumed == bn, "lzfse trailing input (large dst)");
    d = stream_decode(more, bn + 10, bn + 10, 1, text, sizeof text, 1);
    CHECK(d.last == COMPRESSION_STATUS_END && d.matches && d.consumed == bn, "lzfse trailing input (1-byte dst)");

    memset(more, 0xEE, 8);
    d = stream_decode(more, bn, bn, sizeof text + 64, text, sizeof text, 1);
    CHECK(d.last == COMPRESSION_STATUS_ERROR && d.out == 0, "lzfse corrupt input");
    free(more);

    // 2. Empty and small (<4 KiB, LZVN) inputs.
    sn = stream_encode(text, 0, 1, 16, sbuf, sizeof sbuf, NULL);
    CHECK(sn != (size_t) -1 && sn > 0, "lzfse empty stream encode");
    if (sn != (size_t) -1) { d = stream_decode(sbuf, sn, 1, 1, text, 0, 1); CHECK(d.last == COMPRESSION_STATUS_END && d.matches && d.consumed == sn, "lzfse empty stream decode"); }
    sn = stream_encode(text, 1500, 137, 29, sbuf, sizeof sbuf, NULL);
    CHECK(sn != (size_t) -1 && sn > 0, "lzfse 1500B (LZVN) stream encode");
    if (sn != (size_t) -1) { d = stream_decode(sbuf, sn, 17, 13, text, 1500, 1); CHECK(d.last == COMPRESSION_STATUS_END && d.matches && d.consumed == sn, "lzfse 1500B (LZVN) stream decode"); }

    // 3. Large payload (600 KiB > 256 KiB encode chunk and 320 KiB decode sliding window),
    //    encoded with BOTH buffer encoder (cross-block long back-references) and stream encoder,
    //    plus an exact 512 KiB (2 * 256 KiB) multiple of the encode chunk size.
    const size_t big_len = 600000;
    uint8_t *big = malloc(big_len);
    uint8_t *big_enc = malloc(big_len + 65536);
    CHECK(big != NULL && big_enc != NULL, "alloc 600 KiB");
    for (size_t i = 0; i < big_len; i++) {
        // Mix short repeats and a 200 KiB long-distance repeat to exercise the sliding history window.
        if (i >= 200000 && i < 400000 && (i % 1024) < 256)
            big[i] = big[i - 200000];
        else
            big[i] = (uint8_t) ((i * 131 + (i >> 9) * 17) & 0xff);
    }
    size_t big_bn = compression_encode_buffer(big_enc, big_len + 65536, big, big_len, NULL, COMPRESSION_LZFSE);
    CHECK(big_bn > 0, "lzfse 600 KiB buffer encode");
    d = stream_decode(big_enc, big_bn, 1021, 509, big, big_len, 1);
    CHECK(d.last == COMPRESSION_STATUS_END && d.matches && d.consumed == big_bn, "lzfse 600 KiB buffer->stream decode");

    size_t big_sn = stream_encode(big, big_len, 7777, 1331, big_enc, big_len + 65536, NULL);
    CHECK(big_sn != (size_t) -1 && big_sn > 0, "lzfse 600 KiB stream encode");
    if (big_sn != (size_t) -1) {
        d = stream_decode(big_enc, big_sn, 1500, 1024, big, big_len, 1);
        CHECK(d.last == COMPRESSION_STATUS_END && d.matches && d.consumed == big_sn, "lzfse 600 KiB stream->stream decode");
    }

    // Exact multiple of 262144 bytes (524288 = 2 * 256 KiB).
    const size_t exact_len = 524288;
    size_t ex_sn = stream_encode(big, exact_len, 65536, 4096, big_enc, big_len + 65536, NULL);
    CHECK(ex_sn != (size_t) -1 && ex_sn > 0, "lzfse 512 KiB exact-multiple stream encode");
    if (ex_sn != (size_t) -1) {
        d = stream_decode(big_enc, ex_sn, 4096, 4096, big, exact_len, 1);
        CHECK(d.last == COMPRESSION_STATUS_END && d.matches && d.consumed == ex_sn, "lzfse 512 KiB exact-multiple stream decode");
    }

    // 4. Exact 256 KiB fed with flags=0, drained, then finalized with src_size=0 (hits standalone bvx$ emit).
    {
        compression_stream s = { 0 };
        int ok = compression_stream_init(&s, COMPRESSION_STREAM_ENCODE, COMPRESSION_LZFSE) == COMPRESSION_STATUS_OK;
        CHECK(ok, "256k-fin init");
        if (ok) {
            size_t fed = 0, got = 0;
            compression_status st = COMPRESSION_STATUS_OK;
            while (fed < 262144) {
                size_t ch = 262144 - fed < 16384 ? 262144 - fed : 16384;
                s.src_ptr = big + fed; s.src_size = ch;
                s.dst_ptr = big_enc + got; s.dst_size = (big_len + 65536) - got;
                st = compression_stream_process(&s, 0);
                fed += ch - s.src_size;
                got = (size_t) (s.dst_ptr - big_enc);
                if (st != COMPRESSION_STATUS_OK) break;
            }
            CHECK(st == COMPRESSION_STATUS_OK && fed == 262144 && got > 0, "256k-fin pre-finalize flush");
            s.src_ptr = big; s.src_size = 0;
            s.dst_ptr = big_enc + got; s.dst_size = (big_len + 65536) - got;
            st = compression_stream_process(&s, COMPRESSION_STREAM_FINALIZE);
            got = (size_t) (s.dst_ptr - big_enc);
            CHECK(st == COMPRESSION_STATUS_END, "256k-fin empty finalize");
            CHECK(compression_stream_destroy(&s) == COMPRESSION_STATUS_OK, "256k-fin destroy");
            d = stream_decode(big_enc, got, 1024, 1024, big, 262144, 1);
            CHECK(d.last == COMPRESSION_STATUS_END && d.matches && d.consumed == got, "256k-fin roundtrip");
        }
    }

    // 5. Incompressible data: small (<4 KiB, emits bvx-), large >256 KiB stream roundtrip,
    //    and an explicit >256 KiB bvx- block (exercises uncompressed block decode + history).
    {
        const size_t rnd_len = 300000;
        uint32_t x = 0x12345678u;
        for (size_t i = 0; i < rnd_len; i++) {
            x ^= x << 13; x ^= x >> 17; x ^= x << 5;
            big[i] = (uint8_t) x;
        }
        size_t sm_sn = stream_encode(big, 1000, 128, 64, sbuf, sizeof sbuf, NULL);
        CHECK(sm_sn == 1012 && get4(sbuf) == 0x2d787662u, "lzfse small incompressible bvx- encode");
        if (sm_sn != (size_t) -1) {
            d = stream_decode(sbuf, sm_sn, 17, 13, big, 1000, 1);
            CHECK(d.last == COMPRESSION_STATUS_END && d.matches && d.consumed == sm_sn, "lzfse small bvx- decode");
        }

        size_t rnd_sn = stream_encode(big, rnd_len, 4096, 1024, big_enc, big_len + 65536, NULL);
        CHECK(rnd_sn != (size_t) -1 && rnd_sn > 0, "lzfse 300 KiB incompressible stream encode");
        if (rnd_sn != (size_t) -1) {
            d = stream_decode(big_enc, rnd_sn, 777, 513, big, rnd_len, 1);
            CHECK(d.last == COMPRESSION_STATUS_END && d.matches && d.consumed == rnd_sn, "lzfse 300 KiB incompressible stream decode");
        }

        put4(big_enc + 0, 0x2d787662u); // bvx-
        put4(big_enc + 4, (uint32_t) rnd_len);
        memcpy(big_enc + 8, big, rnd_len);
        put4(big_enc + 8 + rnd_len, 0x24787662u); // bvx$
        d = stream_decode(big_enc, rnd_len + 12, 777, 513, big, rnd_len, 1);
        CHECK(d.last == COMPRESSION_STATUS_END && d.matches && d.consumed == rnd_len + 12, "lzfse 300 KiB explicit bvx- decode");
    }

    // 6. Exact-sized dst buffer (dst_size == 0 right before bvx$) and empty stream with dst_size == 0.
    {
        compression_stream s = { 0 };
        uint8_t exact_out[20000];
        int ok = compression_stream_init(&s, COMPRESSION_STREAM_DECODE, COMPRESSION_LZFSE) == COMPRESSION_STATUS_OK;
        CHECK(ok, "exact-dst init");
        if (ok) {
            s.src_ptr = buf; s.src_size = bn; s.dst_ptr = exact_out; s.dst_size = sizeof exact_out;
            compression_status st = compression_stream_process(&s, COMPRESSION_STREAM_FINALIZE);
            CHECK(st == COMPRESSION_STATUS_END && s.src_size == 0 && s.dst_size == 0
                  && memcmp(exact_out, text, sizeof text) == 0, "exact-sized dst reaches END");
            CHECK(compression_stream_destroy(&s) == COMPRESSION_STATUS_OK, "exact-dst destroy");
        }

        uint8_t eos_only[4];
        put4(eos_only, 0x24787662u);
        memset(&s, 0, sizeof s);
        ok = compression_stream_init(&s, COMPRESSION_STREAM_DECODE, COMPRESSION_LZFSE) == COMPRESSION_STATUS_OK;
        CHECK(ok, "empty-dst0 init");
        if (ok) {
            s.src_ptr = eos_only; s.src_size = 4; s.dst_ptr = exact_out; s.dst_size = 0;
            compression_status st = compression_stream_process(&s, COMPRESSION_STREAM_FINALIZE);
            CHECK(st == COMPRESSION_STATUS_END && s.src_size == 0, "empty stream with dst_size==0 reaches END");
            CHECK(compression_stream_destroy(&s) == COMPRESSION_STATUS_OK, "empty-dst0 destroy");
        }
    }

    // 7. Large LZVN block (> 40 KiB, crossing out_buf 16 KiB/32 KiB DST_FULL with partial L/M/D,
    //    > 4 KiB payload compaction, and trailing nop + eos).
    {
        uint8_t *lz_in = malloc(60000), *lz_exp = malloc(60000), *lz_ref = malloc(60000);
        CHECK(lz_in && lz_exp && lz_ref, "alloc large lzvn");
        size_t ip = 12, ep = 0;
        // Emit 30 x 200B literals (6000B payload > 4096 compaction threshold), plus interleaved
        // 10B sml_d + 256B lrg_m matches to cross 16384 and 32768 mid-match and mid-literal.
        for (int blk = 0; blk < 30; blk++) {
            lz_in[ip++] = 0xe0; lz_in[ip++] = (uint8_t) (200 - 16); // lrg_l, L=200
            for (int j = 0; j < 200; j++) {
                uint8_t b = (uint8_t) ((blk * 37 + j * 13) & 0xff);
                lz_in[ip++] = b;
                lz_exp[ep++] = b;
            }
            for (int rep = 0; rep < 4; rep++) {
                lz_in[ip++] = 0x38; lz_in[ip++] = 200; // sml_d: L=0, M=10, D=200
                for (int j = 0; j < 10; j++) { uint8_t b = lz_exp[ep - 200]; lz_exp[ep++] = b; }
                lz_in[ip++] = 0xf0; lz_in[ip++] = (uint8_t) (256 - 16); // lrg_m: M=256, d_prev=200
                for (int j = 0; j < 256; j++) { uint8_t b = lz_exp[ep - 200]; lz_exp[ep++] = b; }
            }
        }
        lz_in[ip++] = 0x0e; // trailing nop at raw_rem == 0
        memset(lz_in + ip, 0, 8); lz_in[ip] = 0x06; ip += 8; // lzvn eos
        put4(lz_in + 0, 0x6e787662u); // bvxn
        put4(lz_in + 4, (uint32_t) ep);
        put4(lz_in + 8, (uint32_t) (ip - 12));
        put4(lz_in + ip, 0x24787662u); ip += 4; // bvx$

        size_t rn = compression_decode_buffer(lz_ref, 60000, lz_in, ip, NULL, COMPRESSION_LZFSE);
        CHECK(rn == ep && memcmp(lz_ref, lz_exp, ep) == 0, "large lzvn matches buffer decode");
        d = stream_decode(lz_in, ip, 1, 13, lz_exp, ep, 1);
        CHECK(d.last == COMPRESSION_STATUS_END && d.matches && d.consumed == ip, "large lzvn 1B stream decode");
        d = stream_decode(lz_in, ip, 500, 500, lz_exp, ep, 1);
        CHECK(d.last == COMPRESSION_STATUS_END && d.matches && d.consumed == ip, "large lzvn 500B stream decode");
        free(lz_in); free(lz_exp); free(lz_ref);
    }

    // 8. Malformed LZVN: udef opcode (0x70), invalid D==0, D > produced, short payload (< 8).
    {
        uint8_t bad[32];
        memset(bad, 0, sizeof bad);
        put4(bad + 0, 0x6e787662u); put4(bad + 4, 16); put4(bad + 8, 9);
        bad[12] = 0x70; bad[13] = 0x06; // udef + eos
        put4(bad + 21, 0x24787662u);
        d = stream_decode(bad, 25, 25, 64, text, 16, 1);
        CHECK(d.last == COMPRESSION_STATUS_ERROR, "lzvn udef opcode errors (no hang)");

        bad[12] = 0x00; bad[13] = 0x00; bad[14] = 0x06; // sml_d L=0,M=3,D=0
        put4(bad + 8, 10); put4(bad + 22, 0x24787662u);
        d = stream_decode(bad, 26, 26, 64, text, 16, 1);
        CHECK(d.last == COMPRESSION_STATUS_ERROR, "lzvn D==0 errors");

        bad[12] = 0x00; bad[13] = 0x05; // sml_d L=0,M=3,D=5 at offset 0
        d = stream_decode(bad, 26, 26, 64, text, 16, 1);
        CHECK(d.last == COMPRESSION_STATUS_ERROR, "lzvn D>produced errors");

        put4(bad + 8, 4); // n_payload_bytes < 8
        d = stream_decode(bad, 20, 20, 64, text, 16, 1);
        CHECK(d.last == COMPRESSION_STATUS_ERROR, "lzvn short payload errors");
    }

    // 9. Crafted V2 huge header_size and V1 huge payload size must fail immediately without OOM.
    {
        uint8_t hdr[800];
        memset(hdr, 0, sizeof hdr);
        put4(hdr + 0, 0x32787662u); // bvx2
        put8(hdr + 24, 0xffffffffu); // header_size = 4 GiB
        d = stream_decode(hdr, 64, 64, 64, text, 16, 1);
        CHECK(d.last == COMPRESSION_STATUS_ERROR, "crafted bvx2 huge header_size errors");

        memset(hdr, 0, sizeof hdr);
        put4(hdr + 0, 0x31787662u); // bvx1
        put4(hdr + 20, 0xffffffffu); // n_literal_payload_bytes = 4 GiB
        d = stream_decode(hdr, sizeof hdr, sizeof hdr, 64, text, 16, 1);
        CHECK(d.last == COMPRESSION_STATUS_ERROR, "crafted bvx1 huge payload errors");
    }

    // 10. 64-bit V2 lmd_bits == 0 ending at exact malloc boundary (no trailing slack in caller buf)
    //     + corrupt V2 LMD stream across a DST_FULL pause.
    {
        int found_lmd0 = 0;
        static uint8_t var[20000];
        for (int k = 0; k < 48; k++) {
            size_t len = 10000 + (size_t) k * 37;
            uint32_t x = 0x9e3779b9u + (uint32_t) k * 2654435761u;
            for (size_t i = 0; i < len; i++) {
                if ((i % 64) < 32 && i >= 64)
                    var[i] = var[i - 64];
                else {
                    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
                    var[i] = (uint8_t) (x & 0x3f);
                }
            }
            size_t cn = compression_encode_buffer(sbuf, sizeof sbuf, var, len, NULL, COMPRESSION_LZFSE);
            if (cn > 32 && get4(sbuf) == 0x32787662u && (((get8(sbuf + 16) >> 60) & 7) == 7))
                found_lmd0++;
            uint8_t *exact_src = malloc(cn);
            CHECK(exact_src != NULL, "alloc exact_src");
            memcpy(exact_src, sbuf, cn);
            d = stream_decode(exact_src, cn, cn, len, var, len, 1);
            CHECK(d.last == COMPRESSION_STATUS_END && d.matches && d.consumed == cn, "exact-end bvx2 decode");
            free(exact_src);
        }
        CHECK(found_lmd0 > 0, "exercised at least one lmd_bits==0 bvx2 block");

        // Build a 32 KiB payload with many matches (crosses 16 KiB out_buf DST_FULL mid-LMD),
        // then corrupt the LMD payload to verify no lmd_in_buf underflow crash under ASan.
        size_t clen = 32768;
        uint32_t x = 0x517cc1b7u;
        for (size_t i = 0; i < clen; i++) {
            if ((i % 32) < 16 && i >= 32)
                big[i] = big[i - 32];
            else {
                x ^= x << 13; x ^= x >> 17; x ^= x << 5;
                big[i] = (uint8_t) (x & 0x7f);
            }
        }
        size_t cbn = compression_encode_buffer(big_enc, big_len + 65536, big, clen, NULL, COMPRESSION_LZFSE);
        CHECK(cbn > 32 && get4(big_enc) == 0x32787662u, "encoded 32 KiB bvx2 for corrupt LMD test");
        uint32_t hsz = get4(big_enc + 24);
        uint32_t lit_sz = (uint32_t) ((get8(big_enc + 8) >> 20) & 0xfffffu);
        uint32_t lmd_off = hsz + lit_sz;
        uint32_t lmd_sz = (uint32_t) ((get8(big_enc + 16) >> 40) & 0xfffffu);
        CHECK(lmd_off + lmd_sz <= cbn && lmd_sz > 64, "located 32 KiB bvx2 lmd payload");
        int saw_err = 0;
        for (int m = 0; m < 4; m++) {
            uint8_t *corrupt = malloc(cbn);
            memcpy(corrupt, big_enc, cbn);
            if (m == 0) memset(corrupt + lmd_off, 0, lmd_sz / 2);
            else if (m == 1) memset(corrupt + lmd_off, 0xff, lmd_sz / 2);
            else if (m == 2) memset(corrupt + lmd_off, 0, lmd_sz);
            else memset(corrupt + lmd_off, 0xff, lmd_sz);
            d = stream_decode(corrupt, cbn, cbn, 4096, big, clen, 1);
            if (d.last == COMPRESSION_STATUS_ERROR) saw_err++;
            free(corrupt);
        }
        CHECK(saw_err >= 2, "corrupt bvx2 LMD across DST_FULL errors cleanly");
    }

    free(big);
    free(big_enc);

    printf("%s (%d failures)\n", failures ? "FAILED" : "PASS", failures);
    return failures != 0;
}
