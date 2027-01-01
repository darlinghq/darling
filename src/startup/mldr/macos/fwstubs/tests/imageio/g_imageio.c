typedef unsigned long size_t; extern int strcmp(const char *, const char *); typedef const void *T;
extern long write(int, const void *, size_t);
extern T CFDataCreate(T, const unsigned char *, long), CGImageSourceCreateWithData(T, T), CGImageSourceCreateImageAtIndex(T, size_t, T), CGImageGetDataProvider(T), CGDataProviderCopyData(T);
extern size_t CGImageSourceGetCount(T), CGImageGetWidth(T), CGImageGetHeight(T), CGImageGetBitsPerPixel(T), CGImageGetBytesPerRow(T), CGImageGetAlphaInfo(T); extern long CFDataGetLength(T); extern const unsigned char *CFDataGetBytePtr(T);
extern int CGImageSourceGetStatus(T); extern T CGImageSourceCopyTypeIdentifiers(void), CGImageDestinationCopyTypeIdentifiers(void), CGImageDestinationCreateWithData(T, T, size_t, T), CFDataCreateMutable(T, long), CFStringCreateWithCString(T, const char *, unsigned); extern long CFArrayGetCount(T); extern T CFArrayGetValueAtIndex(T, long); extern int CFStringGetCString(T, char *, long, unsigned); extern void CFRelease(T);
static int bad;
static void pr(const char *s, long v) { char b[96]; int n = 0, i = 0; while (s[n]) b[i++] = s[n++]; b[i++] = '='; unsigned long u = v < 0 ? -v : v; char t[24]; int k = 0; if (v < 0) b[i++] = '-'; do t[k++] = '0' + u % 10; while (u /= 10); while (k) b[i++] = t[--k]; b[i++] = '\n'; write(1, b, i); }
static void chk(const char *s, long v, long w) { pr(s, v); if (v != w) { bad++; pr("  WRONG, wanted", w); } }
static unsigned char bmp[] = { 'B','M', 70,0,0,0, 0,0,0,0, 54,0,0,0, 40,0,0,0, 2,0,0,0, 0xFE,0xFF,0xFF,0xFF, 1,0, 24,0, 0,0,0,0, 16,0,0,0, 0x13,0x0B,0,0, 0x13,0x0B,0,0, 0,0,0,0, 0,0,0,0,
  /* negative height: top row first, BGR, rows padded to 4: red, green */ 0,0,255, 0,255,0, 0,0,
  /* blue, white */ 255,0,0, 255,255,255, 0,0 };
int main(void)
{
	T d = CFDataCreate(0, bmp, sizeof bmp), s = CGImageSourceCreateWithData(d, 0);
	chk("source non-NULL", s != 0, 1); if (!s) return 1;
	chk("count", CGImageSourceGetCount(s), 1);
	T im = CGImageSourceCreateImageAtIndex(s, 0, 0); chk("image non-NULL", im != 0, 1); if (!im) return 1;
	chk("width", CGImageGetWidth(im), 2); chk("height", CGImageGetHeight(im), 2);
	pr("bitsPerPixel", CGImageGetBitsPerPixel(im)); pr("bytesPerRow", CGImageGetBytesPerRow(im)); pr("alphaInfo", CGImageGetAlphaInfo(im));
	T cd = CGDataProviderCopyData(CGImageGetDataProvider(im)); const unsigned char *p = CFDataGetBytePtr(cd); long bpp = CGImageGetBitsPerPixel(im) / 8, rb = CGImageGetBytesPerRow(im);
	const unsigned char *px[4] = { p, p + bpp, p + rb, p + rb + bpp }; const char *nm[4] = { "top-left", "top-right", "bottom-left", "bottom-right" };
	for (int i = 0; i < 4; i++) { char b[64]; int n = 0; for (const char *q = nm[i]; *q; q++) b[n++] = *q; b[n++] = ' '; for (int c = 0; c < bpp; c++) { b[n++] = '0' + px[i][c] / 100; b[n++] = '0' + px[i][c] / 10 % 10; b[n++] = '0' + px[i][c] % 10; b[n++] = ' '; } b[n++] = '\n'; write(1, b, n); }
	int r = px[0][0] > 200 && px[0][1] < 50 && px[0][2] < 50, g = px[1][0] < 50 && px[1][1] > 200 && px[1][2] < 50, bl = px[2][0] < 50 && px[2][1] < 50 && px[2][2] > 200, w = px[3][0] > 200 && px[3][1] > 200 && px[3][2] > 200;
	chk("pixels are red, green, blue, white (RGB order)", r + g + bl + w, 4);
	unsigned char junk[] = { 'B','M', 1, 2, 3 }; T d2 = CFDataCreate(0, junk, sizeof junk), s2 = CGImageSourceCreateWithData(d2, 0);
	T im2 = s2 ? CGImageSourceCreateImageAtIndex(s2, 0, 0) : 0; chk("broken data: no image", im2 == 0, 1);
	unsigned char z = 0; T d3 = CFDataCreate(0, &z, 0), s3 = CGImageSourceCreateWithData(d3, 0); chk("empty data: no source", s3 == 0, 1);
	chk("NULL data: no source", CGImageSourceCreateWithData(0, 0) == 0, 1);
	{ unsigned char gif[] = { 'G','I','F','8','9','a', 1,0,1,0, 0x80,0,0, 0,0,0, 255,255,255, 0x2C,0,0,0,0,1,0,1,0,0, 2,2,0x44,1,0, 0x3B }; T dg = CFDataCreate(0, gif, sizeof gif), sg = CGImageSourceCreateWithData(dg, 0); chk("GIF data: a source", sg != 0, 1); T ig = sg ? CGImageSourceCreateImageAtIndex(sg, 0, 0) : 0; chk("GIF data: an image", ig != 0, 1); if (ig) { chk("GIF width", CGImageGetWidth(ig), 1); chk("GIF height", CGImageGetHeight(ig), 1); } }
	{ T ty = CGImageSourceCopyTypeIdentifiers(); int jp = 0, gi = 0, pn = 0; for (long i = 0; i < CFArrayGetCount(ty); i++) { char b[64]; CFStringGetCString(CFArrayGetValueAtIndex(ty, i), b, 64, 0x08000100); if (!strcmp(b, "public.jpeg")) jp = 1; if (!strcmp(b, "com.compuserve.gif")) gi = 1; if (!strcmp(b, "public.png")) pn = 1; } chk("source types list jpeg", jp, 1); chk("source types list gif", gi, 1); chk("source types list png", pn, 1); }
	{ T d = CFDataCreateMutable(0, 0); chk("destination jpeg: not NULL", CGImageDestinationCreateWithData(d, CFStringCreateWithCString(0, "public.jpeg", 0x08000100), 1, 0) != 0, 1); chk("destination gif: not NULL", CGImageDestinationCreateWithData(d, CFStringCreateWithCString(0, "com.compuserve.gif", 0x08000100), 1, 0) != 0, 1); chk("destination png: not NULL", CGImageDestinationCreateWithData(d, CFStringCreateWithCString(0, "public.png", 0x08000100), 1, 0) != 0, 1); }
	pr("failures", bad); return bad;
}
