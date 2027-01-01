/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef QT29_POLICY_H
#define QT29_POLICY_H

#include "qt28_convert.h"
#include "qt49_extension.h"

static inline uint32_t qt29_gcd(uint32_t a, uint32_t b)
{
    while (b) {
        uint32_t r=a%b;
        a=b;
        b=r;
    }
    return a;
}

/*
 * Experimental QT29 policy, derived from public API
 * observations. No case-specific exception table.
 */
static inline bool qt33_prior_convert(
    int64_t v,int32_t f,int32_t t,int64_t *out)
{
    if (!qt28_convert(v,f,t,out))
        return false;

    if (v!=INT64_MIN && f>2 && t>f) {
        int64_t original;
        int64_t z=*out;

        uint64_t m=qt_time_abs(v);
        uint64_t p=m*(uint64_t)(uint32_t)t;
        uint32_t lo=(uint32_t)p;
        uint64_t u=qt_time_abs(z);

        uint64_t rem=
            ((m%(uint32_t)f)*(uint64_t)(uint32_t)t)
            %(uint32_t)f;

        if (
            qt_time_convert(v,f,t,&original)
            && original==z
            && z<INT64_MAX
            && ((uint64_t)z & UINT64_C(1))
            && rem==0
            && (lo & UINT32_C(0x80000000))
            && (((u & (UINT64_C(1)<<31)) != 0))
        )
            *out=z+1;
    }

    return true;
}

/*
 * Experimental QT33 conversion policy, derived from the
 * independently measured QT32 Mojave corpus.
 * The existing QT29 implementation remains the baseline.
 */
static inline bool qt35_prior_convert(int64_t v, int32_t f,
                                 int32_t t, int64_t *out)
{
    if (!qt33_prior_convert(v,f,t,out))
        return false;

    if (!out || f <= 0 || t <= 0 ||
        f == t || v == INT64_MIN)
        return true;

    const int64_t z = *out;
    const uint64_t m = qt_time_abs(v);

    const uint64_t product_low =
        (uint64_t)(uint32_t)m * (uint32_t)t;

    const uint64_t rem =
        ((m % (uint32_t)f) *
         (uint64_t)(uint32_t)t) % (uint32_t)f;

    const struct qt_time_magnitude a =
        qt_time_scaled(v,(uint32_t)f,(uint32_t)t);

    const uint64_t limit =
        (uint64_t)INT64_MAX + (unsigned)(v < 0);

    const bool overflow = a.high || a.low > limit;
    const bool p31 =
        (product_low & (UINT64_C(1)<<31)) != 0;
    const bool q31 =
        (a.low & (UINT64_C(1)<<31)) != 0;

    const int64_t coarse = INT64_C(9223372032559808512);
    int delta = 0;

    if (overflow) {
        if (v > 0 && f == 1 && t > 1 &&
            (t & 1) && (m & 1) && z == coarse)
            delta += 2;

        if (f == 2 && t > f && rem &&
            (z == coarse || z == -coarse))
            delta += 1;
    } else {
        const int64_t q =
            v < 0 ?
                (a.low == (UINT64_C(1)<<63) ?
                    INT64_MIN : -(int64_t)a.low)
                : (int64_t)a.low;

        if (z == q) {
            if (v > 0 && f == 1 && t > 1 &&
                (t & 1) && (m & 1) && p31 &&
                q <= INT64_MAX-3)
                delta += 3;

            if (v < 0 && f == 1 && t > 1 &&
                (t & 1) && (m & 1) && p31 &&
                q > INT64_MIN)
                delta -= 1;

            if (f == 2 && t > f && !rem &&
                (a.low & 1) && q < INT64_MAX &&
                (p31 || q31))
                delta += 1;

            if (f == 2 && t > f && rem && p31)
                delta += v > 0 ? 1 : -1;

            if (f > 2 && t > f && !rem &&
                (a.low & 1) && q < INT64_MAX && q31)
                delta += 1;
        }
    }

    if ((delta > 0 && z > INT64_MAX-delta) ||
        (delta < 0 && z < INT64_MIN-delta))
        return true;

    *out = z + delta;
    return true;
}

/*
 * QT35 experimental Mojave compatibility policy.
 *
 * R001: for an otherwise uncorrected inexact upward
 * conversion, an odd product, a remainder of from-1,
 * and bit 31 of the truncated quotient together select
 * one further unit away from zero.
 *
 * The historical and prospective API observations
 * are recorded in QT34. This is an empirical rule,
 * not a claim about Apple's internal implementation.
 */
static inline bool qt37_prior_convert(int64_t v, int32_t f,
                                int32_t t, int64_t *out)
{
    if (!qt35_prior_convert(v,f,t,out))
        return false;

    if (!out || f <= 0 || t <= f || v == INT64_MIN)
        return true;

    const int64_t z = *out;
    const uint64_t m = qt_time_abs(v);

    /* Low product bit, without multiplying 96 bits. */
    if (!(m & (uint32_t)t & UINT64_C(1)))
        return true;

    const uint64_t rem =
        ((m % (uint32_t)f) *
         (uint64_t)(uint32_t)t) % (uint32_t)f;

    if (!rem || rem != (uint32_t)f - 1)
        return true;

    const struct qt_time_magnitude a =
        qt_time_scaled(v,(uint32_t)f,(uint32_t)t);

    const uint64_t limit =
        (uint64_t)INT64_MAX + (unsigned)(v < 0);

    if (a.high || a.low > limit)
        return true;

    const int64_t q =
        v < 0 ?
            (a.low == (UINT64_C(1)<<63) ?
                INT64_MIN : -(int64_t)a.low)
            : (int64_t)a.low;

    /* Only the uncorrected arithmetic family. */
    if (z != q)
        return true;

    /*
     * Recover the truncated magnitude before the
     * historical upward-scale rounding adjustment.
     * For the negative-zero clamp, both possible
     * small magnitudes have bit 31 clear.
     */
    const uint64_t trunc =
        v < 0 ? a.low + 1 : a.low - 1;

    if (!(trunc & (UINT64_C(1)<<31)))
        return true;

    /* Defined circular arithmetic at signed limits. */
    if (v < 0)
        *out = z == INT64_MIN ? INT64_MAX : z - 1;
    else
        *out = z == INT64_MAX ? INT64_MIN : z + 1;

    return true;
}

/*
 * Experimental QT37 policy.
 *
 * QT36 selected four additional empirical rules.
 * All predicates are evaluated against the QT33
 * arithmetic family. QT35/R001 keeps priority.
 * These rules are not a claim about Apple's
 * internal implementation.
 */
static inline int64_t qt37_wrap_delta(int64_t z,int64_t delta)
{
    const uint64_t u=(uint64_t)z+(uint64_t)delta;

    return u <= (uint64_t)INT64_MAX ? (int64_t)u :
        INT64_MIN+(int64_t)(u-(UINT64_C(1)<<63));
}

static inline int64_t qt37_apply(int64_t v,int32_t f,int32_t t,
                                  int64_t z33,int64_t z35)
{
    if(f<=0 || t<=0 || f==t || v==INT64_MIN || z33!=z35)
        return z35;

    const uint64_t m=qt_time_abs(v);
    const uint64_t p=(uint64_t)(uint32_t)m*(uint32_t)t;

    const uint64_t rem=
        ((m%(uint32_t)f)*(uint64_t)(uint32_t)t)%(uint32_t)f;

    const struct qt_time_magnitude a=
        qt_time_scaled(v,(uint32_t)f,(uint32_t)t);

    const uint64_t limit=
        (uint64_t)INT64_MAX+(unsigned)(v<0);

    if(a.high || a.low>limit)
        return z35;

    const int64_t q=v<0 ?
        (a.low==(UINT64_C(1)<<63) ?
         INT64_MIN : -(int64_t)a.low) : (int64_t)a.low;

    const bool raw=z33==q;
    const bool q31=(a.low&(UINT64_C(1)<<31))!=0;

    /* R016: decreasing, inexact scale. */
    if(raw && t<f && rem && q31 && rem==(uint32_t)f-1) {

        uint32_t g=(uint32_t)f,h=(uint32_t)t;

        while(h) {
            const uint32_t r=g%h;
            g=h;
            h=r;
        }

        if((rem/g)&1)
            return qt37_wrap_delta(z35,-1);
    }

    /* R004: corrected exact upward conversion. */
    if(!raw && t>f && !rem &&
       (p&(UINT64_C(1)<<30)) && ((uint64_t)z33&1))
        return qt37_wrap_delta(z35,-INT64_C(2147483647));

    /* R015: odd exact upward quotient. */
    if(raw && t>f && !rem && q31 && (a.low&1))
        return qt37_wrap_delta(z35,v<0?-1:1);

    /* R025: remaining source-scale-two downscaling. */
    if(raw && t<f && rem && f==2 && (m&(UINT64_C(1)<<31)))
        return qt37_wrap_delta(z35,1);

    return z35;
}

static inline bool qt49r3_base_convert(int64_t v,int32_t f,
                                int32_t t,int64_t *out)
{
    if(!qt37_prior_convert(v,f,t,out))
        return false;

    if(!out || f<=0 || t<=0 || f==t || v==INT64_MIN)
        return true;

    int64_t z33;

    if(!qt35_prior_convert(v,f,t,&z33))
        return true;

    *out=qt37_apply(v,f,t,z33,*out);

    return true;
}




static inline int64_t qt29_signed_bits(uint64_t v)
{
    const uint64_t edge=UINT64_C(1)<<63;

    return v<edge
        ? (int64_t)v
        : INT64_MIN+(int64_t)(v-edge);
}


/* QT50: QT49-R3 autonomous value engine at the shared conversion boundary.
 * Black-box Mojave public-API evidence: 231448 distinct observations.
 * Preserve the existing failure and output-pointer contract.
 */
static inline bool qt29_convert(int64_t v,int32_t f,
                                int32_t t,int64_t *out)
{
    if (!qt49r3_base_convert(v,f,t,out))
        return false;

    *out = qt29_signed_bits(qt49_extend(
        v,f,t,(uint64_t)*out,0,0));

    return true;
}

static inline int qt29_calculate(
    int64_t x,int32_t f,int64_t y,int32_t t,
    int subtract,int64_t *out)
{
    
    int64_t q;

    if (!out || !qt29_convert(y,t,f,&q))
        return -1;

    bool wrap=true;
    bool saturate=false;

    if (wrap) {
        uint64_t a=(uint64_t)x;
        uint64_t b=(uint64_t)q;

        *out=qt29_signed_bits(
            subtract ? a-b : a+b
        );
        return 0;
    }

    bool positive_overflow;
    bool negative_overflow;

    if (subtract) {
        positive_overflow=q<0 && x>INT64_MAX+q;
        negative_overflow=q>0 && x<INT64_MIN+q;
    } else {
        positive_overflow=q>0 && x>INT64_MAX-q;
        negative_overflow=q<0 && x<INT64_MIN-q;
    }

    if (positive_overflow || negative_overflow) {
        if (!saturate)
            return -1;

        *out=positive_overflow
            ? INT64_MAX : INT64_MIN;

        return 0;
    }

    *out=subtract ? x-q : x+q;
    return 0;

}

#endif
