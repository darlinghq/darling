// CFLAGS: -Isrc/private-frameworks/SidecarUI/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -framework AppKit -F/System/Library/PrivateFrameworks -framework SidecarUI -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for SidecarUI.framework (MRC, link/load and forwarding). */

#if !defined(__LP64__)
#error "sidecarui.m is LP64-only"
#endif

#import <SidecarUI/SidecarUI.h>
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
#error "sidecarui.m must be compiled with MRC (-fno-objc-arc)"
#endif

typedef void *(*scui_stub_fn_t)(void);

static const char *const kTail = "/SidecarUI.framework/Versions/A/SidecarUI";
static const uint32_t kCompatVer = 0x00010000U; /* 1.0.0 */
static const uint32_t kCurVer = 0x01800100U;    /* 384.1.0 */
static const char *const kExpectedSyms[] = {
	"_OBJC_CLASS_$_SidecarAlertController",
	"_OBJC_CLASS_$_SidecarDisplayMenuController",
	"_OBJC_CLASS_$_SidecarMenuController",
	"_OBJC_CLASS_$_SidecarPopover",
	"_OBJC_METACLASS_$_SidecarAlertController",
	"_OBJC_METACLASS_$_SidecarDisplayMenuController",
	"_OBJC_METACLASS_$_SidecarMenuController",
	"_OBJC_METACLASS_$_SidecarPopover",
	"_SidecarDisplayMenuControllerMenuItemsChangedNotification",
	"_SidecarLocalizedWirelessString",
	"_SidecarRequestFromRepresentedObject",
};
enum { kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])) };

static int ends_with(const char *s, const char *suf)
{
	size_t n = s ? strlen(s) : 0, m = suf ? strlen(suf) : 0;
	return s && suf && n >= m && strcmp(s + (n - m), suf) == 0;
}

static int dup2_eintr(int a, int b)
{
	int rc;
	do { rc = dup2(a, b); } while (rc < 0 && errno == EINTR);
	return rc;
}

static int cmp_strp(const void *a, const void *b)
{
	return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static int select_slice(const uint8_t *buf, size_t size, const struct mach_header_64 *loaded,
                        const uint8_t **out_base, size_t *out_size)
{
	if (size < sizeof(struct mach_header_64)) return -1;
	uint32_t magic;
	memcpy(&magic, buf, sizeof(magic));
	if (magic == MH_MAGIC_64) {
		*out_base = buf;
		*out_size = size;
		return 0;
	}
	if (magic != FAT_CIGAM || size < sizeof(struct fat_header)) return -1;
	const struct fat_header *fh = (const struct fat_header *)buf;
	uint32_t nfat = OSSwapBigToHostInt32(fh->nfat_arch);
	if (nfat > (size - sizeof(struct fat_header)) / sizeof(struct fat_arch)) return -1;
	const struct fat_arch *fa = (const struct fat_arch *)(buf + sizeof(struct fat_header));
	for (uint32_t i = 0; i < nfat; ++i) {
		cpu_type_t ct = (cpu_type_t)OSSwapBigToHostInt32(fa[i].cputype);
		cpu_subtype_t cs = (cpu_subtype_t)OSSwapBigToHostInt32(fa[i].cpusubtype);
		if (ct == loaded->cputype &&
		    (cs & ~CPU_SUBTYPE_MASK) == (loaded->cpusubtype & ~CPU_SUBTYPE_MASK)) {
			uint32_t off = OSSwapBigToHostInt32(fa[i].offset);
			uint32_t sz = OSSwapBigToHostInt32(fa[i].size);
			if (off > size || sz > size - off || sz < sizeof(struct mach_header_64)) return -1;
			*out_base = buf + off;
			*out_size = sz;
			return 0;
		}
	}
	return -1;
}

static int dylib_name(const struct load_command *lc, const char **out)
{
	if (lc->cmdsize < sizeof(struct dylib_command)) return -1;
	uint32_t noff = ((const struct dylib_command *)lc)->dylib.name.offset;
	if (noff < sizeof(struct dylib_command) || noff >= lc->cmdsize) return -1;
	const char *name = (const char *)lc + noff;
	if (!memchr(name, '\0', (size_t)(lc->cmdsize - noff))) return -1;
	*out = name;
	return 0;
}

static int check_slice_macho(const uint8_t *base, size_t size)
{
	int f = 0;
	const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
	if (size < sizeof(*mh) || mh->magic != MH_MAGIC_64 ||
	    mh->sizeofcmds > size - sizeof(*mh)) {
		fprintf(stderr, "FAIL macho: invalid slice header\n");
		return 1;
	}
	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, sym_n = 0, dysym_n = 0, csig_n = 0;
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, has_cf = 0, has_app = 0, nextdef = 0;
	struct symtab_command st = {0};
	const uint8_t *cmds = base + sizeof(*mh);

	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (mh->sizeofcmds - off < sizeof(struct load_command)) {
			fprintf(stderr, "FAIL macho: cmd[%u] truncated header at off=%u\n", i, off);
			return f + 1;
		}
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) {
			fprintf(stderr, "FAIL macho: cmd[%u] invalid cmdsize=%u at off=%u\n", i, lc->cmdsize, off);
			return f + 1;
		}
		if (lc->cmd == LC_ID_DYLIB) {
			++id_n;
			const char *name = NULL;
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dylib_name(lc, &name) != 0 || !ends_with(name, "/SidecarUI") ||
			    dc->dylib.compatibility_version != kCompatVer ||
			    dc->dylib.current_version != kCurVer) {
				fprintf(stderr, "FAIL macho: bad LC_ID_DYLIB\n"); ++f;
			}
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB ||
		           lc->cmd == LC_REEXPORT_DYLIB || lc->cmd == LC_LOAD_UPWARD_DYLIB ||
		           lc->cmd == LC_LAZY_LOAD_DYLIB) {
			const char *name = NULL;
			if (dylib_name(lc, &name) != 0) {
				fprintf(stderr, "FAIL macho: cmd[%u] bad dylib_name\n", i); ++f;
			} else if (lc->cmd != LC_LOAD_DYLIB) {
				fprintf(stderr, "FAIL macho: unexpected non-LOAD dylib cmd=0x%x name=%s\n", lc->cmd, name);
				++extra_n;
			} else {
				++load_n;
				if (ends_with(name, "/libSystem.B.dylib") || strcmp(name, "libSystem.B.dylib") == 0) ++has_sys;
				else if (ends_with(name, "/libobjc.A.dylib") || strcmp(name, "libobjc.A.dylib") == 0) ++has_objc;
				else if (strstr(name, "/Foundation.framework/") && ends_with(name, "/Foundation")) ++has_fnd;
				else if (strstr(name, "/CoreFoundation.framework/") && ends_with(name, "/CoreFoundation")) ++has_cf;
				else if (strstr(name, "/AppKit.framework/") && ends_with(name, "/AppKit")) ++has_app;
				else { fprintf(stderr, "FAIL macho: unexpected dep %s\n", name); ++f; }
			}
		} else if (lc->cmd == LC_SYMTAB && lc->cmdsize >= sizeof(st)) {
			++sym_n; memcpy(&st, lc, sizeof(st));
		} else if (lc->cmd == LC_DYSYMTAB && lc->cmdsize >= sizeof(struct dysymtab_command)) {
			++dysym_n; nextdef = ((const struct dysymtab_command *)lc)->nextdefsym;
		} else if (lc->cmd == LC_CODE_SIGNATURE) {
			++csig_n;
			if (lc->cmdsize < sizeof(struct linkedit_data_command) ||
			    ((const struct linkedit_data_command *)lc)->datasize == 0) {
				fprintf(stderr, "FAIL macho: invalid or empty LC_CODE_SIGNATURE\n"); ++f;
			}
		}
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 5 ||
	    has_sys != 1 || has_objc != 1 || has_fnd != 1 || has_cf != 1 || has_app != 1 ||
	    sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n < 1) {
		fprintf(stderr,
		        "FAIL macho: lc check failed off=%u/%u id=%u extra=%u load=%u "
		        "sys=%u objc=%u fnd=%u cf=%u app=%u sym=%u dysym=%u nextdef=%u csig=%u\n",
		        off, mh->sizeofcmds, id_n, extra_n, load_n,
		        has_sys, has_objc, has_fnd, has_cf, has_app,
		        sym_n, dysym_n, nextdef, csig_n);
		return f + 1;
	}
	if (st.symoff > size || st.nsyms > (size - st.symoff) / sizeof(struct nlist_64) ||
	    st.stroff > size || st.strsize > size - st.stroff) {
		fprintf(stderr, "FAIL macho: symtab out of bounds\n");
		return f + 1;
	}
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st.symoff);
	const char *strtab = (const char *)(base + st.stroff);
	const char *found[kExpectedCount + 1];
	int count = 0;
	for (uint32_t i = 0; i < st.nsyms; ++i) {
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		uint32_t sx = syms[i].n_un.n_strx;
		if (sx >= st.strsize || !memchr(strtab + sx, '\0', st.strsize - sx)) {
			fprintf(stderr, "FAIL symtab: bad strx\n"); return f + 1;
		}
		const char *nm = strtab + sx;
		if (strstr(nm, "_OBJC_IVAR_")) { fprintf(stderr, "FAIL ivar leak %s\n", nm); ++f; }
		if (count < kExpectedCount + 1) found[count] = nm;
		++count;
	}
	if (count != kExpectedCount) {
		fprintf(stderr, "FAIL symtab: export count=%d expected=%d\n", count, kExpectedCount);
		return f + 1;
	}
	qsort(found, (size_t)count, sizeof(found[0]), cmp_strp);
	for (int i = 0; i < kExpectedCount; ++i) {
		if (strcmp(found[i], kExpectedSyms[i]) != 0) {
			fprintf(stderr, "FAIL symtab: [%d] got %s exp %s\n", i, found[i], kExpectedSyms[i]); ++f;
		}
	}
	return f;
}

static int check_sym(const void *addr, const void *fbase, const char *sym)
{
	Dl_info di;
	memset(&di, 0, sizeof(di));
	if (!addr || dladdr(addr, &di) == 0 || di.dli_fbase != fbase ||
	    !di.dli_sname || strcmp(di.dli_sname, sym) != 0) {
		fprintf(stderr, "FAIL dladdr %s\n", sym);
		return 1;
	}
	return 0;
}

static int check_stub_fn(void *h, const void *fbase, const char *sym)
{
	scui_stub_fn_t fn = (scui_stub_fn_t)dlsym(h, sym);
	if (!fn) { fprintf(stderr, "FAIL stub %s: dlsym NULL\n", sym); return 1; }
	if (check_sym((const void *)fn, fbase, sym) != 0) return 1;
	if (fflush(stderr) != 0) { fprintf(stderr, "FAIL stub %s: fflush stderr\n", sym); return 1; }
	int sfd = dup(STDERR_FILENO), pfd[2] = {-1, -1};
	if (sfd < 0 || pipe(pfd) != 0 || dup2_eintr(pfd[1], STDERR_FILENO) < 0) {
		if (sfd >= 0) close(sfd);
		if (pfd[0] >= 0) close(pfd[0]);
		if (pfd[1] >= 0) close(pfd[1]);
		fprintf(stderr, "FAIL stub %s: stderr pipe setup\n", sym);
		return 1;
	}
	close(pfd[1]);
	errno = EACCES;
	void *ret = fn();
	int after = errno;
	fflush(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO);
	close(sfd);
	ssize_t n = 0;
	if (rrc >= 0) {
		char buf[64] = {0};
		n = read(pfd[0], buf, sizeof(buf) - 1);
	}
	close(pfd[0]);
	if (rrc < 0 || ret != NULL || after != EACCES || n != 0) {
		fprintf(stderr, "FAIL stub %s rrc=%d ret=%p errno=%d n=%zd\n", sym, rrc, ret, after, n);
		return 1;
	}
	return 0;
}

static int check_forward_closed(id target, SEL sel, int is_direct, const char *label)
{
	int saved = -1;
	if (fflush(stderr) != 0 || (saved = dup(STDERR_FILENO)) < 0) {
		fprintf(stderr, "FAIL fwd %s: stderr dup\n", label);
		return 1;
	}
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	NSInvocation *inv = sig ? [NSInvocation invocationWithMethodSignature:sig] : nil;
	if (!inv) { close(saved); fprintf(stderr, "FAIL sig %s\n", label); return 1; }
	[inv setSelector:sel];
	[inv setTarget:target];
	void *ret = (void *)(uintptr_t)0x1;
	[inv setReturnValue:&ret];
	int threw = 0, after = 0;
	close(STDERR_FILENO);
	@try {
		errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after = errno; [inv getReturnValue:&ret]; }
		else { ret = (void *)[target performSelector:sel]; after = errno; }
	} @catch (NSException *e) {
		threw = 1; (void)e;
	}
	clearerr(stderr);
	int rrc = dup2_eintr(saved, STDERR_FILENO);
	close(saved);
	/* Runtime forwarding may change errno outside forwardInvocation:; check errno directly only. */
	if (rrc < 0 || threw || ret != NULL || (is_direct && after != EACCES)) {
		fprintf(stderr, "FAIL fwd %s threw=%d ret=%p errno=%d\n", label, threw, ret, after);
		return 1;
	}
	return 0;
}

static int check_class(Class cls, Class exp_super, const char *name)
{
	int f = 0;
	if (!cls || class_getSuperclass(cls) != exp_super) {
		fprintf(stderr, "FAIL class %s super\n", name);
		return 1;
	}
	unsigned int ivc = 0;
	Ivar *ivars = class_copyIvarList(cls, &ivc);
	if (ivars) free(ivars);
	if (ivc != 0) { fprintf(stderr, "FAIL class %s ivars=%u\n", name, ivc); ++f; }

	SEL csel = NSSelectorFromString(@"sidecarUIProbeUnknownClass");
	char lbl[96];
	snprintf(lbl, sizeof(lbl), "%s class-direct", name);
	f += check_forward_closed((id)cls, csel, 1, lbl);
	snprintf(lbl, sizeof(lbl), "%s class-dispatch", name);
	f += check_forward_closed((id)cls, csel, 0, lbl);

	id inst = nil;
	@try { inst = [[cls alloc] init]; } @catch (NSException *e) { (void)e; inst = nil; }
	if (!inst) { fprintf(stderr, "FAIL class %s alloc/init nil\n", name); return f + 1; }
	SEL isel = NSSelectorFromString(@"sidecarUIProbeUnknownInst");
	snprintf(lbl, sizeof(lbl), "%s inst-direct", name);
	f += check_forward_closed(inst, isel, 1, lbl);
	snprintf(lbl, sizeof(lbl), "%s inst-dispatch", name);
	f += check_forward_closed(inst, isel, 0, lbl);
	[inst release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		const char *fw_path = NULL;
		const struct mach_header_64 *loaded = NULL;
		for (uint32_t i = 0; i < _dyld_image_count(); ++i) {
			const char *nm = _dyld_get_image_name(i);
			if (ends_with(nm, kTail)) {
				fw_path = nm;
				loaded = (const struct mach_header_64 *)_dyld_get_image_header(i);
				break;
			}
		}
		if (!fw_path || !loaded) { fprintf(stderr, "FAIL image not loaded\n"); return 1; }

		int fd = open(fw_path, O_RDONLY);
		struct stat st;
		if (fd < 0 || fstat(fd, &st) != 0 || st.st_size <= 0) {
			if (fd >= 0) close(fd);
			fprintf(stderr, "FAIL open %s\n", fw_path); return 1;
		}
		size_t fsz = (size_t)st.st_size;
		uint8_t *buf = malloc(fsz);
		if (!buf || pread(fd, buf, fsz, 0) != (ssize_t)fsz) {
			free(buf); close(fd);
			fprintf(stderr, "FAIL read %s\n", fw_path); return 1;
		}
		close(fd);

		const uint8_t *sbase = NULL;
		size_t ssize = 0;
		int f = 0;
		if (select_slice(buf, fsz, loaded, &sbase, &ssize) != 0) {
			fprintf(stderr, "FAIL select_slice\n"); free(buf); return 1;
		}
		f += check_slice_macho(sbase, ssize);
		free(buf);

		(void)dlerror();
		void *h = dlopen(fw_path, RTLD_LAZY | RTLD_NOLOAD);
		const char *dlerr = dlerror();
		if (!h || dlerr) { fprintf(stderr, "FAIL dlopen: %s\n", dlerr ? dlerr : "NULL"); return 1; }

		const void *fbase = (const void *)loaded;
		NSString *const *np = (NSString *const *)dlsym(h, "SidecarDisplayMenuControllerMenuItemsChangedNotification");
		if (!np || np != &SidecarDisplayMenuControllerMenuItemsChangedNotification || !*np ||
		    ![*np isEqualToString:@"SidecarDisplayMenuControllerMenuItemsChangedNotification"]) {
			fprintf(stderr, "FAIL notification constant\n"); ++f;
		} else {
			f += check_sym(np, fbase, "SidecarDisplayMenuControllerMenuItemsChangedNotification");
		}

		f += check_stub_fn(h, fbase, "SidecarLocalizedWirelessString");
		f += check_stub_fn(h, fbase, "SidecarRequestFromRepresentedObject");

		f += check_class([SidecarAlertController class], [NSWindowController class], "SidecarAlertController");
		f += check_class([SidecarDisplayMenuController class], [NSObject class], "SidecarDisplayMenuController");
		f += check_class([SidecarMenuController class], [NSObject class], "SidecarMenuController");
		f += check_class([SidecarPopover class], [NSPopover class], "SidecarPopover");

		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL sidecarui_test: %d failure(s)\n", f); return 1; }
		printf("PASS: sidecarui_test\n");
		return 0;
	}
}
