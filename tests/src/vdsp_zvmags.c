// Copyright (C) 2026 Lubos Dolezel
//
// vDSP_zvmags (Accelerate): C[n*IC] = re(A[n*IA])^2 + im(A[n*IA])^2, the operation Apple documents.
#include <Accelerate/Accelerate.h>
#include <stdio.h>

int main(void)
{
	float re[6] = { 3, 9, -1, 9, 0, 9 };
	float im[6] = { 4, 9, 2, 9, -0.5f, 9 };
	float out[7] = { -1, -1, -1, -1, -1, -1, -1 };
	const float expected[7] = { 25, -1, -1, 5, -1, -1, 0.25f };
	DSPSplitComplex in = { re, im };
	int failures = 0;

	// every second input element into every third output element
	vDSP_zvmags(&in, 2, out, 3, 3);
	for (int i = 0; i < 7; i++) {
		if (out[i] != expected[i]) {
			printf("FAIL: out[%d] = %g, expected %g\n", i, out[i], expected[i]);
			failures++;
		}
	}
	// a length of zero writes nothing
	vDSP_zvmags(&in, 1, out, 1, 0);
	if (out[0] != 25)
		failures++;

	if (!failures)
		printf("PASS\n");
	return failures != 0;
}
