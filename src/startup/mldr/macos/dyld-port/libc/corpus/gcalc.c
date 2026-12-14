/* SPDX-License-Identifier: GPL-3.0-only */
/* gcalc: evaluates each argument as an arithmetic expression (+ - * / parentheses, unary minus); numbers are read with sscanf.
 * Corpus program. Usage: gcalc EXPR ... */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *p;
static int bad;
static double expr(void);

static void blanks(void) { while (isspace((unsigned char)*p)) p++; }

static double atom(void)
{
	double v = 0;
	int used = 0;
	blanks();
	if (*p == '(') {
		p++;
		v = expr();
		blanks();
		if (*p == ')') p++; else bad = 1;
	} else if (*p == '-') {
		p++;
		v = -atom();
	} else if (sscanf(p, "%lf%n", &v, &used) == 1) p += used;
	else bad = 1;
	return v;
}

static double term(void)
{
	double v = atom();
	for (blanks(); *p == '*' || *p == '/'; blanks()) {
		char op = *p++;
		double w = atom();
		if (op == '/' && w == 0) bad = 1;
		v = op == '*' ? v * w : bad ? 0 : v / w;
	}
	return v;
}

static double expr(void)
{
	double v = term();
	for (blanks(); *p == '+' || *p == '-'; blanks()) {
		char op = *p++;
		double w = term();
		v = op == '+' ? v + w : v - w;
	}
	return v;
}

int main(int argc, char **argv)
{
	int status = 0;
	for (int i = 1; i < argc; i++) {
		p = argv[i]; bad = 0;
		double v = expr();
		blanks();
		if (bad || *p) {
			char msg[64];
			strerror_r(EINVAL, msg, sizeof msg);
			fprintf(stderr, "gcalc: %s: %s\n", argv[i], msg);
			status = 1;
		} else printf("%s = %.10g\n", argv[i], v);
	}
	return status;
}
