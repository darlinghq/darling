/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 This program is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "../include/Calculate/Calculate.h"
#include "CalculateInternal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <locale.h>
#include <pthread.h>

#ifdef __APPLE__
#include <xlocale.h>
#endif

#define MAX_DEPTH 256

typedef struct {
    const char *p;
    bool has_error;
    int depth;
} CalcParser;

static locale_t g_c_locale = NULL;
static pthread_once_t g_c_locale_once = PTHREAD_ONCE_INIT;

static void init_c_locale(void) {
    g_c_locale = newlocale(LC_ALL_MASK, "C", NULL);
}

static double parse_number_c(const char *nptr, char **endptr) {
    pthread_once(&g_c_locale_once, init_c_locale);
    if (g_c_locale) {
        return strtod_l(nptr, endptr, g_c_locale);
    }
    return strtod(nptr, endptr);
}

static void skip_spaces(CalcParser *cp) {
    while (*cp->p && isspace((unsigned char)*cp->p)) {
        cp->p++;
    }
}

static double parse_expr(CalcParser *cp);

static double factorial(double n) {
    if (n < 0 || n != floor(n) || n > 170) return NAN;
    double r = 1.0;
    int k = (int)n;
    for (int i = 2; i <= k; i++) r *= i;
    return r;
}

static double parse_factor_inner(CalcParser *cp);

// Every recursive production goes through here so that deeply nested or
// long unary/power chains fail cleanly instead of exhausting the stack.
static double parse_factor(CalcParser *cp) {
    if (++cp->depth > MAX_DEPTH) {
        cp->has_error = true;
        cp->depth--;
        return 0;
    }
    double v = parse_factor_inner(cp);
    cp->depth--;
    return v;
}

static double parse_factor_inner(CalcParser *cp) {
    skip_spaces(cp);
    if (!*cp->p) {
        cp->has_error = true;
        return 0;
    }

    if (*cp->p == '+') {
        cp->p++;
        return parse_factor(cp);
    }
    if (*cp->p == '-') {
        cp->p++;
        return -parse_factor(cp);
    }

    if (*cp->p == '(') {
        cp->p++;
        double val = parse_expr(cp);
        skip_spaces(cp);
        if (*cp->p == ')') {
            cp->p++;
        } else {
            cp->has_error = true;
        }
        skip_spaces(cp);
        if (*cp->p == '!') {
            cp->p++;
            val = factorial(val);
        }
        return val;
    }

    if (isalpha((unsigned char)*cp->p)) {
        char fn[32];
        int len = 0;
        while (isalpha((unsigned char)*cp->p) && len < 31) {
            fn[len++] = *cp->p++;
        }
        fn[len] = '\0';
        skip_spaces(cp);

        double arg = 0;
        if (*cp->p == '(') {
            cp->p++;
            arg = parse_expr(cp);
            skip_spaces(cp);
            if (*cp->p == ')') cp->p++;
            else cp->has_error = true;
        } else {
            arg = parse_factor(cp);
        }

        if (strcasecmp(fn, "sqrt") == 0) return sqrt(arg);
        if (strcasecmp(fn, "cbrt") == 0) return cbrt(arg);
        if (strcasecmp(fn, "sin") == 0) return sin(arg);
        if (strcasecmp(fn, "cos") == 0) return cos(arg);
        if (strcasecmp(fn, "tan") == 0) return tan(arg);
        if (strcasecmp(fn, "asin") == 0) return asin(arg);
        if (strcasecmp(fn, "acos") == 0) return acos(arg);
        if (strcasecmp(fn, "atan") == 0) return atan(arg);
        if (strcasecmp(fn, "ln") == 0) return log(arg);
        if (strcasecmp(fn, "log") == 0) return log10(arg);
        if (strcasecmp(fn, "log2") == 0) return log2(arg);
        if (strcasecmp(fn, "exp") == 0) return exp(arg);
        if (strcasecmp(fn, "abs") == 0) return fabs(arg);
        if (strcasecmp(fn, "fact") == 0) return factorial(arg);

        cp->has_error = true;
        return 0;
    }

    char *end = NULL;
    double val = parse_number_c(cp->p, &end);
    if (end == cp->p) {
        cp->has_error = true;
        return 0;
    }
    cp->p = end;

    skip_spaces(cp);
    if (*cp->p == '!') {
        cp->p++;
        val = factorial(val);
    }
    return val;
}

static double parse_power(CalcParser *cp) {
    double base = parse_factor(cp);
    skip_spaces(cp);
    if (*cp->p == '^' && !cp->has_error) {
        cp->p++;
        if (++cp->depth > MAX_DEPTH) {
            cp->has_error = true;
            cp->depth--;
            return 0;
        }
        double exp_val = parse_power(cp);
        cp->depth--;
        base = pow(base, exp_val);
    }
    return base;
}

static double parse_term(CalcParser *cp) {
    double left = parse_power(cp);
    while (!cp->has_error) {
        skip_spaces(cp);
        char op = *cp->p;
        if (op != '*' && op != '/' && op != '%') break;
        cp->p++;
        double right = parse_power(cp);
        if (op == '*') {
            left *= right;
        } else if (op == '/') {
            if (right == 0.0) {
                cp->has_error = true;
                return 0;
            }
            left /= right;
        } else if (op == '%') {
            if (right == 0.0) {
                cp->has_error = true;
                return 0;
            }
            left = fmod(left, right);
        }
    }
    return left;
}

static double parse_expr(CalcParser *cp) {
    double left = parse_term(cp);
    while (!cp->has_error) {
        skip_spaces(cp);
        char op = *cp->p;
        if (op != '+' && op != '-') break;
        cp->p++;
        double right = parse_term(cp);
        if (op == '+') left += right;
        else left -= right;
    }
    cp->depth--;
    return left;
}

bool CalculateEvaluate(const char *expr, double *outValue) {
    if (!expr || !outValue) {
        return false;
    }

    CalcParser cp = { .p = expr, .has_error = false };
    double result = parse_expr(&cp);
    skip_spaces(&cp);
    if (cp.has_error || *cp.p != '\0') {
        return false;
    }

    *outValue = result;
    return true;
}

bool CalculateExpression(const char *expr, int base, int flags, char *outBuffer, int bufferSize) {
    if (!expr || !outBuffer || bufferSize <= 0) {
        return false;
    }

    double result;
    if (!CalculateEvaluate(expr, &result) || isnan(result) || isinf(result)) {
        return false;
    }

    if (base == 16) {
        if (fabs(result) > 9e18) return false;
        snprintf(outBuffer, bufferSize, "%llX", (unsigned long long)(long long)result);
    } else if (base == 8) {
        if (fabs(result) > 9e18) return false;
        snprintf(outBuffer, bufferSize, "%llo", (unsigned long long)(long long)result);
    } else {
        if (result == floor(result) && fabs(result) < 1e15) {
            snprintf(outBuffer, bufferSize, "%.0f", result);
        } else {
            snprintf(outBuffer, bufferSize, "%.10g", result);
        }
    }

    return true;
}
