// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers

// quadrature_integrate. The expected results, statuses and numbers of evaluations are QUADPACK's (netlib's dqng, dqage,
// dqagse and dqagie, translated to C and run with the same arguments); the error codes are Apple's documented ones.

#include <Accelerate/Accelerate.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

static int g_failures;
#define CHECK(cond, ...) do { \
    if (!(cond)) { \
        printf("FAIL line %d: %s: ", __LINE__, #cond); \
        printf(__VA_ARGS__); \
        printf("\n"); \
        g_failures++; \
    } \
} while (0)

static int which;
static long evaluations, calls;

enum { EXPONENTIAL, ROOT, LOGARITHM, OSCILLATING, STEP, GAUSSIAN, POLE, SPIKE, DAMPED, ZERO, SAW, NOISE, LARGE };

static double integrand(double x) {
    switch (which) {
    case EXPONENTIAL: return exp(x);
    case ROOT: return sqrt(fabs(x));
    case LOGARITHM: return log(fabs(x));
    case OSCILLATING: return cos(100 * x);
    case STEP: return x < 0.3 ? 1 : 2;
    case GAUSSIAN: return exp(-x * x);
    case POLE: return 1 / x;
    case SPIKE: return 1 / (1e4 * (x - 0.4) * (x - 0.4) + 1);
    case DAMPED: return exp(-fabs(x)) * cos(x);
    case SAW: return 64 * x - floor(64 * x);
    case NOISE: return fmod(fabs(x) * 1048573, 1) - 0.25;
    case LARGE: return x < 0.3 ? 1e308 : 0;
    default: return 0;
    }
}

static void function(void *arg, size_t n, const double *x, double *y) {
    CHECK(arg == &which, "argument %p", arg);
    evaluations += n;
    calls++;
    for (size_t i = 0; i < n; i++)
        y[i] = integrand(x[i]);
}

static const struct {
    int function;
    double a, b;
    quadrature_integrator integrator;
    double absolute, relative;
    size_t points, intervals;
    double result, error;
    quadrature_status status;
    long evaluations;
} CASES[] = {
    { EXPONENTIAL, 0, 1, QUADRATURE_INTEGRATE_QNG, 1e-10, 0, 0, 0,
      1.7182818284590453, 1.91e-14, QUADRATURE_SUCCESS, 21 },
    { ROOT, 0, 1, QUADRATURE_INTEGRATE_QNG, 0.0001, 0, 0, 0,
      0.66666691554302526, 6.16e-05, QUADRATURE_SUCCESS, 43 },
    { SPIKE, 0, 1, QUADRATURE_INTEGRATE_QNG, 1e-10, 0, 0, 0,
      0.029456560719179358, 0.0214, QUADRATURE_INTEGRATE_MAX_EVAL_ERROR, 87 },
    { OSCILLATING, 1, -1, QUADRATURE_INTEGRATE_QNG, 0, 1e-06, 0, 0,
      0.010127312822194111, 1.27, QUADRATURE_INTEGRATE_MAX_EVAL_ERROR, 87 },
    { ZERO, 0, 1, QUADRATURE_INTEGRATE_QNG, 1e-10, 0, 0, 0,
      0, 0, QUADRATURE_SUCCESS, 21 },
    { ROOT, 0, 1, QUADRATURE_INTEGRATE_QAG, 1e-08, 0, 15, 40,
      0.66666666666893559, 3.81e-09, QUADRATURE_SUCCESS, 465 },
    { ROOT, 0, 1, QUADRATURE_INTEGRATE_QAG, 1e-08, 0, 21, 40,
      0.66666666667312602, 6.68e-09, QUADRATURE_SUCCESS, 567 },
    { SPIKE, 0, 1, QUADRATURE_INTEGRATE_QAG, 1e-10, 0, 31, 40,
      0.030999327362569322, 9.38e-12, QUADRATURE_SUCCESS, 341 },
    { SPIKE, 1, 0, QUADRATURE_INTEGRATE_QAG, 1e-10, 0, 41, 40,
      -0.030999327362569325, 3.4e-16, QUADRATURE_SUCCESS, 451 },
    { OSCILLATING, 0, 3, QUADRATURE_INTEGRATE_QAG, 1e-10, 0, 51, 40,
      -0.0099975583990110223, 2.13e-14, QUADRATURE_SUCCESS, 765 },
    { STEP, 0, 1, QUADRATURE_INTEGRATE_QAG, 1e-06, 0, 61, 40,
      1.6999999802368517, 9.23e-07, QUADRATURE_SUCCESS, 2379 },
    { STEP, 0, 1, QUADRATURE_INTEGRATE_QAG, 1e-06, 0, 0, 40,
      1.7000000214213198, 9.06e-07, QUADRATURE_SUCCESS, 819 },
    { STEP, 0, 1, QUADRATURE_INTEGRATE_QAG, 1e-09, 0, 15, 5,
      1.6978584588961965, 0.0173, QUADRATURE_INTEGRATE_MAX_EVAL_ERROR, 135 },
    { POLE, 0, 1, QUADRATURE_INTEGRATE_QAG, 1e-09, 0, 21, 30,
      27.813897064189149, 9.35, QUADRATURE_INTEGRATE_MAX_EVAL_ERROR, 1239 },
    { EXPONENTIAL, -1, 2, QUADRATURE_INTEGRATE_QAGS, 0, 1e-10, 0, 40,
      7.0211766577592059, 7.8e-14, QUADRATURE_SUCCESS, 21 },
    { LOGARITHM, 0, 1, QUADRATURE_INTEGRATE_QAGS, 1e-10, 0, 0, 40,
      -0.99999999999999989, 1.11e-15, QUADRATURE_SUCCESS, 231 },
    { ROOT, -1, 1, QUADRATURE_INTEGRATE_QAGS, 1e-09, 0, 0, 40,
      1.3333333333333315, 4.66e-15, QUADRATURE_SUCCESS, 483 },
    { SPIKE, 0, 1, QUADRATURE_INTEGRATE_QAGS, 1e-10, 0, 0, 40,
      0.030999327362569225, 6.6e-11, QUADRATURE_SUCCESS, 315 },
    { POLE, 0, 1, QUADRATURE_INTEGRATE_QAGS, 1e-09, 0, 0, 40,
      34.745368869788621, 9.35, QUADRATURE_INTEGRATE_MAX_EVAL_ERROR, 1659 },
    { STEP, 0, 1, QUADRATURE_INTEGRATE_QAGS, 1e-09, 0, 0, 6,
      1.6996490330952687, 0.0149, QUADRATURE_INTEGRATE_MAX_EVAL_ERROR, 231 },
    { GAUSSIAN, 0, INFINITY, QUADRATURE_INTEGRATE_QAGS, 1e-09, 0, 0, 40,
      0.88622692545275816, 3.47e-10, QUADRATURE_SUCCESS, 165 },
    { GAUSSIAN, -INFINITY, INFINITY, QUADRATURE_INTEGRATE_QAGS, 1e-09, 0, 0, 40,
      1.7724538509055163, 6.93e-10, QUADRATURE_SUCCESS, 330 },
    { EXPONENTIAL, -INFINITY, 1, QUADRATURE_INTEGRATE_QAGS, 1e-09, 0, 0, 40,
      2.7182818284590451, 1.59e-10, QUADRATURE_SUCCESS, 135 },
    { DAMPED, INFINITY, 0, QUADRATURE_INTEGRATE_QAGS, 1e-09, 0, 0, 40,
      -0.5, 6.78e-10, QUADRATURE_SUCCESS, 255 },
    { POLE, 1, INFINITY, QUADRATURE_INTEGRATE_QAGS, 1e-09, 0, 0, 40,
      34.064541013570064, 8.16, QUADRATURE_INTEGRATE_MAX_EVAL_ERROR, 1185 },
    // round-off, intervals too small to bisect, failed extrapolation, divergence, more than half of the intervals used
    { STEP, 0, 1, QUADRATURE_INTEGRATE_QAGS, 1e-15, 0, 0, 30,
      1.7, 2.06e-14, QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR, 819 },
    { NOISE, 0, INFINITY, QUADRATURE_INTEGRATE_QAGS, 1, 0, 0, 100,
      1362615.1292584101, 2.72e+06, QUADRATURE_INTEGRATE_MAX_EVAL_ERROR, 2985 },
    { SAW, 0, 1, QUADRATURE_INTEGRATE_QAGS, 1e-15, 0, 0, 100,
      0.5, 5.1e-15, QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR, 3087 },
    { NOISE, 1, 0, QUADRATURE_INTEGRATE_QAG, 1e-15, 0, 31, 60,
      -0.25000000000000017, 0.169, QUADRATURE_INTEGRATE_MAX_EVAL_ERROR, 3689 },
    { ROOT, 0.2, 0.5, QUADRATURE_INTEGRATE_QAG, 1e-15, 0, 21, 2,
      0.17607378099552143, 1.95e-15, QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR, 21 },
    { ROOT, -1, 1, QUADRATURE_INTEGRATE_QAG, 1, 0, 15, 2,
      1.333360251096835, 0.0452, QUADRATURE_SUCCESS, 45 },
    { STEP, 1, INFINITY, QUADRATURE_INTEGRATE_QAGS, 1, 0, 0, 6,
      -2, 2.22e-15, QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR, 135 },
    { ROOT, 0.2, 0.5, QUADRATURE_INTEGRATE_QAG, 1e-15, 0, 15, 10,
      0.17607378099552143, 1.95e-15, QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR, 225 },
    { STEP, 0.2, 0.5, QUADRATURE_INTEGRATE_QAG, 1e-15, 0, 15, 50,
      0.49999999999999994, 7.46e-15, QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR, 1395 },
    { LOGARITHM, 0, 30, QUADRATURE_INTEGRATE_QAGS, 1e-15, 0, 0, 12,
      72.035921449864702, 8.87e-13, QUADRATURE_INTEGRATE_MAX_EVAL_ERROR, 483 },
    { OSCILLATING, 0, 30, QUADRATURE_INTEGRATE_QAGS, 1, 0, 0, 60,
      0.1017104116072349, 0.876, QUADRATURE_SUCCESS, 2457 },
};

static const quadrature_integrate_function FUNCTION = { function, &which };

static void test_cases(void) {
    for (size_t i = 0; i < sizeof(CASES) / sizeof(CASES[0]); i++) {
        const quadrature_integrate_options options = { CASES[i].integrator, CASES[i].absolute, CASES[i].relative,
            CASES[i].points, CASES[i].intervals };
        quadrature_status status = 1;
        double error = -1;
        which = CASES[i].function;
        evaluations = 0;
        const double result = quadrature_integrate(&FUNCTION, CASES[i].a, CASES[i].b, &options, &status, &error, 0,
                                                   NULL);
        CHECK(fabs(result - CASES[i].result) <= 1e-13 * fmax(1, fabs(CASES[i].result)), "case %zu: %.17g", i, result);
        CHECK(fabs(error - CASES[i].error) <= 0.02 * CASES[i].error + 1e-13, "case %zu: error %g", i, error);
        CHECK(status == CASES[i].status, "case %zu: %d", i, status);
        CHECK(evaluations == CASES[i].evaluations, "case %zu: %ld evaluations", i, evaluations);
    }
}

static quadrature_status status_of(double a, double b, quadrature_integrate_options options, size_t size, void *space) {
    quadrature_status status = 1;
    evaluations = calls = 0;
    quadrature_integrate(&FUNCTION, a, b, &options, &status, NULL, size, space);
    return status;
}

static void test_arguments(void) {
    const quadrature_integrator qng = QUADRATURE_INTEGRATE_QNG, qag = QUADRATURE_INTEGRATE_QAG;
    const quadrature_integrator qags = QUADRATURE_INTEGRATE_QAGS;
    const quadrature_integrate_options good = { qags, 1e-9, 0, 0, 40 };
    quadrature_status status = 1;
    which = STEP;
    // no status and no error wanted
    CHECK(fabs(quadrature_integrate(&FUNCTION, 0, 1, &good, NULL, NULL, 0, NULL) - 1.7) < 1e-8, "NULL outputs");
    double error = 7;
    quadrature_integrate(NULL, 0, 1, &good, &status, &error, 0, NULL);
    CHECK(status == QUADRATURE_INVALID_ARG_ERROR && error == 7, "no function: %d, %g", status, error);
    quadrature_integrate(&FUNCTION, 0, 1, NULL, &status, &error, 0, NULL);
    CHECK(status == QUADRATURE_INVALID_ARG_ERROR && error == 7, "no options: %d, %g", status, error);
#define INVALID(a, b, ...) \
    CHECK(status_of(a, b, (quadrature_integrate_options){ __VA_ARGS__ }, 0, NULL) == QUADRATURE_INVALID_ARG_ERROR, \
          #__VA_ARGS__)
    INVALID(0, 1, qag, 1e-9, 0, 22, 40);
    INVALID(0, 1, qag, 1e-9, 0, 21, 0);
    INVALID(0, 1, qags, 0, 0, 0, 40);
    INVALID(0, 1, qags, 0, 1e-15, 0, 40);
    INVALID(0, INFINITY, qng, 1e-9, 0, 0, 0);

    // An unknown integrator leaves the error as it was, too; other invalid arguments set it to 0.
    const quadrature_integrate_options unknown = { (quadrature_integrator)77, 1e-9, 0, 0, 40 };
    double result = quadrature_integrate(&FUNCTION, 0, 1, &unknown, &status, &error, 0, NULL);
    CHECK(status == QUADRATURE_ERROR && result == 0 && error == 7, "integrator 77: %d, %g, %g", status, result, error);
    const quadrature_integrate_options exact = { qags, 0, 0, 0, 40 };
    result = quadrature_integrate(&FUNCTION, 0, 1, &exact, &status, &error, 0, NULL);
    CHECK(status == QUADRATURE_INVALID_ARG_ERROR && result == 0 && error == 0, "no tolerance: %d, %g, %g", status,
          result, error);

    // A NaN bound is not an invalid argument: the result is a NaN, too. Only QAGS maps infinite bounds.
    static const struct {
        quadrature_integrator integrator;
        double a, b;
    } NOT_FINITE[] = { { qng, NAN, 1 }, { qag, 0, NAN }, { qags, NAN, 1 }, { qags, NAN, INFINITY },
                       { qags, -INFINITY, NAN }, { qags, INFINITY, NAN }, { qag, 0, INFINITY },
                       { qag, -INFINITY, INFINITY } };
    which = EXPONENTIAL;
    for (size_t i = 0; i < sizeof(NOT_FINITE) / sizeof(NOT_FINITE[0]); i++) {
        const quadrature_integrate_options options = { NOT_FINITE[i].integrator, 1e-9, 0, 21, 40 };
        result = quadrature_integrate(&FUNCTION, NOT_FINITE[i].a, NOT_FINITE[i].b, &options, &status, NULL, 0, NULL);
        CHECK(isnan(result) && status == QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR, "not finite %zu: %g, %d", i, result,
              status);
    }
    const quadrature_integrate_options nan_absolute = { qag, NAN, 0, 21, 10 };
    const quadrature_integrate_options nan_relative = { qag, 1e-9, NAN, 21, 10 };
    CHECK(status_of(0, 1, nan_absolute, 0, NULL) == QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR && evaluations == 273,
          "a NaN as absolute tolerance: %ld", evaluations);
    CHECK(status_of(0, 1, nan_relative, 0, NULL) == QUADRATURE_SUCCESS, "a NaN as relative tolerance");
    CHECK(status_of(0, 1, (quadrature_integrate_options){ qng, 1e-9, 0, 0, 0 }, 0, NULL) == QUADRATURE_SUCCESS &&
          evaluations == 21 && calls == 1, "QNG: %ld evaluations in %ld calls", evaluations, calls);
    which = ZERO;
    CHECK(isnan(quadrature_integrate(&FUNCTION, NAN, INFINITY, &good, NULL, NULL, 0, NULL)), "NaN bound, function 0");
    which = EXPONENTIAL;

    // The last interval: QAGS reports it even with a good result.
    CHECK(status_of(0, 1, (quadrature_integrate_options){ qag, 1e-8, 0, 21, 1 }, 0, NULL) == QUADRATURE_SUCCESS,
          "QAG, one interval");
    CHECK(status_of(0, 1, (quadrature_integrate_options){ qags, 1e-8, 0, 0, 1 }, 0, NULL) ==
          QUADRATURE_INTEGRATE_MAX_EVAL_ERROR, "QAGS, one interval");
    // A tolerance below the rounding error
    CHECK(status_of(0, 1, (quadrature_integrate_options){ qag, 1e-300, 0, 21, 1 }, 0, NULL) ==
          QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR, "QAG, one interval, rounding");
    which = ROOT;
    CHECK(status_of(0, 1, (quadrature_integrate_options){ qags, 1e-3, 0, 0, 3 }, 0, NULL) ==
          QUADRATURE_INTEGRATE_MAX_EVAL_ERROR && evaluations == 105, "QAGS, three intervals: %ld", evaluations);
    which = STEP;

    // A workspace replaces max_intervals.
    static double space[5 * QUADRATURE_INTEGRATE_QAGS_WORKSPACE_PER_INTERVAL / sizeof(double)];
    const quadrature_integrate_options few = { qag, 1e-9, 0, 15, 1 };
    CHECK(status_of(0, 1, few, 5 * QUADRATURE_INTEGRATE_QAG_WORKSPACE_PER_INTERVAL, space) ==
          QUADRATURE_INTEGRATE_MAX_EVAL_ERROR && evaluations == 9 * 15, "QAG workspace: %ld", evaluations);
    CHECK(status_of(0, 1, good, sizeof(space), space) == QUADRATURE_INTEGRATE_MAX_EVAL_ERROR &&
          evaluations == 9 * 21, "QAGS workspace: %ld", evaluations);

    which = EXPONENTIAL;
    CHECK(status_of(INFINITY, INFINITY, good, 0, NULL) == QUADRATURE_SUCCESS && evaluations == 0, "empty range");
    CHECK(status_of(INFINITY, INFINITY, (quadrature_integrate_options){ qags, 1e-9, 0, 0, 0 }, 0, NULL) ==
          QUADRATURE_INVALID_ARG_ERROR, "empty range without intervals");
}

// Our choice: a value or a sum that is not finite ends the integration.
static void test_large(void) {
    static const quadrature_integrator INTEGRATORS[] = { QUADRATURE_INTEGRATE_QNG, QUADRATURE_INTEGRATE_QAG,
                                                         QUADRATURE_INTEGRATE_QAGS };
    for (int i = 0; i < 3; i++) {
        const quadrature_integrate_options options = {
            INTEGRATORS[i], 1e-8, 1e-2, 21, 100 };
        which = LOGARITHM; // infinite in the middle
        CHECK(status_of(-1, 1, options, 0, NULL) == QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR && evaluations == 21,
              "integrator %d, infinite value: %ld", i, evaluations);
        which = POLE; // bounds whose sum overflows
        const double result = quadrature_integrate(&FUNCTION, 1e308, 1.7e308, &options, NULL, NULL, 0, NULL);
        CHECK(fabs(result - 0.53062825106217039) < 1e-9, "integrator %d: %.17g", i, result);
        if (i == 0)
            continue;
        which = LOGARITHM; // infinite in the middle of the first half
        const quadrature_integrate_options fine = { options.integrator, 1e-9, 0, 21, 100 };
        CHECK(status_of(-1, 3, fine, 0, NULL) == QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR && evaluations == 63,
              "integrator %d, infinite value later: %ld", i, evaluations);
        which = LARGE;
        CHECK(status_of(0, 1, options, 0, NULL) == QUADRATURE_INTEGRATE_BAD_BEHAVIOUR_ERROR,
              "integrator %d: a sum that overflows", i);
        which = POLE; // intervals whose bounds have a sum that overflows
        const quadrature_integrate_options many = { options.integrator, 1e-8, 0, 15, 100 };
        const double log17 = quadrature_integrate(&FUNCTION, 1e307, 1.7e308, &many, NULL, NULL, 0, NULL);
        CHECK(fabs(log17 - 2.83321334405622) < 1e-9, "integrator %d: %.17g", i, log17);
    }
}

// In the interval that starts at 0 a constant that makes its integral a pseudo-random number near 1.
static void jump(void *arg, size_t n, const double *x, double *y) {
    static unsigned random = 1;
    static bool started;
    const double center = x[n - 1]; // the order of our points
    double least = center;
    for (size_t i = 0; i < n; i++)
        least = fmin(least, x[i]);
    const bool first = least < 0.01 * center;
    if (first)
        random = random * 1103515245u + 12345u;
    for (size_t i = 0; i < n; i++)
        y[i] = first ? (1 + (random >> 16) / 65536.0) / center : 0;
    if (first && !started)
        y[n - 1] *= 1.01;
    started |= first;
    evaluations += n;
}

// The sums jump so long that the table of the extrapolation (50 elements) fills up.
static void test_full_table(void) {
    const quadrature_integrate_function function = { jump, NULL };
    const quadrature_integrate_options options = { QUADRATURE_INTEGRATE_QAGS, 1e-300, 0, 0, 300 };
    quadrature_status status = 1;
    evaluations = 0;
    quadrature_integrate(&function, 0, 1, &options, &status, NULL, 0, NULL);
    CHECK(status == QUADRATURE_INTEGRATE_MAX_EVAL_ERROR && evaluations == 21 * 599, "full table: %d, %ld", status,
          evaluations);
}

int main(void) {
    test_cases();
    test_arguments();
    test_large();
    test_full_table();
    if (g_failures) {
        printf("%d checks failed\n", g_failures);
        return 1;
    }
    puts("PASS quadrature_integrate");
    return 0;
}
