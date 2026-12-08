// Copyright (C) 2026 Lubos Dolezel
//
// FMSwapFont (32-bit only, as on macOS): the Font Manager's record for a font request. What is checked:
//   - every call returns the same record, which the Font Manager owns, with errNum noErr;
//   - the metrics are the font's at the requested size: a larger size has a larger ascent and widMax, and the
//     ascent and descent are those of GetFontInfo for the same family, size and style in a port;
//   - curStyle has only styles of the request (the font's own bold and italic), none for a plain request;
//   - the scaling factors are those of the request.
// Reference: Font Manager Reference, FMInput and FMOutput; Inside Macintosh: Text, "Font Manager".
//
//   qd_fmswapfont
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS qd_fmswapfont (no 64-bit API)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static FMInput request(short family, short size, Style face)
{
	FMInput in;
	memset(&in, 0, sizeof(in));
	in.family = family;
	in.size = size;
	in.face = face;
	in.numer.h = in.numer.v = 1;
	in.denom.h = in.denom.v = 1;
	return in;
}

int main(void)
{
	short geneva;
	GetFNum("\pGeneva", &geneva);
	short family = geneva ? geneva : GetAppFont();

	FMInput in12 = request(family, 12, 0);
	FMOutPtr out = FMSwapFont(&in12);
	CHECK(out != NULL);
	if (!out)
		return 1;
	FMOutput plain12 = *out;
	CHECK(plain12.errNum == noErr);
	CHECK(plain12.ascent > 0 && plain12.descent > 0 && plain12.widMax > 0);
	CHECK(plain12.curStyle == 0);
	CHECK(plain12.numer.h == 1 && plain12.numer.v == 1 && plain12.denom.h == 1 && plain12.denom.v == 1);

	FMInput in24 = request(family, 24, 0);
	in24.numer.h = 2;
	in24.numer.v = 3;
	CHECK(FMSwapFont(&in24) == out);
	CHECK(out->ascent > plain12.ascent && out->widMax > plain12.widMax);
	CHECK(out->numer.h == 2 && out->numer.v == 3 && out->denom.h == 1 && out->denom.v == 1);

	FMInput styled = request(family, 12, bold | italic | underline);
	CHECK(FMSwapFont(&styled) == out);
	CHECK(out->errNum == noErr);
	CHECK((out->curStyle & ~(bold | italic)) == 0);

	// the metrics of a port's font
	CGrafPtr savedPort;
	GDHandle savedDevice;
	GetGWorld(&savedPort, &savedDevice);
	Rect bounds;
	SetRect(&bounds, 0, 0, 16, 16);
	GWorldPtr world = NULL;
	CHECK(NewGWorld(&world, 32, &bounds, NULL, NULL, 0) == noErr && world != NULL);
	if (world) {
		FontInfo info;
		SetGWorld(world, NULL);
		TextFont(family);
		TextSize(12);
		TextFace(0);
		GetFontInfo(&info);
		CHECK(FMSwapFont(&in12) == out);
		CHECK(out->ascent == info.ascent && out->descent == info.descent && out->leading == info.leading);
		SetGWorld(savedPort, savedDevice);
		DisposeGWorld(world);
	}

	if (g_failures)
		printf("FAIL qd_fmswapfont: %d check(s)\n", g_failures);
	else
		printf("PASS qd_fmswapfont\n");
	return g_failures != 0;
}

#endif
