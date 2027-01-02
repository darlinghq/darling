// CFLAGS: -Isrc/private-frameworks/OAuth/include -framework Foundation -F/System/Library/PrivateFrameworks -framework OAuth -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the Darling stub contract for OAuth.framework (MRC, Rung 6,
   NOT macOS OAuth 1.0 signing semantics). */

#import <OAuth/OAuth.h>
#include <dlfcn.h>
#include <errno.h>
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

static int same_image(const void *addr, const void *fw_base)
{
	Dl_info di;
	memset(&di, 0, sizeof(di));
	return addr != NULL && dladdr(addr, &di) != 0 && di.dli_fbase == fw_base;
}

static int check_str(void *h, const void *fw_base, const char *sym,
		     NSString *const *addr, NSString *exp)
{
	NSString *const *p = (NSString *const *)dlsym(h, sym);
	if (addr == NULL || *addr == nil || ![*addr isEqualToString:exp] ||
	    p != addr || *p != *addr || !same_image(p, fw_base)) {
		printf("FAIL string %s\n", sym);
		return 1;
	}
	return 0;
}

static int check_ivars(void *h, const void *fw_base, Class cls, const char *cn,
		       const char *const *names, size_t count, size_t inst_size)
{
	int f = 0;
	ptrdiff_t seen[4] = { -1, -1, -1, -1 };
	for (size_t i = 0; i < count; ++i) {
		char sym[128];
		snprintf(sym, sizeof(sym), "OBJC_IVAR_$_%s.%s", cn, names[i]);
		const void *p = dlsym(h, sym);
		Ivar iv = class_getInstanceVariable(cls, names[i]);
		if (p == NULL || iv == NULL || !same_image(p, fw_base)) {
			printf("FAIL ivar %s lookup/dladdr\n", sym);
			++f;
			continue;
		}
		ptrdiff_t off = ivar_getOffset(iv);
#if __OBJC2__
		if (*(const int32_t *)p != (int32_t)off) {
			printf("FAIL ivar %s offset mismatch (%d != %td)\n",
			       sym, *(const int32_t *)p, off);
			++f;
		}
#endif
		if (off < 8 || (size_t)off >= inst_size || (off % 8) != 0) {
			printf("FAIL ivar %s bounds/align (%td)\n", sym, off);
			++f;
		}
		for (size_t j = 0; j < i; ++j) {
			if (seen[j] == off) {
				printf("FAIL ivar %s duplicate offset %td\n", sym, off);
				++f;
			}
		}
		seen[i] = off;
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

static int check_cls(void *h, const void *fw_base, Class cls, NSString *name,
		     size_t exp_size, const char *const *ivars, size_t ivar_count)
{
	int f = 0;
	const char *cn = [name UTF8String];
	char cs[128], ms[128];
	snprintf(cs, sizeof(cs), "OBJC_CLASS_$_%s", cn);
	snprintf(ms, sizeof(ms), "OBJC_METACLASS_$_%s", cn);
	void *cp = dlsym(h, cs);
	void *mp = dlsym(h, ms);
	if (cls == Nil || NSClassFromString(name) != cls ||
	    (Class)cp != cls || !same_image(cp, fw_base) ||
	    (Class)mp != object_getClass(cls) || !same_image(mp, fw_base) ||
	    class_getSuperclass(cls) != [NSObject class]) {
		printf("FAIL class %s lookup/dladdr/super\n", cn);
		return 1;
	}
	size_t actual_size = class_getInstanceSize(cls);
	if (actual_size != exp_size) {
		printf("FAIL class %s instanceSize=%zu exp=%zu\n", cn, actual_size, exp_size);
		++f;
	}
	f += check_ivars(h, fw_base, cls, cn, ivars, ivar_count, exp_size);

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
	NSMethodSignature *csig = [cls methodSignatureForSelector:NSSelectorFromString(@"oauthProbeUnknownClass")];
	NSMethodSignature *isig = [inst methodSignatureForSelector:NSSelectorFromString(@"oauthProbeUnknownInst:")];
	if (csig == nil || [csig numberOfArguments] != 2 || strcmp([csig methodReturnType], "@") != 0 ||
	    isig == nil || [isig numberOfArguments] != 3 || strcmp([isig methodReturnType], "@") != 0 ||
	    strcmp([isig getArgumentTypeAtIndex:2], "@") != 0) {
		printf("FAIL class %s stub signature fallback\n", cn);
		++f;
	}
	int sfd = -1, pfd[2] = { -1, -1 };
	char buf[1024];
	if (capture_stderr_begin(&sfd, pfd) != 0) {
		printf("FAIL class %s stderr capture setup\n", cn);
		[base release]; [inst release];
		return f + 1;
	}
	id cr = nil, ir = nil;
	@try {
		cr = [cls performSelector:NSSelectorFromString(@"oauthProbeUnknownClass")];
		ir = [inst performSelector:NSSelectorFromString(@"oauthProbeUnknownInst")];
	} @catch (NSException *e) {
		(void)capture_stderr_end(sfd, pfd, buf, sizeof(buf));
		printf("FAIL class %s threw %s\n", cn, [[e name] UTF8String]);
		[base release]; [inst release];
		return f + 1;
	}
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0 ||
	    cr != nil || ir != nil ||
	    strstr(buf, "Stub called:") == NULL ||
	    strstr(buf, "oauthProbeUnknownClass") == NULL ||
	    strstr(buf, "oauthProbeUnknownInst") == NULL) {
		printf("FAIL class %s forwarding\n", cn);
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
		if (dladdr((const void *)[OACredential class], &fw) == 0 || fw.dli_fname == NULL) {
			printf("FAIL dladdr OACredential\n");
			return 1;
		}
		(void)dlerror();
		void *h = dlopen(fw.dli_fname, RTLD_LAZY | RTLD_NOLOAD);
		if (h == NULL || dlerror() != NULL) {
			printf("FAIL dlopen OAuth.framework\n");
			return 1;
		}
		f += check_str(h, fw.dli_fbase, "OAAuthTokenKey", &OAAuthTokenKey, @"oauth_token");
		f += check_str(h, fw.dli_fbase, "OAConsumerKeyKey", &OAConsumerKeyKey, @"oauth_consumer_key");
		f += check_str(h, fw.dli_fbase, "OANonceKey", &OANonceKey, @"oauth_nonce");
		f += check_str(h, fw.dli_fbase, "OASignatureKey", &OASignatureKey, @"oauth_signature");
		f += check_str(h, fw.dli_fbase, "OASignatureMethodKey", &OASignatureMethodKey, @"oauth_signature_method");
		f += check_str(h, fw.dli_fbase, "OATimestampKey", &OATimestampKey, @"oauth_timestamp");
		f += check_str(h, fw.dli_fbase, "OAVersionKey", &OAVersionKey, @"oauth_version");

		const void *vp = dlsym(h, "oauth_version");
		if (vp == NULL || vp != (const void *)&oauth_version || !same_image(vp, fw.dli_fbase)) {
			printf("FAIL oauth_version lookup/dladdr\n");
			++f;
		}

		static const char *const cred_ivars[] = {
			"_consumerKey", "_consumerSecret", "_oauthToken", "_oauthTokenSecret"
		};
		static const char *const signer_ivars[] = {
			"_credential", "_signatureMethod"
		};
		f += check_cls(h, fw.dli_fbase, [OACredential class], @"OACredential", 40, cred_ivars, 4);
		f += check_cls(h, fw.dli_fbase, [OAHMAC_SHA1Signer class], @"OAHMAC_SHA1Signer", 8, NULL, 0);
		f += check_cls(h, fw.dli_fbase, [OAPlainTextSigner class], @"OAPlainTextSigner", 8, NULL, 0);
		f += check_cls(h, fw.dli_fbase, [OAURLRequestSigner class], @"OAURLRequestSigner", 24, signer_ivars, 2);

		dlclose(h);
		if (f != 0) { printf("FAIL OAuth: %d failure(s)\n", f); return 1; }
		printf("PASS OAuth: Darling stub contract ok (Rung 6, NOT macOS semantics)\n");
		return 0;
	}
}
