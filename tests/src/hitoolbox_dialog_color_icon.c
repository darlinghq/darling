// Copyright (C) 2026 Lubos Dolezel
//
// The icon item of a dialog shows the 'cicn' resource of its ID when there is one, and the 'ICON' resource of that ID otherwise
// (Macintosh Toolbox Essentials, Dialog Manager, icon items): the control of the item has color icon content then, and the dialog
// shows the color icon (a solid green one here).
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
	printf("PASSED (the Dialog Manager item lists: 32-bit only)\n");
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

// A 'cicn' resource of 16 by 16 pixels, 8 bits each, all of the only color of its table, green, and a mask that covers all of it
// (Imaging With QuickDraw, Color QuickDraw, the color icon resource): the pixel map, the mask and icon bitmaps and the data handle,
// then the mask and bitmap data, the color table and the pixel image
static void makeGreenColorIcon(unsigned char *p)
{
	unsigned char *q = p;

	put32(&q, 0); put16(&q, 0x8010); put16(&q, 0); put16(&q, 0); put16(&q, 16); put16(&q, 16);
	put16(&q, 0); put16(&q, 0); put32(&q, 0); put32(&q, 0x00480000); put32(&q, 0x00480000);
	put16(&q, 0); put16(&q, 8); put16(&q, 1); put16(&q, 8); put32(&q, 0); put32(&q, 0); put32(&q, 0);
	for (int i = 0; i < 2; i++) {
		put32(&q, 0); put16(&q, 2); put16(&q, 0); put16(&q, 0); put16(&q, 16); put16(&q, 16);
	}
	put32(&q, 0);
	memset(q, 0xFF, 32);   // the mask
	q += 32;
	memset(q, 0xFF, 32);   // the icon bitmap
	q += 32;
	put32(&q, 0); put16(&q, 0); put16(&q, 0);   // the color table: one entry
	put16(&q, 0); put16(&q, 0); put16(&q, 0xFFFF); put16(&q, 0);
	memset(q, 0, 256);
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

// The content type of the control of a dialog's item
static ControlContentType contentOf(DialogRef dialog, DialogItemIndex item)
{
	ControlRef control = NULL;
	ControlButtonContentInfo info;

	memset(&info, 0, sizeof(info));
	if (GetDialogItemAsControl(dialog, item, &control) != noErr || !control)
		return -1;
	if (GetControlData(control, kControlEntireControl, kControlIconContentTag, sizeof(info), &info, NULL) != noErr)
		return -1;
	return info.contentType;
}

int main(void)
{
	// two icon items: 300 has a 'cicn' and an 'ICON' resource, 301 an 'ICON' resource only
	static const unsigned char items[] = { 0x00, 0x01,
		0, 0, 0, 0,  0x00, 0x0A, 0x00, 0x0A, 0x00, 0x2A, 0x00, 0x2A,  0xA0, 0x02, 0x01, 0x2C,
		0, 0, 0, 0,  0x00, 0x0A, 0x00, 0x40, 0x00, 0x2A, 0x00, 0x60,  0xA0, 0x02, 0x01, 0x2D };
	static unsigned char cicn[418], icon[128];
	char dir[] = "/tmp/dialog_cicn_XXXXXX", path[300];
	FSRef fileRef;
	SInt16 refNum;

	memset(icon, 0xFF, sizeof(icon));
	makeGreenColorIcon(cicn);
	CHECK(mkdtemp(dir) != NULL);
	snprintf(path, sizeof(path), "%s/t.rsrc", dir);
	close(open(path, O_CREAT | O_WRONLY | O_TRUNC, 0644));
	struct Res resources[] = { { 'cicn', 300, cicn, sizeof(cicn) }, { 'ICON', 300, icon, sizeof(icon) }, { 'ICON', 301, icon, sizeof(icon) } };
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

	Rect bounds = { 100, 100, 200, 300 };
	Handle list = NewHandle(sizeof(items));
	memcpy(*list, items, sizeof(items));
	DialogRef dialog = NewDialog(NULL, &bounds, "\p", true, movableDBoxProc, (WindowRef) -1, false, 0, list);

	CHECK(dialog != NULL);
	if (dialog)
	{
		CHECK(CountDITL(dialog) == 2);
		CHECK(contentOf(dialog, 1) == kControlContentCIconRes);
		CHECK(contentOf(dialog, 2) == kControlContentICONRes);
		Rect colorItem = { 10, 10, 42, 42 }, plainItem = { 10, 64, 42, 96 };
		DrawDialog(dialog);
		CHECK(countGreen(GetDialogWindow(dialog), &colorItem) >= 200);
		CHECK(countGreen(GetDialogWindow(dialog), &plainItem) == 0);
		DisposeDialog(dialog);
	}
	CloseResFile(refNum);
	unlink(path);
	rmdir(dir);
	printf(g_failures ? "FAILED\n" : "PASSED\n");
	return g_failures != 0;
}
#endif
