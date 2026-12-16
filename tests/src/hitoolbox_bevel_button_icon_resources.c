// Copyright (C) 2026 Lubos Dolezel
//
// A bevel button made with NewControl whose content is a color icon ('cicn') or an 'ICON' resource, and one given a color icon
// handle, plots the icon in the middle of the button at its own size (Control Manager, bevel button content types 2, 4 and 130).
// The color icon is 16 by 16, with a mask over columns 2..13 of rows 2..13, green in its right half; the ICON is solid black,
// 32 by 32. A button with no content shows the light face of the bevel at the same place.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/xattr.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (QuickDraw ports: 32-bit only)\n");
	return 0;
}
#else

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void put16(unsigned char **p, int v) { *(*p)++ = (unsigned char) (v >> 8); *(*p)++ = (unsigned char) v; }
static void put32(unsigned char **p, unsigned v) { put16(p, (int) (v >> 16)); put16(p, (int) (v & 0xffff)); }

// The data of a 16 by 16 color icon with 8 pixel bits and four colors, in the layout of a 'cicn' resource: the pixel map, the
// mask bitmap and the black-and-white bitmap, the mask and bitmap data, the color table and the pixels.
static long makeCIcon(unsigned char *buf)
{
	unsigned char *p = buf;
	put32(&p, 0); put16(&p, 0x8000 | 16); put16(&p, 0); put16(&p, 0); put16(&p, 16); put16(&p, 16);
	put16(&p, 0); put16(&p, 0); put32(&p, 0); put32(&p, 0x480000); put32(&p, 0x480000);
	put16(&p, 0); put16(&p, 8); put16(&p, 1); put16(&p, 8); put32(&p, 0); put32(&p, 0); put32(&p, 0);
	for (int i = 0; i < 2; i++) { put32(&p, 0); put16(&p, 2); put16(&p, 0); put16(&p, 0); put16(&p, 16); put16(&p, 16); }
	put32(&p, 0);
	for (int y = 0; y < 16; y++) put16(&p, (y >= 2 && y < 14) ? 0x3ffc : 0);
	for (int y = 0; y < 16; y++) put16(&p, (y >= 4 && y < 12) ? 0x0ff0 : 0);
	put32(&p, 0); put16(&p, 0); put16(&p, 3);
	static const unsigned short colors[4][3] = { { 0xffff, 0xffff, 0xffff }, { 0xffff, 0, 0 }, { 0, 0xffff, 0 }, { 0, 0, 0xffff } };
	for (int i = 0; i < 4; i++) { put16(&p, i); put16(&p, colors[i][0]); put16(&p, colors[i][1]); put16(&p, colors[i][2]); }
	for (int y = 0; y < 16; y++)
		for (int x = 0; x < 16; x++)
			*p++ = x < 8 ? ((y & 1) ? 1 : 3) : 2;
	return p - buf;
}

// A resource fork: the 256 byte header area, the data of the resources and the map (one reference list per type), in big
// endian order, as a resource file holds them (the Resource Manager converts the data of a color icon when it reads the file)
struct Res { OSType type; short id; const unsigned char *data; long length; };

// A resource fork: the 256 byte header area, the data of the resources and the map (one reference list per type)
static long build_fork(unsigned char *out, const struct Res *rs, int n)
{
	unsigned char *data = out + 256, *p = data;
	long offsets[32];
	for (int i = 0; i < n; i++) {
		offsets[i] = p - data;
		put32(&p, (unsigned) rs[i].length);
		memcpy(p, rs[i].data, (size_t) rs[i].length);
		p += rs[i].length;
	}
	long dataLength = p - data;
	unsigned char *map = p, *q = map;
	OSType types[16];
	int nt = 0;
	for (int i = 0; i < n; i++) {
		int seen = 0;
		for (int j = 0; j < nt; j++)
			if (types[j] == rs[i].type)
				seen = 1;
		if (!seen)
			types[nt++] = rs[i].type;
	}
	memset(q, 0, 22);
	q += 22;
	put16(&q, 0);   // attributes
	put16(&q, 28);  // the type list follows the map's header
	unsigned char *nameList = q;
	put16(&q, 0);
	put16(&q, nt - 1);
	long refs = 2 + 8 * nt;
	for (int t = 0; t < nt; t++) {
		int count = 0;
		for (int i = 0; i < n; i++)
			if (rs[i].type == types[t])
				count++;
		put32(&q, types[t]);
		put16(&q, count - 1);
		put16(&q, (int) refs);
		refs += 12 * count;
	}
	for (int t = 0; t < nt; t++)
		for (int i = 0; i < n; i++)
			if (rs[i].type == types[t]) {
				put16(&q, rs[i].id);
				put16(&q, 0xffff);
				put32(&q, (unsigned) offsets[i]);
				put32(&q, 0);
			}
	long mapLength = q - map;
	unsigned char *h = out;
	put32(&h, 256);
	put32(&h, (unsigned) (256 + dataLength));
	put32(&h, (unsigned) dataLength);
	put32(&h, (unsigned) mapLength);
	memcpy(map, out, 16);
	put16(&nameList, (int) mapLength);
	return 256 + dataLength + mapLength;
}

static void pixelAt(WindowRef window, int x, int y, RGBColor* c)
{
	GrafPtr saved;

	GetPort(&saved);
	SetPort(GetWindowPort(window));
	GetCPixel((short) x, (short) y, c);
	SetPort(saved);
}

int main(void)
{
	Rect bounds = { 100, 100, 300, 500 };
	Rect rIcon = { 20, 20, 60, 60 }, rCIcon = { 20, 100, 60, 140 }, rHandle = { 20, 180, 60, 220 }, rPlain = { 20, 260, 60, 300 };
	static const unsigned char pEmpty[] = { 0 };
	static unsigned char cicn[1000], icon[128];
	char dir[] = "/tmp/bevel_icons_XXXXXX", path[300];
	FSRef fileRef;
	WindowRef window = NULL;
	ControlRef root, byIcon, byCIcon, byHandle, plain = NULL;
	ControlButtonContentInfo content;
	RGBColor c;
	SInt16 refNum;
	long cicnLength = makeCIcon(cicn);

	memset(icon, 0xFF, sizeof(icon));
	CHECK(mkdtemp(dir) != NULL);
	snprintf(path, sizeof(path), "%s/b.rsrc", dir);
	close(open(path, O_CREAT | O_WRONLY | O_TRUNC, 0644));
	struct Res resources[] = { { 'cicn', 300, cicn, cicnLength }, { 'ICON', 301, icon, 128 } };
	static unsigned char fork[2000];
	long forkLength = build_fork(fork, resources, 2);
	char forkPath[400];
	snprintf(forkPath, sizeof(forkPath), "%s/..namedfork/rsrc", path);
	int fd = open(forkPath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (fd >= 0)
	{
		CHECK(write(fd, fork, (size_t) forkLength) == forkLength);
		close(fd);
	}
	else
		CHECK(setxattr(path, "com.apple.ResourceFork", fork, (size_t) forkLength, 0, 0) == 0);
	CHECK(FSPathMakeRef((const UInt8*) path, &fileRef, NULL) == noErr);
	refNum = FSOpenResFile(&fileRef, fsRdPerm);
	CHECK(refNum != -1);
	UseResFile(refNum);

	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowStandardHandlerAttribute, &bounds, &window) == noErr && window);
	ShowWindow(window);
	SetPortWindowPort(window);
	CHECK(CreateRootControl(window, &root) == noErr);

	byIcon = NewControl(window, &rIcon, pEmpty, true, 0, kControlContentICONRes, 301, kControlBevelButtonNormalBevelProc, 0);
	byCIcon = NewControl(window, &rCIcon, pEmpty, true, 0, kControlContentCIconRes, 300, kControlBevelButtonNormalBevelProc, 0);
	memset(&content, 0, sizeof(content));
	content.contentType = kControlContentCIconHandle;
	content.u.cIconHandle = (Handle) GetCIcon(300);
	CHECK(content.u.cIconHandle != NULL);
	CHECK(CreateBevelButtonControl(window, &rHandle, NULL, kControlBevelButtonNormalBevel, kControlBehaviorPushbutton, &content, 0, 0, 0,
		&byHandle) == noErr && byHandle);
	CHECK(CreateBevelButtonControl(window, &rPlain, NULL, kControlBevelButtonNormalBevel, kControlBehaviorPushbutton, NULL, 0, 0, 0,
		&plain) == noErr && plain);
	CHECK(byIcon && byCIcon);
	if (byIcon && byCIcon && byHandle && plain)
	{
		Draw1Control(byIcon);
		Draw1Control(byCIcon);
		Draw1Control(byHandle);
		Draw1Control(plain);

		// the ICON, 32 by 32, is centered on the button at (40, 40): its middle is black
		pixelAt(window, 40, 40, &c);
		CHECK(((int) c.red + c.green + c.blue) / 3 < 0x4000);
		// the color icon, 16 by 16, is centered on (120, 40): column 11 of row 8 is in its green right half
		pixelAt(window, 120 - 8 + 11, 40, &c);
		CHECK(c.green > 0xC000 && c.red < 0x4000 && c.blue < 0x4000);
		pixelAt(window, 200 - 8 + 11, 40, &c);
		CHECK(c.green > 0xC000 && c.red < 0x4000 && c.blue < 0x4000);
		// the button without content has the light face of the bevel there
		pixelAt(window, 280, 40, &c);
		CHECK(((int) c.red + c.green + c.blue) / 3 > 0x8000);
	}
	CloseResFile(refNum);
	unlink(path);
	rmdir(dir);
	printf(g_failures ? "FAILED\n" : "PASSED\n");
	return g_failures != 0;
}
#endif
