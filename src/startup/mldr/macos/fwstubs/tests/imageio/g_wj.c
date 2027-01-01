/* g_wj W H GREY QUALITY(-1 none) OUT : writes a gradient as public.jpeg through CGImageDestination */
typedef unsigned long size_t; typedef const void *T;
extern long write(int, const void *, size_t); extern int printf(const char *, ...); extern void *fopen(const char *, const char *); extern size_t fwrite(const void *, size_t, size_t, void *); extern int fclose(void *); extern void *calloc(size_t, size_t); extern int atoi(const char *); extern double atof(const char *);
extern T CGColorSpaceCreateDeviceRGB(void), CGColorSpaceCreateDeviceGray(void), CGBitmapContextCreate(void *, size_t, size_t, size_t, size_t, T, unsigned), CGBitmapContextCreateImage(T), CFDataCreateMutable(T, long), CFStringCreateWithCString(T, const char *, unsigned), CGImageDestinationCreateWithData(T, T, size_t, T), CFNumberCreate(T, int, const void *), CFDictionaryCreate(T, const void **, const void **, long, const void *, const void *);
extern T CGImageSourceCreateWithData(T, T), CGImageSourceCreateImageAtIndex(T, size_t, T); extern size_t CGImageGetWidth(T), CGImageGetHeight(T);
extern void CGImageDestinationAddImage(T, T, T); extern int CGImageDestinationFinalize(T); extern long CFDataGetLength(T); extern const unsigned char *CFDataGetBytePtr(T);
extern const T kCGImageDestinationLossyCompressionQuality; extern char kCFTypeDictionaryKeyCallBacks[], kCFTypeDictionaryValueCallBacks[];
int main(int c, char **v)
{
	int w = atoi(v[1]), h = atoi(v[2]), grey = atoi(v[3]); double q = atof(v[4]); int bpp = grey ? 1 : 4;
	unsigned char *px = calloc(w * h, bpp);
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { unsigned char *p = px + bpp * (y * w + x); if (grey) p[0] = (x * 255 / (w > 1 ? w - 1 : 1) + (x * y) % 17) & 255; else { p[0] = x * 255 / (w > 1 ? w - 1 : 1); p[1] = y * 255 / (h > 1 ? h - 1 : 1); p[2] = (x ^ y) * 7; p[3] = 255; } }
	T cs = grey ? CGColorSpaceCreateDeviceGray() : CGColorSpaceCreateDeviceRGB();
	T cx = CGBitmapContextCreate(px, w, h, 8, w * bpp, cs, grey ? 0 : 1); T im = CGBitmapContextCreateImage(cx); T d = CFDataCreateMutable(0, 0);
	T dest = CGImageDestinationCreateWithData(d, CFStringCreateWithCString(0, "public.jpeg", 0x08000100), 1, 0); if (!dest) { printf("no destination\n"); return 1; }
	T opts = 0; if (q >= 0) { T n = CFNumberCreate(0, 13 /* kCFNumberDoubleType */, &q); const void *k[1] = { kCGImageDestinationLossyCompressionQuality }, *vv[1] = { n }; opts = CFDictionaryCreate(0, k, vv, 1, kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks); }
	CGImageDestinationAddImage(dest, im, opts); int ok = CGImageDestinationFinalize(dest); long n = CFDataGetLength(d); printf("%dx%d grey %d q %g: finalize %d bytes %ld\n", w, h, grey, q, ok, n);
	// read it back through our own ImageIO: a JPEG (FF D8), of the size that was written
	int bad = !ok || n < 10 || CFDataGetBytePtr(d)[0] != 0xFF || CFDataGetBytePtr(d)[1] != 0xD8;
	T rs = bad ? 0 : CGImageSourceCreateWithData(d, 0), ri = rs ? CGImageSourceCreateImageAtIndex(rs, 0, 0) : 0;
	if (!ri || CGImageGetWidth(ri) != (size_t)w || CGImageGetHeight(ri) != (size_t)h) { printf("read back: FAILED\n"); bad = 1; } else printf("read back: %zux%zu ok\n", CGImageGetWidth(ri), CGImageGetHeight(ri));
	void *f = fopen(v[5], "wb"); if (f) { fwrite(CFDataGetBytePtr(d), 1, n, f); fclose(f); } else { printf("cannot write %s\n", v[5]); bad = 1; } return bad;
}
