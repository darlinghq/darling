// img_dump [-fixed] OUTDIR FILE...: up to 16 pages of each file through CGImageSourceCreateWithData and CreateImageAtIndex, drawn into an 8-bit premultiplied-last RGBA context
// (DeviceRGB, size of the image, transparent black start, source-over): OUTDIR/<name>.<page>.rgba, and one line per page "name page status w h count dpiW dpiH".
// -fixed (or IMG_FIXED in the environment, which a sandboxed guest may not get): every page goes to OUTDIR/cur.<page>.rgba, so that no disk grows.
// The same source runs on the Mac (its own ImageIO) and in the guest (ours); the comparison is made by cmp_dump.py.
typedef unsigned long size_t; typedef const void *T; typedef struct { double x, y, w, h; } R;
extern int printf(const char *, ...); extern void *fopen(const char *, const char *); extern size_t fread(void *, size_t, size_t, void *), fwrite(const void *, size_t, size_t, void *); extern int fclose(void *);
extern void *malloc(size_t), *calloc(size_t, size_t), *realloc(void *, size_t); extern void free(void *); extern char *strrchr(const char *, int); extern int snprintf(char *, size_t, const char *, ...);
extern T CFDataCreate(T, const unsigned char *, long), CGImageSourceCreateWithData(T, T), CGImageSourceCreateImageAtIndex(T, size_t, T), CGColorSpaceCreateDeviceRGB(void), CGBitmapContextCreate(void *, size_t, size_t, size_t, size_t, T, unsigned);
extern T CGImageSourceCopyPropertiesAtIndex(T, size_t, T), CFDictionaryGetValue(T, T), CFStringCreateWithCString(T, const char *, unsigned);
extern int CFNumberGetValue(T, int, void *); extern char *getenv(const char *);
extern size_t CGImageSourceGetCount(T), CGImageGetWidth(T), CGImageGetHeight(T); extern void CGContextDrawImage(T, R, T), CFRelease(T);
static double nested(T props, const char *outer, const char *k) { double v = -1; if (!props) return v; T ok = CFStringCreateWithCString(0, outer, 0x08000100), o = CFDictionaryGetValue(props, ok); CFRelease(ok); if (!o) return v; T key = CFStringCreateWithCString(0, k, 0x08000100), n = CFDictionaryGetValue(o, key); CFRelease(key); if (!n || !CFNumberGetValue(n, 6, &v)) return -1; return v; }
static double dpi(T props, const char *k) { double v = 0; if (!props) return -1; T key = CFStringCreateWithCString(0, k, 0x08000100), n = CFDictionaryGetValue(props, key); CFRelease(key); if (!n || !CFNumberGetValue(n, 6 /* double */, &v)) return -1; return v; }
extern int strcmp(const char *, const char *);
int main(int argc, char **argv)
{
	int fixed = argc > 2 && !strcmp(argv[1], "-fixed"); if (fixed) { argv++; argc--; }
	for (int i = 2; i < argc; i++) {
		const char *base = strrchr(argv[i], '/'); base = base ? base + 1 : argv[i];
		void *f = fopen(argv[i], "rb"); if (!f) { printf("%s 0 nofile 0 0 0 0 0\n", base); continue; }
		size_t cap = 1 << 20, n = 0; unsigned char *b = malloc(cap);
		for (;;) { size_t r = fread(b + n, 1, cap - n, f); n += r; if (n < cap) break; cap *= 2; b = realloc(b, cap); }
		fclose(f);
		T d = CFDataCreate(0, b, (long)n), s = CGImageSourceCreateWithData(d, 0);
		if (!s) { printf("%s 0 nosource 0 0 0 0 0\n", base); free(b); continue; }
		size_t cnt = CGImageSourceGetCount(s); if (cnt > 16) cnt = 16;
		for (size_t pg = 0; pg < (cnt ? cnt : 1); pg++) {
			T im = CGImageSourceCreateImageAtIndex(s, pg, 0);
			if (!im) { printf("%s %zu noimage 0 0 %zu 0 0\n", base, pg, cnt); continue; }
			size_t w = CGImageGetWidth(im), h = CGImageGetHeight(im); const char *st = "ok";
			T pr = CGImageSourceCopyPropertiesAtIndex(s, pg, 0); double dw = dpi(pr, "DPIWidth"), dh = dpi(pr, "DPIHeight");
			unsigned char *px = calloc(w * h + 1, 4); T cs = CGColorSpaceCreateDeviceRGB(), cx = CGBitmapContextCreate(px, w, h, 8, w * 4, cs, 1 /* premultiplied last */);
			if (!cx) st = "nocontext"; else { R r = { 0, 0, (double)w, (double)h }; CGContextDrawImage(cx, r, im); char p[1024]; if (fixed || getenv("IMG_FIXED")) snprintf(p, sizeof p, "%s/cur.%zu.rgba", argv[1], pg); else snprintf(p, sizeof p, "%s/%s.%zu.rgba", argv[1], base, pg); void *o = fopen(p, "wb"); if (o) { if (fwrite(px, 4, w * h, o) != w * h) st = "writefail"; if (fclose(o)) st = "writefail"; } else st = "writefail"; }
			printf("%s %zu %s %zu %zu %zu %g %g orient %g delay %g unclamped %g loop %g\n", base, pg, st, w, h, cnt, dw, dh, dpi(pr, "Orientation"), nested(pr, "{GIF}", "DelayTime"), nested(pr, "{GIF}", "UnclampedDelayTime"), nested(pr, "{GIF}", "LoopCount")); free(px);
		}
		free(b);
	}
	return 0;
}
