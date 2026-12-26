// CFLAGS: -framework Foundation -F/System/Library/PrivateFrameworks -framework JetPack -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#if !defined(__LP64__)
#error "jetpack.m requires an LP64 target"
#endif

/*
 * Guest contract test for the Darling JetPack.framework stub (MRC, Rung 6).
 *
 * NOT VERIFIED: real macOS JetPack.framework runtime semantics are NOT
 * VERIFIED by this test. It verifies only the Darling stub contract:
 * loadability, 161-symbol export parity, Mach-O load commands/versions and
 * LC_CODE_SIGNATURE presence, Objective-C hierarchy, 0 ivars, preserved
 * NSObject selectors, unknown selector forwarding, errno preservation, and
 * stderr diagnostics.
 */

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <errno.h>
#include <mach-o/loader.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "jetpack_syms.h"

typedef void *(*jp_stub_fn_t)(void);

static int dup2_eintr(int oldfd, int newfd)
{
	int rc;
	do { rc = dup2(oldfd, newfd); } while (rc < 0 && errno == EINTR);
	return rc;
}

static int capture_stderr_begin(int *saved_fd, int pfd[2])
{
	if (fflush(stderr) != 0) return -1;
	*saved_fd = dup(STDERR_FILENO);
	if (*saved_fd < 0 || pipe(pfd) != 0) {
		if (*saved_fd >= 0) { close(*saved_fd); *saved_fd = -1; }
		return -1;
	}
	if (dup2_eintr(pfd[1], STDERR_FILENO) < 0) {
		close(pfd[0]); close(pfd[1]); pfd[0] = pfd[1] = -1;
		close(*saved_fd); *saved_fd = -1;
		return -1;
	}
	close(pfd[1]); pfd[1] = -1;
	return 0;
}

static int capture_stderr_end(int saved_fd, int pfd[2], char *buf, size_t buf_sz)
{
	size_t used = 0;
	int rc = 0;
	fflush(stderr);
	if (dup2_eintr(saved_fd, STDERR_FILENO) < 0) rc = -1;
	close(saved_fd);
	while (rc == 0 && used + 1 < buf_sz) {
		ssize_t n = read(pfd[0], buf + used, buf_sz - 1 - used);
		if (n < 0 && errno == EINTR) continue;
		if (n < 0) { rc = -1; break; }
		if (n == 0) break;
		used += (size_t)n;
	}
	buf[used] = '\0';
	close(pfd[0]); pfd[0] = -1;
	return rc;
}

static int ends_with(const char *s, const char *suffix)
{
	size_t slen = strlen(s);
	size_t xlen = strlen(suffix);
	return slen >= xlen && strcmp(s + slen - xlen, suffix) == 0;
}

static int check_macho_metadata(const Dl_info *fw)
{
	int f = 0;
	if (!ends_with(fw->dli_fname, "/JetPack.framework/Versions/A/JetPack")) {
		printf("FAIL bundle version/path: %s\n", fw->dli_fname);
		++f;
	}
	const struct mach_header_64 *mh = (const struct mach_header_64 *)fw->dli_fbase;
	if (mh == NULL || mh->magic != MH_MAGIC_64) {
		printf("FAIL mach_header_64 magic\n");
		return f + 1;
	}
	const uint8_t *cur = (const uint8_t *)(mh + 1);
	uint32_t off = 0, load_count = 0, bad_load = 0, saw_id = 0, saw_sig = 0;
	uint32_t saw_sys = 0, saw_objc = 0, saw_fnd = 0, saw_cf = 0, saw_dysym = 0;
	uint32_t compat = 0, current = 0, nextdefsym = 0;
	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (off + sizeof(struct load_command) > mh->sizeofcmds) {
			printf("FAIL truncated load command\n");
			return f + 1;
		}
		const struct load_command *lc = (const struct load_command *)(cur + off);
		if (lc->cmdsize < sizeof(struct load_command) || off + lc->cmdsize > mh->sizeofcmds) {
			printf("FAIL invalid load command size\n");
			return f + 1;
		}
		if (lc->cmd == LC_ID_DYLIB) {
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			saw_id = 1;
			compat = dc->dylib.compatibility_version;
			current = dc->dylib.current_version;
		} else if (lc->cmd == LC_CODE_SIGNATURE) {
			saw_sig = 1;
		} else if (lc->cmd == LC_DYSYMTAB) {
			if (lc->cmdsize < sizeof(struct dysymtab_command)) {
				printf("FAIL truncated LC_DYSYMTAB\n");
				return f + 1;
			}
			const struct dysymtab_command *dt = (const struct dysymtab_command *)lc;
			saw_dysym = 1;
			nextdefsym = dt->nextdefsym;
		} else if (lc->cmd == LC_LOAD_DYLIB) {
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			uint32_t noff = dc->dylib.name.offset;
			if (noff >= lc->cmdsize) {
				printf("FAIL bad dylib name offset\n");
				return f + 1;
			}
			const char *name = (const char *)lc + noff;
			++load_count;
			if (ends_with(name, "/libSystem.B.dylib")) saw_sys = 1;
			else if (ends_with(name, "/libobjc.A.dylib")) saw_objc = 1;
			else if (strstr(name, "/Foundation.framework/") != NULL) saw_fnd = 1;
			else if (strstr(name, "/CoreFoundation.framework/") != NULL) saw_cf = 1;
			else {
				printf("FAIL unexpected LC_LOAD_DYLIB: %s\n", name);
				++bad_load;
			}
		} else if (lc->cmd == LC_LOAD_WEAK_DYLIB || lc->cmd == LC_REEXPORT_DYLIB ||
			   lc->cmd == LC_LAZY_LOAD_DYLIB || lc->cmd == LC_LOAD_UPWARD_DYLIB) {
			printf("FAIL unexpected dylib load cmd 0x%x\n", lc->cmd);
			++bad_load;
		}
		off += lc->cmdsize;
	}
	if (!saw_id || compat != 0x00010000 || current != 0x00010000) {
		printf("FAIL LC_ID_DYLIB version compat=0x%x current=0x%x\n", compat, current);
		++f;
	}
	if (!saw_sig) {
		printf("FAIL missing LC_CODE_SIGNATURE\n");
		++f;
	}
	if (!saw_dysym || nextdefsym != JP_EXPECTED_EXPORTS) {
		printf("FAIL LC_DYSYMTAB saw=%u nextdefsym=%u expected=%u\n",
		       saw_dysym, nextdefsym, (unsigned)JP_EXPECTED_EXPORTS);
		++f;
	}
	if (load_count != 4 || bad_load != 0 || !saw_sys || !saw_objc || !saw_fnd || !saw_cf) {
		printf("FAIL LC_LOAD_DYLIB count=%u sys=%u objc=%u fnd=%u cf=%u\n",
		       load_count, saw_sys, saw_objc, saw_fnd, saw_cf);
		++f;
	}
	return f;
}

static int check_all_symbols(void *h, const void *fw_base)
{
	int f = 0;
	const void *addrs[JP_EXPECTED_EXPORTS];
	for (size_t i = 0; i < JP_EXPECTED_EXPORTS; ++i) {
		const char *sym = k_jp_syms[i];
		(void)dlerror();
		void *p = dlsym(h, sym);
		const char *err = dlerror();
		Dl_info di;
		memset(&di, 0, sizeof(di));
		if (err != NULL || p == NULL || dladdr(p, &di) == 0 || di.dli_fbase != fw_base) {
			printf("FAIL dlsym/dladdr %s (%s)\n", sym, err ? err : "bad image");
			++f;
			addrs[i] = NULL;
			continue;
		}
		if (di.dli_sname == NULL || strcmp(di.dli_sname, sym) != 0) {
			printf("FAIL dladdr sname %s (got %s)\n", sym, di.dli_sname ? di.dli_sname : "NULL");
			++f;
		}
		addrs[i] = p;
		if (strncmp(sym, "_ZTS", 4) == 0) {
			const char *expected = sym + 4;
			if (strcmp((const char *)p, expected) != 0) {
				printf("FAIL ZTS %s (got %s)\n", sym, (const char *)p);
				++f;
			}
		}
	}
	for (size_t i = 0; i < JP_EXPECTED_EXPORTS; ++i) {
		if (addrs[i] == NULL) continue;
		for (size_t j = i + 1; j < JP_EXPECTED_EXPORTS; ++j) {
			if (addrs[i] == addrs[j]) {
				printf("FAIL aliased addresses: %s == %s\n", k_jp_syms[i], k_jp_syms[j]);
				++f;
			}
		}
	}
	const double *vnum = (const double *)dlsym(h, "JetPackVersionNumber");
	const unsigned char *vstr = (const unsigned char *)dlsym(h, "JetPackVersionString");
	/* GUESS: assert Darling placeholder version values (unprobed upstream). */
	if (vnum == NULL || vstr == NULL || *vnum != 1.0 || strcmp((const char *)vstr, "1.0.0") != 0) {
		printf("FAIL version symbol values\n");
		++f;
	}
	return f;
}

static int check_stub_call(void *h, const char *sym)
{
	void *p = dlsym(h, sym);
	if (p == NULL) {
		printf("FAIL stub call lookup %s\n", sym);
		return 1;
	}
	int sfd = -1, pfd[2] = { -1, -1 };
	char buf[512];
	if (capture_stderr_begin(&sfd, pfd) != 0) {
		printf("FAIL stub call capture setup %s\n", sym);
		return 1;
	}
	errno = EIO;
	void *ret = ((jp_stub_fn_t)p)();
	int after_errno = errno;
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0) {
		printf("FAIL stub call capture end %s\n", sym);
		return 1;
	}
	int f = 0;
	if (ret != NULL) {
		printf("FAIL stub call %s returned %p\n", sym, ret);
		++f;
	}
	if (after_errno != EIO) {
		printf("FAIL stub call %s clobbered errno (%d != %d)\n", sym, after_errno, EIO);
		++f;
	}
	if (strstr(buf, "Stub called:") == NULL || strstr(buf, sym) == NULL) {
		printf("FAIL stub call %s missing stderr diagnostic\n", sym);
		++f;
	}
	return f;
}

static int sig_eq(NSMethodSignature *a, NSMethodSignature *b)
{
	if (a == nil || b == nil) return 0;
	if ([a numberOfArguments] != [b numberOfArguments]) return 0;
	if (strcmp([a methodReturnType], [b methodReturnType]) != 0) return 0;
	for (NSUInteger i = 0; i < [a numberOfArguments]; ++i) {
		if (strcmp([a getArgumentTypeAtIndex:i], [b getArgumentTypeAtIndex:i]) != 0)
			return 0;
	}
	return 1;
}

static int check_class(NSString *name, NSString *super_name)
{
	int f = 0;
	Class cls = objc_getClass([name UTF8String]);
	Class exp_super = objc_getClass([super_name UTF8String]);
	if (cls == Nil || NSClassFromString(name) != cls || exp_super == Nil ||
	    class_getSuperclass(cls) != exp_super) {
		printf("FAIL class %s superclass expected %s\n", [name UTF8String], [super_name UTF8String]);
		return 1;
	}
	unsigned int ivar_count = 0;
	Ivar *ivars = class_copyIvarList(cls, &ivar_count);
	if (ivars != NULL) free(ivars);
	if (ivar_count != 0) {
		printf("FAIL class %s ivar_count=%u\n", [name UTF8String], ivar_count);
		++f;
	}
	id a = [[cls alloc] init];
	id b = [[cls alloc] init];
	if (a == nil || b == nil) {
		[a release];
		[b release];
		printf("FAIL class %s alloc/init\n", [name UTF8String]);
		return f + 1;
	}
	int sfd = -1, pfd[2] = { -1, -1 };
	char buf[1024];
	if (capture_stderr_begin(&sfd, pfd) != 0) {
		printf("FAIL class %s stderr capture setup\n", [name UTF8String]);
		[a release];
		[b release];
		return f + 1;
	}
	int preserved_ok =
		sig_eq([cls methodSignatureForSelector:@selector(hash)],
		       [NSObject methodSignatureForSelector:@selector(hash)]) &&
		sig_eq([cls methodSignatureForSelector:@selector(isEqual:)],
		       [NSObject methodSignatureForSelector:@selector(isEqual:)]) &&
		sig_eq([a methodSignatureForSelector:@selector(hash)],
		       [NSObject instanceMethodSignatureForSelector:@selector(hash)]) &&
		sig_eq([a methodSignatureForSelector:@selector(isEqual:)],
		       [NSObject instanceMethodSignatureForSelector:@selector(isEqual:)]) &&
		[a isEqual:a] && ![a isEqual:b] && ([a hash] == [a hash]);
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0 ||
	    !preserved_ok || strstr(buf, "Stub called:") != NULL) {
		printf("FAIL class %s preserved NSObject selectors\n", [name UTF8String]);
		++f;
	}
	sfd = -1;
	pfd[0] = pfd[1] = -1;
	if (capture_stderr_begin(&sfd, pfd) != 0) {
		printf("FAIL class %s stderr capture setup\n", [name UTF8String]);
		[a release];
		[b release];
		return f + 1;
	}
	id cr = nil, ir = nil;
	@try {
		cr = [cls performSelector:NSSelectorFromString(@"jpProbeUnknownClass")];
		ir = [a performSelector:NSSelectorFromString(@"jpProbeUnknownInst")];
	} @catch (NSException *e) {
		(void)capture_stderr_end(sfd, pfd, buf, sizeof(buf));
		printf("FAIL class %s threw %s\n", [name UTF8String], [[e name] UTF8String]);
		[a release];
		[b release];
		return f + 1;
	}
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0 ||
	    cr != nil || ir != nil ||
	    strstr(buf, "Stub called:") == NULL ||
	    strstr(buf, "jpProbeUnknownClass") == NULL ||
	    strstr(buf, "jpProbeUnknownInst") == NULL) {
		printf("FAIL class %s forwarding\n", [name UTF8String]);
		++f;
	}
	[a release];
	[b release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		int f = 0;
		Class anchor = objc_getClass("JPReader");
		Dl_info fw;
		memset(&fw, 0, sizeof(fw));
		if (anchor == Nil || dladdr((const void *)anchor, &fw) == 0 || fw.dli_fname == NULL) {
			printf("FAIL dladdr JPReader\n");
			return 1;
		}
		(void)dlerror();
		void *h = dlopen(fw.dli_fname, RTLD_LAZY | RTLD_NOLOAD);
		if (h == NULL) {
			const char *err = dlerror();
			printf("FAIL dlopen JetPack.framework: %s\n", err ? err : "unknown");
			return 1;
		}
		f += check_macho_metadata(&fw);
		f += check_all_symbols(h, fw.dli_fbase);
		f += check_class(@"JPStream", @"NSObject");
		f += check_class(@"JPCallbackStream", @"JPStream");
		f += check_class(@"JPDataStream", @"JPStream");
		f += check_class(@"JPFileStream", @"JPStream");
		f += check_class(@"JPFileEntry", @"NSObject");
		f += check_class(@"JPReader", @"NSObject");
		f += check_class(@"JPSignatureVerifier", @"NSObject");
		static const char *const k_call_probes[] = {
			"JetPackReaderCreate",
			"JetPackStreamRead",
			"JetPackSignatureVerifierCreateDefault",
			"readStreamCallback",
			"_ZN7JetPack10FileStream10isFinishedEv",
			"_ZN7JetPack21CFReleaseIgnoringNullEPKv",
			"_ZN7JetPack6detail12openCallbackEP7archivePv",
		};
		for (size_t i = 0; i < sizeof(k_call_probes) / sizeof(k_call_probes[0]); ++i) {
			f += check_stub_call(h, k_call_probes[i]);
		}
		dlclose(h);
		if (f != 0) {
			printf("FAIL JetPack: %d failure(s)\n", f);
			return 1;
		}
		printf("PASS JetPack: Darling stub contract ok (161 symbols, 4 deps, Rung 6; NOT VERIFIED: real macOS JetPack.framework semantics)\n");
		return 0;
	}
}
