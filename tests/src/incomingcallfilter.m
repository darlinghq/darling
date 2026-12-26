// CFLAGS: -Isrc/private-frameworks/IncomingCallFilter/include -fno-objc-arc -framework Foundation -F/System/Library/PrivateFrameworks -framework IncomingCallFilter -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for IncomingCallFilter.framework
   (MRC, link/load and forwarding behavior, not call filtering semantics). */

#if !defined(__LP64__)
#error "incomingcallfilter.m requires LP64 (64-bit architecture)"
#endif

#import <Foundation/Foundation.h>
#import <IncomingCallFilter/IncomingCallFilter.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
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
#error "incomingcallfilter.m must be compiled with MRC (-fno-objc-arc)"
#endif

#define ICF_IMAGE_TAIL "/IncomingCallFilter.framework/Versions/A/IncomingCallFilter"
#define ICF_COMPAT_VER 0x00010000U /* 1.0.0 */
#define ICF_CURR_VER   0x03200000U /* 800.0.0 */
#define ICF_EXP_COUNT  13U

#if defined(__x86_64__)
#define ICF_TARGET_CPUTYPE CPU_TYPE_X86_64
#elif defined(__arm64__)
#define ICF_TARGET_CPUTYPE CPU_TYPE_ARM64
#else
#error "incomingcallfilter.m supports x86_64 and arm64 only"
#endif

typedef void *(*icf_stub_fn_t)(void);

static const char *const kExpectedExports[ICF_EXP_COUNT] = {
	"_ICFCallProviderShouldAllowIncomingCall", "_ICFCallProviderShouldAllowIncomingCallWithQueue",
	"_ICFRegisterCallFilterBlockWithIdentifier", "_ICFRegisterCallFilterResultBlockWithIdentifier",
	"_ICFServiceIdentifierFaceTime", "_ICFServiceIdentifierFaceTimeAudio",
	"_ICFServiceIdentifierTelephony", "_ICFServiceIdentifierTelephonyRelay", "_ICFUnknownID",
	"_ICFUnregisterCallFilterBlockWithIdentifier", "_ICFUnregisterCallFilterResultBlockWithIdentifier",
	"_OBJC_CLASS_$_ICFCallServer", "_OBJC_METACLASS_$_ICFCallServer",
};

static const char *const kStubSyms[] = {
	"ICFCallProviderShouldAllowIncomingCall", "ICFCallProviderShouldAllowIncomingCallWithQueue",
	"ICFRegisterCallFilterBlockWithIdentifier", "ICFRegisterCallFilterResultBlockWithIdentifier",
	"ICFUnregisterCallFilterBlockWithIdentifier", "ICFUnregisterCallFilterResultBlockWithIdentifier",
};

static int ends_with(const char *s, const char *suf)
{
	if (!s || !suf) return 0;
	size_t sl = strlen(s), xl = strlen(suf);
	return sl >= xl && strcmp(s + (sl - xl), suf) == 0;
}

static uint32_t read_be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static int dup2_eintr(int a, int b)
{
	int rc;
	do { rc = dup2(a, b); } while (rc < 0 && errno == EINTR);
	return rc;
}

static int cap_begin(int fd, FILE *st, int *saved, int pfd[2])
{
	*saved = -1; pfd[0] = pfd[1] = -1;
	if (fflush(st) != 0 || (*saved = dup(fd)) < 0 || pipe(pfd) != 0) {
		if (*saved >= 0) { close(*saved); *saved = -1; }
		return -1;
	}
	if (dup2_eintr(pfd[1], fd) < 0) {
		close(pfd[0]); close(pfd[1]); close(*saved);
		pfd[0] = pfd[1] = *saved = -1; return -1;
	}
	close(pfd[1]); pfd[1] = -1; return 0;
}

static int cap_end(int fd, FILE *st, int *saved, int pfd[2], size_t *out_len)
{
	size_t used = 0;
	int rc = fflush(st) != 0 ? -1 : 0;
	if (*saved >= 0) { if (dup2_eintr(*saved, fd) < 0) rc = -1; close(*saved); *saved = -1; }
	if (pfd[1] >= 0) { close(pfd[1]); pfd[1] = -1; }
	if (pfd[0] >= 0) {
		char tmp[256];
		for (;;) {
			ssize_t n = read(pfd[0], tmp, sizeof(tmp));
			if (n < 0 && errno == EINTR) continue;
			if (n < 0) { rc = -1; break; }
			if (n == 0) break;
			used += (size_t)n;
		}
		close(pfd[0]); pfd[0] = -1;
	}
	if (out_len) *out_len = used;
	return rc;
}

static int read_file_all(const char *path, uint8_t **out_buf, size_t *out_len)
{
	struct stat st;
	int fd = open(path, O_RDONLY);
	*out_buf = NULL; *out_len = 0;
	if (fd < 0) return -1;
	if (fstat(fd, &st) != 0 || st.st_size < (off_t)sizeof(uint32_t)) { close(fd); return -1; }
	size_t len = (size_t)st.st_size, off = 0;
	uint8_t *buf = (uint8_t *)malloc(len);
	if (!buf) { close(fd); return -1; }
	while (off < len) {
		ssize_t n = read(fd, buf + off, len - off);
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) { free(buf); close(fd); return -1; }
		off += (size_t)n;
	}
	close(fd); *out_buf = buf; *out_len = len; return 0;
}

static int select_slice(const uint8_t *buf, size_t file_len, const uint8_t **out_base, size_t *out_len)
{
	if (!buf || file_len < sizeof(uint32_t)) return -1;
	uint32_t magic_le = 0;
	memcpy(&magic_le, buf, sizeof(magic_le));
	if (magic_le == MH_MAGIC_64) {
		if (file_len < sizeof(struct mach_header_64)) return -1;
		*out_base = buf; *out_len = file_len; return 0;
	}
	if (read_be32(buf) != FAT_MAGIC || file_len < sizeof(struct fat_header)) return -1;
	uint32_t nfat = read_be32(buf + 4);
	if (nfat > (file_len - sizeof(struct fat_header)) / sizeof(struct fat_arch)) return -1;
	for (uint32_t i = 0; i < nfat; ++i) {
		const uint8_t *e = buf + sizeof(struct fat_header) + (size_t)i * sizeof(struct fat_arch);
		uint32_t cputype = read_be32(e), off = read_be32(e + 8), sz = read_be32(e + 12);
		if (cputype != (uint32_t)ICF_TARGET_CPUTYPE) continue;
		if ((size_t)off > file_len || (size_t)sz > file_len - (size_t)off || (size_t)sz < sizeof(struct mach_header_64)) return -1;
		*out_base = buf + off; *out_len = (size_t)sz; return 0;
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

static int cmp_cstr_ptr(const void *a, const void *b)
{
	return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static int check_macho_file(const char *path)
{
	uint8_t *buf = NULL;
	const uint8_t *base = NULL;
	size_t file_len = 0, slice_len = 0;
	if (read_file_all(path, &buf, &file_len) != 0 ||
	    select_slice(buf, file_len, &base, &slice_len) != 0) {
		fprintf(stderr, "FAIL macho: read/select_slice %s\n", path);
		free(buf);
		return 1;
	}
	int f = 0;
	const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
	if (mh->magic != MH_MAGIC_64 || mh->sizeofcmds < sizeof(struct load_command) ||
	    mh->sizeofcmds > slice_len - sizeof(struct mach_header_64)) {
		fprintf(stderr, "FAIL macho: invalid header %s\n", path);
		free(buf);
		return 1;
	}
	const uint8_t *cmds = base + sizeof(struct mach_header_64);
	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, dysym_n = 0, symtab_n = 0, csig_n = 0;
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, nextdef = 0;
	uint32_t symoff = 0, nsyms = 0, stroff = 0, strsize = 0;

	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (mh->sizeofcmds - off < sizeof(struct load_command)) { fprintf(stderr, "FAIL macho: cmd[%u] truncated\n", i); ++f; break; }
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) { fprintf(stderr, "FAIL macho: cmd[%u] bad size\n", i); ++f; break; }
		if (lc->cmd == LC_ID_DYLIB) {
			const char *name = NULL;
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			++id_n;
			if (dylib_name(lc, &name) != 0 || !ends_with(name, "/IncomingCallFilter") ||
			    dc->dylib.compatibility_version != ICF_COMPAT_VER ||
			    dc->dylib.current_version != ICF_CURR_VER) {
				fprintf(stderr, "FAIL macho: bad LC_ID_DYLIB %s\n", name ? name : "INVALID"); ++f;
			}
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB ||
			   lc->cmd == LC_REEXPORT_DYLIB || lc->cmd == LC_LOAD_UPWARD_DYLIB ||
			   lc->cmd == LC_LAZY_LOAD_DYLIB) {
			const char *name = NULL;
			if (dylib_name(lc, &name) != 0) { fprintf(stderr, "FAIL macho: cmd[%u] bad dylib_name\n", i); ++f; }
			else {
				if (strstr(name, "CommunicationsFilter") || strstr(name, "CoreFoundation") ||
				    strstr(name, "IMFoundation")) { fprintf(stderr, "FAIL macho: forbidden dep %s\n", name); ++f; }
				if (lc->cmd != LC_LOAD_DYLIB) ++extra_n;
				else if (++load_n, ends_with(name, "/libSystem.B.dylib") || !strcmp(name, "libSystem.B.dylib")) ++has_sys;
				else if (ends_with(name, "/libobjc.A.dylib") || !strcmp(name, "libobjc.A.dylib")) ++has_objc;
				else if (strstr(name, "/Foundation.framework/") && ends_with(name, "/Foundation")) ++has_fnd;
				else { fprintf(stderr, "FAIL macho: unexpected dep %s\n", name); ++f; }
			}
		} else if (lc->cmd == LC_SYMTAB && lc->cmdsize >= sizeof(struct symtab_command)) {
			const struct symtab_command *st = (const struct symtab_command *)lc;
			++symtab_n; symoff = st->symoff; nsyms = st->nsyms; stroff = st->stroff; strsize = st->strsize;
		} else if (lc->cmd == LC_DYSYMTAB && lc->cmdsize >= sizeof(struct dysymtab_command)) {
			++dysym_n; nextdef = ((const struct dysymtab_command *)lc)->nextdefsym;
		} else if (lc->cmd == LC_CODE_SIGNATURE && lc->cmdsize >= sizeof(struct linkedit_data_command) &&
			   ((const struct linkedit_data_command *)lc)->datasize > 0) ++csig_n;
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 3 ||
	    has_sys != 1 || has_objc != 1 || has_fnd != 1 ||
	    symtab_n != 1 || dysym_n != 1 || nextdef != ICF_EXP_COUNT || csig_n < 1) {
		fprintf(stderr, "FAIL macho: counts off=%u/%u id=%u load=%u(%u,%u,%u) extra=%u sym=%u dysym=%u(%u) csig=%u\n",
			off, mh->sizeofcmds, id_n, load_n, has_sys, has_objc, has_fnd, extra_n, symtab_n, dysym_n, nextdef, csig_n);
		++f;
	}
	if (symtab_n == 1) {
		if ((size_t)symoff > slice_len || (size_t)nsyms > (slice_len - (size_t)symoff) / sizeof(struct nlist_64) ||
		    (size_t)stroff > slice_len || (size_t)strsize > slice_len - (size_t)stroff) { fprintf(stderr, "FAIL macho: symtab OOB\n"); free(buf); return f + 1; }
		const struct nlist_64 *syms = (const struct nlist_64 *)(base + symoff);
		const char *strtab = (const char *)(base + stroff);
		const char **found = nsyms ? (const char **)malloc((size_t)nsyms * sizeof(const char *)) : NULL;
		if (nsyms && !found) { fprintf(stderr, "FAIL macho: symtab malloc\n"); free(buf); return f + 1; }
		size_t found_n = 0;
		for (uint32_t i = 0; i < nsyms; ++i) {
			if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
			uint32_t strx = syms[i].n_un.n_strx;
			if (strx >= strsize || !memchr(strtab + strx, '\0', (size_t)(strsize - strx))) { fprintf(stderr, "FAIL macho: sym[%u] bad strx\n", i); ++f; continue; }
			if (strstr(strtab + strx, "_OBJC_IVAR_")) { fprintf(stderr, "FAIL macho: ivar %s\n", strtab + strx); ++f; }
			found[found_n++] = strtab + strx;
		}
		if (found_n > 1) qsort(found, found_n, sizeof(const char *), cmp_cstr_ptr);
		if (found_n != ICF_EXP_COUNT) { fprintf(stderr, "FAIL macho: export count %zu\n", found_n); ++f; }
		else for (size_t i = 0; i < ICF_EXP_COUNT; ++i)
			if (strcmp(found[i], kExpectedExports[i]) != 0) { fprintf(stderr, "FAIL macho: %s != %s\n", found[i], kExpectedExports[i]); ++f; }
		free(found);
	}
	free(buf); return f;
}

static int check_sym(const void *addr, const void *base, const char *sym)
{
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!addr || !dladdr(addr, &di) || di.dli_fbase != base || !di.dli_sname || strcmp(di.dli_sname, sym)) {
		fprintf(stderr, "FAIL dladdr %s (got %s)\n", sym, di.dli_sname ? di.dli_sname : "NULL");
		return 1;
	}
	return 0;
}

static int check_forwarding(Class cls, id inst)
{
	int f = 0, err_cls = 0, err_inst = 0, threw = 0, restore_rc = 0, saved_fd = -1;
	void *cret = (void *)0x1, *iret = (void *)0x1;
	NSMethodSignature *sig = [NSMethodSignature signatureWithObjCTypes:"@@:"];
	NSInvocation *cinv = sig ? [NSInvocation invocationWithMethodSignature:sig] : nil;
	NSInvocation *iinv = sig ? [NSInvocation invocationWithMethodSignature:sig] : nil;
	if (!cinv || !iinv || fflush(stderr) != 0 || (saved_fd = dup(STDERR_FILENO)) < 0) { fprintf(stderr, "FAIL forward: setup\n"); return 1; }
	[cinv setTarget:cls]; [cinv setSelector:NSSelectorFromString(@"icfDirectUnknownClass")];
	[iinv setTarget:inst]; [iinv setSelector:NSSelectorFromString(@"icfDirectUnknownInst")];
	close(STDERR_FILENO);
	@try {
		errno = EINVAL; [cls forwardInvocation:cinv]; err_cls = errno;
		errno = EIO; [inst forwardInvocation:iinv]; err_inst = errno;
	} @catch (NSException *e) { threw = 1; (void)e; }
	@finally {
		clearerr(stderr);
		if (dup2_eintr(saved_fd, STDERR_FILENO) < 0) restore_rc = -1;
		close(saved_fd);
	}
	if (restore_rc != 0 || threw) { fprintf(stderr, "FAIL forward: restore=%d threw=%d\n", restore_rc, threw); return 1; }
	[cinv getReturnValue:&cret]; [iinv getReturnValue:&iret];
	if (err_cls != EINVAL || err_inst != EIO || cret || iret) {
		fprintf(stderr, "FAIL forward: errno(%d,%d) ret(%p,%p)\n", err_cls, err_inst, cret, iret); ++f;
	}
	int sfd = -1, pfd[2] = { -1, -1 }, pthrew = 0, cap_rc = 0;
	id pcr = (id)0x1, pir = (id)0x1;
	if (cap_begin(STDERR_FILENO, stderr, &sfd, pfd) != 0) { fprintf(stderr, "FAIL forward: cap_begin\n"); return f + 1; }
	@try {
		pcr = [cls performSelector:NSSelectorFromString(@"icfProbeUnknownClass")];
		pir = [inst performSelector:NSSelectorFromString(@"icfProbeUnknownInst")];
	} @catch (NSException *e) { pthrew = 1; (void)e; }
	@finally { cap_rc = cap_end(STDERR_FILENO, stderr, &sfd, pfd, NULL); }
	if (cap_rc != 0 || pthrew || pcr || pir) {
		fprintf(stderr, "FAIL forward: performSelector cap=%d threw=%d\n", cap_rc, pthrew); ++f;
	}
	return f;
}

static int check_stub_syms(void *h, const void *base)
{
	int f = 0;
	for (size_t i = 0; i < sizeof(kStubSyms) / sizeof(kStubSyms[0]); ++i) {
		void *p = dlsym(h, kStubSyms[i]);
		if (!p) { fprintf(stderr, "FAIL stub %s: dlsym NULL\n", kStubSyms[i]); ++f; continue; }
		f += check_sym(p, base, kStubSyms[i]);
		int os = -1, es = -1, op[2] = { -1, -1 }, ep[2] = { -1, -1 }, after = 0, threw = 0, cap_rc = 0;
		size_t on = 0, en = 0;
		void *ret = (void *)0x1;
		if (cap_begin(STDOUT_FILENO, stdout, &os, op) != 0) { fprintf(stderr, "FAIL stub %s: cap stdout\n", kStubSyms[i]); ++f; continue; }
		if (cap_begin(STDERR_FILENO, stderr, &es, ep) != 0) { cap_end(STDOUT_FILENO, stdout, &os, op, NULL); fprintf(stderr, "FAIL stub %s: cap stderr\n", kStubSyms[i]); ++f; continue; }
		@try { errno = EDOM; ret = ((icf_stub_fn_t)p)(); after = errno; }
		@catch (NSException *e) { threw = 1; (void)e; }
		@finally { cap_rc |= cap_end(STDERR_FILENO, stderr, &es, ep, &en); cap_rc |= cap_end(STDOUT_FILENO, stdout, &os, op, &on); }
		if (cap_rc != 0 || threw || ret || after != EDOM || on || en) {
			fprintf(stderr, "FAIL stub %s: cap=%d threw=%d ret=%p errno=%d out=%zu err=%zu\n",
				kStubSyms[i], cap_rc, threw, ret, after, on, en); ++f;
		}
	}
	return f;
}

int main(void)
{
	@autoreleasepool {
		const char *path = NULL;
		const void *base = NULL;
		for (uint32_t i = 0, n = _dyld_image_count(); i < n; ++i) {
			const char *name = _dyld_get_image_name(i);
			if (name && ends_with(name, ICF_IMAGE_TAIL)) { path = name; base = _dyld_get_image_header(i); break; }
		}
		if (!path || !base) { fprintf(stderr, "FAIL dyld: image not loaded\n"); return 1; }
		int f = check_macho_file(path);
		(void)dlerror();
		void *h = dlopen(path, RTLD_LAZY | RTLD_NOLOAD);
		if (!h || dlerror()) { fprintf(stderr, "FAIL dlopen %s\n", path); return 1; }
		const struct { const char *sym; NSString *const *addr; NSString *exp; } kStrings[] = {
			{ "ICFServiceIdentifierFaceTime", &ICFServiceIdentifierFaceTime, @"kICFServiceIdentifierFaceTime" },
			{ "ICFServiceIdentifierFaceTimeAudio", &ICFServiceIdentifierFaceTimeAudio, @"kICFServiceIdentifierFaceTimeAudio" },
			{ "ICFServiceIdentifierTelephony", &ICFServiceIdentifierTelephony, @"kICFServiceIdentifierTelephony" },
			{ "ICFServiceIdentifierTelephonyRelay", &ICFServiceIdentifierTelephonyRelay, @"kICFServiceIdentifierTelephonyRelay" },
			{ "ICFUnknownID", &ICFUnknownID, @"kICFUnknownID" },
		};
		for (size_t i = 0; i < sizeof(kStrings) / sizeof(kStrings[0]); ++i) {
			NSString *const *p = (NSString *const *)dlsym(h, kStrings[i].sym);
			if (!p || p != kStrings[i].addr || !*p || *p != *kStrings[i].addr ||
			    ![*p isKindOfClass:[NSString class]] || ![*p isEqualToString:kStrings[i].exp]) {
				fprintf(stderr, "FAIL string %s\n", kStrings[i].sym); ++f;
			} else f += check_sym(p, base, kStrings[i].sym);
		}
		Class cls = objc_getClass("ICFCallServer");
		void *cp = dlsym(h, "OBJC_CLASS_$_ICFCallServer"), *mp = dlsym(h, "OBJC_METACLASS_$_ICFCallServer");
		Class meta = cls ? object_getClass(cls) : Nil;
		if (!cls || NSClassFromString(@"ICFCallServer") != cls || (Class)cp != cls ||
		    !meta || !class_isMetaClass(meta) || (Class)mp != meta || class_getSuperclass(cls) != [NSObject class]) {
			fprintf(stderr, "FAIL class ICFCallServer\n"); ++f;
		} else {
			f += check_sym(cp, base, "OBJC_CLASS_$_ICFCallServer") + check_sym(mp, base, "OBJC_METACLASS_$_ICFCallServer");
			unsigned int ivc = 0; Ivar *ivars = class_copyIvarList(cls, &ivc);
			if (ivars) free(ivars);
			if (ivc != 0) { fprintf(stderr, "FAIL ivar_count=%u\n", ivc); ++f; }
			id inst = [[cls alloc] init];
			if (!inst) { fprintf(stderr, "FAIL alloc/init\n"); ++f; }
			else { f += check_forwarding(cls, inst); [inst release]; }
		}
		f += check_stub_syms(h, base); dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL: incomingcallfilter_test (%d)\n", f); return 1; }
		printf("PASS: incomingcallfilter_test\n"); return 0;
	}
}
