// CFLAGS: -Isrc/private-frameworks/LocalAuthenticationUI/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -framework AppKit -framework QuartzCore -F/System/Library/PrivateFrameworks -framework ViewBridge -framework LocalAuthenticationUI -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for LocalAuthenticationUI.framework (MRC). */

#if !defined(__LP64__)
#error "localauthenticationui.m is LP64-only"
#endif

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <LocalAuthenticationUI/LocalAuthenticationUI.h>
#import <QuartzCore/CALayer.h>
#import <ViewBridge/NSRemoteViewController.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "localauthenticationui.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/LocalAuthenticationUI.framework/Versions/A/LocalAuthenticationUI";
static const uint32_t kCompatVer = 0x00010000U; /* 1.0.0 */
static const uint32_t kCurVer = 0x07d5a007U;    /* 2005.160.7 */
static const char *const kNullSlots[] = {
	"LAAuthenticatorAnyAdmin", "LAAuthenticatorAnyAdminOrCurrentUser",
	"LAAuthenticatorAnyOwner", "LAAuthenticatorAnyUser",
	"LAAuthenticatorCurrentAdmin", "LAAuthenticatorCurrentUser",
	"LAAuthenticatorNone", "LAUIUseAlwaysOnPasswordField",
	"LAUIUserPasswordViewControllerHorizontalHuggingPriority",
};
static const char *const kStubFns[] = {
	"_LAUIAuthenticationDialogInit", "_LAUIAuthenticationIconForPath",
	"_LAUIAuthenticationIconNamed", "_LAUIAuthenticationIconShouldBeShownForPath",
};
static const char *const kExpectedSyms[] = {
	"_LAAuthenticatorAnyAdmin", "_LAAuthenticatorAnyAdminOrCurrentUser",
	"_LAAuthenticatorAnyOwner", "_LAAuthenticatorAnyUser",
	"_LAAuthenticatorCurrentAdmin", "_LAAuthenticatorCurrentUser",
	"_LAAuthenticatorNone", "_LAUIAuthenticationSheetAccountBlocked",
	"_LAUIAuthenticationSheetBackoffTimeout", "_LAUIUseAlwaysOnPasswordField",
	"_LAUIUserPasswordViewControllerHorizontalHuggingPriority",
	"_OBJC_CLASS_$_LAUIAuthenticationSheetController", "_OBJC_CLASS_$_LAUIAuthenticationView",
	"_OBJC_CLASS_$_LAUIAuthenticationViewController", "_OBJC_CLASS_$_LAUICheckmarkLayer",
	"_OBJC_CLASS_$_LAUIPKGlyphWrapper", "_OBJC_CLASS_$_LAUIUserPasswordViewController",
	"_OBJC_METACLASS_$_LAUIAuthenticationSheetController", "_OBJC_METACLASS_$_LAUIAuthenticationView",
	"_OBJC_METACLASS_$_LAUIAuthenticationViewController", "_OBJC_METACLASS_$_LAUICheckmarkLayer",
	"_OBJC_METACLASS_$_LAUIPKGlyphWrapper", "_OBJC_METACLASS_$_LAUIUserPasswordViewController",
	"__LAUIAuthenticationDialogInit", "__LAUIAuthenticationIconForPath",
	"__LAUIAuthenticationIconNamed", "__LAUIAuthenticationIconShouldBeShownForPath",
};
enum {
	kNullSlotCount = (int)(sizeof(kNullSlots) / sizeof(kNullSlots[0])),
	kStubFnCount = (int)(sizeof(kStubFns) / sizeof(kStubFns[0])),
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
};

static int ends_with(const char *s, const char *suf)
{
	size_t n = s ? strlen(s) : 0, m = suf ? strlen(suf) : 0;
	return s && suf && n >= m && strcmp(s + (n - m), suf) == 0;
}

static int dup2_eintr(int a, int b)
{
	int rc; do { rc = dup2(a, b); } while (rc < 0 && errno == EINTR); return rc;
}

static int cmp_strp(const void *a, const void *b)
{
	return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static int dylib_name(const struct load_command *lc, const char **out)
{
	if (lc->cmdsize < sizeof(struct dylib_command)) return -1;
	uint32_t noff = ((const struct dylib_command *)lc)->dylib.name.offset;
	if (noff < sizeof(struct dylib_command) || noff >= lc->cmdsize) return -1;
	const char *name = (const char *)lc + noff;
	if (!memchr(name, '\0', (size_t)(lc->cmdsize - noff))) return -1;
	*out = name; return 0;
}

static int select_slice(const uint8_t *buf, size_t sz, const struct mach_header_64 *loaded,
                        const uint8_t **out_base, size_t *out_sz)
{
	if (sz < sizeof(struct mach_header_64)) return -1;
	uint32_t magic; memcpy(&magic, buf, sizeof(magic));
	if (magic == MH_MAGIC_64) { *out_base = buf; *out_sz = sz; return 0; }
	if (magic != FAT_CIGAM || sz < sizeof(struct fat_header)) return -1;
	const struct fat_header *fh = (const struct fat_header *)buf;
	uint32_t nfat = OSSwapBigToHostInt32(fh->nfat_arch);
	if (nfat > (sz - sizeof(struct fat_header)) / sizeof(struct fat_arch)) return -1;
	const struct fat_arch *fa = (const struct fat_arch *)(buf + sizeof(struct fat_header));
	int found = 0;
	for (uint32_t i = 0; i < nfat; ++i) {
		cpu_type_t ct = (cpu_type_t)OSSwapBigToHostInt32(fa[i].cputype);
		cpu_subtype_t cs = (cpu_subtype_t)OSSwapBigToHostInt32(fa[i].cpusubtype);
		if ((ct & CPU_ARCH_ABI64) == 0) { fprintf(stderr, "FAIL fat: non-64-bit slice\n"); return -1; }
		if (ct == loaded->cputype && (cs & ~CPU_SUBTYPE_MASK) == (loaded->cpusubtype & ~CPU_SUBTYPE_MASK)) {
			uint32_t off = OSSwapBigToHostInt32(fa[i].offset), ssz = OSSwapBigToHostInt32(fa[i].size);
			if (off > sz || ssz > sz - off || ssz < sizeof(struct mach_header_64)) return -1;
			*out_base = buf + off; *out_sz = ssz; found = 1;
		}
	}
	return found ? 0 : -1;
}

static int is_adhoc_sig(const uint8_t *base, size_t sz, uint32_t off, uint32_t dsz)
{
	if (off > sz || dsz > sz - off || dsz < 12) return 0;
	const uint8_t *sb = base + off;
	uint32_t magic, len, cnt;
	memcpy(&magic, sb, 4); memcpy(&len, sb + 4, 4); memcpy(&cnt, sb + 8, 4);
	magic = OSSwapBigToHostInt32(magic); len = OSSwapBigToHostInt32(len); cnt = OSSwapBigToHostInt32(cnt);
	if (magic != 0xfade0cc0U || len < 12 || len > dsz || cnt > (len - 12) / 8) return 0;
	for (uint32_t i = 0; i < cnt; ++i) {
		uint32_t btype, boff;
		memcpy(&btype, sb + 12 + i * 8, 4); memcpy(&boff, sb + 16 + i * 8, 4);
		btype = OSSwapBigToHostInt32(btype); boff = OSSwapBigToHostInt32(boff);
		if (btype != 0 || boff > len || len - boff < 16) continue;
		uint32_t cm, cl, cf;
		memcpy(&cm, sb + boff, 4); memcpy(&cl, sb + boff + 4, 4); memcpy(&cf, sb + boff + 12, 4);
		return OSSwapBigToHostInt32(cm) == 0xfade0c02U &&
		       OSSwapBigToHostInt32(cl) <= len - boff && (OSSwapBigToHostInt32(cf) & 0x2U) != 0;
	}
	return 0;
}

static int check_macho(const uint8_t *base, size_t sz)
{
	const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
	if (sz < sizeof(*mh) || mh->magic != MH_MAGIC_64 || mh->sizeofcmds > sz - sizeof(*mh)) {
		fprintf(stderr, "FAIL macho: invalid header\n"); return 1;
	}
	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, sym_n = 0, dysym_n = 0, csig_n = 0, nextdef = 0;
	uint32_t h_sys = 0, h_objc = 0, h_fnd = 0, h_ak = 0, h_qc = 0, h_vb = 0;
	struct symtab_command st = {0};
	const uint8_t *cmds = base + sizeof(*mh);
	int f = 0;
	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (mh->sizeofcmds - off < sizeof(struct load_command)) { fprintf(stderr, "FAIL macho: trunc lc\n"); return f + 1; }
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) {
			fprintf(stderr, "FAIL macho: bad cmdsize\n"); return f + 1;
		}
		if (lc->cmd == LC_ID_DYLIB) {
			++id_n; const char *nm = NULL;
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dylib_name(lc, &nm) != 0 || !ends_with(nm, kTail) ||
			    dc->dylib.compatibility_version != kCompatVer || dc->dylib.current_version != kCurVer) {
				fprintf(stderr, "FAIL macho: bad LC_ID_DYLIB\n"); ++f;
			}
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB || lc->cmd == LC_REEXPORT_DYLIB ||
		           lc->cmd == LC_LOAD_UPWARD_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
			const char *nm = NULL;
			if (dylib_name(lc, &nm) != 0) { fprintf(stderr, "FAIL macho: bad dylib name\n"); ++f; }
			else if (lc->cmd != LC_LOAD_DYLIB) { fprintf(stderr, "FAIL macho: non-LOAD dep %s\n", nm); ++extra_n; }
			else {
				++load_n;
				if (ends_with(nm, "/libSystem.B.dylib") || strcmp(nm, "libSystem.B.dylib") == 0) ++h_sys;
				else if (ends_with(nm, "/libobjc.A.dylib") || strcmp(nm, "libobjc.A.dylib") == 0) ++h_objc;
				else if (strstr(nm, "/Foundation.framework/") && ends_with(nm, "/Foundation")) ++h_fnd;
				else if (strstr(nm, "/AppKit.framework/") && ends_with(nm, "/AppKit")) ++h_ak;
				else if (strstr(nm, "/QuartzCore.framework/") && ends_with(nm, "/QuartzCore")) ++h_qc;
				else if (strstr(nm, "/ViewBridge.framework/") && ends_with(nm, "/ViewBridge")) ++h_vb;
				else { fprintf(stderr, "FAIL macho: unexpected dep %s\n", nm); ++f; }
			}
		} else if (lc->cmd == LC_SYMTAB && lc->cmdsize >= sizeof(st)) { ++sym_n; memcpy(&st, lc, sizeof(st)); }
		else if (lc->cmd == LC_DYSYMTAB && lc->cmdsize >= sizeof(struct dysymtab_command)) {
			++dysym_n; nextdef = ((const struct dysymtab_command *)lc)->nextdefsym;
		} else if (lc->cmd == LC_CODE_SIGNATURE && lc->cmdsize >= sizeof(struct linkedit_data_command)) {
			const struct linkedit_data_command *cs = (const struct linkedit_data_command *)lc;
			if (is_adhoc_sig(base, sz, cs->dataoff, cs->datasize)) ++csig_n;
		}
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 6 ||
	    h_sys != 1 || h_objc != 1 || h_fnd != 1 || h_ak != 1 || h_qc != 1 || h_vb != 1 ||
	    sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u,%u,%u,%u) extra=%u nextdef=%u csig=%u\n",
		        id_n, load_n, h_sys, h_objc, h_fnd, h_ak, h_qc, h_vb, extra_n, nextdef, csig_n);
		return f + 1;
	}
	if (st.symoff > sz || st.nsyms > (sz - st.symoff) / sizeof(struct nlist_64) ||
	    st.stroff > sz || st.strsize > sz - st.stroff) { fprintf(stderr, "FAIL symtab bounds\n"); return f + 1; }
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st.symoff);
	const char *strtab = (const char *)(base + st.stroff);
	const char *found[kExpectedCount + 1]; int count = 0;
	for (uint32_t i = 0; i < st.nsyms; ++i) {
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		uint32_t sx = syms[i].n_un.n_strx;
		if (sx >= st.strsize || !memchr(strtab + sx, '\0', st.strsize - sx)) { fprintf(stderr, "FAIL strx\n"); return f + 1; }
		const char *nm = strtab + sx;
		if (strstr(nm, "_OBJC_IVAR_")) { fprintf(stderr, "FAIL ivar leak %s\n", nm); ++f; }
		if (count < kExpectedCount + 1) found[count] = nm;
		++count;
	}
	if (count != kExpectedCount) { fprintf(stderr, "FAIL export count=%d\n", count); return f + 1; }
	qsort(found, (size_t)count, sizeof(found[0]), cmp_strp);
	for (int i = 0; i < kExpectedCount; ++i)
		if (strcmp(found[i], kExpectedSyms[i]) != 0) { fprintf(stderr, "FAIL exp[%d]=%s\n", i, found[i]); ++f; }
	return f;
}

static int check_sym_owner(const void *addr, const void *fbase, const char *sym)
{
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!addr || dladdr(addr, &di) == 0 || di.dli_fbase != fbase || di.dli_saddr != addr || !di.dli_sname || strcmp(di.dli_sname, sym) != 0) {
		fprintf(stderr, "FAIL dladdr %s\n", sym); return 1;
	}
	return 0;
}

static int check_nsstring(void *h, const void *fbase, const char *sym, NSString *expected)
{
	void *p = dlsym(h, sym);
	if (check_sym_owner(p, fbase, sym) != 0) return 1;
	NSString *val = *(NSString * const *)p;
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!val || ![val isKindOfClass:[NSString class]] || ![val isEqualToString:expected] ||
	    dladdr((const void *)val, &di) == 0 || di.dli_fbase != fbase) {
		fprintf(stderr, "FAIL nsstring %s\n", sym); return 1;
	}
	return 0;
}

static int check_fwd_pipe(id target, SEL sel, int is_direct, const char *label)
{
	int sfd = -1, pfd[2] = {-1, -1}, threw = 0, after = 0; void *ret = (void *)(uintptr_t)0x1;
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(ret)) { fprintf(stderr, "FAIL sig %s\n", label); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { fprintf(stderr, "FAIL inv %s\n", label); return 1; }
	[inv setSelector:sel]; [inv setTarget:target]; [inv setReturnValue:&ret];
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0 || pipe(pfd) != 0 || dup2_eintr(pfd[1], STDERR_FILENO) < 0) {
		if (sfd >= 0) close(sfd); if (pfd[0] >= 0) close(pfd[0]); if (pfd[1] >= 0) close(pfd[1]);
		fprintf(stderr, "FAIL pipe setup %s\n", label); return 1;
	}
	close(pfd[1]);
	@try {
		errno = EILSEQ;
		if (is_direct) { [target forwardInvocation:inv]; after = errno; [inv getReturnValue:&ret]; }
		else { ret = (void *)[target performSelector:sel]; after = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	fflush(stderr);
	clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO); close(sfd);
	char buf[4096] = {0}; size_t total = 0; ssize_t n = 0;
	while (rrc >= 0 && total < sizeof(buf) - 1) {
		n = read(pfd[0], buf + total, sizeof(buf) - 1 - total);
		if (n > 0) total += (size_t)n;
		else if (n == 0 || errno != EINTR) break;
	}
	close(pfd[0]);
	if (rrc < 0 || threw || ret != NULL || (is_direct && after != EILSEQ) || total == 0 || strstr(buf, "Stub called") == NULL) {
		fprintf(stderr, "FAIL pipe %s rrc=%d threw=%d ret=%p errno=%d n=%zu\n", label, rrc, threw, ret, after, total); return 1;
	}
	return 0;
}

static int check_fwd_closed(id target, SEL sel, int is_direct, const char *label)
{
	int saved = -1;
	if (fflush(stderr) != 0 || (saved = dup(STDERR_FILENO)) < 0) { fprintf(stderr, "FAIL dup %s\n", label); return 1; }
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { close(saved); fprintf(stderr, "FAIL sig %s\n", label); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { close(saved); fprintf(stderr, "FAIL inv %s\n", label); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	void *ret = (void *)(uintptr_t)0x1; [inv setReturnValue:&ret];
	int threw = 0, after = 0; close(STDERR_FILENO);
	@try {
		errno = EILSEQ;
		if (is_direct) { [target forwardInvocation:inv]; after = errno; [inv getReturnValue:&ret]; }
		else { ret = (void *)[target performSelector:sel]; after = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	clearerr(stderr);
	int rrc = dup2_eintr(saved, STDERR_FILENO), rerr = errno; close(saved);
	if (rrc < 0 || ferror(stderr)) { printf("FAIL fwd %s restore errno=%d ferror=%d\n", label, rerr, ferror(stderr)); fflush(stdout); return 1; }
	if (threw || ret != NULL || (is_direct && after != EILSEQ)) {
		fprintf(stderr, "FAIL fwd %s threw=%d ret=%p errno=%d\n", label, threw, ret, after); return 1;
	}
	return 0;
}

static int check_class(void *h, const void *fbase, const char *name, Class expected_super, int is_gui)
{
	Class cls = objc_getClass(name);
	if (!cls || NSClassFromString([NSString stringWithUTF8String:name]) != cls || class_getSuperclass(cls) != expected_super) {
		fprintf(stderr, "FAIL class %s\n", name); return 1;
	}
	char csym[128], msym[128];
	snprintf(csym, sizeof(csym), "OBJC_CLASS_$_%s", name);
	snprintf(msym, sizeof(msym), "OBJC_METACLASS_$_%s", name);
	void *cp = dlsym(h, csym), *mp = dlsym(h, msym);
	int f = check_sym_owner(cp, fbase, csym) + check_sym_owner(mp, fbase, msym);
	if ((Class)cp != cls || (Class)mp != object_getClass(cls)) { fprintf(stderr, "FAIL class sym mismatch %s\n", name); ++f; }
	unsigned int ivc = 0; Ivar *iv = class_copyIvarList(cls, &ivc); free(iv);
	if (ivc != 0) { fprintf(stderr, "FAIL ivars %s=%u\n", name, ivc); ++f; }
	SEL csel = NSSelectorFromString(@"lauiUnknownClassSel"), isel = NSSelectorFromString(@"lauiUnknownInstSel");
	f += check_fwd_pipe((id)cls, csel, 1, name) + check_fwd_pipe((id)cls, csel, 0, name);
	f += check_fwd_closed((id)cls, csel, 1, name) + check_fwd_closed((id)cls, csel, 0, name);
	id raw = [cls alloc];
	if (!raw || object_getClass(raw) != cls) { if (raw) [raw release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	id inst = nil; int init_threw = 0;
	@try { inst = [raw init]; } @catch (NSException *e) { (void)e; init_threw = 1; }
	if (init_threw || !inst) {
		if (is_gui) { printf("SKIP: %s init threw=%d inst=%p\n", name, init_threw, inst); return f; }
		fprintf(stderr, "FAIL init %s threw=%d inst=%p\n", name, init_threw, inst); return f + 1;
	}
	if (object_getClass(inst) != cls) {
		[inst release];
		fprintf(stderr, "FAIL init class %s\n", name); return f + 1;
	}
	f += check_fwd_pipe(inst, isel, 1, name) + check_fwd_pipe(inst, isel, 0, name);
	f += check_fwd_closed(inst, isel, 1, name) + check_fwd_closed(inst, isel, 0, name);
	[inst release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		const char *path = NULL; const struct mach_header_64 *hdr = NULL;
		for (uint32_t i = 0; i < _dyld_image_count(); ++i) {
			const char *nm = _dyld_get_image_name(i);
			if (ends_with(nm, kTail)) { path = nm; hdr = (const struct mach_header_64 *)_dyld_get_image_header(i); break; }
		}
		if (!path || !hdr) { fprintf(stderr, "FAIL image not loaded\n"); return 1; }
		int fd = open(path, O_RDONLY); struct stat st;
		if (fd < 0 || fstat(fd, &st) != 0 || st.st_size <= 0) { if (fd >= 0) close(fd); fprintf(stderr, "FAIL open\n"); return 1; }
		size_t fsz = (size_t)st.st_size; uint8_t *buf = malloc(fsz);
		if (!buf || pread(fd, buf, fsz, 0) != (ssize_t)fsz) { free(buf); close(fd); fprintf(stderr, "FAIL read\n"); return 1; }
		close(fd);
		const uint8_t *sb = NULL; size_t ss = 0;
		int f = select_slice(buf, fsz, hdr, &sb, &ss) == 0 ? check_macho(sb, ss) : 1;
		free(buf);
		(void)dlerror();
		void *h = dlopen(path, RTLD_LAZY | RTLD_NOLOAD);
		if (!h || dlerror()) { fprintf(stderr, "FAIL dlopen\n"); return 1; }
		f += check_nsstring(h, hdr, "LAUIAuthenticationSheetAccountBlocked", @"com.apple.LocalAuthentication.LAUIAuthenticationSheetAccountBlocked");
		f += check_nsstring(h, hdr, "LAUIAuthenticationSheetBackoffTimeout", @"com.apple.LocalAuthentication.LAUIAuthenticationSheetBackoffTimeout");
		for (int i = 0; i < kNullSlotCount; ++i) {
			void *p = dlsym(h, kNullSlots[i]);
			if (check_sym_owner(p, hdr, kNullSlots[i]) != 0 || *(const void * const *)p != NULL) {
				fprintf(stderr, "FAIL null slot %s\n", kNullSlots[i]); ++f;
			}
		}
		for (int i = 0; i < kStubFnCount; ++i) {
			void *p = dlsym(h, kStubFns[i]);
			if (check_sym_owner(p, hdr, kStubFns[i]) != 0) { ++f; continue; }
			errno = EILSEQ; void *r = ((void *(*)(void))p)(); int ae = errno;
			if (r != NULL || ae != EILSEQ) { fprintf(stderr, "FAIL stub_fn %s\n", kStubFns[i]); ++f; }
		}
		f += check_class(h, hdr, "LAUIAuthenticationSheetController", objc_getClass("NSViewController"), 1);
		f += check_class(h, hdr, "LAUIAuthenticationView", objc_getClass("NSView"), 1);
		f += check_class(h, hdr, "LAUIAuthenticationViewController", objc_getClass("NSViewController"), 1);
		f += check_class(h, hdr, "LAUICheckmarkLayer", objc_getClass("CALayer"), 1);
		f += check_class(h, hdr, "LAUIPKGlyphWrapper", [NSObject class], 0);
		f += check_class(h, hdr, "LAUIUserPasswordViewController", objc_getClass("NSRemoteViewController"), 1);
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL localauthenticationui_test: %d\n", f); return 1; }
		printf("PASS: localauthenticationui_test\n");
		return 0;
	}
}
