// CFLAGS: -Isrc/private-frameworks/BiometricKit/include -fno-objc-arc -framework Foundation -F/System/Library/PrivateFrameworks -framework BiometricKit -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the Darling stub contract for BiometricKit.framework (LP64, MRC,
   Rung 6, NOT macOS biometric matching, enrollment, sensor, or XPC semantics). */

#if !defined(__LP64__)
#error "biometrickit.m requires LP64 (64-bit architecture)"
#endif

#import <BiometricKit/BiometricKit.h>
#include <dlfcn.h>
#include <errno.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "biometrickit.m must be compiled with MRC (-fno-objc-arc)"
#endif

typedef void *(*bk_stub_fn_t)(void);

struct StrCase { const char *sym; NSString *const *addr; const char *exp; };
struct FnCase { const char *sym; const void *addr; };
struct ClsCase { const char *name; const char *super_name; };

static int dup2_eintr(int oldfd, int newfd)
{
	int rc;
	do { rc = dup2(oldfd, newfd); } while (rc < 0 && errno == EINTR);
	return rc;
}

static int capture_begin(int *saved_fd, int pfd[2])
{
	*saved_fd = -1;
	pfd[0] = pfd[1] = -1;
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

static int capture_end(int *saved_fd, int pfd[2], char *buf, size_t buf_sz)
{
	size_t used = 0;
	int rc = 0;
	if (fflush(stderr) != 0) rc = -1;
	if (*saved_fd >= 0) {
		if (dup2_eintr(*saved_fd, STDERR_FILENO) < 0) rc = -1;
		close(*saved_fd); *saved_fd = -1;
	}
	if (pfd[1] >= 0) { close(pfd[1]); pfd[1] = -1; }
	if (pfd[0] >= 0) {
		while (buf != NULL && buf_sz > 1 && used + 1 < buf_sz) {
			ssize_t n = read(pfd[0], buf + used, buf_sz - 1 - used);
			if (n < 0 && errno == EINTR) continue;
			if (n < 0) { rc = -1; break; }
			if (n == 0) break;
			used += (size_t)n;
		}
		close(pfd[0]); pfd[0] = -1;
	}
	if (buf != NULL && buf_sz > 0) buf[used] = '\0';
	return rc;
}

static int ends_with(const char *s, const char *suffix)
{
	size_t sl = strlen(s), xl = strlen(suffix);
	return sl >= xl && strcmp(s + (sl - xl), suffix) == 0;
}

static int check_dladdr_sym(const void *addr, const void *fw_base, const char *sym)
{
	Dl_info di;
	memset(&di, 0, sizeof(di));
	if (addr == NULL || dladdr(addr, &di) == 0 || di.dli_fbase != fw_base) {
		printf("FAIL dladdr image %s\n", sym);
		return 1;
	}
	if (di.dli_sname == NULL || strcmp(di.dli_sname, sym) != 0) {
		printf("FAIL dladdr sname %s (got %s)\n", sym, di.dli_sname ? di.dli_sname : "NULL");
		return 1;
	}
	return 0;
}

static int sig_eq(NSMethodSignature *a, NSMethodSignature *b)
{
	if (a == nil || b == nil) return 0;
	if ([a numberOfArguments] != [b numberOfArguments]) return 0;
	if (strcmp([a methodReturnType], [b methodReturnType]) != 0) return 0;
	for (NSUInteger i = 0; i < [a numberOfArguments]; ++i) {
		if (strcmp([a getArgumentTypeAtIndex:i], [b getArgumentTypeAtIndex:i]) != 0) return 0;
	}
	return 1;
}

static int check_str(void *h, const void *fw_base, const struct StrCase *tc)
{
	NSString *const *p = (NSString *const *)dlsym(h, tc->sym);
	NSString *exp = [NSString stringWithUTF8String:tc->exp];
	if (tc->addr == NULL || *tc->addr == nil || ![*tc->addr isEqualToString:exp] ||
	    p != tc->addr || *p != *tc->addr) {
		printf("FAIL string %s\n", tc->sym);
		return 1;
	}
	return check_dladdr_sym(p, fw_base, tc->sym);
}

static int check_fn(void *h, const void *fw_base, const struct FnCase *tc)
{
	const void *p = dlsym(h, tc->sym);
	if (p == NULL || p != tc->addr) {
		printf("FAIL fn %s lookup/identity\n", tc->sym);
		return 1;
	}
	int f = check_dladdr_sym(p, fw_base, tc->sym);
	int sfd = -1, pfd[2] = { -1, -1 };
	char buf[512];
	if (capture_begin(&sfd, pfd) != 0) {
		printf("FAIL fn %s stderr capture setup\n", tc->sym);
		return f + 1;
	}
	void *ret = (void *)0x1;
	int after_errno = 0, threw = 0, cap_rc = -1;
	@try {
		errno = EIO;
		ret = ((bk_stub_fn_t)p)();
		after_errno = errno;
	} @catch (NSException *e) {
		printf("FAIL fn %s threw %s\n", tc->sym, [[e name] UTF8String]);
		threw = 1;
	} @finally {
		cap_rc = capture_end(&sfd, pfd, buf, sizeof(buf));
	}
	if (threw) return f + 1;
	if (cap_rc != 0) { printf("FAIL fn %s stderr capture end\n", tc->sym); ++f; }
	if (ret != NULL) { printf("FAIL fn %s returned %p\n", tc->sym, ret); ++f; }
	if (after_errno != EIO) { printf("FAIL fn %s errno %d != %d\n", tc->sym, after_errno, EIO); ++f; }
	if (strstr(buf, "Stub called:") == NULL || strstr(buf, tc->sym) == NULL) {
		printf("FAIL fn %s missing diagnostic\n", tc->sym);
		++f;
	}
	return f;
}

static int check_cls(void *h, const void *fw_base, const struct ClsCase *tc)
{
	int f = 0;
	char cs[128], ms[128];
	snprintf(cs, sizeof(cs), "OBJC_CLASS_$_%s", tc->name);
	snprintf(ms, sizeof(ms), "OBJC_METACLASS_$_%s", tc->name);
	NSString *ns_name = [NSString stringWithUTF8String:tc->name];
	NSString *ns_sup = [NSString stringWithUTF8String:tc->super_name];
	Class cls = objc_getClass(tc->name);
	Class sup = objc_getClass(tc->super_name);
	void *cp = dlsym(h, cs), *mp = dlsym(h, ms);
	if (cls == Nil || sup == Nil || NSClassFromString(ns_name) != cls ||
	    NSClassFromString(ns_sup) != sup || (Class)cp != cls ||
	    (Class)mp != object_getClass(cls) || class_getSuperclass(cls) != sup) {
		printf("FAIL class %s lookup/super %s\n", tc->name, tc->super_name);
		return 1;
	}
	f += check_dladdr_sym(cp, fw_base, cs);
	f += check_dladdr_sym(mp, fw_base, ms);

	unsigned int ivar_count = 0;
	Ivar *ivars = class_copyIvarList(cls, &ivar_count);
	if (ivars != NULL) free(ivars);
	if (ivar_count != 0) {
		printf("FAIL class %s ivar_count=%u\n", tc->name, ivar_count);
		++f;
	}

	id base = [[NSObject alloc] init], inst = [[cls alloc] init];
	if (base == nil || inst == nil) {
		[base release]; [inst release];
		printf("FAIL class %s alloc/init\n", tc->name);
		return f + 1;
	}

	int sfd = -1, pfd[2] = { -1, -1 }, cap_rc = -1, threw = 0, preserved_ok = 0;
	char buf[1024];
	if (capture_begin(&sfd, pfd) != 0) {
		printf("FAIL class %s preserved stderr capture setup\n", tc->name);
		[base release]; [inst release];
		return f + 1;
	}
	@try {
		preserved_ok =
			sig_eq([cls methodSignatureForSelector:@selector(hash)],
			       [NSObject methodSignatureForSelector:@selector(hash)]) &&
			sig_eq([cls methodSignatureForSelector:@selector(isEqual:)],
			       [NSObject methodSignatureForSelector:@selector(isEqual:)]) &&
			sig_eq([inst methodSignatureForSelector:@selector(hash)],
			       [base methodSignatureForSelector:@selector(hash)]) &&
			sig_eq([inst methodSignatureForSelector:@selector(isEqual:)],
			       [base methodSignatureForSelector:@selector(isEqual:)]) &&
			[inst isEqual:inst] && ![inst isEqual:base] && ([inst hash] == [inst hash]);
	} @catch (NSException *e) {
		printf("FAIL class %s preserved threw %s\n", tc->name, [[e name] UTF8String]);
		threw = 1;
	} @finally {
		cap_rc = capture_end(&sfd, pfd, buf, sizeof(buf));
	}
	if (threw || cap_rc != 0 || !preserved_ok || buf[0] != '\0') {
		printf("FAIL class %s NSObject preserved selectors\n", tc->name);
		++f;
	}

	NSMethodSignature *csig = [cls methodSignatureForSelector:NSSelectorFromString(@"bkProbeUnknownClass")];
	NSMethodSignature *isig = [inst methodSignatureForSelector:NSSelectorFromString(@"bkProbeUnknownInst:")];
	if (csig == nil || [csig numberOfArguments] != 2 || strcmp([csig methodReturnType], "@") != 0 ||
	    isig == nil || [isig numberOfArguments] != 3 || strcmp([isig methodReturnType], "@") != 0 ||
	    strcmp([isig getArgumentTypeAtIndex:2], "@") != 0) {
		printf("FAIL class %s stub signature fallback\n", tc->name);
		++f;
	}

	sfd = -1; pfd[0] = pfd[1] = -1; cap_rc = -1; threw = 0;
	id cr = (id)0x1, ir = (id)0x1;
	if (capture_begin(&sfd, pfd) != 0) {
		printf("FAIL class %s forwarding stderr capture setup\n", tc->name);
		[base release]; [inst release];
		return f + 1;
	}
	@try {
		cr = [cls performSelector:NSSelectorFromString(@"bkProbeUnknownClass")];
		ir = [inst performSelector:NSSelectorFromString(@"bkProbeUnknownInst")];
	} @catch (NSException *e) {
		printf("FAIL class %s forwarding threw %s\n", tc->name, [[e name] UTF8String]);
		threw = 1;
	} @finally {
		cap_rc = capture_end(&sfd, pfd, buf, sizeof(buf));
	}
	if (threw || cap_rc != 0 || cr != nil || ir != nil ||
	    strstr(buf, "Stub called:") == NULL ||
	    strstr(buf, "bkProbeUnknownClass") == NULL ||
	    strstr(buf, "bkProbeUnknownInst") == NULL) {
		printf("FAIL class %s forwarding\n", tc->name);
		++f;
	}
	[base release]; [inst release];
	return f;
}

static const struct StrCase kStrings[] = {
	{ "BKErrorDomain", &BKErrorDomain, "com.apple.BiometricKit" },
	{ "kBiometricKitEnrollProgressDetailExtendedComponentID", &kBiometricKitEnrollProgressDetailExtendedComponentID, "BKEPDExtendedComponentID" },
	{ "kBiometricKitEnrollProgressDetailMergedInComponents", &kBiometricKitEnrollProgressDetailMergedInComponents, "BKEPDMergedInComponents" },
	{ "kBiometricKitEnrollProgressDetailNewComponentID", &kBiometricKitEnrollProgressDetailNewComponentID, "BKEPDNewComponentID" },
	{ "kBiometricKitEnrollProgressDetailNewNodeCoordinates", &kBiometricKitEnrollProgressDetailNewNodeCoordinates, "BKEPDNewNodeCoordinates" },
	{ "kBiometricKitEnrollProgressDetailNewNodeID", &kBiometricKitEnrollProgressDetailNewNodeID, "BKEPDNewNodeID" },
	{ "kBiometricKitEnrollProgressDetailReason", &kBiometricKitEnrollProgressDetailReason, "BKEPDReason" },
	{ "kBiometricKitEnrollProgressDetailRedundantNode", &kBiometricKitEnrollProgressDetailRedundantNode, "BKEPDRedundantNode" },
	{ "kBiometricKitEnrollProgressDetailRemovedComponentID", &kBiometricKitEnrollProgressDetailRemovedComponentID, "BKEPDRemovedComponentID" },
	{ "kBiometricKitEnrollProgressDetailRemovedNodeID", &kBiometricKitEnrollProgressDetailRemovedNodeID, "BKEPDRemovedNodeID" },
	{ "kBiometricKitEnrollProgressDetailResultComponentID", &kBiometricKitEnrollProgressDetailResultComponentID, "BKEPDResultComponentID" },
	{ "kBiometricKitIdentityAccessoryKey", &kBiometricKitIdentityAccessoryKey, "BKIdentityAccessory" },
	{ "kBiometricKitIdentityAttributeKey", &kBiometricKitIdentityAttributeKey, "BKIdentityAttribute" },
	{ "kBiometricKitIdentityCreationTimeKey", &kBiometricKitIdentityCreationTimeKey, "BKIdentityCreationTime" },
	{ "kBiometricKitIdentityEntityKey", &kBiometricKitIdentityEntityKey, "BKIdentityEntityNumber" },
	{ "kBiometricKitIdentityFlagsKey", &kBiometricKitIdentityFlagsKey, "BKIdentityFlags" },
	{ "kBiometricKitIdentityMatchCountContinuousKey", &kBiometricKitIdentityMatchCountContinuousKey, "BKIdentityMatchCountContinuous" },
	{ "kBiometricKitIdentityMatchCountKey", &kBiometricKitIdentityMatchCountKey, "BKIdentityMatchCount" },
	{ "kBiometricKitIdentityNameKey", &kBiometricKitIdentityNameKey, "BKIdentityName" },
	{ "kBiometricKitIdentityTypeKey", &kBiometricKitIdentityTypeKey, "BKIdentityType" },
	{ "kBiometricKitIdentityUUIDKey", &kBiometricKitIdentityUUIDKey, "BKIdentityUUID" },
	{ "kBiometricKitIdentityUpdateCountKey", &kBiometricKitIdentityUpdateCountKey, "BKIdentityUpdateCount" },
	{ "kBiometricKitIdentityUserIDKey", &kBiometricKitIdentityUserIDKey, "BKIdentityUserID" },
	{ "kBiometricKitTemplateDetailLargestComponentArea", &kBiometricKitTemplateDetailLargestComponentArea, "BKTDLargestCompArea" },
	{ "kBiometricKitTemplateDetailLargestComponentNodes", &kBiometricKitTemplateDetailLargestComponentNodes, "BKTDLargestCompNodes" },
	{ "kBiometricKitTemplateDetailTotalArea", &kBiometricKitTemplateDetailTotalArea, "BKTDTotalArea" },
	{ "kBiometricKitTemplateDetailTotalNodes", &kBiometricKitTemplateDetailTotalNodes, "BKTDTotalNodes" },
	{ "kBiometricKitTemplateUpdated", &kBiometricKitTemplateUpdated, "BKTemplateUpdated" },
};

static const struct FnCase kFns[] = {
	{ "AppendCommentToPGM", (const void *)&AppendCommentToPGM },
	{ "BKLogCode", (const void *)&BKLogCode },
	{ "BKLogEvent", (const void *)&BKLogEvent },
	{ "LoadRawImageAsPGM", (const void *)&LoadRawImageAsPGM },
	{ "RIESAdd", (const void *)&RIESAdd },
	{ "RIESClear", (const void *)&RIESClear },
	{ "RIESDelete", (const void *)&RIESDelete },
	{ "RIESInit", (const void *)&RIESInit },
	{ "RIESLoad", (const void *)&RIESLoad },
	{ "RIESSave", (const void *)&RIESSave },
	{ "RIESUpdate", (const void *)&RIESUpdate },
	{ "SaveRawImageAsPGM", (const void *)&SaveRawImageAsPGM },
	{ "_BKLogEventOrCode", (const void *)&_BKLogEventOrCode },
	{ "absoluteToMiliseconds", (const void *)&absoluteToMiliseconds },
	{ "absoluteToNanoseconds", (const void *)&absoluteToNanoseconds },
	{ "dictionaryGetBool", (const void *)&dictionaryGetBool },
	{ "dictionaryGetData", (const void *)&dictionaryGetData },
	{ "dictionaryGetDouble", (const void *)&dictionaryGetDouble },
	{ "dictionaryGetInteger", (const void *)&dictionaryGetInteger },
	{ "getBootArgs", (const void *)&getBootArgs },
	{ "getCurrentUserID", (const void *)&getCurrentUserID },
	{ "getSensorPatchVersion", (const void *)&getSensorPatchVersion },
	{ "isEphemeralMultiUser", (const void *)&isEphemeralMultiUser },
	{ "isFaceIDPlatform", (const void *)&isFaceIDPlatform },
	{ "isInternalBuild", (const void *)&isInternalBuild },
	{ "isTouchIDPlatform", (const void *)&isTouchIDPlatform },
	{ "isTouchIDPlatformWithFailure", (const void *)&isTouchIDPlatformWithFailure },
	{ "localizeAbsolute", (const void *)&localizeAbsolute },
	{ "nanosecondsToAbsolute", (const void *)&nanosecondsToAbsolute },
	{ "rotateBitmap90Data16", (const void *)&rotateBitmap90Data16 },
	{ "rotateBitmap90Data8", (const void *)&rotateBitmap90Data8 },
	{ "roundMostSignificant", (const void *)&roundMostSignificant },
};

static const struct ClsCase kClasses[] = {
	{ "BKAccessory", "NSObject" }, { "BKAccessoryGroup", "NSObject" },
	{ "BKDefaults", "NSObject" }, { "BKDevice", "NSObject" },
	{ "BKDeviceDescriptor", "NSObject" }, { "BKDeviceManager", "NSObject" },
	{ "BKDevicePearl", "BKDevice" }, { "BKDeviceTouchID", "BKDevice" },
	{ "BKEnrollOperation", "BKOperation" }, { "BKEnrollPearlOperation", "BKEnrollOperation" },
	{ "BKEnrollPearlProgressInfo", "NSObject" }, { "BKEnrollPearlResultInfo", "BKEnrollResultInfo" },
	{ "BKEnrollResultInfo", "NSObject" }, { "BKEnrollTouchIDOperation", "BKEnrollOperation" },
	{ "BKExtendEnrollTouchIDOperation", "BKOperation" }, { "BKFaceDetectOperation", "BKPresenceDetectOperation" },
	{ "BKFaceDetectStateInfo", "NSObject" }, { "BKFaceOcclusionInfo", "NSObject" },
	{ "BKFaceWUPoseEligibilityInfo", "NSObject" }, { "BKFingerDetectOperation", "BKPresenceDetectOperation" },
	{ "BKIdentity", "NSObject" }, { "BKMatchEvent", "NSObject" },
	{ "BKMatchOperation", "BKOperation" }, { "BKMatchPearlOperation", "BKMatchOperation" },
	{ "BKMatchPearlResultInfo", "BKMatchResultInfo" }, { "BKMatchResultInfo", "NSObject" },
	{ "BKMatchTouchIDOperation", "BKMatchOperation" }, { "BKMotionDetectStateInfo", "NSObject" },
	{ "BKOperation", "NSObject" }, { "BKPresenceDetectOperation", "BKOperation" },
	{ "BKSystemProtectedConfiguration", "NSObject" }, { "BKUserProtectedConfiguration", "NSObject" },
	{ "BioUserDefaults", "NSObject" }, { "BiometricKit", "NSObject" },
	{ "BiometricKitAccessory", "NSObject" }, { "BiometricKitAccessoryGroup", "NSObject" },
	{ "BiometricKitEnrollProgressCoordinates", "NSObject" }, { "BiometricKitEnrollProgressInfo", "NSObject" },
	{ "BiometricKitEnrollProgressMergedComponent", "NSObject" }, { "BiometricKitIdentity", "NSObject" },
	{ "BiometricKitMatchInfo", "NSObject" }, { "BiometricKitTemplateInfo", "NSObject" },
	{ "BiometricKitXPCClient", "NSObject" }, { "BiometricKitXPCClientConnection", "NSObject" },
	{ "BiometricSupportTools", "NSObject" },
};

int main(void)
{
	@autoreleasepool {
		int f = 0;
		Dl_info fw;
		memset(&fw, 0, sizeof(fw));
		if (dladdr((const void *)&BKErrorDomain, &fw) == 0 || fw.dli_fname == NULL ||
		    !ends_with(fw.dli_fname, "/BiometricKit")) {
			printf("FAIL dladdr anchor BKErrorDomain\n");
			return 1;
		}
		(void)dlerror();
		void *h = dlopen(fw.dli_fname, RTLD_NOW | RTLD_LOCAL);
		if (h == NULL || dlerror() != NULL) {
			printf("FAIL dlopen BiometricKit.framework\n");
			return 1;
		}
		for (size_t i = 0; i < sizeof(kStrings) / sizeof(kStrings[0]); ++i) f += check_str(h, fw.dli_fbase, &kStrings[i]);
		for (size_t i = 0; i < sizeof(kFns) / sizeof(kFns[0]); ++i) f += check_fn(h, fw.dli_fbase, &kFns[i]);
		for (size_t i = 0; i < sizeof(kClasses) / sizeof(kClasses[0]); ++i) f += check_cls(h, fw.dli_fbase, &kClasses[i]);
		dlclose(h);
		if (f != 0) {
			printf("FAIL BiometricKit: %d failure(s)\n", f);
			return 1;
		}
		printf("PASS BiometricKit: Darling stub contract ok (150 symbols, Rung 6, NOT macOS semantics)\n");
		return 0;
	}
}
