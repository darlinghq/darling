// CFLAGS: -Isrc/private-frameworks/HeroDataClient/include -framework Foundation -F/System/Library/PrivateFrameworks -framework ProtocolBuffer -framework HeroDataClient -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the Darling stub contract for HeroDataClient.framework (MRC, Rung 6,
   NOT macOS Hero App prediction or XPC semantics). Covers T-01..T-10. */

#import <HeroDataClient/HeroDataClient.h>
#if !defined(__LP64__)
#error "herodataclient.m is 64-bit only (DARLING_ARCHS_64BIT)"
#endif
#include <dlfcn.h>
#include <errno.h>
#include <mach-o/loader.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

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
		close(pfd[0]); close(pfd[1]); close(*saved_fd);
		pfd[0] = pfd[1] = *saved_fd = -1;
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
	if (pfd[1] >= 0) { close(pfd[1]); pfd[1] = -1; }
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

/* T-01 / T-02: inspect in-memory Mach-O header for version and exact 5 deps. */
static int check_macho_header(const void *fw_base, const char *fw_fname)
{
	int f = 0;
	if (strstr(fw_fname, "HeroDataClient.framework/Versions/A/HeroDataClient") == NULL) {
		printf("FAIL T-01 unexpected framework path: %s\n", fw_fname);
		++f;
	}
	const struct mach_header_64 *mh = (const struct mach_header_64 *)fw_base;
	if (mh->magic != MH_MAGIC_64) {
		printf("FAIL T-01/T-02 bad Mach-O magic 0x%x\n", mh->magic);
		return f + 1;
	}
	static const char *const req_deps[5] = {
		"/ProtocolBuffer.framework/", "/Foundation.framework/",
		"/libobjc.A.dylib", "/libSystem.B.dylib", "/CoreFoundation.framework/"
	};
	int found[5] = { 0, 0, 0, 0, 0 };
	int seen_id = 0, dep_count = 0;
	const uint8_t *p = (const uint8_t *)(mh + 1);
	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		const struct load_command *lc = (const struct load_command *)p;
		if (lc->cmdsize < sizeof(*lc)) {
			printf("FAIL T-01/T-02 corrupt load command\n");
			return f + 1;
		}
		if (lc->cmd == LC_ID_DYLIB) {
			const struct dylib_command *dc = (const struct dylib_command *)p;
			seen_id = 1;
			if (dc->dylib.compatibility_version != 0x00010000U ||
			    dc->dylib.current_version != 0x00010000U) {
				printf("FAIL T-01 version mismatch compat=0x%x cur=0x%x\n",
				       dc->dylib.compatibility_version, dc->dylib.current_version);
				++f;
			}
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB ||
			   lc->cmd == LC_REEXPORT_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB ||
			   lc->cmd == LC_LOAD_UPWARD_DYLIB) {
			const struct dylib_command *dc = (const struct dylib_command *)p;
			if (dc->dylib.name.offset >= lc->cmdsize) { ++f; break; }
			const char *name = (const char *)(p + dc->dylib.name.offset);
			if (memchr(name, '\0', lc->cmdsize - dc->dylib.name.offset) == NULL) { ++f; break; }
			++dep_count;
			int matched = 0;
			for (int j = 0; j < 5; ++j) {
				if (strstr(name, req_deps[j]) != NULL) {
					found[j]++;
					matched = 1;
					break;
				}
			}
			if (!matched || strstr(name, "libsystem_trace") != NULL) {
				printf("FAIL T-02 unexpected dylib dep: %s\n", name);
				++f;
			}
		}
		p += lc->cmdsize;
	}
	if (!seen_id) { printf("FAIL T-01 missing LC_ID_DYLIB\n"); ++f; }
	if (dep_count != 5) { printf("FAIL T-02 dep_count=%d expected=5\n", dep_count); ++f; }
	for (int j = 0; j < 5; ++j) {
		if (found[j] != 1) { printf("FAIL T-02 dep %s count=%d expected=1\n", req_deps[j], found[j]); ++f; }
	}
	return f;
}

/* T-04: pointer identity and image ownership for every exported symbol. */
static int check_sym(void *h, const void *fw_base, const char *fw_fname, const char *sym)
{
	void *p = dlsym(h, sym);
	Dl_info di;
	memset(&di, 0, sizeof(di));
	if (p == NULL || dladdr(p, &di) == 0 ||
	    di.dli_fbase != fw_base || di.dli_fname == NULL ||
	    strcmp(di.dli_fname, fw_fname) != 0 ||
	    di.dli_saddr != p || di.dli_sname == NULL ||
	    strcmp(di.dli_sname, sym) != 0) {
		printf("FAIL T-04 sym %s lookup/dladdr/identity\n", sym);
		return 1;
	}
	return 0;
}

/* T-06: exact NSString * const values. */
static int check_str(void *h, const void *fw_base, const char *fw_fname,
		     const char *sym, NSString *const *addr, NSString *exp)
{
	NSString *const *p = (NSString *const *)dlsym(h, sym);
	if (addr == NULL || *addr == nil || ![*addr isEqualToString:exp] ||
	    [*addr length] != [exp length] || p != addr || *p != *addr ||
	    check_sym(h, fw_base, fw_fname, sym) != 0) {
		printf("FAIL T-06 string %s\n", sym);
		return 1;
	}
	return 0;
}

/* T-08: errno-preserving C function stubs. */
static int check_c_stub(void *h, const void *fw_base, const char *fw_fname,
			const char *sym, void *(*addr)(void))
{
	void *p = dlsym(h, sym);
	if (addr == NULL || p != (void *)addr || check_sym(h, fw_base, fw_fname, sym) != 0) {
		printf("FAIL T-08 stub %s lookup/dladdr\n", sym);
		return 1;
	}
	void *(*fn)(void) = (void *(*)(void))p;
	int f = 0, sfd = -1, pfd[2] = { -1, -1 };
	char buf[512];
	if (capture_stderr_begin(&sfd, pfd) != 0) {
		printf("FAIL T-08 stub %s stderr capture setup\n", sym);
		return 1;
	}
	errno = EDOM;
	void *ret = fn();
	int err_after = errno;
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0 ||
	    ret != NULL || err_after != EDOM ||
	    strstr(buf, "Stub called:") == NULL ||
	    strstr(buf, sym) == NULL) {
		printf("FAIL T-08 stub %s writable stderr/errno/ret\n", sym);
		++f;
	}
	if (fflush(stderr) != 0) return f + 1;
	int saved_fd = dup(STDERR_FILENO);
	if (saved_fd < 0) return f + 1;
	close(STDERR_FILENO);
	errno = EINVAL;
	void *ret2 = fn();
	int err_after2 = errno;
	clearerr(stderr);
	if (dup2_eintr(saved_fd, STDERR_FILENO) < 0) {
		close(saved_fd);
		return f + 1;
	}
	close(saved_fd);
	if (ret2 != NULL || err_after2 != EINVAL) {
		printf("FAIL T-08 stub %s closed stderr errno/ret (%d)\n", sym, err_after2);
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

/* T-05, T-09, T-10: class identity, superclass, forwarding, and inherited selectors. */
static int check_cls(void *h, const void *fw_base, const char *fw_fname,
		     Class cls, NSString *name, Class exp_super)
{
	int f = 0;
	const char *cn = [name UTF8String];
	char cs[128], ms[128];
	snprintf(cs, sizeof(cs), "OBJC_CLASS_$_%s", cn);
	snprintf(ms, sizeof(ms), "OBJC_METACLASS_$_%s", cn);
	void *cp = dlsym(h, cs);
	void *mp = dlsym(h, ms);
	if (cls == Nil || NSClassFromString(name) != cls || objc_getClass(cn) != cls ||
	    (Class)cp != cls || (Class)mp != object_getClass(cls) ||
	    check_sym(h, fw_base, fw_fname, cs) != 0 ||
	    check_sym(h, fw_base, fw_fname, ms) != 0 ||
	    class_getSuperclass(cls) != exp_super) {
		printf("FAIL T-05 class %s lookup/dladdr/super\n", cn);
		return 1;
	}

	id base = [[NSObject alloc] init];
	id inst = [[cls alloc] init];
	if (base == nil || inst == nil) {
		[base release]; [inst release];
		printf("FAIL T-05 class %s alloc/init\n", cn);
		return f + 1;
	}
	if (!sig_eq([cls methodSignatureForSelector:@selector(hash)],
		    [exp_super methodSignatureForSelector:@selector(hash)]) ||
	    !sig_eq([cls methodSignatureForSelector:@selector(isEqual:)],
		    [exp_super methodSignatureForSelector:@selector(isEqual:)]) ||
	    !sig_eq([inst methodSignatureForSelector:@selector(hash)],
		    [base methodSignatureForSelector:@selector(hash)]) ||
	    !sig_eq([inst methodSignatureForSelector:@selector(isEqual:)],
		    [base methodSignatureForSelector:@selector(isEqual:)])) {
		printf("FAIL T-10 class %s signature preservation\n", cn);
		++f;
	}

	int sfd = -1, pfd[2] = { -1, -1 };
	char buf[2048];
	if (capture_stderr_begin(&sfd, pfd) != 0) {
		[base release]; [inst release];
		return f + 1;
	}
	NSUInteger h1 = [inst hash];
	NSUInteger h2 = [inst hash];
	BOOL eq_self = [inst isEqual:inst];
	BOOL eq_base = [inst isEqual:base];
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0 ||
	    h1 != h2 || !eq_self || eq_base || strstr(buf, "Stub called:") != NULL) {
		printf("FAIL T-10 class %s inherited hash/isEqual:\n", cn);
		++f;
	}

	char exp_cls[160], exp_inst[160];
	snprintf(exp_cls, sizeof(exp_cls), "+[%s hdcProbeUnknownClass]", cn);
	snprintf(exp_inst, sizeof(exp_inst), "-[%s hdcProbeUnknownInst]", cn);
	sfd = -1; pfd[0] = pfd[1] = -1;
	if (capture_stderr_begin(&sfd, pfd) != 0) {
		[base release]; [inst release];
		return f + 1;
	}
	id cr = nil, ir = nil;
	@try {
		cr = [cls performSelector:NSSelectorFromString(@"hdcProbeUnknownClass")];
		ir = [inst performSelector:NSSelectorFromString(@"hdcProbeUnknownInst")];
	} @catch (NSException *e) {
		(void)capture_stderr_end(sfd, pfd, buf, sizeof(buf));
		printf("FAIL T-09 class %s threw %s\n", cn, [[e name] UTF8String]);
		[base release]; [inst release];
		return f + 1;
	}
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0 ||
	    cr != nil || ir != nil ||
	    strstr(buf, "Stub called:") == NULL ||
	    strstr(buf, exp_cls) == NULL ||
	    strstr(buf, exp_inst) == NULL) {
		printf("FAIL T-09 class %s forwarding\n", cn);
		++f;
	}
	[base release];
	[inst release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		int f = 0;
		Dl_info fw;
		memset(&fw, 0, sizeof(fw));
		if (dladdr((const void *)[ATXHeroData class], &fw) == 0 || fw.dli_fname == NULL) {
			printf("FAIL dladdr ATXHeroData\n");
			return 1;
		}
		(void)dlerror();
		void *h = dlopen(fw.dli_fname, RTLD_LAZY | RTLD_NOLOAD);
		if (h == NULL || dlerror() != NULL) {
			printf("FAIL dlopen HeroDataClient.framework\n");
			return 1;
		}

		f += check_macho_header(fw.dli_fbase, fw.dli_fname);

		f += check_cls(h, fw.dli_fbase, fw.dli_fname, [ATXHeroData class], @"ATXHeroData", [NSObject class]);
		f += check_cls(h, fw.dli_fbase, fw.dli_fname, [ATXHeroDataClient class], @"ATXHeroDataClient", [NSObject class]);
		f += check_cls(h, fw.dli_fbase, fw.dli_fname, [ATXPBHeroAppPrediction class], @"ATXPBHeroAppPrediction", [PBCodable class]);

		static const char *const pb_ivars[15] = {
			"OBJC_IVAR_$_ATXPBHeroAppPrediction._adamId", "OBJC_IVAR_$_ATXPBHeroAppPrediction._bundleId",
			"OBJC_IVAR_$_ATXPBHeroAppPrediction._clipMetadata", "OBJC_IVAR_$_ATXPBHeroAppPrediction._has",
			"OBJC_IVAR_$_ATXPBHeroAppPrediction._isTouristApp", "OBJC_IVAR_$_ATXPBHeroAppPrediction._latitude",
			"OBJC_IVAR_$_ATXPBHeroAppPrediction._latitudeAtPredictionTime", "OBJC_IVAR_$_ATXPBHeroAppPrediction._longitude",
			"OBJC_IVAR_$_ATXPBHeroAppPrediction._longitudeAtPredictionTime", "OBJC_IVAR_$_ATXPBHeroAppPrediction._poiCategory",
			"OBJC_IVAR_$_ATXPBHeroAppPrediction._poiMuid", "OBJC_IVAR_$_ATXPBHeroAppPrediction._radius",
			"OBJC_IVAR_$_ATXPBHeroAppPrediction._rank", "OBJC_IVAR_$_ATXPBHeroAppPrediction._score",
			"OBJC_IVAR_$_ATXPBHeroAppPrediction._urlHash"
		};
		for (size_t i = 0; i < 15; ++i)
			f += check_sym(h, fw.dli_fbase, fw.dli_fname, pb_ivars[i]);

		f += check_str(h, fw.dli_fbase, fw.dli_fname, "kATXHeroAppDecodeErrorDomain",
			       &kATXHeroAppDecodeErrorDomain, @"com.apple.proactive.hero");
		f += check_str(h, fw.dli_fbase, fw.dli_fname, "kATXHeroAppUninstalledOrUnknownBundleId",
			       &kATXHeroAppUninstalledOrUnknownBundleId, @"");
		f += check_str(h, fw.dli_fbase, fw.dli_fname, "kATXHeroDataXPCInterfaceMachServiceName",
			       &kATXHeroDataXPCInterfaceMachServiceName, @"com.apple.proactive.hero.AppPrediction.predictions");

		/* T-07: resolve 7 GUESS placeholder constants by address only; no semantic values asserted. */
		static const char *const placeholder_consts[7] = {
			"kATXHeroAppDecodeErrorCode", "kATXHeroAppDefaultIsTouristApp",
			"kATXHeroAppDefaultLatitudeAndLongitude", "kATXHeroAppDefaultRadius",
			"kATXHeroAppDefaultRank", "kATXHeroAppScoreNotSet",
			"kATXHeroAppUninstalledOrUnknownAdamId"
		};
		for (size_t i = 0; i < 7; ++i)
			f += check_sym(h, fw.dli_fbase, fw.dli_fname, placeholder_consts[i]);

		f += check_c_stub(h, fw.dli_fbase, fw.dli_fname, "ATXHeroDataXPCInterface", ATXHeroDataXPCInterface);
		f += check_c_stub(h, fw.dli_fbase, fw.dli_fname, "ATXPBHeroAppPredictionReadFrom", ATXPBHeroAppPredictionReadFrom);

		f += check_sym(h, fw.dli_fbase, fw.dli_fname, "HeroDataClientVersionNumber");
		f += check_sym(h, fw.dli_fbase, fw.dli_fname, "HeroDataClientVersionString");

		dlclose(h);
		if (f != 0) { printf("FAIL HeroDataClient: %d failure(s)\n", f); return 1; }
		printf("PASS HeroDataClient: Darling stub contract ok (Rung 6, NOT macOS semantics)\n");
		return 0;
	}
}
