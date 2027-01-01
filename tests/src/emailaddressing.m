// CFLAGS: -Isrc/private-frameworks/EmailAddressing/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework EmailAddressing -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for EmailAddressing.framework (MRC). */

#if !defined(__LP64__)
#error "emailaddressing.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <EmailAddressing/EmailAddressing.h>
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
#error "emailaddressing.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/EmailAddressing.framework/Versions/A/EmailAddressing";
static const uint32_t kCompatVer = 0x00010000U; /* 1.0.0 */
static const uint32_t kCurVer = 0x00010000U;    /* 1.0.0 */
static const char *const kExpectedSyms[] = {
	"_EAAddressComment",
	"_OBJC_CLASS_$_EAEmailAddressGenerator",
	"_OBJC_CLASS_$_EAEmailAddressLists",
	"_OBJC_CLASS_$_EAEmailAddressParser",
	"_OBJC_CLASS_$_EAEmailAddressSet",
	"_OBJC_CLASS_$__EAEmailAddress",
	"_OBJC_CLASS_$__EAEmailAddressSetEnumerator",
	"_OBJC_METACLASS_$_EAEmailAddressGenerator",
	"_OBJC_METACLASS_$_EAEmailAddressLists",
	"_OBJC_METACLASS_$_EAEmailAddressParser",
	"_OBJC_METACLASS_$_EAEmailAddressSet",
	"_OBJC_METACLASS_$__EAEmailAddress",
	"_OBJC_METACLASS_$__EAEmailAddressSetEnumerator",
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
	for (uint32_t i = 0; i < nfat; ++i) {
		cpu_type_t ct = (cpu_type_t)OSSwapBigToHostInt32(fa[i].cputype);
		cpu_subtype_t cs = (cpu_subtype_t)OSSwapBigToHostInt32(fa[i].cpusubtype);
		if (ct == loaded->cputype && (cs & ~CPU_SUBTYPE_MASK) == (loaded->cpusubtype & ~CPU_SUBTYPE_MASK)) {
			uint32_t off = OSSwapBigToHostInt32(fa[i].offset), ssz = OSSwapBigToHostInt32(fa[i].size);
			if (off > sz || ssz > sz - off || ssz < sizeof(struct mach_header_64)) return -1;
			*out_base = buf + off; *out_sz = ssz; return 0;
		}
	}
	return -1;
}

static int check_macho(const uint8_t *base, size_t sz)
{
	const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
	if (sz < sizeof(*mh) || mh->magic != MH_MAGIC_64 || mh->sizeofcmds > sz - sizeof(*mh)) {
		fprintf(stderr, "FAIL macho: invalid header\n"); return 1;
	}
	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, sym_n = 0, dysym_n = 0, csig_n = 0;
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, nextdef = 0;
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
				if (ends_with(nm, "/libSystem.B.dylib") || strcmp(nm, "libSystem.B.dylib") == 0) ++has_sys;
				else if (ends_with(nm, "/libobjc.A.dylib") || strcmp(nm, "libobjc.A.dylib") == 0) ++has_objc;
				else if (strstr(nm, "/Foundation.framework/") && ends_with(nm, "/Foundation")) ++has_fnd;
				else { fprintf(stderr, "FAIL macho: unexpected dep %s\n", nm); ++f; }
			}
		} else if (lc->cmd == LC_SYMTAB && lc->cmdsize >= sizeof(st)) { ++sym_n; memcpy(&st, lc, sizeof(st)); }
		else if (lc->cmd == LC_DYSYMTAB && lc->cmdsize >= sizeof(struct dysymtab_command)) {
			++dysym_n; nextdef = ((const struct dysymtab_command *)lc)->nextdefsym;
		} else if (lc->cmd == LC_CODE_SIGNATURE && lc->cmdsize >= sizeof(struct linkedit_data_command) &&
		           ((const struct linkedit_data_command *)lc)->datasize > 0) { ++csig_n; }
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 3 ||
	    has_sys != 1 || has_objc != 1 || has_fnd != 1 || sym_n != 1 || dysym_n != 1 ||
	    nextdef != kExpectedCount || csig_n < 1) {
		fprintf(stderr, "FAIL macho: summary id=%u load=%u(%u,%u,%u) extra=%u nextdef=%u csig=%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, extra_n, nextdef, csig_n);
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
	if (!addr || dladdr(addr, &di) == 0 || di.dli_fbase != fbase || !di.dli_sname || strcmp(di.dli_sname, sym) != 0) {
		fprintf(stderr, "FAIL dladdr %s\n", sym); return 1;
	}
	return 0;
}

static int check_stub_fn(void *h, const void *fbase, const char *sym)
{
	void *p = dlsym(h, sym);
	if (check_sym_owner(p, fbase, sym) != 0) return 1;
	void *(*fn)(void) = (void *(*)(void))p;
	errno = EACCES;
	void *ret = fn();
	int after = errno;
	if (ret != NULL || after != EACCES) {
		fprintf(stderr, "FAIL stub_fn %s ret=%p errno=%d\n", sym, ret, after); return 1;
	}
	return 0;
}

static int check_fwd_pipe(id target, SEL sel, const char *label)
{
	int sfd = -1, pfd[2] = {-1, -1}, threw = 0; id ret = (id)0x1;
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0 || pipe(pfd) != 0 || dup2_eintr(pfd[1], STDERR_FILENO) < 0) {
		if (sfd >= 0) close(sfd);
		if (pfd[0] >= 0) close(pfd[0]);
		if (pfd[1] >= 0) close(pfd[1]);
		fprintf(stderr, "FAIL pipe setup %s\n", label); return 1;
	}
	close(pfd[1]);
	@try { ret = [target performSelector:sel]; } @catch (NSException *e) { (void)e; threw = 1; }
	fflush(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO); close(sfd);
	char buf[256] = {0}; ssize_t n = 0;
	if (rrc >= 0) { do { n = read(pfd[0], buf, sizeof(buf) - 1); } while (n < 0 && errno == EINTR); }
	close(pfd[0]);
	if (rrc < 0 || threw || ret != nil || n <= 0 || strstr(buf, "Stub called") == NULL) {
		fprintf(stderr, "FAIL pipe %s rrc=%d threw=%d ret=%p n=%zd\n", label, rrc, threw, ret, n); return 1;
	}
	return 0;
}

static int check_fwd_closed(id target, SEL sel, int is_direct, const char *label)
{
	int saved = -1;
	if (fflush(stderr) != 0 || (saved = dup(STDERR_FILENO)) < 0) { fprintf(stderr, "FAIL dup %s\n", label); return 1; }
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	NSInvocation *inv = sig ? [NSInvocation invocationWithMethodSignature:sig] : nil;
	if (!inv) { close(saved); fprintf(stderr, "FAIL inv %s\n", label); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	void *ret = (void *)(uintptr_t)0x1;
	[inv setReturnValue:&ret];
	int threw = 0, after = 0;
	close(STDERR_FILENO);
	@try {
		errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after = errno; [inv getReturnValue:&ret]; }
		else { ret = (void *)[target performSelector:sel]; after = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	clearerr(stderr);
	int rrc = dup2_eintr(saved, STDERR_FILENO), rerr = errno;
	close(saved);
	if (rrc < 0) { printf("FAIL fwd %s restore errno=%d\n", label, rerr); fflush(stdout); return 1; }
	/* Runtime forwarding may change errno outside forwardInvocation:; check errno directly only. */
	if (threw || ret != NULL || (is_direct && after != EACCES)) {
		fprintf(stderr, "FAIL fwd %s threw=%d ret=%p errno=%d\n", label, threw, ret, after); return 1;
	}
	return 0;
}

static int check_class(void *h, const void *fbase, const char *name, Class expected_super, int is_abstract)
{
	Class cls = objc_getClass(name);
	if (!cls || NSClassFromString([NSString stringWithUTF8String:name]) != cls ||
	    class_getSuperclass(cls) != expected_super) {
		fprintf(stderr, "FAIL class %s\n", name); return 1;
	}
	char csym[96], msym[96];
	snprintf(csym, sizeof(csym), "OBJC_CLASS_$_%s", name);
	snprintf(msym, sizeof(msym), "OBJC_METACLASS_$_%s", name);
	int f = check_sym_owner(dlsym(h, csym), fbase, csym) + check_sym_owner(dlsym(h, msym), fbase, msym);
	unsigned int ivc = 0; Ivar *iv = class_copyIvarList(cls, &ivc); free(iv);
	if (ivc != 0) { fprintf(stderr, "FAIL ivars %s=%u\n", name, ivc); ++f; }
	SEL csel = NSSelectorFromString(@"eaUnknownClassSel"), isel = NSSelectorFromString(@"eaUnknownInstSel");
	f += check_fwd_pipe((id)cls, csel, name);
	f += check_fwd_closed((id)cls, csel, 1, name) + check_fwd_closed((id)cls, csel, 0, name);
	id inst = nil;
	if (is_abstract) {
		@try { inst = [[cls alloc] init]; } @catch (NSException *e) { (void)e; inst = nil; }
	} else {
		inst = [[cls alloc] init];
		if (!inst) { fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	}
	if (inst) {
		f += check_fwd_pipe(inst, isel, name);
		f += check_fwd_closed(inst, isel, 1, name) + check_fwd_closed(inst, isel, 0, name);
		[inst release];
	}
	return f;
}

static int check_parser(void)
{
	int f = 0;
	if (![EAEmailAddressParser respondsToSelector:@selector(rawAddressFromFullAddress:)] ||
	    ![EAEmailAddressParser respondsToSelector:@selector(addressDomainFromAddress:)]) {
		fprintf(stderr, "FAIL parser selectors missing\n");
		return 1;
	}
	if ([EAEmailAddressParser rawAddressFromFullAddress:nil] != nil ||
	    [EAEmailAddressParser rawAddressFromFullAddress:@""] != nil ||
	    [EAEmailAddressParser rawAddressFromFullAddress:@"   \t\n "] != nil ||
	    [EAEmailAddressParser rawAddressFromFullAddress:@"Alice <>"] != nil ||
	    [EAEmailAddressParser rawAddressFromFullAddress:@"(only comment)"] != nil) {
		fprintf(stderr, "FAIL parser empty/nil rawAddress\n");
		++f;
	}
	if (![[EAEmailAddressParser rawAddressFromFullAddress:@"user@example.com"] isEqualToString:@"user@example.com"] ||
	    ![[EAEmailAddressParser rawAddressFromFullAddress:@"  <user@example.com>  "] isEqualToString:@"user@example.com"] ||
	    ![[EAEmailAddressParser rawAddressFromFullAddress:@"Alice Smith <alice@example.com>"] isEqualToString:@"alice@example.com"] ||
	    ![[EAEmailAddressParser rawAddressFromFullAddress:@"<alice@example.com> \"<fake@bad>\""] isEqualToString:@"alice@example.com"] ||
	    ![[EAEmailAddressParser rawAddressFromFullAddress:@"<alice@example.com> (note <fake@bad>)"] isEqualToString:@"alice@example.com"] ||
	    ![[EAEmailAddressParser rawAddressFromFullAddress:@"\"Alice \\\"\" <alice@example.com>"] isEqualToString:@"alice@example.com"] ||
	    ![[EAEmailAddressParser rawAddressFromFullAddress:@"alice@example.com (Alice (Nested) Smith)"] isEqualToString:@"alice@example.com"] ||
	    ![[EAEmailAddressParser rawAddressFromFullAddress:@"alice@example.com (escaped \\) paren)"] isEqualToString:@"alice@example.com"] ||
	    ![[EAEmailAddressParser rawAddressFromFullAddress:@"\"a(b)\"@example.com"] isEqualToString:@"\"a(b)\"@example.com"] ||
	    ![[EAEmailAddressParser rawAddressFromFullAddress:@"\"a\\\"(b)\"@example.com"] isEqualToString:@"\"a\\\"(b)\"@example.com"] ||
	    ![[EAEmailAddressParser rawAddressFromFullAddress:@"\"a@b\"@sub.example.com"] isEqualToString:@"\"a@b\"@sub.example.com"] ||
	    ![[EAEmailAddressParser rawAddressFromFullAddress:@"user-\U0001F4E7@example.com (note)"] isEqualToString:@"user-\U0001F4E7@example.com"]) {
		fprintf(stderr, "FAIL parser rawAddress cases\n");
		++f;
	}
	if (![[EAEmailAddressParser addressDomainFromAddress:@"user@example.com"] isEqualToString:@"example.com"] ||
	    ![[EAEmailAddressParser addressDomainFromAddress:@"Alice <alice@sub.example.com>"] isEqualToString:@"sub.example.com"] ||
	    ![[EAEmailAddressParser addressDomainFromAddress:@"\"a@b\"@example.org"] isEqualToString:@"example.org"] ||
	    ![[EAEmailAddressParser addressDomainFromAddress:@"\"a\\\"@b\"@example.org"] isEqualToString:@"example.org"] ||
	    ![[EAEmailAddressParser addressDomainFromAddress:@"\"a@b\" <user@mail.example.net>"] isEqualToString:@"mail.example.net"]) {
		fprintf(stderr, "FAIL parser domain valid cases\n");
		++f;
	}
	if ([EAEmailAddressParser addressDomainFromAddress:nil] != nil ||
	    [EAEmailAddressParser addressDomainFromAddress:@""] != nil ||
	    [EAEmailAddressParser addressDomainFromAddress:@"nodomain"] != nil ||
	    [EAEmailAddressParser addressDomainFromAddress:@"@example.com"] != nil ||
	    [EAEmailAddressParser addressDomainFromAddress:@"@@example.com"] != nil ||
	    [EAEmailAddressParser addressDomainFromAddress:@"a@b@example.com"] != nil ||
	    [EAEmailAddressParser addressDomainFromAddress:@"user@"] != nil ||
	    [EAEmailAddressParser addressDomainFromAddress:@"user@   "] != nil ||
	    [EAEmailAddressParser addressDomainFromAddress:@"user@foo bar.com"] != nil ||
	    [EAEmailAddressParser addressDomainFromAddress:@"\"a@b\""] != nil ||
	    [EAEmailAddressParser addressDomainFromAddress:@"\"a\\\"@b\""] != nil) {
		fprintf(stderr, "FAIL parser domain invalid cases\n");
		++f;
	}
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
		f += check_stub_fn(h, hdr, "EAAddressComment");
		f += check_class(h, hdr, "EAEmailAddressGenerator", [NSObject class], 0);
		f += check_class(h, hdr, "EAEmailAddressLists", [NSObject class], 0);
		f += check_class(h, hdr, "EAEmailAddressParser", [NSObject class], 0);
		f += check_class(h, hdr, "EAEmailAddressSet", [NSMutableSet class], 1);
		f += check_class(h, hdr, "_EAEmailAddress", [NSObject class], 0);
		f += check_class(h, hdr, "_EAEmailAddressSetEnumerator", [NSEnumerator class], 1);
		f += check_parser();
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL emailaddressing_test: %d\n", f); return 1; }
		printf("PASS: emailaddressing_test\n");
		return 0;
	}
}
