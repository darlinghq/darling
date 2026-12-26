/* SPDX-License-Identifier: GPL-3.0-only */
/* The _dyld_* image list from a guest. Usage: dl_images LIBDIR. Prints only facts that hold on the host too (its list is longer). */
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define P(...) (printf(__VA_ARGS__), fflush(stdout))
#define YN(x) ((x) ? "yes" : "NO")
struct seg64 { uint32_t cmd, cmdsize; char segname[16]; uint64_t vmaddr, vmsize, fileoff, filesize; };
struct hdr64 { uint32_t magic, cputype, cpusubtype, filetype, ncmds, sizeofcmds, flags, reserved; };
static const char *base(const char *p) { const char *s = strrchr(p, '/'); return s ? s + 1 : p; }
static int text_vmaddr(const void *mh, uint64_t *out)
{
	const struct hdr64 *h = mh;
	const char *c = (const char *)(h + 1);
	for (uint32_t i = 0; i < h->ncmds; i++, c += ((const uint32_t *)c)[1])
		if (((const uint32_t *)c)[0] == 0x19 && !strcmp(((const struct seg64 *)c)->segname, "__TEXT")) { *out = ((const struct seg64 *)c)->vmaddr; return 1; }
	return 0;
}
static const char *added[16];
static int nadded, nremoved, replay_done, replayed;
static const char *name_of(const struct mach_header *mh)
{
	for (uint32_t i = 0; i < _dyld_image_count(); i++) if (_dyld_get_image_header(i) == mh) return base(_dyld_get_image_name(i));
	return 0;
}
static void on_add(const struct mach_header *mh, intptr_t slide)
{
	(void)slide;
	if (!replay_done) { replayed++; return; }
	if (nadded < 16) added[nadded++] = name_of(mh);
}
static const char *removed_names[16]; /* copies: the image may be gone when we print */
static void on_remove(const struct mach_header *mh, intptr_t slide)
{
	(void)slide;
	const char *n = name_of(mh); /* still listed while the callback runs */
	if (nremoved < 16) { removed_names[nremoved] = n ? strdup(n) : "?"; nremoved++; }
}
static void list(const char *what, const char **v, int n)
{
	printf("%s:", what);
	for (int i = 0; i < n; i++) printf(" %s", v[i] ? v[i] : "?");
	P("\n");
}
int main(int argc, char **argv)
{
	char py[512];
	if (argc < 2) return 2;
	snprintf(py, sizeof py, "%s/libY.dylib", argv[1]);
	uint32_t n = _dyld_image_count();
	P("image 0 is the program: %s\n", YN(!strcmp(base(_dyld_get_image_name(0)), base(argv[0]))));
	int bad = 0;
	for (uint32_t i = 0; i < n; i++) {
		const struct mach_header *mh = _dyld_get_image_header(i);
		uint64_t pref;
		if (!mh || !_dyld_get_image_name(i) || *(const uint32_t *)mh != 0xfeedfacf || !text_vmaddr(mh, &pref)) { bad++; continue; }
		if ((intptr_t)((uint64_t)mh - pref) != _dyld_get_image_vmaddr_slide(i)) bad++;
	}
	P("all %s images have a header, a name and slide = header - preferred address: %s\n", n > 1 ? "listed" : "ONE", YN(!bad && n > 1));
	P("past the end: %s\n", YN(!_dyld_get_image_name(n) && !_dyld_get_image_header(n)));
	int libsystem = 0;
	for (uint32_t i = 0; i < n; i++) libsystem |= strstr(_dyld_get_image_name(i), "libSystem") != 0;
	P("libSystem is listed: %s\n", YN(libsystem));
	_dyld_register_func_for_add_image(on_add);
	replay_done = 1;
	P("add callback replayed every loaded image once: %s\n", YN(replayed == (int)n));
	_dyld_register_func_for_remove_image(on_remove);
	void *y = dlopen(py, RTLD_LAZY | RTLD_LOCAL);
	P("opened Y: %s, two more images: %s\n", y ? "ok" : "NULL", YN(_dyld_image_count() == n + 2));
	list("added", added, nadded);
	const char *l1 = base(_dyld_get_image_name(_dyld_image_count() - 1)), *l2 = base(_dyld_get_image_name(_dyld_image_count() - 2));
	P("the two new images are the last two in the list: %s\n", YN((!strcmp(l1, "libX.dylib") && !strcmp(l2, "libY.dylib")) || (!strcmp(l2, "libX.dylib") && !strcmp(l1, "libY.dylib"))));
	P("close Y: %d\n", dlclose(y));
	list("removed", (const char **)removed_names, nremoved);
	P("image count is back: %s\n", YN(_dyld_image_count() == n));
	P("Y is gone: %s\n", YN(!dlopen(py, RTLD_NOW | RTLD_NOLOAD)));
	return 0;
}
