/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the Darling stub contract for ExchangeSyncExpress.framework (MRC,
   Rung 6, NOT macOS Exchange sync semantics). */

#import <ExchangeSyncExpress/ExchangeSyncExpress.h>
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

static int check_str(const char *sym, NSString *const *addr, NSString *exp)
{
	NSString *const *p = (NSString *const *)dlsym(RTLD_DEFAULT, sym);
	if (addr == NULL || *addr == nil || ![*addr isEqualToString:exp] ||
	    p != addr || *p != *addr) {
		printf("FAIL string %s\n", sym);
		return 1;
	}
	return 0;
}

static int check_cls(Class cls, NSString *name)
{
	int f = 0;
	const char *cn = [name UTF8String];
	char cs[128], ms[128];
	snprintf(cs, sizeof(cs), "OBJC_CLASS_$_%s", cn);
	snprintf(ms, sizeof(ms), "OBJC_METACLASS_$_%s", cn);
	if (cls == Nil || NSClassFromString(name) != cls ||
	    (Class)dlsym(RTLD_DEFAULT, cs) != cls ||
	    (Class)dlsym(RTLD_DEFAULT, ms) != object_getClass(cls) ||
	    class_getSuperclass(cls) != [NSObject class]) {
		printf("FAIL class %s lookup/super\n", cn);
		return 1;
	}
	unsigned int ic = 0;
	Ivar *iv = class_copyIvarList(cls, &ic);
	if (iv != NULL) free(iv);
	if (ic != 0) { printf("FAIL class %s ivars=%u\n", cn, ic); ++f; }

	id inst = [[cls alloc] init];
	if (inst == nil) { printf("FAIL class %s alloc/init\n", cn); return f + 1; }
	int sfd = -1, pfd[2] = { -1, -1 };
	char buf[1024];
	if (capture_stderr_begin(&sfd, pfd) != 0) { [inst release]; return f + 1; }
	id cr = nil, ir = nil;
	@try {
		cr = [cls performSelector:NSSelectorFromString(@"eseProbeUnknownClass")];
		ir = [inst performSelector:NSSelectorFromString(@"eseProbeUnknownInst")];
	} @catch (NSException *e) {
		(void)capture_stderr_end(sfd, pfd, buf, sizeof(buf));
		printf("FAIL class %s threw %s\n", cn, [[e name] UTF8String]);
		[inst release]; return f + 1;
	}
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0 ||
	    cr != nil || ir != nil ||
	    strstr(buf, "Stub called:") == NULL ||
	    strstr(buf, "eseProbeUnknownClass") == NULL ||
	    strstr(buf, "eseProbeUnknownInst") == NULL) {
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
		f += check_str("ESDCalendarDirectorySearchRecordType_Groups", &ESDCalendarDirectorySearchRecordType_Groups, @"Groups");
		f += check_str("ESDCalendarDirectorySearchRecordType_Locations", &ESDCalendarDirectorySearchRecordType_Locations, @"Locations");
		f += check_str("ESDCalendarDirectorySearchRecordType_Resources", &ESDCalendarDirectorySearchRecordType_Resources, @"Resources");
		f += check_str("ESDCalendarDirectorySearchRecordType_Users", &ESDCalendarDirectorySearchRecordType_Users, @"Users");
		f += check_str("ESErrorDomain", &ESErrorDomain, @"DAErrorDomain");
		f += check_str("kESDPortName", &kESDPortName, @"com.apple.exchange.exchangesyncd");
		f += check_str("kESExchangeAccountWipeOnly", &kESExchangeAccountWipeOnly, @"ESExchangeAccountWipeOnly");
		f += check_str("kESExchangeDeviceID", &kESExchangeDeviceID, @"ESExchangeDeviceID");
		f += check_str("kESExchangeUserEnrollmentMode", &kESExchangeUserEnrollmentMode, @"ESExchangeUserEnrollmentMode");
		f += check_str("kESMailChangeNotification", &kESMailChangeNotification, @"com.apple.exchangesyncd.ping");

		if (ExchangeSyncDaemonShutdownRequestNoteName == NULL ||
		    dlsym(RTLD_DEFAULT, "ExchangeSyncDaemonShutdownRequestNoteName") != &ExchangeSyncDaemonShutdownRequestNoteName ||
		    ExchangeSyncExpressVersionNumber != 1.0 ||
		    dlsym(RTLD_DEFAULT, "ExchangeSyncExpressVersionNumber") != &ExchangeSyncExpressVersionNumber ||
		    strcmp((const char *)ExchangeSyncExpressVersionString, "@(#)PROGRAM:ExchangeSyncExpress\n") != 0 ||
		    dlsym(RTLD_DEFAULT, "ExchangeSyncExpressVersionString") != ExchangeSyncExpressVersionString) {
			printf("FAIL note/version constants\n");
			++f;
		}

		f += check_cls([ESDAMContainerIDCacheKey class], @"ESDAMContainerIDCacheKey");
		f += check_cls([ESDConnection class], @"ESDConnection");
		f += check_cls([ESDownloadContext class], @"ESDownloadContext");
		f += check_cls([ESECalendarAvailabilityContext class], @"ESECalendarAvailabilityContext");
		f += check_cls([ESECalendarAvailabilitySpan class], @"ESECalendarAvailabilitySpan");
		f += check_cls([ESECalendarDirectorySearchContext class], @"ESECalendarDirectorySearchContext");
		f += check_cls([ESECalendarDirectorySearchResult class], @"ESECalendarDirectorySearchResult");
		f += check_cls([ESEGrantedDelegate class], @"ESEGrantedDelegate");
		f += check_cls([ESEGrantedDelegateContext class], @"ESEGrantedDelegateContext");
		f += check_cls([ESEGrantedDelegatesListContext class], @"ESEGrantedDelegatesListContext");
		f += check_cls([ESSharedCalendarContext class], @"ESSharedCalendarContext");

		int sfd = -1, pfd[2] = { -1, -1 };
		char buf[512];
		void *sym = dlsym(RTLD_DEFAULT, "ESECalendarAvailabilityTypeAsString");
		if (sym != (void *)&ESECalendarAvailabilityTypeAsString || capture_stderr_begin(&sfd, pfd) != 0) {
			printf("FAIL C stub lookup/capture\n");
			return 1;
		}
		errno = EILSEQ;
		void *ret = ESECalendarAvailabilityTypeAsString();
		int err_after = errno;
		if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0 ||
		    ret != NULL || err_after != EILSEQ ||
		    strstr(buf, "STUB: ExchangeSyncExpress: ESECalendarAvailabilityTypeAsString\n") == NULL) {
			printf("FAIL C stub contract\n");
			++f;
		}
		if (f != 0) { printf("FAIL ExchangeSyncExpress: %d failure(s)\n", f); return 1; }
		printf("PASS ExchangeSyncExpress: Darling stub contract ok (Rung 6, NOT macOS semantics)\n");
		return 0;
	}
}
