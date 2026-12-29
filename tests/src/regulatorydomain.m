// CFLAGS: -Isrc/private-frameworks/RegulatoryDomain/include -framework Foundation -F/System/Library/PrivateFrameworks -framework RegulatoryDomain -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the Darling stub contract for RegulatoryDomain.framework (MRC, Rung 6,
   NOT macOS regulatory domain semantics). */

#import <RegulatoryDomain/RegulatoryDomain.h>
#include <dlfcn.h>
#include <errno.h>
#include <objc/runtime.h>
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

static int same_image_and_name(const void *addr, const void *fw_base, const char *sym)
{
	Dl_info di;
	memset(&di, 0, sizeof(di));
	if (addr == NULL || dladdr(addr, &di) == 0 || di.dli_fbase != fw_base)
		return 0;
	if (di.dli_sname == NULL)
		return 0;
	return strcmp(di.dli_sname, sym) == 0;
}

static int check_str(void *h, const void *fw_base, const char *sym,
		     NSString *const *addr, NSString *exp)
{
	NSString *const *p = (NSString *const *)dlsym(h, sym);
	if (addr == NULL || *addr == nil || ![*addr isEqualToString:exp] ||
	    p != addr || *p != *addr || !same_image_and_name(p, fw_base, sym)) {
		printf("FAIL string %s\n", sym);
		return 1;
	}
	return 0;
}

static int check_priority_int(void *h, const void *fw_base, const char *sym,
			      const int *addr)
{
	const int *p = (const int *)dlsym(h, sym);
	if (addr == NULL || p != addr || !same_image_and_name(p, fw_base, sym) || *p != 0) {
		printf("FAIL priority %s\n", sym);
		return 1;
	}
	return 0;
}

static int check_c_stub(void *h, const void *fw_base, const char *sym,
			void *(*addr)(void))
{
	void *p = dlsym(h, sym);
	if (addr == NULL || p != (void *)addr || !same_image_and_name(p, fw_base, sym)) {
		printf("FAIL stub %s lookup/dladdr\n", sym);
		return 1;
	}
	void *(*fn)(void) = (void *(*)(void))p;
	int f = 0;

	int sfd = -1, pfd[2] = { -1, -1 };
	char buf[512];
	if (capture_stderr_begin(&sfd, pfd) != 0) {
		printf("FAIL stub %s stderr capture setup\n", sym);
		return 1;
	}
	errno = EDOM;
	void *ret = fn();
	int err_after = errno;
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0 ||
	    ret != NULL || err_after != EDOM ||
	    strstr(buf, "Stub called:") == NULL ||
	    strstr(buf, sym) == NULL) {
		printf("FAIL stub %s writable stderr/errno/ret\n", sym);
		++f;
	}

	/* Force stderr write failure to prove errno save/restore is exercised. */
	if (fflush(stderr) != 0) {
		printf("FAIL stub %s fflush before closed stderr\n", sym);
		return f + 1;
	}
	int saved_fd = dup(STDERR_FILENO);
	if (saved_fd < 0) {
		printf("FAIL stub %s dup stderr\n", sym);
		return f + 1;
	}
	close(STDERR_FILENO);
	errno = EINVAL;
	void *ret2 = fn();
	int err_after2 = errno;
	clearerr(stderr);
	if (dup2_eintr(saved_fd, STDERR_FILENO) < 0) {
		close(saved_fd);
		printf("FAIL stub %s restore stderr\n", sym);
		return f + 1;
	}
	close(saved_fd);
	if (ret2 != NULL || err_after2 != EINVAL) {
		printf("FAIL stub %s closed stderr errno/ret (%d)\n", sym, err_after2);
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

static int check_cls(void *h, const void *fw_base, Class cls, NSString *name)
{
	int f = 0;
	const char *cn = [name UTF8String];
	char cs[128], ms[128];
	snprintf(cs, sizeof(cs), "OBJC_CLASS_$_%s", cn);
	snprintf(ms, sizeof(ms), "OBJC_METACLASS_$_%s", cn);
	void *cp = dlsym(h, cs);
	void *mp = dlsym(h, ms);
	if (cls == Nil || NSClassFromString(name) != cls || objc_getClass(cn) != cls ||
	    (Class)cp != cls || !same_image_and_name(cp, fw_base, cs) ||
	    (Class)mp != object_getClass(cls) || !same_image_and_name(mp, fw_base, ms) ||
	    class_getSuperclass(cls) != [NSObject class]) {
		printf("FAIL class %s lookup/dladdr/super\n", cn);
		return 1;
	}
	unsigned int ivar_count = 0;
	Ivar *ivars = class_copyIvarList(cls, &ivar_count);
	free(ivars);
	if (ivar_count != 0) {
		printf("FAIL class %s ivar_count=%u exp=0\n", cn, ivar_count);
		++f;
	}

	id base = [[NSObject alloc] init];
	id inst = [[cls alloc] init];
	if (base == nil || inst == nil) {
		[base release]; [inst release];
		printf("FAIL class %s alloc/init\n", cn);
		return f + 1;
	}
	if (!sig_eq([cls methodSignatureForSelector:@selector(hash)],
		    [NSObject methodSignatureForSelector:@selector(hash)]) ||
	    !sig_eq([cls methodSignatureForSelector:@selector(isEqual:)],
		    [NSObject methodSignatureForSelector:@selector(isEqual:)]) ||
	    !sig_eq([inst methodSignatureForSelector:@selector(hash)],
		    [base methodSignatureForSelector:@selector(hash)]) ||
	    !sig_eq([inst methodSignatureForSelector:@selector(isEqual:)],
		    [base methodSignatureForSelector:@selector(isEqual:)])) {
		printf("FAIL class %s NSObject signature preservation\n", cn);
		++f;
	}

	int sfd = -1, pfd[2] = { -1, -1 };
	char buf[2048];
	if (capture_stderr_begin(&sfd, pfd) != 0) {
		printf("FAIL class %s NSObject stderr capture setup\n", cn);
		[base release]; [inst release];
		return f + 1;
	}
	NSUInteger hval = [inst hash];
	BOOL eq_self = [inst isEqual:inst];
	BOOL eq_base = [inst isEqual:base];
	(void)hval;
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0 ||
	    !eq_self || eq_base || strstr(buf, "Stub called:") != NULL) {
		printf("FAIL class %s NSObject behavior\n", cn);
		++f;
	}

	NSMethodSignature *csig = [cls methodSignatureForSelector:NSSelectorFromString(@"rdProbeUnknownClass")];
	NSMethodSignature *isig = [inst methodSignatureForSelector:NSSelectorFromString(@"rdProbeUnknownInst:")];
	if (csig == nil || [csig numberOfArguments] != 2 || strcmp([csig methodReturnType], "@") != 0 ||
	    isig == nil || [isig numberOfArguments] != 3 || strcmp([isig methodReturnType], "@") != 0 ||
	    strcmp([isig getArgumentTypeAtIndex:2], "@") != 0) {
		printf("FAIL class %s stub signature fallback\n", cn);
		++f;
	}

	char exp_cls[160], exp_inst[160];
	snprintf(exp_cls, sizeof(exp_cls), "+[%s rdProbeUnknownClass]", cn);
	snprintf(exp_inst, sizeof(exp_inst), "-[%s rdProbeUnknownInst]", cn);
	for (int iter = 0; iter < 4; ++iter) {
		@autoreleasepool {
			sfd = -1; pfd[0] = pfd[1] = -1;
			if (capture_stderr_begin(&sfd, pfd) != 0) {
				printf("FAIL class %s stderr capture setup\n", cn);
				[base release]; [inst release];
				return f + 1;
			}
			id cr = nil, ir = nil;
			@try {
				cr = [cls performSelector:NSSelectorFromString(@"rdProbeUnknownClass")];
				ir = [inst performSelector:NSSelectorFromString(@"rdProbeUnknownInst")];
			} @catch (NSException *e) {
				(void)capture_stderr_end(sfd, pfd, buf, sizeof(buf));
				printf("FAIL class %s threw %s\n", cn, [[e name] UTF8String]);
				[base release]; [inst release];
				return f + 1;
			}
			if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0 ||
			    cr != nil || ir != nil ||
			    strstr(buf, "Stub called:") == NULL ||
			    strstr(buf, exp_cls) == NULL ||
			    strstr(buf, exp_inst) == NULL) {
				printf("FAIL class %s forwarding iter=%d\n", cn, iter);
				++f;
				break;
			}
		}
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
		if (dladdr((const void *)[RDEstimate class], &fw) == 0 || fw.dli_fname == NULL) {
			printf("FAIL dladdr RDEstimate\n");
			return 1;
		}
		(void)dlerror();
		void *h = dlopen(fw.dli_fname, RTLD_LAZY | RTLD_NOLOAD);
		if (h == NULL || dlerror() != NULL) {
			printf("FAIL dlopen RegulatoryDomain.framework\n");
			return 1;
		}

		f += check_str(h, fw.dli_fbase, "kRDUpdateKeyCountryCodes", &kRDUpdateKeyCountryCodes, @"kRDUpdateKeyCountryCodes");
		f += check_str(h, fw.dli_fbase, "kRDUpdateKeyInDisputedArea", &kRDUpdateKeyInDisputedArea, @"kRDUpdateKeyInDisputedArea");
		f += check_str(h, fw.dli_fbase, "kRegulatoryDomainMontaraUpdateNotification", &kRegulatoryDomainMontaraUpdateNotification, @"com.apple.RegulatoryDomain.MontaraUpdateNotification");
		f += check_str(h, fw.dli_fbase, "kRegulatoryDomainUpdateNotification", &kRegulatoryDomainUpdateNotification, @"kRegulatoryDomainUpdateNotification");

		f += check_priority_int(h, fw.dli_fbase, "kRDPriorityGEOIP", &kRDPriorityGEOIP);
		f += check_priority_int(h, fw.dli_fbase, "kRDPriorityNearbyCellsMCC", &kRDPriorityNearbyCellsMCC);
		f += check_priority_int(h, fw.dli_fbase, "kRDPriorityServingCellMCC", &kRDPriorityServingCellMCC);
		f += check_priority_int(h, fw.dli_fbase, "kRDPrioritySingleLocation", &kRDPrioritySingleLocation);
		f += check_priority_int(h, fw.dli_fbase, "kRDPriorityWiFiAP", &kRDPriorityWiFiAP);

		f += check_c_stub(h, fw.dli_fbase, "RDClearCacheData", RDClearCacheData);
		f += check_c_stub(h, fw.dli_fbase, "RDForceCacheRecompute", RDForceCacheRecompute);
		f += check_c_stub(h, fw.dli_fbase, "RDKickstartDaemon", RDKickstartDaemon);
		f += check_c_stub(h, fw.dli_fbase, "RDSetCacheLockState", RDSetCacheLockState);
		f += check_c_stub(h, fw.dli_fbase, "RDTriggerUpdateToEligibilityEngine", RDTriggerUpdateToEligibilityEngine);
		f += check_c_stub(h, fw.dli_fbase, "RDUpdateCountryCodeFromMCC", RDUpdateCountryCodeFromMCC);
		f += check_c_stub(h, fw.dli_fbase, "RDUpdateCountryCodeFromPeer", RDUpdateCountryCodeFromPeer);
		f += check_c_stub(h, fw.dli_fbase, "RDUpdateCountryCodeFromPeerInfo", RDUpdateCountryCodeFromPeerInfo);
		f += check_c_stub(h, fw.dli_fbase, "RDUpdateCountryCodeFromWiFiAPs", RDUpdateCountryCodeFromWiFiAPs);
		f += check_c_stub(h, fw.dli_fbase, "RDUpdateCountryCodeInfoFromLocation", RDUpdateCountryCodeInfoFromLocation);
		f += check_c_stub(h, fw.dli_fbase, "RDUpdateCountryCodesFromGeoIP", RDUpdateCountryCodesFromGeoIP);
		f += check_c_stub(h, fw.dli_fbase, "RDUpdateCountryCodesFromLocation", RDUpdateCountryCodesFromLocation);
		f += check_c_stub(h, fw.dli_fbase, "RDUpdateCountryCodesFromNearbyCells", RDUpdateCountryCodesFromNearbyCells);
		f += check_c_stub(h, fw.dli_fbase, "RDUpdateCountryCodesFromPeer", RDUpdateCountryCodesFromPeer);
		f += check_c_stub(h, fw.dli_fbase, "RDUpdateCountryCodesFromServingCell", RDUpdateCountryCodesFromServingCell);
		f += check_c_stub(h, fw.dli_fbase, "RDUpdateCountryCodesFromWiFiAPs", RDUpdateCountryCodesFromWiFiAPs);

		f += check_cls(h, fw.dli_fbase, [RDCachedData class], @"RDCachedData");
		f += check_cls(h, fw.dli_fbase, [RDEstimate class], @"RDEstimate");
		f += check_cls(h, fw.dli_fbase, [RDStatusShareWrapper class], @"RDStatusShareWrapper");

		dlclose(h);
		if (f != 0) { printf("FAIL RegulatoryDomain: %d failure(s)\n", f); return 1; }
		printf("PASS RegulatoryDomain: Darling stub contract ok (Rung 6, NOT macOS semantics)\n");
		return 0;
	}
}
