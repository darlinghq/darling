/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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

#include <libvMisc/vForce.h>

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { max_dim = 16, capacity = max_dim * max_dim, trials = 1024 };
typedef union { float plain[capacity]; vFloat vectors[capacity/4]; } Buffer;
static uint32_t state = 0x924ae111;

static uint32_t random_value(void)
{
	state ^= state << 13;
	state ^= state >> 17;
	return state ^= state << 5;
}

static void require(int predicate, const char *name)
{
	if (!predicate)
	{
		fprintf(stderr, "%s failed\n", name);
		exit(1);
	}
}

static void fill(Buffer *x)
{
	for (int i = 0; i < capacity; ++i)
		x->plain[i] = (float)((int)(random_value() % 35) - 17);
}

static void same(const char *name, const Buffer *actual, const Buffer *expected)
{
	for (int i = 0; i < capacity; ++i)
		if (actual->plain[i] != expected->plain[i])
		{
			fprintf(stderr, "%s element %d got %g expected %g\n", name, i,
				actual->plain[i], expected->plain[i]);
			exit(1);
		}
}

static void test_level1(const Buffer *x, const Buffer *y, int n, float alpha)
{
	const float c = 0.5f, s = -0.25f;
	float asum = 0, sum = 0, dot = 0, squares = 0;
	int amax = 0, amin = 0, max = 0, min = 0;
	for (int i = 0; i < n; ++i)
	{
		const float p = x->plain[i], q = y->plain[i];
		asum += fabsf(p);
		sum += p;
		dot += p*q;
		squares += p*p;
		if (fabsf(p) > fabsf(x->plain[amax])) amax = i;
		if (fabsf(p) < fabsf(x->plain[amin])) amin = i;
		if (p > x->plain[max]) max = i;
		if (p < x->plain[min]) min = i;
	}
	require(vIsamax(n,x->vectors) == amax, "vIsamax");
	require(vIsamin(n,x->vectors) == amin, "vIsamin");
	require(vIsmax(n,x->vectors) == max, "vIsmax");
	require(vIsmin(n,x->vectors) == min, "vIsmin");
	require(vSasum(n,x->vectors) == asum, "vSasum");
	require(vSsum(n,x->vectors) == sum, "vSsum");
	require(vSdot(n,x->vectors,y->vectors) == dot, "vSdot");
	require(vSnorm2(n,x->vectors) == sqrtf(squares), "vSnorm2");
	require(vSnrm2(n,x->vectors) == sqrtf(squares), "vSnrm2");

	Buffer a = *x, b = *y, want_a = a, want_b = b;
	for (int i = 0; i < n; ++i) want_b.plain[i] = a.plain[i];
	vScopy(n,a.vectors,b.vectors); same("vScopy",&b,&want_b);

	b = *y; want_b = b;
	for (int i = 0; i < n; ++i) want_b.plain[i] = a.plain[i] * alpha;
	vSyax(n,alpha,a.vectors,b.vectors); same("vSyax",&b,&want_b);
	Buffer z = *y;
	for (int i = 0; i < n; ++i) want_b.plain[i] += y->plain[i];
	vSzaxpy(n,alpha,a.vectors,y->vectors,z.vectors); same("vSzaxpy",&z,&want_b);

	b = *y;
	vSaxpy(n,alpha,a.vectors,b.vectors); same("vSaxpy",&b,&want_b);
	for (int i = 0; i < n; ++i) want_a.plain[i] = a.plain[i] * alpha;
	vSscal(n,alpha,a.vectors); same("vSscal",&a,&want_a);

	a = *x; b = *y; want_a = *x; want_b = *y;
	for (int i = 0; i < n; ++i)
	{
		want_a.plain[i] = c * a.plain[i] + s * b.plain[i];
		want_b.plain[i] = c * b.plain[i] - s * a.plain[i];
	}
	vSrot(n,a.vectors,b.vectors,c,s);
	same("vSrot x",&a,&want_a); same("vSrot y",&b,&want_b);

	a = *x; b = *y; want_a = *x; want_b = *y;
	for (int i = 0; i < n; ++i)
	{
		want_a.plain[i] = b.plain[i];
		want_b.plain[i] = a.plain[i];
	}
	vSswap(n,a.vectors,b.vectors);
	same("vSswap x",&a,&want_a); same("vSswap y",&b,&want_b);
}

static void test_batched(const Buffer *x, const Buffer *y, const Buffer *factors, int n, int m)
{
	Buffer out = *y, expected = *y;
	for (int i = 0; i < n*m; ++i)
		expected.plain[i] += factors->plain[i/m] * x->plain[i];
	vSnaxpy(n,m,factors->vectors,x->vectors,out.vectors);
	same("vSnaxpy",&out,&expected);
	for (int mode = 1; mode <= 4; ++mode)
	{
		out = *factors;
		expected = out;
		for (int r = 0; r < n; ++r)
		{
			float total = 0;
			for (int k = 0; k < m; ++k)
				total += x->plain[r*m+k] * y->plain[r*m+k];
			expected.plain[r] = (mode > 2 ? expected.plain[r] : 0) +
				(mode % 2 ? total : -total);
		}
		vSndot(n,m,out.plain,mode,x->vectors,y->vectors);
		same("vSndot",&out,&expected);
	}
}

static void transpose(Buffer *to, const Buffer *from, int r, int c)
{
	for (int j = 0; j < c; ++j)
		for (int i = 0; i < r; ++i)
			to->plain[j*r+i] = from->plain[i*c+j];
}

static void test_matrix(const Buffer *a, const Buffer *b, Buffer *c, int m, int k, int n)
{
	Buffer at = *a, bt = *b;
	transpose(&at,a,m,k);
	transpose(&bt,b,k,n);

	for (int t = 0; t < 4; ++t)
	{
		const Buffer *x = t & 1 ? &at : a, *y = t & 2 ? &bt : b;
		const char fx = t & 1 ? 'T' : 'N', fy = t & 2 ? 'T' : 'N';
		Buffer out = *c, expected = *c;
		for (int r = 0; r < m; ++r)
			for (int s = 0; s < n; ++s)
			{
				float dot = 0;
				for (int j = 0; j < k; ++j)
					dot += a->plain[r*k+j] * b->plain[j*n+s];
				expected.plain[r*n+s] = dot;
			}
		vSgemul(m,k,n,x->vectors,fx,y->vectors,fy,out.vectors);
		same("vSgemul",&out,&expected);

		out = *c;
		for (int i = 0; i < m*n; ++i)
			expected.plain[i] = 2 * expected.plain[i] - 3 * c->plain[i];
		vSgemm(m,k,n,x->vectors,fx,y->vectors,fy,c->vectors,2,-3,out.vectors);
		same("vSgemm",&out,&expected);

		Buffer tx = *a, ty = *b;
		transpose(&tx,a,m,n); transpose(&ty,b,m,n);
		x = t & 1 ? &tx : a; y = t & 2 ? &ty : b;
		out = *c; expected = *c;
		for (int i = 0; i < m*n; ++i)
			expected.plain[i] = a->plain[i] + b->plain[i];
		vSgeadd(m,n,x->vectors,fx,y->vectors,fy,out.vectors);
		same("vSgeadd",&out,&expected);
		for (int i = 0; i < m*n; ++i)
			expected.plain[i] = a->plain[i] - b->plain[i];
		vSgesub(m,n,x->vectors,fx,y->vectors,fy,out.vectors);
		same("vSgesub",&out,&expected);
	}

	Buffer out = *c, expected = *c;
	for (int r = 0; r < m; ++r)
		for (int q = 0; q < n; ++q)
			expected.plain[r*n+q] = a->plain[r] * b->plain[q];
	vSgevv(m,n,a->vectors,b->vectors,out.vectors);
	same("vSgevv",&out,&expected);

	out = *c; expected = *c;
	transpose(&expected,a,m,n);
	vSgetmo(m,n,a->vectors,out.vectors);
	same("vSgetmo",&out,&expected);
	out = *a; expected = *a;
	transpose(&expected,a,m,m);
	vSgetmi(m,out.vectors);
	same("vSgetmi",&out,&expected);
}

static void test_matrix_vector(const Buffer *a, const Buffer *x, const Buffer *y, int m, int n)
{
	for (int t = 0; t < 2; ++t)
	{
		Buffer out = *y, expected = *y;
		const int len = t ? n : m;
		for (int i = 0; i < len; ++i)
		{
			float total = 0;
			for (int j = 0; j < (t ? m : n); ++j)
				total += a->plain[t ? j*n+i : i*n+j] * x->plain[j];
			expected.plain[i] = 2*total + 3*y->plain[i];
		}
		vSgemv(t ? 'T' : 'N',m,n,2,a->vectors,x->vectors,3,out.vectors);
		same("vSgemv",&out,&expected);
		out = *y;
		for (int i = 0; i < len; ++i)
			expected.plain[i] -= 2*y->plain[i];
		if (t)
			vSgemtx(m,n,2,a->vectors,x->vectors,out.vectors);
		else
			vSgemx(m,n,2,a->vectors,x->vectors,out.vectors);
		same(t ? "vSgemtx" : "vSgemx",&out,&expected);
	}
}

static void test_quirk_matrix_form(void)
{
	const vFloat a[] = {{1,2,3,4},{8,10,13,17},{-2,3,4,-3},{0,1,4,1}};
	const vFloat x = {11,12,13,14};
	vFloat y = {-99,-99,-99,-99};
	vSgemv('n',4,4,2,a,&x,3,&y);
	require(y[0] == -135 && y[1] == 93 && y[2] == 297 && y[3] == 149, "vSgemv lowercase form");
}

static void test_edges(void)
{
	const vFloat input = {1,2,3,4}, big = {FLT_MAX,0,0,0}, tiny = {FLT_TRUE_MIN,0,0,0};
	vFloat y = {5,6,7,8};
	vScopy(3,&input,&y);
	require(y[0] == 5 && y[3] == 8, "vScopy ignores partial vector");
	vSswap(-1,&y,&y);
	require(y[0] == 5 && vSsum(0,&y) == 0, "empty vector");
	require(isinf(vSnorm2(4,&big)) && vSnrm2(4,&big) == FLT_MAX, "norm upper range");
	require(vSnorm2(4,&tiny) == 0 && vSnrm2(4,&tiny) == FLT_TRUE_MIN, "norm lower range");
	const vFloat ties = {-2,2,2,-2};
	require(vIsamax(4,&ties) == 0 && vIsamin(4,&ties) == 0 &&
		vIsmax(4,&ties) == 1 && vIsmin(4,&ties) == 0, "first extrema on ties");
}

int main(void)
{
	test_quirk_matrix_form();
	test_edges();
	for (unsigned j = 0; j < trials; ++j)
	{
		Buffer a, b, c;
		fill(&a); fill(&b); fill(&c);
		const int m = 4 * (1 + (int)(random_value() % 4));
		const int n = 4 * (1 + (int)(random_value() % 4));
		const int k = 4 * (1 + (int)(random_value() % 4));
		test_level1(&a,&b,m, (float)((int)(random_value() % 9) - 4));
		test_batched(&a,&b,&c,m,n);
		test_matrix(&a,&b,&c,m,k,n);
		test_matrix_vector(&a,&b,&c,m,n);
	}
	puts("vectorOps model: OK");
	return 0;
}
