// Copyright (C) 2026 Lubos Dolezel
// Graphics importers over data references and handles of image data (QuickTime). Expected values observed on macOS 10.14.4 (i386).
#include <QuickTime/QuickTime.h>
#include <stdio.h>
#include <string.h>

static const unsigned char kPng[] = { 137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,8,0,0,0,4,8,6,0,0,0,179,205,126,240,0,0,0,22,73,68,65,84,120,156,99,248,207,192,240,31,25,163,113,255,99,136,80,95,1,0,81,20,63,193,104,48,186,69,0,0,0,0,73,69,78,68,174,66,96,130 };
static void hex(const void *p, int n) { const unsigned char *c = p; for (int i = 0; i < n; i++) printf("%02x", c[i]); }
static Handle makeRef(Handle data, const char *name) {
	long n = name ? (long) strlen(name) : 0; Handle ref = NewHandle(4 + (name ? 1 + n : 0)); memcpy(*ref, &data, 4);
	if (name) { ((unsigned char *) *ref)[4] = (unsigned char) n; memcpy(*ref + 5, name, n); } return ref; }

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void) {
	setbuf(stdout, NULL);
	Handle png = NewHandle(sizeof kPng); memcpy(*png, kPng, sizeof kPng);
	ComponentInstance gi = NULL; OSErr e; Rect r; ImageDescriptionHandle d = NULL;
	Handle ref = makeRef(png, NULL);

	// a handle data reference opens an importer for the image in the handle
	e = GetGraphicsImporterForDataRef(ref, 'hndl', &gi); CHECK(e == noErr && gi);
	if (gi) {
		memset(&r, 0xaa, sizeof r); CHECK(GraphicsImportGetNaturalBounds(gi, &r) == noErr && r.top == 0 && r.left == 0 && r.bottom == 4 && r.right == 8);
		CHECK(GraphicsImportGetImageDescription(gi, &d) == noErr && d);
		if (d) CHECK((**d).cType == 'png ' && (**d).width == 8 && (**d).height == 4 && (**d).depth == 32);
		Handle h = NULL; CHECK(GraphicsImportGetDataHandle(gi, &h) == noErr && h == png);
		// the data reference given back is a copy of the one that was set
		Handle rr = NULL; OSType t = 0; CHECK(GraphicsImportGetDataReference(gi, &rr, &t) == noErr && t == 'hndl' && rr && rr != ref && GetHandleSize(rr) == GetHandleSize(ref) && memcmp(*rr, *ref, GetHandleSize(rr)) == 0);
		if (rr) DisposeHandle(rr);
		Rect b = { 0, 0, 4, 8 }; GWorldPtr gw = NULL; CHECK(NewGWorld(&gw, 32, &b, NULL, NULL, 0) == noErr && gw);
		if (gw) { CHECK(GraphicsImportSetGWorld(gi, gw, NULL) == noErr); CHECK(GraphicsImportDraw(gi) == noErr);
			PixMapHandle pm = GetGWorldPixMap(gw); LockPixels(pm); unsigned char *base = (unsigned char *) GetPixBaseAddr(pm); long rb = GetPixRowBytes(pm);
			CHECK(memcmp(base + rb + 4, "\xff\xff\x00\x00", 4) == 0 && memcmp(base + rb + 24, "\xff\x00\x00\xff", 4) == 0); // red left half, blue right half
			UnlockPixels(pm); DisposeGWorld(gw); }
		CloseComponent(gi); }
	DisposeHandle(ref);

	// the name that follows the handle in the reference is accepted, and the content (not the name) decides the type
	ref = makeRef(png, "image.png"); gi = NULL; CHECK(GetGraphicsImporterForDataRef(ref, 'hndl', &gi) == noErr && gi); if (gi) CloseComponent(gi); DisposeHandle(ref);
	ref = makeRef(png, "image.jpg"); gi = NULL; CHECK(GetGraphicsImporterForDataRef(ref, 'hndl', &gi) == noErr && gi);
	if (gi) { memset(&r, 0xaa, sizeof r); CHECK(GraphicsImportGetNaturalBounds(gi, &r) == noErr && r.bottom == 4 && r.right == 8); CloseComponent(gi); } DisposeHandle(ref);

	// errors
	{ Handle junk = NewHandle(64); memset(*junk, 0x5a, 64); ref = makeRef(junk, "x.png"); gi = (ComponentInstance) 7; e = GetGraphicsImporterForDataRef(ref, 'hndl', &gi); CHECK(e == cantFindHandler && gi == NULL); DisposeHandle(ref); DisposeHandle(junk); }
	{ Handle empty = NewHandle(0); ref = makeRef(empty, NULL); gi = (ComponentInstance) 7; e = GetGraphicsImporterForDataRef(ref, 'hndl', &gi); CHECK(e == cantFindHandler && gi == NULL); DisposeHandle(ref); DisposeHandle(empty); }
	ref = makeRef(png, NULL); gi = (ComponentInstance) 7; e = GetGraphicsImporterForDataRef(ref, 'abcd', &gi); CHECK(e == handlerNotFoundErr && gi == NULL);
	gi = (ComponentInstance) 7; e = GetGraphicsImporterForDataRef(NULL, 'hndl', &gi); CHECK(e == paramErr && gi == NULL);
	CHECK(GetGraphicsImporterForDataRef(ref, 'hndl', NULL) == paramErr);
	gi = NULL; CHECK(GetGraphicsImporterForDataRefWithFlags(ref, 'hndl', &gi, 0) == noErr && gi); if (gi) CloseComponent(gi);

	// an importer opened by type takes its data afterwards
	{ ComponentDescription cd = { 'grip', 'PNGf', 0, 0, 0 }; Component c = FindNextComponent(NULL, &cd); CHECK(c != NULL);
	  if (c) { ComponentInstance o = OpenComponent(c);
	    // QUIRK: the natural bounds before any data was set fail with cantOpenHandler
	    memset(&r, 0xaa, sizeof r); CHECK(GraphicsImportGetNaturalBounds(o, &r) == cantOpenHandler);
	    CHECK(GraphicsImportSetDataHandle(o, png) == noErr); CHECK(GraphicsImportGetNaturalBounds(o, &r) == noErr && r.bottom == 4 && r.right == 8);
	    CHECK(GraphicsImportSetDataReference(o, ref, 'hndl') == noErr); CHECK(GraphicsImportSetDataReference(o, ref, 'abcd') == cantFindHandler);
	    CloseComponent(o); } }
	DisposeHandle(ref); DisposeHandle(png);
	printf(g_failures ? "FAILED: %d\n" : "PASS\n", g_failures);
	return g_failures != 0;
}
