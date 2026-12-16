/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <BNNS/BNNS.h>
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct bnns_random_generator {
    pthread_mutex_t lock;
    uint64_t state[4];
    BNNSFree free_memory;
};

static uint64_t splitmix64_next(uint64_t *state)
{
    uint64_t z = (*state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static inline uint64_t rotl64(uint64_t x, int k)
{
    return (x << k) | (x >> (64 - k));
}

static uint64_t xoshiro256ss_next(uint64_t s[4])
{
    const uint64_t result = rotl64(s[1] * 5ULL, 7) * 9ULL;
    const uint64_t t = s[1] << 17;

    s[2] ^= s[0];
    s[3] ^= s[1];
    s[1] ^= s[2];
    s[0] ^= s[3];

    s[2] ^= t;
    s[3] = rotl64(s[3], 45);

    return result;
}

static double prng_next_unit_double(struct bnns_random_generator *gen)
{
    return (double)(xoshiro256ss_next(gen->state) >> 11) * 0x1.0p-53;
}

static uint16_t prev_ieee16(uint16_t x)
{
    if ((x & 0x7FFFU) == 0)
        return 0x8001U;
    if ((x & 0x8000U) != 0)
        return (uint16_t)(x + 1U);
    return (uint16_t)(x - 1U);
}

static float bf16_to_float(uint16_t h)
{
    uint32_t u = (uint32_t)h << 16;
    float f;
    memcpy(&f, &u, sizeof(f));
    return f;
}

static uint16_t float_to_bf16_finite(float f)
{
    const float max_bf16 = bf16_to_float(0x7F7FU);
    if (f >= max_bf16)
        return 0x7F7FU;
    if (f <= -max_bf16)
        return 0xFF7FU;

    uint32_t u;
    memcpy(&u, &f, sizeof(u));
    u += 0x7FFFU + ((u >> 16) & 1U);
    uint16_t res = (uint16_t)(u >> 16);
    if (res == 0x7F80U) return 0x7F7FU;
    if (res == 0xFF80U) return 0xFF7FU;
    return res;
}

static float fp16_to_float(uint16_t h)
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
            while ((frac & 0x400U) == 0) { frac <<= 1; e--; }
            u = sign | (e << 23) | ((frac & 0x3FFU) << 13);
        }
    } else if (exp == 31) {
        u = sign | 0x7F800000U | (frac << 13);
    } else {
        u = sign | ((exp + 112U) << 23) | (frac << 13);
    }

    float f;
    memcpy(&f, &u, sizeof(f));
    return f;
}

static uint16_t float_to_fp16_finite(float f)
{
    if (f >= 65504.0f)
        return 0x7BFFU;
    if (f <= -65504.0f)
        return 0xFBFFU;

    uint32_t u;
    memcpy(&u, &f, sizeof(u));
    uint16_t sign = (uint16_t)((u >> 16) & 0x8000U);
    uint32_t abs_u = u & 0x7FFFFFFFU;

    if (abs_u < 0x33000000U)
        return sign;

    if (abs_u < 0x38800000U) {
        int exp_f = (int)(abs_u >> 23) - 127;
        uint32_t mant = 0x00800000U | (abs_u & 0x007FFFFFU);
        int shift = -14 - exp_f + 13;
        uint32_t round_bit = 1U << (shift - 1);
        uint32_t sticky_mask = round_bit - 1U;
        uint32_t res_frac = mant >> shift;
        if ((mant & round_bit) && ((mant & sticky_mask) || (res_frac & 1U)))
            res_frac++;
        return (uint16_t)(sign | res_frac);
    }

    int new_exp = (int)(abs_u >> 23) - 112;
    uint32_t frac = abs_u & 0x007FFFFFU;
    uint32_t lsb = (frac >> 13) & 1U;
    uint32_t frac_rounded = (frac + 0x0FFFU + lsb) >> 13;
    if (frac_rounded == 0x400U) {
        frac_rounded = 0;
        new_exp++;
    }
    if (new_exp >= 31)
        return (uint16_t)(sign | 0x7BFFU);
    return (uint16_t)(sign | ((uint16_t)new_exp << 10) | (uint16_t)frac_rounded);
}

static float sample_uniform_f32(struct bnns_random_generator *gen, float a, float b)
{
    if (a == b)
        return a;

    double da = (double)a, span = (double)b - (double)a;
    for (int attempt = 0; attempt < 8; attempt++) {
        float val = (float)(da + span * prng_next_unit_double(gen));
        if (val >= a && val < b)
            return val;
    }

    float clamped = nextafterf(b, a);
    return (clamped < a) ? a : clamped;
}

static uint16_t sample_uniform_16(struct bnns_random_generator *gen,
                                  float a, float b, bool is_bf16)
{
    uint16_t (*to_16)(float) = is_bf16 ? float_to_bf16_finite : float_to_fp16_finite;
    float (*to_f32)(uint16_t) = is_bf16 ? bf16_to_float : fp16_to_float;

    uint16_t a16 = to_16(a), b16 = to_16(b);
    float fa = to_f32(a16), fb = to_f32(b16);
    if (fa >= fb)
        return a16;

    double da = (double)fa, span = (double)fb - da;
    for (int attempt = 0; attempt < 8; attempt++) {
        uint16_t h = to_16((float)(da + span * prng_next_unit_double(gen)));
        float fh = to_f32(h);
        if (fh >= fa && fh < fb)
            return h;
    }

    uint16_t clamped = prev_ieee16(b16);
    return (to_f32(clamped) < fa) ? a16 : clamped;
}

enum axis_mode {
    AXIS_LAST_MAJOR = 0,
    AXIS_FIRST_MAJOR = 1,
    AXIS_MHA_DHK = 2,
};

static int parse_layout(BNNSDataLayout layout, size_t *rank_out,
                        size_t size_perm[BNNS_MAX_TENSOR_DIMENSION])
{
    static const struct {
        BNNSDataLayout layout;
        uint8_t rank;
        uint8_t mode;
    } kLayouts[] = {
        { BNNSDataLayoutVector, 1, AXIS_LAST_MAJOR },
        { BNNSDataLayout1DLastMajor, 1, AXIS_LAST_MAJOR },
        { BNNSDataLayout1DFirstMajor, 1, AXIS_LAST_MAJOR },
        { BNNSDataLayoutRowMajorMatrix, 2, AXIS_LAST_MAJOR },
        { BNNSDataLayoutColumnMajorMatrix, 2, AXIS_LAST_MAJOR },
        { BNNSDataLayout2DLastMajor, 2, AXIS_LAST_MAJOR },
        { BNNSDataLayout2DFirstMajor, 2, AXIS_FIRST_MAJOR },
        { BNNSDataLayoutImageCHW, 3, AXIS_LAST_MAJOR },
        { BNNSDataLayoutSNE, 3, AXIS_LAST_MAJOR },
        { BNNSDataLayoutNSE, 3, AXIS_LAST_MAJOR },
        { BNNSDataLayoutMHA_DHK, 3, AXIS_MHA_DHK },
        { BNNSDataLayout3DLastMajor, 3, AXIS_LAST_MAJOR },
        { BNNSDataLayout3DFirstMajor, 3, AXIS_FIRST_MAJOR },
        { BNNSDataLayoutConvolutionWeightsOIHW, 4, AXIS_LAST_MAJOR },
        { BNNSDataLayoutConvolutionWeightsOIHrWr, 4, AXIS_LAST_MAJOR },
        { BNNSDataLayoutConvolutionWeightsIOHrWr, 4, AXIS_LAST_MAJOR },
        { BNNSDataLayout4DLastMajor, 4, AXIS_LAST_MAJOR },
        { BNNSDataLayout4DFirstMajor, 4, AXIS_FIRST_MAJOR },
        { BNNSDataLayout5DLastMajor, 5, AXIS_LAST_MAJOR },
        { BNNSDataLayout5DFirstMajor, 5, AXIS_FIRST_MAJOR },
        { BNNSDataLayout6DLastMajor, 6, AXIS_LAST_MAJOR },
        { BNNSDataLayout6DFirstMajor, 6, AXIS_FIRST_MAJOR },
        { BNNSDataLayout7DLastMajor, 7, AXIS_LAST_MAJOR },
        { BNNSDataLayout7DFirstMajor, 7, AXIS_FIRST_MAJOR },
        { BNNSDataLayout8DLastMajor, 8, AXIS_LAST_MAJOR },
        { BNNSDataLayout8DFirstMajor, 8, AXIS_FIRST_MAJOR },
    };

    for (size_t i = 0; i < sizeof(kLayouts) / sizeof(kLayouts[0]); i++) {
        if (kLayouts[i].layout != layout)
            continue;
        size_t rank = kLayouts[i].rank;
        *rank_out = rank;
        if (kLayouts[i].mode == AXIS_MHA_DHK) {
            size_perm[0] = 1;
            size_perm[1] = 2;
            size_perm[2] = 0;
        } else {
            for (size_t k = 0; k < rank; k++)
                size_perm[k] = (kLayouts[i].mode == AXIS_FIRST_MAJOR) ? (rank - 1 - k) : k;
        }
        return 0;
    }
    return -1;
}

static bool valid_filter_params(const BNNSFilterParameters *filter_params)
{
    return !filter_params ||
           ((filter_params->alloc_memory == NULL) == (filter_params->free_memory == NULL));
}

static void free_gen_mem(BNNSFree free_fn, void *ptr)
{
    if (free_fn)
        free_fn(ptr);
    else
        free(ptr);
}

BNNSRandomGenerator BNNSCreateRandomGeneratorWithSeed(BNNSRandomGeneratorMethod method,
                                                      uint64_t seed,
                                                      const BNNSFilterParameters *filter_params)
{
    if (method != BNNSRandomGeneratorMethodAES_CTR || !valid_filter_params(filter_params))
        return NULL;

    struct bnns_random_generator *gen = NULL;
    BNNSAlloc alloc_fn = filter_params ? filter_params->alloc_memory : NULL;
    BNNSFree free_fn = filter_params ? filter_params->free_memory : NULL;

    if (alloc_fn) {
        void *mem = NULL;
        if (alloc_fn(&mem, 16, sizeof(*gen)) != 0 || !mem)
            return NULL;
        gen = (struct bnns_random_generator *)mem;
        memset(gen, 0, sizeof(*gen));
    } else {
        gen = (struct bnns_random_generator *)calloc(1, sizeof(*gen));
        if (!gen)
            return NULL;
    }

    if (pthread_mutex_init(&gen->lock, NULL) != 0) {
        free_gen_mem(free_fn, gen);
        return NULL;
    }

    uint64_t sm = seed;
    for (int i = 0; i < 4; i++)
        gen->state[i] = splitmix64_next(&sm);
    if ((gen->state[0] | gen->state[1] | gen->state[2] | gen->state[3]) == 0)
        gen->state[0] = 0x9e3779b97f4a7c15ULL;

    gen->free_memory = free_fn;
    return (BNNSRandomGenerator)gen;
}

BNNSRandomGenerator BNNSCreateRandomGenerator(BNNSRandomGeneratorMethod method,
                                              const BNNSFilterParameters *filter_params)
{
    if (method != BNNSRandomGeneratorMethodAES_CTR || !valid_filter_params(filter_params))
        return NULL;

    uint64_t seed = 0;
    arc4random_buf(&seed, sizeof(seed));
    return BNNSCreateRandomGeneratorWithSeed(method, seed, filter_params);
}

void BNNSDestroyRandomGenerator(BNNSRandomGenerator generator)
{
    if (!generator)
        return;

    struct bnns_random_generator *gen = (struct bnns_random_generator *)generator;
    BNNSFree free_fn = gen->free_memory;
    pthread_mutex_destroy(&gen->lock);
    free_gen_mem(free_fn, gen);
}

int BNNSRandomFillUniformFloat(BNNSRandomGenerator generator,
                               BNNSNDArrayDescriptor *desc,
                               float a,
                               float b)
{
    if (!generator || !desc || !desc->data)
        return -1;
    if (!isfinite(a) || !isfinite(b) || a > b)
        return -1;

    size_t elem_size;
    if (desc->data_type == BNNSDataTypeFloat32)
        elem_size = sizeof(float);
    else if (desc->data_type == BNNSDataTypeFloat16 || desc->data_type == BNNSDataTypeBFloat16)
        elem_size = sizeof(uint16_t);
    else
        return -1;

    size_t rank = 0;
    size_t size_perm[BNNS_MAX_TENSOR_DIMENSION] = {0};
    if (parse_layout(desc->layout, &rank, size_perm) != 0)
        return -1;

    size_t eff_size[BNNS_MAX_TENSOR_DIMENSION] = {0};
    size_t eff_stride[BNNS_MAX_TENSOR_DIMENSION] = {0};
    size_t max_index = 0;

    for (size_t k = 0; k < rank; k++) {
        size_t sz = desc->size[size_perm[k]];
        if (sz == 0)
            return -1;
        eff_size[k] = sz;

        if (desc->stride[k] != 0) {
            eff_stride[k] = desc->stride[k];
        } else if (k == 0) {
            eff_stride[k] = 1;
        } else {
            if (eff_stride[k - 1] > SIZE_MAX / eff_size[k - 1])
                return -1;
            eff_stride[k] = eff_size[k - 1] * eff_stride[k - 1];
        }

        size_t span = eff_size[k] - 1;
        if (span != 0) {
            if (eff_stride[k] > SIZE_MAX / span)
                return -1;
            size_t term = span * eff_stride[k];
            if (max_index > SIZE_MAX - term)
                return -1;
            max_index += term;
        }
    }

    if (max_index > (SIZE_MAX / elem_size) - 1)
        return -1;

    struct bnns_random_generator *gen = (struct bnns_random_generator *)generator;
    pthread_mutex_lock(&gen->lock);

    size_t coord[BNNS_MAX_TENSOR_DIMENSION] = {0};
    size_t offset = 0;
    float *out_f32 = (float *)desc->data;
    uint16_t *out_16 = (uint16_t *)desc->data;
    bool is_bf16 = (desc->data_type == BNNSDataTypeBFloat16);

    for (;;) {
        if (desc->data_type == BNNSDataTypeFloat32)
            out_f32[offset] = sample_uniform_f32(gen, a, b);
        else
            out_16[offset] = sample_uniform_16(gen, a, b, is_bf16);

        size_t dim = 0;
        while (dim < rank) {
            coord[dim]++;
            if (coord[dim] < eff_size[dim]) {
                offset += eff_stride[dim];
                break;
            }
            offset -= (eff_size[dim] - 1) * eff_stride[dim];
            coord[dim] = 0;
            dim++;
        }
        if (dim == rank)
            break;
    }

    pthread_mutex_unlock(&gen->lock);
    return 0;
}
