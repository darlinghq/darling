/*
 * Clean-room unit tests for BNNS random number generator APIs.
 */

#include <BNNS/BNNS.h>
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static uint32_t float_bits(float v)
{
    uint32_t u = 0;
    memcpy(&u, &v, sizeof(u));
    return u;
}

static float bf16_to_f32(uint16_t h)
{
    uint32_t u = (uint32_t)h << 16;
    float f = 0.0f;
    memcpy(&f, &u, sizeof(f));
    return f;
}

static float fp16_to_f32(uint16_t h)
{
    uint32_t sign = (uint32_t)(h & 0x8000U) << 16;
    uint32_t exp = (h >> 10) & 0x1FU;
    uint32_t frac = h & 0x3FFU;
    uint32_t u;
    if (exp == 0) {
        if (frac == 0) {
            u = sign;
        } else {
            uint32_t e = 113U;
            while ((frac & 0x400U) == 0) {
                frac <<= 1;
                e--;
            }
            u = sign | (e << 23) | ((frac & 0x3FFU) << 13);
        }
    } else if (exp == 31) {
        u = sign | 0x7F800000U | (frac << 13);
    } else {
        u = sign | ((exp + 112U) << 23) | (frac << 13);
    }
    float f = 0.0f;
    memcpy(&f, &u, sizeof(f));
    return f;
}

static int g_alloc_calls = 0;
static int g_free_calls = 0;

static int test_alloc(void **memptr, size_t alignment, size_t size)
{
    g_alloc_calls++;
    return posix_memalign(memptr, alignment, size);
}

static void test_free(void *ptr)
{
    g_free_calls++;
    free(ptr);
}

static int fail_alloc(void **memptr, size_t alignment, size_t size)
{
    (void)memptr;
    (void)alignment;
    (void)size;
    return -1;
}

static int null_alloc(void **memptr, size_t alignment, size_t size)
{
    (void)alignment;
    (void)size;
    *memptr = NULL;
    return 0;
}

static void fill_sentinel(float *buf, size_t n, float sentinel)
{
    for (size_t i = 0; i < n; i++)
        buf[i] = sentinel;
}

static BNNSNDArrayDescriptor make_vec_desc(void *data, size_t n, BNNSDataType dt)
{
    BNNSNDArrayDescriptor d = {
        .layout = BNNSDataLayoutVector,
        .size = { n },
        .data = data,
        .data_type = dt,
    };
    return d;
}

static void test_seed_reproducibility(void)
{
    float a[64], b[64], c[64];
    BNNSNDArrayDescriptor desc_a = make_vec_desc(a, 64, BNNSDataTypeFloat32);
    BNNSNDArrayDescriptor desc_b = make_vec_desc(b, 64, BNNSDataTypeFloat32);
    BNNSNDArrayDescriptor desc_c = make_vec_desc(c, 64, BNNSDataTypeFloat32);

    BNNSFilterParameters params = {
        .alloc_memory = test_alloc,
        .free_memory = test_free,
    };
    BNNSRandomGenerator gu = BNNSCreateRandomGenerator(BNNSRandomGeneratorMethodAES_CTR, &params);
    CHECK(gu != NULL);
    CHECK(g_alloc_calls == 1);
    BNNSDestroyRandomGenerator(gu);
    CHECK(g_free_calls == 1);

    BNNSRandomGenerator g1 = BNNSCreateRandomGeneratorWithSeed(
        BNNSRandomGeneratorMethodAES_CTR, 0ULL, NULL);
    BNNSRandomGenerator g2 = BNNSCreateRandomGeneratorWithSeed(
        BNNSRandomGeneratorMethodAES_CTR, 0ULL, &params);
    CHECK(g1 != NULL && g2 != NULL);
    CHECK(g_alloc_calls == 2);

    CHECK(BNNSRandomFillUniformFloat(g1, &desc_a, -5.0f, 5.0f) == 0);
    CHECK(BNNSRandomFillUniformFloat(g2, &desc_b, -5.0f, 5.0f) == 0);
    CHECK(memcmp(a, b, sizeof(a)) == 0);

    BNNSRandomGenerator g3 = BNNSCreateRandomGeneratorWithSeed(
        BNNSRandomGeneratorMethodAES_CTR, 123456789ULL, NULL);
    CHECK(g3 != NULL);
    CHECK(BNNSRandomFillUniformFloat(g3, &desc_c, -5.0f, 5.0f) == 0);
    CHECK(memcmp(a, c, sizeof(a)) != 0);

    BNNSDestroyRandomGenerator(g1);
    BNNSDestroyRandomGenerator(g2);
    BNNSDestroyRandomGenerator(g3);
    CHECK(g_free_calls == 2);
}

static void test_unseeded_generators(void)
{
    float a[32], b[32];
    BNNSNDArrayDescriptor desc_a = make_vec_desc(a, 32, BNNSDataTypeFloat32);
    BNNSNDArrayDescriptor desc_b = make_vec_desc(b, 32, BNNSDataTypeFloat32);

    BNNSRandomGenerator g1 = BNNSCreateRandomGenerator(BNNSRandomGeneratorMethodAES_CTR, NULL);
    BNNSRandomGenerator g2 = BNNSCreateRandomGenerator(BNNSRandomGeneratorMethodAES_CTR, NULL);
    CHECK(g1 != NULL && g2 != NULL);
    CHECK(BNNSRandomFillUniformFloat(g1, &desc_a, 0.0f, 1.0f) == 0);
    CHECK(BNNSRandomFillUniformFloat(g2, &desc_b, 0.0f, 1.0f) == 0);
    CHECK(memcmp(a, b, sizeof(a)) != 0);
    for (size_t i = 0; i < 32; i++) {
        CHECK(isfinite(a[i]) && a[i] >= 0.0f && a[i] < 1.0f);
        CHECK(isfinite(b[i]) && b[i] >= 0.0f && b[i] < 1.0f);
    }

    BNNSDestroyRandomGenerator(g1);
    BNNSDestroyRandomGenerator(g2);
}

static void test_bounds_and_layouts(void)
{
    BNNSRandomGenerator g = BNNSCreateRandomGeneratorWithSeed(
        BNNSRandomGeneratorMethodAES_CTR, 42ULL, NULL);
    CHECK(g != NULL);

    /* 1D strided with sentinel preservation */
    float buf1d[20];
    const float sentinel = -9999.0f;
    for (size_t i = 0; i < 20; i++)
        buf1d[i] = sentinel;

    BNNSNDArrayDescriptor d1 = {
        .layout = BNNSDataLayoutVector,
        .size = { 6 },
        .stride = { 3 },
        .data = buf1d,
        .data_type = BNNSDataTypeFloat32,
    };
    CHECK(BNNSRandomFillUniformFloat(g, &d1, -10.0f, -2.5f) == 0);
    for (size_t i = 0; i < 20; i++) {
        if (i < 18 && (i % 3) == 0)
            CHECK(buf1d[i] >= -10.0f && buf1d[i] < -2.5f);
        else
            CHECK(float_bits(buf1d[i]) == float_bits(sentinel));
    }

    /* 2D LastMajor with custom stride[0]=2 and default stride[1]=0 -> 2*3=6 */
    float buf2d[24];
    for (size_t i = 0; i < 24; i++)
        buf2d[i] = sentinel;
    BNNSNDArrayDescriptor d2 = {
        .layout = BNNSDataLayout2DLastMajor,
        .size = { 3, 4 },
        .stride = { 2, 0 },
        .data = buf2d,
        .data_type = BNNSDataTypeFloat32,
    };
    CHECK(BNNSRandomFillUniformFloat(g, &d2, 0.0f, 1.0f) == 0);
    for (size_t j = 0; j < 4; j++) {
        for (size_t i = 0; i < 3; i++) {
            size_t idx = i * 2 + j * 6;
            CHECK(buf2d[idx] >= 0.0f && buf2d[idx] < 1.0f);
            CHECK(float_bits(buf2d[idx + 1]) == float_bits(sentinel));
        }
    }

    /* 2D FirstMajor with default strides: size={2, 5} -> j*1 + i*5 */
    float buf2d_fm[12];
    fill_sentinel(buf2d_fm, 12, sentinel);
    BNNSNDArrayDescriptor d2_fm = {
        .layout = BNNSDataLayout2DFirstMajor,
        .size = { 2, 5 },
        .data = buf2d_fm,
        .data_type = BNNSDataTypeFloat32,
    };
    CHECK(BNNSRandomFillUniformFloat(g, &d2_fm, 10.0f, 20.0f) == 0);
    for (size_t i = 0; i < 10; i++)
        CHECK(buf2d_fm[i] >= 10.0f && buf2d_fm[i] < 20.0f);
    CHECK(float_bits(buf2d_fm[10]) == float_bits(sentinel));
    CHECK(float_bits(buf2d_fm[11]) == float_bits(sentinel));

    /* 2D FirstMajor with explicit strides: size={3, 4}, stride={2, 10} -> j*2 + i*10 */
    float buf2d_fm_s[32];
    fill_sentinel(buf2d_fm_s, 32, sentinel);
    BNNSNDArrayDescriptor d2_fm_s = {
        .layout = BNNSDataLayout2DFirstMajor,
        .size = { 3, 4 },
        .stride = { 2, 10 },
        .data = buf2d_fm_s,
        .data_type = BNNSDataTypeFloat32,
    };
    CHECK(BNNSRandomFillUniformFloat(g, &d2_fm_s, 1.0f, 2.0f) == 0);
    size_t fm_count = 0;
    for (size_t idx = 0; idx < 32; idx++) {
        size_t i = idx / 10, rem = idx % 10;
        int expected = (i < 3 && (rem % 2) == 0 && (rem / 2) < 4);
        if (expected) {
            CHECK(buf2d_fm_s[idx] >= 1.0f && buf2d_fm_s[idx] < 2.0f);
            fm_count++;
        } else {
            CHECK(float_bits(buf2d_fm_s[idx]) == float_bits(sentinel));
        }
    }
    CHECK(fm_count == 12);

    /* MHA_DHK with unequal dims {3, 5, 2}: k=3, d=5, h=2; partial zero strides {2, 0, 0} */
    float buf_mha0[64];
    fill_sentinel(buf_mha0, 64, sentinel);
    BNNSNDArrayDescriptor dmha0 = {
        .layout = BNNSDataLayoutMHA_DHK,
        .size = { 3, 5, 2 },
        .stride = { 2, 0, 0 },
        .data = buf_mha0,
        .data_type = BNNSDataTypeFloat32,
    };
    CHECK(BNNSRandomFillUniformFloat(g, &dmha0, -2.0f, 3.0f) == 0);
    size_t mha0_count = 0;
    for (size_t idx = 0; idx < 64; idx++) {
        if (idx < 60 && (idx % 2) == 0) {
            CHECK(buf_mha0[idx] >= -2.0f && buf_mha0[idx] < 3.0f);
            mha0_count++;
        } else {
            CHECK(float_bits(buf_mha0[idx]) == float_bits(sentinel));
        }
    }
    CHECK(mha0_count == 30);

    /* MHA_DHK with explicit strides {2, 12, 26}: d*2 + h*12 + k*26 */
    float buf_mha1[80];
    fill_sentinel(buf_mha1, 80, sentinel);
    BNNSNDArrayDescriptor dmha1 = {
        .layout = BNNSDataLayoutMHA_DHK,
        .size = { 3, 5, 2 },
        .stride = { 2, 12, 26 },
        .data = buf_mha1,
        .data_type = BNNSDataTypeFloat32,
    };
    CHECK(BNNSRandomFillUniformFloat(g, &dmha1, 5.0f, 6.0f) == 0);
    size_t mha1_count = 0;
    for (size_t idx = 0; idx < 80; idx++) {
        size_t k = idx / 26, rem = idx % 26;
        size_t h = rem / 12, rem2 = rem % 12;
        int expected = (k < 3 && h < 2 && (rem2 % 2) == 0 && (rem2 / 2) < 5);
        if (expected) {
            CHECK(buf_mha1[idx] >= 5.0f && buf_mha1[idx] < 6.0f);
            mha1_count++;
        } else {
            CHECK(float_bits(buf_mha1[idx]) == float_bits(sentinel));
        }
    }
    CHECK(mha1_count == 30);

    /* 4D LastMajor with default strides */
    float buf4d[2 * 3 * 2 * 2];
    BNNSNDArrayDescriptor d4 = {
        .layout = BNNSDataLayout4DLastMajor,
        .size = { 2, 3, 2, 2 },
        .data = buf4d,
        .data_type = BNNSDataTypeFloat32,
    };
    CHECK(BNNSRandomFillUniformFloat(g, &d4, -1.0f, 1.0f) == 0);
    for (size_t i = 0; i < 24; i++)
        CHECK(buf4d[i] >= -1.0f && buf4d[i] < 1.0f);

    /* min == max */
    float buf_eq[8];
    BNNSNDArrayDescriptor deq = {
        .layout = BNNSDataLayoutVector,
        .size = { 8 },
        .data = buf_eq,
        .data_type = BNNSDataTypeFloat32,
    };
    CHECK(BNNSRandomFillUniformFloat(g, &deq, 3.25f, 3.25f) == 0);
    for (size_t i = 0; i < 8; i++)
        CHECK(buf_eq[i] == 3.25f);

    /* Adjacent floats [1.0f, nextafterf(1.0f, 2.0f)) */
    float adj_hi = nextafterf(1.0f, 2.0f);
    CHECK(BNNSRandomFillUniformFloat(g, &deq, 1.0f, adj_hi) == 0);
    for (size_t i = 0; i < 8; i++)
        CHECK(buf_eq[i] == 1.0f);

    /* Float16 and BFloat16: normal, negative, adjacent representable, and range-capped */
    uint16_t buf_fp16[32];
    BNNSNDArrayDescriptor dfp16 = make_vec_desc(buf_fp16, 32, BNNSDataTypeFloat16);
    CHECK(BNNSRandomFillUniformFloat(g, &dfp16, -2.0f, 4.0f) == 0);
    for (size_t i = 0; i < 32; i++) {
        float v = fp16_to_f32(buf_fp16[i]);
        CHECK(isfinite(v) && v >= -2.0f && v < 4.0f);
    }
    CHECK(BNNSRandomFillUniformFloat(g, &dfp16, -1.0f, 0.0f) == 0);
    for (size_t i = 0; i < 32; i++) {
        float v = fp16_to_f32(buf_fp16[i]);
        CHECK(isfinite(v) && v >= -1.0f && v < 0.0f);
    }
    CHECK(BNNSRandomFillUniformFloat(g, &dfp16, 1.0f, 1.0f + 1.0f / 1024.0f) == 0);
    for (size_t i = 0; i < 32; i++)
        CHECK(buf_fp16[i] == 0x3C00U);
    CHECK(BNNSRandomFillUniformFloat(g, &dfp16, 70000.0f, 80000.0f) == 0);
    for (size_t i = 0; i < 32; i++)
        CHECK(buf_fp16[i] == 0x7BFFU);
    CHECK(BNNSRandomFillUniformFloat(g, &dfp16, -80000.0f, -70000.0f) == 0);
    for (size_t i = 0; i < 32; i++)
        CHECK(buf_fp16[i] == 0xFBFFU);

    uint16_t buf_bf16[32];
    BNNSNDArrayDescriptor dbf16 = make_vec_desc(buf_bf16, 32, BNNSDataTypeBFloat16);
    CHECK(BNNSRandomFillUniformFloat(g, &dbf16, 0.5f, 2.5f) == 0);
    for (size_t i = 0; i < 32; i++) {
        float v = bf16_to_f32(buf_bf16[i]);
        CHECK(isfinite(v) && v >= 0.5f && v < 2.5f);
    }
    CHECK(BNNSRandomFillUniformFloat(g, &dbf16, -1.0f, 0.0f) == 0);
    for (size_t i = 0; i < 32; i++) {
        float v = bf16_to_f32(buf_bf16[i]);
        CHECK(isfinite(v) && v >= -1.0f && v < 0.0f);
    }
    CHECK(BNNSRandomFillUniformFloat(g, &dbf16, 1.0f, 1.0f + 1.0f / 128.0f) == 0);
    for (size_t i = 0; i < 32; i++)
        CHECK(buf_bf16[i] == 0x3F80U);

    BNNSDestroyRandomGenerator(g);
}

static void test_error_handling(void)
{
    BNNSDestroyRandomGenerator(NULL);

    CHECK(BNNSCreateRandomGenerator((BNNSRandomGeneratorMethod)99, NULL) == NULL);
    CHECK(BNNSCreateRandomGeneratorWithSeed((BNNSRandomGeneratorMethod)99, 1ULL, NULL) == NULL);

    BNNSFilterParameters p_fail = { .alloc_memory = fail_alloc, .free_memory = test_free };
    BNNSFilterParameters p_null = { .alloc_memory = null_alloc, .free_memory = test_free };
    BNNSFilterParameters p_only_alloc = { .alloc_memory = test_alloc, .free_memory = NULL };
    BNNSFilterParameters p_only_free = { .alloc_memory = NULL, .free_memory = test_free };
    int free_before = g_free_calls;
    CHECK(BNNSCreateRandomGeneratorWithSeed(BNNSRandomGeneratorMethodAES_CTR, 1ULL, &p_fail) == NULL);
    CHECK(BNNSCreateRandomGeneratorWithSeed(BNNSRandomGeneratorMethodAES_CTR, 1ULL, &p_null) == NULL);
    CHECK(BNNSCreateRandomGeneratorWithSeed(BNNSRandomGeneratorMethodAES_CTR, 1ULL, &p_only_alloc) == NULL);
    CHECK(BNNSCreateRandomGeneratorWithSeed(BNNSRandomGeneratorMethodAES_CTR, 1ULL, &p_only_free) == NULL);
    CHECK(BNNSCreateRandomGenerator(BNNSRandomGeneratorMethodAES_CTR, &p_only_alloc) == NULL);
    CHECK(BNNSCreateRandomGenerator(BNNSRandomGeneratorMethodAES_CTR, &p_only_free) == NULL);
    CHECK(g_free_calls == free_before);

    BNNSRandomGenerator g = BNNSCreateRandomGeneratorWithSeed(
        BNNSRandomGeneratorMethodAES_CTR, 7ULL, NULL);
    CHECK(g != NULL);

    const float err_sentinel = 123.5f;
    float buf[4] = { err_sentinel, err_sentinel, err_sentinel, err_sentinel };
    BNNSNDArrayDescriptor valid = make_vec_desc(buf, 4, BNNSDataTypeFloat32);

    CHECK(BNNSRandomFillUniformFloat(NULL, &valid, 0.0f, 1.0f) == -1);
    CHECK(BNNSRandomFillUniformFloat(g, NULL, 0.0f, 1.0f) == -1);

    BNNSNDArrayDescriptor null_data = valid;
    null_data.data = NULL;
    CHECK(BNNSRandomFillUniformFloat(g, &null_data, 0.0f, 1.0f) == -1);

    CHECK(BNNSRandomFillUniformFloat(g, &valid, 2.0f, 1.0f) == -1);
    CHECK(BNNSRandomFillUniformFloat(g, &valid, NAN, 1.0f) == -1);
    CHECK(BNNSRandomFillUniformFloat(g, &valid, 0.0f, NAN) == -1);
    CHECK(BNNSRandomFillUniformFloat(g, &valid, -INFINITY, 1.0f) == -1);
    CHECK(BNNSRandomFillUniformFloat(g, &valid, 0.0f, INFINITY) == -1);

    BNNSNDArrayDescriptor bad_type = valid;
    bad_type.data_type = BNNSDataTypeInt32;
    CHECK(BNNSRandomFillUniformFloat(g, &bad_type, 0.0f, 1.0f) == -1);

    BNNSNDArrayDescriptor bad_layout = valid;
    bad_layout.layout = BNNSDataLayoutFullyConnectedSparse;
    CHECK(BNNSRandomFillUniformFloat(g, &bad_layout, 0.0f, 1.0f) == -1);

    BNNSNDArrayDescriptor zero_size0 = valid;
    zero_size0.size[0] = 0;
    CHECK(BNNSRandomFillUniformFloat(g, &zero_size0, 0.0f, 1.0f) == -1);

    BNNSNDArrayDescriptor zero_size1 = {
        .layout = BNNSDataLayout2DLastMajor,
        .size = { 2, 0 },
        .data = buf,
        .data_type = BNNSDataTypeFloat32,
    };
    CHECK(BNNSRandomFillUniformFloat(g, &zero_size1, 0.0f, 1.0f) == -1);

    BNNSNDArrayDescriptor overflow_stride = {
        .layout = BNNSDataLayout2DLastMajor,
        .size = { SIZE_MAX / 2, 4 },
        .stride = { 4, 0 },
        .data = buf,
        .data_type = BNNSDataTypeFloat32,
    };
    CHECK(BNNSRandomFillUniformFloat(g, &overflow_stride, 0.0f, 1.0f) == -1);

    BNNSNDArrayDescriptor overflow_default_stride = {
        .layout = BNNSDataLayout2DLastMajor,
        .size = { 2, 2 },
        .stride = { SIZE_MAX / 2 + 1, 0 },
        .data = buf,
        .data_type = BNNSDataTypeFloat32,
    };
    CHECK(BNNSRandomFillUniformFloat(g, &overflow_default_stride, 0.0f, 1.0f) == -1);

    for (size_t i = 0; i < 4; i++)
        CHECK(float_bits(buf[i]) == float_bits(err_sentinel));

    BNNSDestroyRandomGenerator(g);
}

struct thread_ctx {
    BNNSRandomGenerator gen;
    float out[256];
    int rc;
};

static void *worker_fn(void *arg)
{
    struct thread_ctx *ctx = (struct thread_ctx *)arg;
    BNNSNDArrayDescriptor desc = {
        .layout = BNNSDataLayoutVector,
        .size = { 256 },
        .data = ctx->out,
        .data_type = BNNSDataTypeFloat32,
    };
    ctx->rc = 0;
    for (int iter = 0; iter < 16; iter++) {
        if (BNNSRandomFillUniformFloat(ctx->gen, &desc, -3.0f, 7.0f) != 0) {
            ctx->rc = -1;
            return NULL;
        }
        for (size_t i = 0; i < 256; i++) {
            if (!isfinite(ctx->out[i]) || ctx->out[i] < -3.0f || ctx->out[i] >= 7.0f) {
                ctx->rc = -1;
                return NULL;
            }
        }
    }
    return NULL;
}

static void test_concurrent_fill(void)
{
    BNNSRandomGenerator g = BNNSCreateRandomGeneratorWithSeed(
        BNNSRandomGeneratorMethodAES_CTR, 999ULL, NULL);
    CHECK(g != NULL);

    enum { NTHREADS = 4 };
    pthread_t tids[NTHREADS];
    struct thread_ctx ctxs[NTHREADS];

    for (int i = 0; i < NTHREADS; i++) {
        ctxs[i].gen = g;
        ctxs[i].rc = -1;
        CHECK(pthread_create(&tids[i], NULL, worker_fn, &ctxs[i]) == 0);
    }
    for (int i = 0; i < NTHREADS; i++) {
        CHECK(pthread_join(tids[i], NULL) == 0);
        CHECK(ctxs[i].rc == 0);
    }

    BNNSDestroyRandomGenerator(g);
}

int main(void)
{
    test_seed_reproducibility();
    test_unseeded_generators();
    test_bounds_and_layouts();
    test_error_handling();
    test_concurrent_fill();

    if (g_failures != 0) {
        fprintf(stderr, "bnns_random_generator: %d failure(s)\n", g_failures);
        return 1;
    }
    printf("PASS bnns_random_generator\n");
    return 0;
}
