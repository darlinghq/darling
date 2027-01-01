// CFLAGS: -framework Carbon
// Carbon Porting Guide, appendix A, p. 91. GetParamText returns the current
// ParamText strings. A caller may pass NULL for any unwanted output.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
#ifdef __LP64__
	puts("SKIP: GetParamText requires 32-bit Carbon");
	return 77;
#else
	unsigned char a[] = { 3, 'a', 0, 'b' }, b[] = { 1, 'B' }, empty[] = { 0 }, full[256];
	Str255 out[4];

	memset(full, 'd', sizeof full);
	full[0] = 255;
	memset(out, 0xcc, sizeof out);
	ParamText(a, b, empty, full);
	GetParamText(out[0], out[1], out[2], out[3]);
	if (memcmp(out[0], a, sizeof a) || memcmp(out[1], b, sizeof b) || out[2][0] || memcmp(out[3], full, sizeof full))
	{
		puts("FAIL: initial strings");
		return 1;
	}

	ParamText(full, empty, b, a);
	GetParamText(NULL, out[1], NULL, out[3]);
	if (out[1][0] || memcmp(out[3], a, sizeof a))
	{
		puts("FAIL: selected outputs");
		return 1;
	}

	// Reading a subset or skipping all outputs must leave the current strings available.
	GetParamText(NULL, NULL, NULL, NULL);
	memset(out, 0xcc, sizeof out);
	GetParamText(out[0], out[1], out[2], out[3]);
	if (memcmp(out[0], full, sizeof full) || out[1][0] || memcmp(out[2], b, sizeof b) || memcmp(out[3], a, sizeof a))
	{
		puts("FAIL: repeated read after replacement");
		return 1;
	}
	puts("PASS: ParamText and GetParamText");
#endif
	return 0;
}
