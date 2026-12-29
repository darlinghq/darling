// Copyright (C) 2026 Lubos Dolezel
//
// A tab of a tabs control whose tab information names an icon plots that small icon on the tab, also when the tab has no name
// (Control Manager, ControlTabInfoRecV1.iconSuiteID and ControlTabEntry.icon). The icon is a small icon suite ('ics#' and a solid green
// 'ics8'); a tab without an icon has no green pixel.
// A tab control made with NewControl takes the names and icons of its tabs from the 'tab#' resource whose ID is its initial
// value; a maximum of 0 in that call keeps the number of tabs of the resource.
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

// A resource fork: the 256 byte header area, the data of the resources and the map (one reference list per type), in big
// endian order, as a resource file holds them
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

static int countGreen(WindowRef window, const Rect* r)
{
	GrafPtr saved;
	RGBColor c;
	int n = 0;

	GetPort(&saved);
	SetPort(GetWindowPort(window));
	for (int y = r->top; y < r->bottom; y++)
		for (int x = r->left; x < r->right; x++)
		{
			GetCPixel((short) x, (short) y, &c);
			if (c.green > 0xC000 && c.red < 0x4000 && c.blue < 0x4000)
				n++;
		}
	SetPort(saved);
	return n;
}

int main(void)
{
	Rect bounds = { 100, 100, 300, 500 };
	Rect rEntry = { 20, 20, 120, 320 }, rData = { 140, 20, 180, 320 };
	static unsigned char list[64], color[256];
	// version 0, two tabs: icon suite ID, name, six reserved bytes
	static const unsigned char tabs[] = { 0, 0, 0, 2,  0, 0, 5, 'I', 'm', 'a', 'g', 'e', 0, 0, 0, 0, 0, 0,  1, 44, 4, 'E', 'X', 'I', 'F', 0, 0, 0, 0, 0, 0 };
	char dir[] = "/tmp/tab_icons_XXXXXX", path[300];
	FSRef fileRef;
	WindowRef window = NULL;
	ControlRef root, byEntry = NULL, byData = NULL;
	SInt16 refNum;
	// the mask covers the icon; 185 is pure green in the standard 8-bit color table
	memset(list, 0xFF, sizeof(list));
	memset(color, 185, sizeof(color));

	CHECK(mkdtemp(dir) != NULL);
	snprintf(path, sizeof(path), "%s/t.rsrc", dir);
	close(open(path, O_CREAT | O_WRONLY | O_TRUNC, 0644));
	struct Res resources[] = { { 'ics#', 300, list, 64 }, { 'ics8', 300, color, 256 }, { 'tab#', 128, tabs, sizeof(tabs) } };
	static unsigned char fork[2000];
	long forkLength = build_fork(fork, resources, 3);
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

	ControlButtonContentInfo icon;
	memset(&icon, 0, sizeof(icon));
	icon.contentType = kControlContentIconSuiteRes;
	icon.u.resID = 300;
	ControlTabEntry entries[2] = { { &icon, NULL, true }, { NULL, CFSTR("Plain"), true } };
	CHECK(CreateTabsControl(window, &rEntry, kControlTabSizeSmall, kThemeTabNorth, 2, entries, &byEntry) == noErr && byEntry);

	ControlTabEntry named[1] = { { NULL, CFSTR("Set"), true } };
	CHECK(CreateTabsControl(window, &rData, kControlTabSizeSmall, kThemeTabNorth, 1, named, &byData) == noErr && byData);
	if (byEntry && byData)
	{
		Rect tabs = { 20, 20, 40, 320 }, data = { 140, 20, 160, 320 };

		Draw1Control(byEntry);
		Draw1Control(byData);
		CHECK(countGreen(window, &tabs) >= 40);
		CHECK(countGreen(window, &data) == 0);

		ControlTabInfoRecV1 info = { kControlTabInfoVersionOne, 300, CFSTR("Set") };
		CHECK(SetControlData(byData, 1, kControlTabInfoTag, sizeof(info), &info) == noErr);
		Draw1Control(byData);
		CHECK(countGreen(window, &data) >= 40);
	}
	Rect rNew = { 80, 20, 120, 320 };
	ControlRef made = NewControl(window, &rNew, "\p", true, 128, 0, 2, kControlTabSmallProc, 0);

	CHECK(made != NULL);
	if (made)
	{
		CHECK(GetControlValue(made) == 1 && GetControlMaximum(made) == 2);
		for (int i = 0; i < 2; i++)
		{
			ControlTabInfoRecV1 info;
			memset(&info, 0, sizeof(info));
			info.version = kControlTabInfoVersionOne;
			CHECK(GetControlData(made, i + 1, kControlTabInfoTag, sizeof(info), &info, NULL) == noErr);
			CHECK(info.name && CFStringCompare(info.name, i ? CFSTR("EXIF") : CFSTR("Image"), 0) == kCFCompareEqualTo);
			CHECK(info.iconSuiteID == (i ? 300 : 0));
		}
		Rect second = { 80, 20, 100, 320 };
		Draw1Control(made);
		CHECK(countGreen(window, &second) >= 40);
	}
	// a maximum of 0 in the control resource leaves the number of tabs of the tab# resource, and a click on the second tab can select it
	Rect rZero = { 180, 20, 220, 320 };
	ControlRef zero = NewControl(window, &rZero, "\p", true, 128, 0, 0, kControlTabSmallProc, 0);

	CHECK(zero != NULL);
	if (zero)
	{
		CHECK(GetControlValue(zero) == 1 && GetControlMaximum(zero) == 2);
		SetControlValue(zero, 2);
		CHECK(GetControlValue(zero) == 2);
	}
	CloseResFile(refNum);
	unlink(path);
	rmdir(dir);
	printf(g_failures ? "FAILED\n" : "PASSED\n");
	return g_failures != 0;
}
#endif
