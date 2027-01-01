/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the Darling stub contract for RevealCore.framework (MRC, Rung 6,
   NOT macOS RevealCore semantics). */

#import <RevealCore/RevealCore.h>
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

static int check_str(void *dlh, const char *sym, NSString *const *addr, NSString *exp)
{
	NSString *const *p = (NSString *const *)dlsym(dlh, sym);
	if (addr == NULL || *addr == nil || ![*addr isEqualToString:exp] ||
	    p != addr || *p != *addr) {
		printf("FAIL string %s\n", sym);
		return 1;
	}
	return 0;
}

static int check_cls(void *dlh, Class cls, NSString *name)
{
	int f = 0;
	const char *cn = [name UTF8String];
	if (cls == Nil || NSClassFromString(name) != cls ||
	    class_getSuperclass(cls) != [NSObject class]) {
		printf("FAIL class %s lookup/super\n", cn);
		return 1;
	}
#if __OBJC2__
	char cs[128], ms[128];
	snprintf(cs, sizeof(cs), "OBJC_CLASS_$_%s", cn);
	snprintf(ms, sizeof(ms), "OBJC_METACLASS_$_%s", cn);
	if ((Class)dlsym(dlh, cs) != cls ||
	    (Class)dlsym(dlh, ms) != object_getClass(cls)) {
		printf("FAIL class %s dlsym\n", cn);
		++f;
	}
#else
	(void)dlh;
#endif
	unsigned int ic = 0;
	Ivar *iv = class_copyIvarList(cls, &ic);
	if (iv != NULL) free(iv);
	if (ic != 0 || class_getInstanceSize(cls) != class_getInstanceSize([NSObject class])) {
		printf("FAIL class %s ivars=%u\n", cn, ic);
		++f;
	}
	id inst = [[cls alloc] init];
	if (inst == nil) { printf("FAIL class %s alloc/init\n", cn); return f + 1; }
	int sfd = -1, pfd[2] = { -1, -1 };
	char buf[1024];
	if (capture_stderr_begin(&sfd, pfd) != 0) { [inst release]; return f + 1; }
	id cr = nil, ir = nil;
	@try {
		cr = [cls performSelector:NSSelectorFromString(@"rvProbeUnknownClass")];
		ir = [inst performSelector:NSSelectorFromString(@"rvProbeUnknownInst")];
	} @catch (NSException *e) {
		(void)capture_stderr_end(sfd, pfd, buf, sizeof(buf));
		printf("FAIL class %s threw %s\n", cn, [[e name] UTF8String]);
		[inst release]; return f + 1;
	}
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0 ||
	    cr != nil || ir != nil ||
	    strstr(buf, "rvProbeUnknownClass") == NULL ||
	    strstr(buf, "rvProbeUnknownInst") == NULL) {
		printf("FAIL class %s forwarding\n", cn);
		++f;
	}
	[inst release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		int f = 0;
		Dl_info info;
		if (dladdr(&RevealCoreVersionNumber, &info) == 0 || info.dli_fname == NULL) {
			printf("FAIL dladdr RevealCore\n");
			return 1;
		}
		(void)dlerror();
		void *dlh = dlopen(info.dli_fname, RTLD_NOW);
		if (dlh == NULL) {
			printf("FAIL dlopen %s: %s\n", info.dli_fname, dlerror());
			return 1;
		}
		f += check_str(dlh, "RVContextTypeSceneThumbnailKey", &RVContextTypeSceneThumbnailKey, @"RVContextTypeSceneThumbnailKey");
		f += check_str(dlh, "RVReportAnIssueMetadataPreviewImage", &RVReportAnIssueMetadataPreviewImage, @"RVReportAnIssueMetadataPreviewImage");
		/* GUESS version symbol values matching DYLIB_CURRENT_VERSION 1.0.0. */
		if (RevealCoreVersionNumber != 1.0 ||
		    dlsym(dlh, "RevealCoreVersionNumber") != &RevealCoreVersionNumber ||
		    strcmp((const char *)RevealCoreVersionString, "@(#)PROGRAM:RevealCore\n") != 0 ||
		    dlsym(dlh, "RevealCoreVersionString") != RevealCoreVersionString) {
			printf("FAIL version symbols\n");
			++f;
		}
		f += check_cls(dlh, [RVDocumentContext class], @"RVDocumentContext");
		f += check_cls(dlh, [RVItem class], @"RVItem");
		f += check_cls(dlh, [RVQuery class], @"RVQuery");
		f += check_cls(dlh, [RVSelection class], @"RVSelection");
		dlclose(dlh);
		if (f != 0) { printf("FAIL RevealCore: %d failure(s)\n", f); return 1; }
		printf("PASS RevealCore: Darling stub contract ok (Rung 6, NOT macOS semantics)\n");
		return 0;
	}
}
