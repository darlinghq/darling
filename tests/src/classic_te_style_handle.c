// Copyright (C) 2026 Lubos Dolezel
//
// The classic TextEdit (32-bit): TEGetStyleHandle gives the style record of a record made by TEStyleNew (the runs, the table of the
// styles) and NULL for one made by TENew; TEStyleInsert inserts text with the styles of a style scrap. Contract: Inside Macintosh: Text,
// TextEdit (Styled TextEdit records, TEStyleInsert, TEGetStyleHandle).
// Build: guest-cc.sh -a i386 -t 10.9 -o t classic_te_style_handle.c -framework Carbon -Wl,-sdk_version,10.5
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

#ifdef __LP64__
int main(void) { printf("PASS classic_te_style_handle (no 64-bit API)\n"); return 0; }
#else

int main(void)
{
	GWorldPtr world = NULL;
	Rect bounds = { 0, 0, 80, 200 }, view = { 4, 4, 76, 196 };
	CGrafPtr savedPort;
	GDHandle savedDevice;

	if (NewGWorld(&world, 32, &bounds, NULL, NULL, 0) != noErr || !world) {
		printf("FAIL: NewGWorld\n");
		return 2;
	}
	GetGWorld(&savedPort, &savedDevice);
	LockPixels(GetGWorldPixMap(world));
	SetGWorld(world, NULL);
	TextFont(0);
	TextSize(12);

	TEHandle plain = TENew(&view, &view);
	CHECK(plain != NULL && TEGetStyleHandle(plain) == NULL);

	TEHandle styled = TEStyleNew(&view, &view);
	CHECK(styled != NULL);
	TEStyleHandle sh = TEGetStyleHandle(styled);
	CHECK(sh != NULL && (*sh)->nRuns == 1 && (*sh)->nStyles == 1 && (*sh)->runs[0].startChar == 0);

	StScrpHandle scrap = (StScrpHandle) NewHandleClear(sizeof(short) + 2 * sizeof(ScrpSTElement));
	CHECK(scrap != NULL);
	(*scrap)->scrpNStyles = 2;
	(*scrap)->scrpStyleTab[0].scrpStartChar = 0;
	(*scrap)->scrpStyleTab[0].scrpFont = 0;
	(*scrap)->scrpStyleTab[0].scrpFace = bold;
	(*scrap)->scrpStyleTab[0].scrpSize = 12;
	(*scrap)->scrpStyleTab[1].scrpStartChar = 6;
	(*scrap)->scrpStyleTab[1].scrpFont = 0;
	(*scrap)->scrpStyleTab[1].scrpFace = italic;
	(*scrap)->scrpStyleTab[1].scrpSize = 14;
	TESetSelect(0, 0, styled);
	TEStyleInsert("hello world", 11, scrap, styled);

	CHECK((*styled)->teLength == 11);
	TextStyle style;
	short height, ascent;
	TEGetStyle(2, &style, &height, &ascent, styled);
	CHECK(style.tsFace == bold && style.tsSize == 12);
	TEGetStyle(8, &style, &height, &ascent, styled);
	CHECK(style.tsFace == italic && style.tsSize == 14);

	sh = TEGetStyleHandle(styled);
	CHECK(sh != NULL && (*sh)->nRuns == 2 && (*sh)->nStyles == 2);
	CHECK((*sh)->runs[0].startChar == 0 && (*sh)->runs[1].startChar == 6 && (*sh)->runs[2].startChar == 11);
	CHECK((*sh)->runs[0].styleIndex != (*sh)->runs[1].styleIndex);
	CHECK((*sh)->styleTab != NULL && (*(*sh)->styleTab)[(*sh)->runs[1].styleIndex].stSize == 14);

	// Without a scrap the text is inserted like TEInsert does, in the style it goes into
	TESetSelect(11, 11, styled);
	TEStyleInsert("!!", 2, NULL, styled);
	CHECK((*styled)->teLength == 13);
	sh = TEGetStyleHandle(styled);
	CHECK(sh != NULL && (*sh)->nRuns == 2);

	TEDispose(styled);
	TEDispose(plain);
	DisposeHandle((Handle) scrap);
	SetGWorld(savedPort, savedDevice);
	DisposeGWorld(world);
	if (failures)
		return 1;
	printf("PASS classic_te_style_handle\n");
	return 0;
}

#endif
