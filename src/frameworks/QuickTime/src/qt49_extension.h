
#ifndef QT49_EXTENSION_H
#define QT49_EXTENSION_H

#include <stdint.h>
#include <limits.h>

#define QT49_W (UINT64_C(1)<<32)
#define QT49_S (UINT64_C(1)<<31)
#define QT49_M (QT49_W-1)
#define QT49_HI UINT64_C(0x7fffffffffffffff)

#define QT49_RULES 17
#define QT49_STAGES 9

struct qt49_div {
    uint64_t n, r, h, u, nl, q, sg;
    uint32_t q2;
    int ok, odd, neg;
};

/*
 * Exact unsigned 96-bit multiplication and division.
 * No compiler-specific 128-bit integer dependency.
 * Precondition: positive source and target scales.
 */

static inline struct qt49_div
qt49_divide(int64_t v, uint32_t f, uint32_t t)
{
    struct qt49_div a;

    uint64_t av = v < 0
        ? UINT64_C(0)-(uint64_t)v
        : (uint64_t)v;

    uint64_t low = (av & QT49_M)*t;
    uint64_t high = (av>>32)*t+(low>>32);
    uint64_t top = high>>32;

    uint64_t mid =
        ((top%f)<<32)|(high&QT49_M);

    a.h = mid%f;

    uint64_t bottom =
        (a.h<<32)|(low&QT49_M);

    a.q2 = (uint32_t)(top/f);
    a.nl = bottom/f;
    a.n = ((mid/f)<<32)|a.nl;
    a.r = bottom%f;
    a.u = low&QT49_M;

    a.neg = v < 0;

    a.sg = a.neg
        ? UINT64_MAX
        : UINT64_C(1);

    a.q = a.neg
        ? UINT64_C(0)-a.n
        : a.n;

    a.ok =
        a.q2==0 &&
        a.n<=QT49_HI+(uint64_t)a.neg;

    a.odd = (a.u&1)!=0;

    return a;
}


struct qt49_raw {
    uint64_t q;
    unsigned flags;
};


/*
 * Historical raw quotient, as authenticated in
 * QT49-R2/RAW-REFERENCE.py.
 *
 * Signed truncation, followed by +1 on inexact
 * upward conversions, followed by the negative
 * zero clamp.
 *
 * Retain a 96-bit unsigned magnitude until the
 * signed representability flags are established.
 */

static inline struct qt49_raw
qt49_raw_value(
    struct qt49_div a,
    uint64_t f,
    uint64_t t
)
{
    uint64_t mag=a.n;
    uint32_t top=a.q2;

    if(t>f && a.r) {
        if(a.neg) {
            if(top || mag>1) {
                top-=mag==0;
                --mag;
            }
        } else {
            ++mag;
            top+=mag==0;
        }
    }

    if(a.neg && !top && !mag)
        mag=1;

    struct qt49_raw x;

    x.q=a.neg
        ? UINT64_C(0)-mag
        : mag;

    x.flags=(
        top==0 &&
        mag<=QT49_HI+(unsigned)a.neg
    ) ? 1U : 0U;

    if(!a.neg && top==0 && mag==QT49_HI+1)
        x.flags|=2U;

    return x;
}

#define QT49_RAW_AUTONOMOUS 1

/*
 * QT38-QT48 arithmetic extensions.
 *
 * z: bit pattern returned by the qualified QT37 base.
 *
 * disabled: experimental ablation mask, zero in
 * the complete candidate.
 *
 * trace: optional intermediate stage observations.
 *
 * All potentially overflowing operations use
 * unsigned modular arithmetic.
 */

static inline uint64_t
qt49_extend_state(
    int64_t v,
    int32_t fs,
    int32_t ts,
    uint64_t z,
    uint32_t disabled,
    uint64_t *trace,
    const struct qt49_raw *supplied
)
{
#define ON(i) \
    ((disabled & (UINT32_C(1)<<(i)))==0)

#define TRACE(i) \
    do { if (trace) trace[i]=z; } while(0)

    if (
        fs<=0 ||
        ts<=0 ||
        fs==ts ||
        v==INT64_MIN
    ) {
        if (trace)
            for (int i=0;i<QT49_STAGES;i++)
                trace[i]=z;

        return z;
    }

    uint64_t f=(uint32_t)fs;
    uint64_t t=(uint32_t)ts;

    struct qt49_div a=
        qt49_divide(
            v,(uint32_t)f,(uint32_t)t
        );

    uint64_t r=a.r;
    uint64_t u=a.u;
    uint64_t h=a.h;
    uint64_t nl=a.nl;
    struct qt49_raw raw=supplied
        ? *supplied
        : qt49_raw_value(a,f,t);

    uint64_t q=raw.q;
    uint64_t truncated=a.q;
    uint64_t sg=a.sg;

    a.ok=(raw.flags&1U)!=0;


    int up=t>f;
    int down=t<f;
    int pre=2*h+2==f;

    /* QT38 */

    if (
        ON(0) && a.ok && down && r &&
        z!=q &&
        (
            z!=q+sg ||
            q==(a.neg ? QT49_HI+1 : QT49_HI)
        ) &&
        !(q&(QT49_S>>1))
    )
        z+=2*sg;

    TRACE(0);

    /* QT40 */

    if (a.ok) {
        if (
            ON(1) && down && r &&
            u+f-r<QT49_W && z!=q
        )
            z=q+sg;

        else if (
            ON(2) && up && !r &&
            (nl&(QT49_S>>1)) &&
            ((u+f)&QT49_M)==0
        )
            z=q+1;
    }

    TRACE(1);

    /* QT41 */

    if (!a.ok) {
        if (
            ON(3) && (raw.flags&2U) &&
            u==QT49_M
        )
            z=QT49_HI;
    } else {
        if (
            ON(4) && r &&
            u==QT49_M &&
            nl==QT49_M
        )
            z=q-sg;

        else if (
            ON(5) && down && r &&
            u==QT49_M &&
            nl==QT49_S-1
        )
            z=q+sg;
    }

    TRACE(2);

    /* QT42 ordered predicates. */

    if (a.ok) {
        if (
            ON(6) && up && !r &&
            pre && (u&QT49_S) &&
            (nl&1)
        )
            z=q+1;

        else if (
            ON(7) && down && r &&
            pre && (u&QT49_S) &&
            r+1==f
        )
            z=q+sg;

        else if (
            ON(8) && up && r &&
            pre && u==QT49_M
        )
            z=q+sg;
    }

    TRACE(3);

    /* QT45 ordered predicates. */

    if (a.ok && r) {
        if (
            ON(9) && down &&
            h==f-1 && a.odd &&
            u+f-r<QT49_W &&
            2*h==f+1
        )
            z=q+sg;

        else if (
            ON(10) && up &&
            (nl&QT49_S) &&
            u==QT49_M &&
            r+2==f
        )
            z=q+sg;

        else if (
            ON(11) && up &&
            2*h!=f &&
            nl==QT49_S &&
            r+2==f
        )
            z=q+sg;
    }

    TRACE(4);

    /* Independently qualified DOWN45. */

    if (
        ON(12) && a.ok && down && r &&
        (nl&QT49_S) &&
        u==QT49_M &&
        r+2==f
    )
        z+=sg;

    TRACE(5);

    /*
     * QT46: equivalent merge of the two rules
     * with identical guards and identical action.
     */

    if (
        ON(13) && a.ok && down && r &&
        (f-r==1 || f-r==2) &&
        a.odd && (nl&QT49_S) &&
        a.q2==0 && a.n<QT49_HI &&
        z==truncated
    )
        z=truncated+sg;

    TRACE(6);

    /* QT47: preserve the asymmetric baseline. */

    if (
        a.ok && up && r &&
        a.odd &&
        a.q2==0 && a.n<QT49_HI &&
        z==truncated+1
    ) {
        if (
            ON(14) &&
            f-r==1 &&
            !(nl&QT49_S) &&
            pre &&
            (u&QT49_S)
        )
            z+=sg;

        else if (
            ON(15) &&
            f-r==2 &&
            (nl&QT49_S)
        )
            z+=sg;
    }

    TRACE(7);

    /*
     * QT48: finite unit-source boundary.
     * The seven admissible positive configurations
     * were all observed on Mojave.
     */

    if (
        ON(16) &&
        v>0 &&
        f==1 &&
        up &&
        a.q2==0 &&
        a.n==QT49_HI-2 &&
        z==QT49_HI-1
    )
        z+=2;

    TRACE(8);

#undef ON
#undef TRACE

    return z;
}


#if QT49_RAW_AUTONOMOUS

static inline uint64_t
qt49_extend(
    int64_t v,
    int32_t fs,
    int32_t ts,
    uint64_t z,
    uint32_t disabled,
    uint64_t *trace
)
{
    return qt49_extend_state(
        v,fs,ts,z,disabled,trace,0
    );
}

#endif

#endif
