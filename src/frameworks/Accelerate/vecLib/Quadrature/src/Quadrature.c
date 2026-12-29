/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

// The integrators of QUADPACK (public domain; R. Piessens, E. de Doncker, C. Ueberhuber, D. Kahaner, 1983), rewritten
// from netlib's dqng, dqag and dqags/dqagi. The tables are in QuadratureTables.h.
#include <Quadrature/Quadrature.h>
#include <float.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#include "QuadratureTables.h"

typedef struct {
    const quadrature_integrate_function *function;
    int infinite; // 0; 1: from bound to infinity, -1: from -infinity to bound, 2: everywhere, all mapped to (0, 1]
    double bound;
} Integrand;

typedef struct {
    double result, error;
    double magnitude; // of the integral of |f|
    double variation; // of the integral of |f - mean|
} Estimate;

static double larger(double a, double b) {
    return a > b ? a : b;
}

static void evaluate(const Integrand *f, size_t n, const double *x, double *y) {
    const quadrature_integrate_function *function = f->function;
    if (!f->infinite) {
        function->fun(function->fun_arg, n, x, y);
        return;
    }
    double mapped[MOST_POINTS], opposite[MOST_POINTS];
    for (size_t i = 0; i < n; i++)
        mapped[i] = f->bound + (f->infinite < 0 ? -1 : 1) * (1 - x[i]) / x[i];
    function->fun(function->fun_arg, n, mapped, y);
    if (f->infinite == 2) {
        for (size_t i = 0; i < n; i++)
            mapped[i] = -mapped[i];
        function->fun(function->fun_arg, n, mapped, opposite);
    }
    for (size_t i = 0; i < n; i++)
        y[i] = (f->infinite == 2 ? y[i] + opposite[i] : y[i]) / x[i] / x[i];
}

static double scaled_error(double difference, double magnitude, double variation) {
    double error = fabs(difference);
    if (variation != 0 && error != 0)
        error = variation * fmin(1, pow(200 * error / variation, 1.5));
    return magnitude > DBL_MIN / (50 * DBL_EPSILON) ? larger(50 * DBL_EPSILON * magnitude, error) : error;
}

static Estimate kronrod(const Integrand *f, const Rule *rule, double a, double b) {
    const double center = 0.5 * a + 0.5 * b, half = 0.5 * b - 0.5 * a;
    const size_t pairs = rule->pairs;
    double x[MOST_POINTS], y[MOST_POINTS];
    x[2 * pairs] = center;
    for (size_t i = 0; i < pairs; i++) {
        x[2 * i] = center - half * rule->nodes[i];
        x[2 * i + 1] = center + half * rule->nodes[i];
    }
    evaluate(f, 2 * pairs + 1, x, y);

    const double middle = y[2 * pairs];
    double sum = rule->weights[pairs] * middle, gauss = pairs % 2 ? rule->gauss[pairs / 2] * middle : 0;
    double magnitude = fabs(sum);
    for (size_t i = 0; i < pairs; i++) {
        const double both = y[2 * i] + y[2 * i + 1];
        sum += rule->weights[i] * both;
        magnitude += rule->weights[i] * (fabs(y[2 * i]) + fabs(y[2 * i + 1]));
        if (i < pairs / 2)
            gauss += rule->gauss[i] * both;
    }
    const double mean = 0.5 * sum;
    double variation = rule->weights[pairs] * fabs(middle - mean);
    for (size_t i = 0; i < pairs; i++)
        variation += rule->weights[i] * (fabs(y[2 * i] - mean) + fabs(y[2 * i + 1] - mean));
    magnitude *= fabs(half);
    variation *= fabs(half);
    return (Estimate){ sum * half, scaled_error((sum - gauss) * half, magnitude, variation), magnitude, variation };
}

static double tolerance(const quadrature_integrate_options *options, double result) {
    // This order ignores a NaN rel_tolerance, and nothing meets a NaN abs_tolerance.
    return larger(options->rel_tolerance * fabs(result), options->abs_tolerance);
}

// 21, 43 and 87 points, each rule using the points of the one before
static quadrature_status qng(const Integrand *f, double a, double b, const quadrature_integrate_options *options,
                             double *result, double *error) {
    const double center = 0.5 * a + 0.5 * b, half = 0.5 * b - 0.5 * a;
    double x[2 * NG_PAIRS + 1], y[2 * NG_PAIRS + 1], pair[NG_PAIRS], previous = 0, magnitude = 0, variation = 0;
    size_t known = 0; // pairs
    x[0] = center;
    for (int level = 0; level < 3; level++) {
        const size_t pairs = NG_LEVEL_PAIRS[level];
        const double *weights = NG_WEIGHTS[level];
        for (size_t i = known; i < pairs; i++) {
            x[2 * i + 1] = center + half * NG_NODES[i];
            x[2 * i + 2] = center - half * NG_NODES[i];
        }
        const size_t first = level == 0 ? 0 : 2 * known + 1; // the centre comes with the first rule
        evaluate(f, 2 * pairs + 1 - first, x + first, y + first);
        const double middle = y[0];
        double sum = weights[pairs] * middle;
        for (size_t i = 0; i < pairs; i++) {
            pair[i] = i < known ? pair[i] : y[2 * i + 1] + y[2 * i + 2];
            sum += weights[i] * pair[i];
        }
        if (level == 0) {
            const double mean = 0.5 * sum;
            magnitude = weights[pairs] * fabs(middle);
            variation = weights[pairs] * fabs(middle - mean);
            for (size_t i = 0; i < pairs; i++) {
                magnitude += weights[i] * (fabs(y[2 * i + 1]) + fabs(y[2 * i + 2]));
                variation += weights[i] * (fabs(y[2 * i + 1] - mean) + fabs(y[2 * i + 2] - mean));
                if (i < 5)
                    previous += NG_GAUSS[i] * pair[i];
            }
            magnitude *= fabs(half);
            variation *= fabs(half);
        }
        *result = sum * half;
        *error = scaled_error((sum - previous) * half, magnitude, variation);
        if (!isfinite(*result) || !isfinite(*error))
            return QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR;
        if (*error <= tolerance(options, *result))
            return QUADRATURE_SUCCESS;
        previous = sum;
        known = pairs;
    }
    return QUADRATURE_INTEGRATE_MAX_EVAL_ERROR;
}

// ---- the adaptive integrators

typedef struct {
    double a, b, result, error;
    size_t ranked; // intervals[i].ranked is the interval with the i-th largest error
} Interval;

typedef struct {
    const Integrand *f;
    const Rule *rule;
    Interval *intervals;
    size_t count, limit;
    size_t rank; // of the interval to bisect next
    double area, error;
    int stalled, grown; // bisections that did not help
} Adaptive;

typedef struct {
    double width;        // of each half
    double before, error; // error estimates of the interval and of its halves
    bool stalled;
    bool hopeless; // too small to bisect, or values that are not finite
} Bisection;

static Interval *next_interval(const Adaptive *s) {
    return &s->intervals[s->intervals[s->rank].ranked];
}

static double width_of(const Interval *interval) {
    return fabs(interval->b - interval->a);
}

static double error_at(const Adaptive *s, size_t rank) {
    return s->intervals[s->intervals[rank].ranked].error;
}

// Near the limit only as many intervals are kept in order as can still be bisected.
static size_t ranked_count(const Adaptive *s) {
    return s->count > 2 + s->limit / 2 ? s->limit + 3 - s->count : s->count;
}

static Bisection bisect(Adaptive *s) {
    const size_t index = s->intervals[s->rank].ranked, added = s->count++;
    const Interval old = s->intervals[index];
    const double middle = 0.5 * old.a + 0.5 * old.b;
    const Estimate left = kronrod(s->f, s->rule, old.a, middle), right = kronrod(s->f, s->rule, middle, old.b);
    const double result = left.result + right.result;
    Bisection split = { fabs(middle - old.a), old.error, left.error + right.error, false, false };

    s->error += split.error - old.error;
    s->area += result - old.result;
    if (left.variation != left.error && right.variation != right.error) {
        split.stalled = fabs(old.result - result) <= 1e-5 * fabs(result) && split.error >= 0.99 * old.error;
        s->stalled += split.stalled;
        s->grown += s->count > 10 && split.error > old.error;
    }
    split.hopeless = !isfinite(s->error) || !isfinite(s->area) ||
        larger(fabs(old.a), fabs(old.b)) <= (1 + 100 * DBL_EPSILON) * (fabs(middle) + 1000 * DBL_MIN);

    // The half with the larger error takes the old place.
    const bool swap = right.error > left.error;
    Interval *first = &s->intervals[index], *second = &s->intervals[added];
    const Interval low = { old.a, middle, left.result, left.error, 0 };
    const Interval high = { middle, old.b, right.result, right.error, 0 };
    const size_t kept = first->ranked;
    *first = swap ? high : low;
    first->ranked = kept;
    *second = swap ? low : high;

    const size_t end = ranked_count(s) - 1;
    size_t rank = s->rank;
    while (rank > 0 && first->error > error_at(s, rank - 1)) {
        s->intervals[rank].ranked = s->intervals[rank - 1].ranked;
        s->rank = --rank;
    }
    while (rank + 1 < end && first->error < error_at(s, rank + 1)) {
        s->intervals[rank].ranked = s->intervals[rank + 1].ranked;
        rank++;
    }
    rank = rank < end ? rank : end - 1;
    s->intervals[rank].ranked = index;
    size_t other = end;
    for (; other > rank + 1 && second->error >= error_at(s, other - 1); other--)
        s->intervals[other].ranked = s->intervals[other - 1].ranked;
    s->intervals[other].ranked = added;
    return split;
}

// Why no further bisection makes sense.
static quadrature_status stop_reason(const Adaptive *s, const Bisection *split, int most_stalled) {
    if (split->hopeless)
        return QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR;
    if (s->count == s->limit)
        return QUADRATURE_INTEGRATE_MAX_EVAL_ERROR;
    return s->stalled >= most_stalled || s->grown >= 20 ? QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR :
        QUADRATURE_SUCCESS;
}

static bool accurate(const Adaptive *s, double wanted) {
    return isfinite(s->area) && isfinite(s->error) && s->error <= wanted;
}

static double sum_results(const Adaptive *s) {
    double sum = 0;
    for (size_t i = 0; i < s->count; i++)
        sum += s->intervals[i].result;
    return sum;
}

static quadrature_status qag(Adaptive *s, const quadrature_integrate_options *options, double *result,
                             double *error) {
    quadrature_status status = QUADRATURE_SUCCESS;
    while (status == QUADRATURE_SUCCESS) {
        const Bisection split = bisect(s);
        if (accurate(s, tolerance(options, s->area)))
            break;
        status = stop_reason(s, &split, 6);
    }
    *result = sum_results(s);
    *error = s->error;
    return status;
}

// Wynn's epsilon algorithm (dqelg)
#define TABLE_LIMIT 50
typedef struct {
    double table[TABLE_LIMIT + 2];
    size_t count;
    double last[3]; // results
    size_t calls;
} Extrapolation;

static double extrapolate(Extrapolation *e, double value, double *error) {
    double *t = e->table;
    size_t n = e->count; // index of the new element
    t[n] = value;
    e->count++;
    e->calls++;
    double result = value;
    *error = DBL_MAX;
    if (n < 2)
        return result;
    t[n + 2] = t[n];
    t[n] = DBL_MAX;
    const size_t steps = n / 2;
    for (size_t i = 0, k = n; i < steps; i++, k -= 2) {
        const double e0 = t[k - 2], e1 = t[k - 1], e2 = t[k + 2], e3 = t[k];
        const double delta1 = e1 - e3, delta2 = e2 - e1, delta3 = e1 - e0;
        const bool same2 = fabs(delta2) <= larger(fabs(e2), fabs(e1)) * DBL_EPSILON;
        const bool same3 = fabs(delta3) <= larger(fabs(e1), fabs(e0)) * DBL_EPSILON;
        if (same2 && same3) { // converged
            *error = larger(fabs(delta2) + fabs(delta3), 5 * DBL_EPSILON * fabs(e2));
            if (e->count == TABLE_LIMIT)
                e->count = TABLE_LIMIT - 1;
            return e2;
        }
        t[k] = e1;
        const double sum = 1 / delta1 + 1 / delta2 - 1 / delta3;
        if (fabs(delta1) <= larger(fabs(e1), fabs(e3)) * DBL_EPSILON || same2 || same3 || !(fabs(sum * e1) > 1e-4)) {
            e->count = 2 * i + 1; // irregular: drop the rest of the table
            break;
        }
        const double next = e1 + 1 / sum, next_error = fabs(delta2) + fabs(next - e2) + fabs(delta3);
        t[k] = next;
        if (next_error <= *error) {
            *error = next_error;
            result = next;
        }
    }
    if (e->count == TABLE_LIMIT)
        e->count = TABLE_LIMIT - 1;
    for (size_t i = 0, k = n % 2; i <= steps; i++, k += 2)
        t[k] = t[k + 2];
    for (size_t i = 0; e->count != n + 1 && i < e->count; i++)
        t[i] = t[n + 1 - e->count + i];
    if (e->calls < 4) {
        e->last[e->calls - 1] = result;
        *error = DBL_MAX;
    } else {
        *error = fabs(result - e->last[2]) + fabs(result - e->last[1]) + fabs(result - e->last[0]);
        e->last[0] = e->last[1];
        e->last[1] = e->last[2];
        e->last[2] = result;
    }
    *error = larger(*error, 5 * DBL_EPSILON * fabs(result));
    return result;
}

// QUIRK: QAGS (as in QUADPACK) reports its last interval even with a good result; QAG does not. Evidence: black-box
// observation (tier 2) of macOS's quadrature_integrate, called in a Darling guest on arm64 (guest probe G-XM81).
// Test: tests/src/quadrature_integrate.c.
static quadrature_status at_limit(size_t count, size_t limit) {
    return count == limit ? QUADRATURE_INTEGRATE_MAX_EVAL_ERROR : QUADRATURE_SUCCESS;
}

static quadrature_status qags(Adaptive *s, const quadrature_integrate_options *options, double half,
                              double magnitude, double *result, double *error) {
    const bool one_sign = fabs(s->area) >= (1 - 50 * DBL_EPSILON) * magnitude;
    Extrapolation table = { .table = { s->area }, .count = 1 };
    double small = 0, large_error = 0, wanted = 0, correction = 0, best = s->area, best_error = DBL_MAX;
    int failures = 0, stalled_small = 0;
    bool extrapolating = false, disabled = false, noisy = false;
    quadrature_status status = QUADRATURE_SUCCESS;

    while (status == QUADRATURE_SUCCESS) {
        const Bisection split = bisect(s);
        const double bound = tolerance(options, s->area);
        stalled_small += extrapolating && split.stalled;
        noisy |= stalled_small >= 5;
        if (accurate(s, bound)) {
            status = at_limit(s->count, s->limit);
            goto sum;
        }
        status = stop_reason(s, &split, 10);
        if (status != QUADRATURE_SUCCESS)
            break;
        if (s->count == 2) {
            small = 0.75 * half;
            large_error = s->error;
            wanted = bound;
            table.table[1] = s->area;
            table.count = 2;
            continue;
        }
        if (disabled)
            continue;
        large_error += (split.width > small ? split.error : 0) - split.before;
        if (!extrapolating) {
            if (width_of(next_interval(s)) > small)
                continue;
            extrapolating = true;
            s->rank = 1;
        }
        if (!noisy && large_error > wanted) {
            // First bisect the larger intervals that are left.
            const size_t end = ranked_count(s);
            while (s->rank < end && width_of(next_interval(s)) <= small)
                s->rank++;
            if (s->rank < end)
                continue;
        }
        double value_error;
        const double value = extrapolate(&table, s->area, &value_error);
        failures++;
        if (failures > 5 && best_error < 1e-3 * s->error)
            status = QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR;
        if (value_error < best_error) {
            failures = 0;
            best_error = value_error;
            best = value;
            correction = large_error;
            wanted = tolerance(options, value);
            if (best_error <= wanted)
                break;
        }
        disabled |= table.count == 1;
        s->rank = 0;
        extrapolating = false;
        small *= 0.5;
        large_error = s->error;
    }

    if (best_error == DBL_MAX)
        goto sum;
    const bool troubled = status != QUADRATURE_SUCCESS || noisy;
    if (troubled) {
        if (noisy)
            best_error += correction;
        if (status == QUADRATURE_SUCCESS)
            status = QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR;
        if (best != 0 && s->area != 0 ? best_error / fabs(best) > s->error / fabs(s->area) : best_error > s->error)
            goto sum;
    }
    if (!(troubled && s->area == 0) && (one_sign || larger(fabs(best), fabs(s->area)) > 0.01 * magnitude)) {
        const double ratio = best / s->area;
        if (ratio < 0.01 || ratio > 100 || s->error > fabs(s->area)) // divergent
            status = QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR;
    }
    *result = best;
    *error = best_error;
    return status;
sum:
    *result = sum_results(s);
    *error = s->error;
    return status;
}

static quadrature_status adaptive(const Integrand *f, double a, double b, const quadrature_integrate_options *options,
                                  size_t limit, double *result, double *error) {
    const bool qags_rules = options->integrator == QUADRATURE_INTEGRATE_QAGS;
    const size_t points = f->infinite ? 15 : qags_rules || !options->qag_points_per_interval ? 21 :
        options->qag_points_per_interval;
    const Rule *rule = NULL;
    for (size_t i = 0; i < sizeof(RULES) / sizeof(RULES[0]); i++)
        if (2 * RULES[i].pairs + 1 == points)
            rule = &RULES[i];
    if (!rule || !limit)
        return QUADRATURE_INVALID_ARG_ERROR;

    const Estimate whole = kronrod(f, rule, a, b);
    *result = whole.result;
    *error = whole.error;
    if (!isfinite(whole.result) || !isfinite(whole.error))
        return QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR;
    const double wanted = tolerance(options, whole.result);
    if ((whole.error <= wanted && whole.error != whole.variation) || whole.error == 0)
        return qags_rules ? at_limit(1, limit) : QUADRATURE_SUCCESS;
    // QUIRK: with one interval, QAG reports the rounding error first. Evidence as for at_limit.
// Test: tests/src/quadrature_integrate.c.
    if (limit == 1 && qags_rules)
        return QUADRATURE_INTEGRATE_MAX_EVAL_ERROR;
    if (whole.error > wanted && whole.error <= (qags_rules ? 100 : 50) * DBL_EPSILON * whole.magnitude)
        return QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR;
    if (limit == 1)
        return QUADRATURE_INTEGRATE_MAX_EVAL_ERROR;

    Adaptive state = { f, rule, calloc(limit, sizeof(Interval)), 1, limit, 0, whole.result, whole.error, 0, 0 };
    if (!state.intervals)
        return QUADRATURE_ALLOC_ERROR;
    state.intervals[0] = (Interval){ a, b, whole.result, whole.error, 0 };
    const quadrature_status status = qags_rules ?
        qags(&state, options, fabs(0.5 * b - 0.5 * a), whole.magnitude, result, error) :
        qag(&state, options, result, error);
    free(state.intervals);
    return status;
}

static quadrature_status integrate(const quadrature_integrate_function *function, double a, double b,
                                   const quadrature_integrate_options *options, size_t workspace_size,
                                   const void *workspace, double *result, double *error) {
    if (!function || !function->fun || !options)
        return QUADRATURE_INVALID_ARG_ERROR;
    if (options->integrator != QUADRATURE_INTEGRATE_QNG && options->integrator != QUADRATURE_INTEGRATE_QAG &&
        options->integrator != QUADRATURE_INTEGRATE_QAGS)
        return QUADRATURE_ERROR;
    *error = 0; // only from here on
    if (options->abs_tolerance <= 0 && options->rel_tolerance < 50 * DBL_EPSILON)
        return QUADRATURE_INVALID_ARG_ERROR;
    Integrand f = { function, 0, 0 };
    if (options->integrator == QUADRATURE_INTEGRATE_QNG)
        return isinf(a) || isinf(b) ? QUADRATURE_INVALID_ARG_ERROR : qng(&f, a, b, options, result, error);

    // The workspace only limits the intervals; their memory is allocated here.
    size_t limit = options->max_intervals;
    if (options->integrator == QUADRATURE_INTEGRATE_QAG) {
        if (workspace)
            limit = workspace_size / QUADRATURE_INTEGRATE_QAG_WORKSPACE_PER_INTERVAL;
        return adaptive(&f, a, b, options, limit, result, error);
    }
    if (workspace)
        limit = workspace_size / QUADRATURE_INTEGRATE_QAGS_WORKSPACE_PER_INTERVAL;
    if (isnan(a) || isnan(b) || (!isinf(a) && !isinf(b)))
        return adaptive(&f, a, b, options, limit, result, error);
    if (a == b)
        return limit ? at_limit(1, limit) : QUADRATURE_INVALID_ARG_ERROR;
    const double low = fmin(a, b), high = fmax(a, b);
    f.infinite = isinf(low) && isinf(high) ? 2 : isinf(high) ? 1 : -1;
    f.bound = f.infinite == 2 ? 0 : f.infinite == 1 ? low : high;
    const quadrature_status status = adaptive(&f, 0, 1, options, limit, result, error);
    if (a > b)
        *result = -*result;
    return status;
}

double quadrature_integrate(const quadrature_integrate_function *__f, double __a, double __b,
                            const quadrature_integrate_options *options, quadrature_status *status, double *abs_error,
                            size_t workspace_size, void *__restrict workspace) {
    double result = 0, unused;
    const quadrature_status code = integrate(__f, __a, __b, options, workspace_size, workspace, &result,
                                             abs_error ? abs_error : &unused);
    if (status)
        *status = code;
    return result;
}
