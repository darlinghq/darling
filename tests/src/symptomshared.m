/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the Darling stub contract for SymptomShared.framework (MRC, Rung 6,
   NOT macOS network advice, prediction, bandit learning, or caching semantics). */

#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "symptomshared.m must be compiled with MRC (-fno-objc-arc)"
#endif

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

static void *lookup_sym(void *h, const void *fw_base, const char *sym, int *fails)
{
	(void)dlerror();
	void *p = dlsym(h, sym);
	const char *err = dlerror();
	if (err != NULL || p == NULL) {
		printf("FAIL dlsym %s: %s\n", sym, err ? err : "NULL");
		++(*fails);
		return NULL;
	}
	Dl_info di;
	memset(&di, 0, sizeof(di));
	if (dladdr(p, &di) == 0 || di.dli_fbase != fw_base || di.dli_saddr != p) {
		printf("FAIL dladdr %s (fbase=%p exp=%p saddr=%p p=%p)\n",
		       sym, di.dli_fbase, fw_base, di.dli_saddr, p);
		++(*fails);
		return NULL;
	}
	if (di.dli_sname == NULL || strcmp(di.dli_sname, sym) != 0) {
		printf("FAIL dladdr sname %s (got %s)\n", sym, di.dli_sname ? di.dli_sname : "NULL");
		++(*fails);
		return NULL;
	}
	return p;
}

static int check_str(void *h, const void *fw_base, const char *sym, NSString *expected)
{
	int f = 0;
	void *p = lookup_sym(h, fw_base, sym, &f);
	if (p == NULL) return f;
	NSString *value = nil;
	memcpy(&value, p, sizeof(value));
	if (value == nil || ![value isEqualToString:expected]) {
		printf("FAIL string %s (got %s, exp %s)\n",
		       sym, value ? [value UTF8String] : "(nil)", [expected UTF8String]);
		return f + 1;
	}
	return f;
}

static int check_zero_int(void *h, const void *fw_base, const char *sym)
{
	int f = 0;
	void *p = lookup_sym(h, fw_base, sym, &f);
	if (p == NULL) return f;
	int val = -1;
	memcpy(&val, p, sizeof(val));
	if (val != 0) {
		printf("FAIL placeholder %s not zero (got %d)\n", sym, val);
		return f + 1;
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

static int ends_with(const char *s, const char *suffix)
{
	if (s == NULL || suffix == NULL) return 0;
	size_t slen = strlen(s), suflen = strlen(suffix);
	return slen >= suflen && strcmp(s + slen - suflen, suffix) == 0;
}

static int check_class(void *h, const void *fw_base, const char *name, const char *super_name)
{
	int f = 0;
	Class cls = objc_getClass(name);
	Class exp_super = objc_getClass(super_name);
#if __OBJC2__
	char cls_sym[128], meta_sym[128];
	snprintf(cls_sym, sizeof(cls_sym), "OBJC_CLASS_$_%s", name);
	snprintf(meta_sym, sizeof(meta_sym), "OBJC_METACLASS_$_%s", name);

	void *cp = lookup_sym(h, fw_base, cls_sym, &f);
	void *mp = lookup_sym(h, fw_base, meta_sym, &f);
	if (cls == Nil || exp_super == Nil ||
	    (Class)cp != cls || (Class)mp != object_getClass(cls) ||
	    class_getSuperclass(cls) != exp_super) {
		printf("FAIL class %s identity/super (cls=%p cp=%p mp=%p super=%s)\n",
		       name, cls, cp, mp, super_name);
		return f + 1;
	}
#else
	(void)h;
	(void)fw_base;
	if (cls == Nil || exp_super == Nil || class_getSuperclass(cls) != exp_super) {
		printf("FAIL class %s lookup/super (cls=%p super=%s)\n",
		       name, cls, super_name);
		return f + 1;
	}
#endif

	id base = [[NSObject alloc] init];
	id inst = [[cls alloc] init];
	id inst2 = [[cls alloc] init];
	if (base == nil || inst == nil || inst2 == nil) {
		[base release];
		[inst release];
		[inst2 release];
		printf("FAIL class %s alloc/init\n", name);
		return f + 1;
	}

	int sfd = -1, pfd[2] = { -1, -1 };
	char buf[1024];
	if (capture_stderr_begin(&sfd, pfd) != 0) {
		printf("FAIL class %s preserved stderr capture setup\n", name);
		[base release];
		[inst release];
		[inst2 release];
		return f + 1;
	}
	int preserved_ok = 0;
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
			[inst isEqual:inst] &&
			![inst isEqual:inst2] &&
			![inst isEqual:base] &&
			([inst hash] == [inst hash]);
	} @catch (NSException *e) {
		(void)capture_stderr_end(sfd, pfd, buf, sizeof(buf));
		printf("FAIL class %s preserved threw %s\n", name, [[e name] UTF8String]);
		[base release];
		[inst release];
		[inst2 release];
		return f + 1;
	}
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0 ||
	    !preserved_ok || buf[0] != '\0') {
		printf("FAIL class %s preserved NSObject selectors\n", name);
		++f;
	}

	SEL unk_cls = NSSelectorFromString(@"ssProbeUnknownClass");
	SEL unk_inst = NSSelectorFromString(@"ssProbeUnknownInst");
	SEL unk_arg = NSSelectorFromString(@"ssProbeUnknownArg:");
	NSMethodSignature *csig = [cls methodSignatureForSelector:unk_cls];
	NSMethodSignature *isig = [inst methodSignatureForSelector:unk_arg];
	if (csig == nil || [csig numberOfArguments] != 2 || strcmp([csig methodReturnType], "@") != 0 ||
	    isig == nil || [isig numberOfArguments] != 3 || strcmp([isig methodReturnType], "@") != 0 ||
	    strcmp([isig getArgumentTypeAtIndex:2], "@") != 0) {
		printf("FAIL class %s stub signature fallback\n", name);
		++f;
	}

	sfd = -1;
	pfd[0] = pfd[1] = -1;
	if (capture_stderr_begin(&sfd, pfd) != 0) {
		printf("FAIL class %s forwarding stderr capture setup\n", name);
		[base release];
		[inst release];
		[inst2 release];
		return f + 1;
	}
	id cr = nil, ir = nil;
	@try {
		cr = [cls performSelector:unk_cls];
		ir = [inst performSelector:unk_inst];
	} @catch (NSException *e) {
		(void)capture_stderr_end(sfd, pfd, buf, sizeof(buf));
		printf("FAIL class %s threw %s\n", name, [[e name] UTF8String]);
		[base release];
		[inst release];
		[inst2 release];
		return f + 1;
	}
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0 ||
	    cr != nil || ir != nil ||
	    strstr(buf, "Stub called:") == NULL ||
	    strstr(buf, "ssProbeUnknownClass") == NULL ||
	    strstr(buf, "ssProbeUnknownInst") == NULL) {
		printf("FAIL class %s forwarding\n", name);
		++f;
	}

	[base release];
	[inst release];
	[inst2 release];
	return f;
}

int main(int argc, const char *argv[])
{
	@autoreleasepool {
		const char *path = "/System/Library/PrivateFrameworks/SymptomShared.framework/SymptomShared";
		if (argc > 1 && argv[1][0] != '\0') {
			path = argv[1];
		}

		/* F1: dlopen */
		(void)dlerror();
		void *h = dlopen(path, RTLD_NOW | RTLD_LOCAL);
		const char *err = dlerror();
		if (h == NULL || err != NULL) {
			printf("FAIL dlopen %s: %s\n", path, err ? err : "NULL");
			return 1;
		}

		void *anchor = dlsym(h, "kNWPVarModelAnalytics");
		Dl_info fw;
		memset(&fw, 0, sizeof(fw));
		if (anchor == NULL || dladdr(anchor, &fw) == 0 || fw.dli_fbase == NULL ||
		    !ends_with(fw.dli_fname, "/SymptomShared")) {
			printf("FAIL dladdr anchor kNWPVarModelAnalytics (fname=%s)\n",
			       fw.dli_fname ? fw.dli_fname : "NULL");
			dlclose(h);
			return 1;
		}

		int f = 0;

		/* F2, F3, F7, F8: 9 classes (and 9 metaclasses on ObjC2) */
		f += check_class(h, fw.dli_fbase, "FunctionalInterfaceUtils", "NSObject");
		f += check_class(h, fw.dli_fbase, "NWAppAdvice", "NSObject");
		f += check_class(h, fw.dli_fbase, "NWNetworkAdviceUpdate", "NSObject");
		f += check_class(h, fw.dli_fbase, "NWNetworkOfInterest", "NSObject");
		f += check_class(h, fw.dli_fbase, "NWNetworkPredictions", "NSObject");
		f += check_class(h, fw.dli_fbase, "NWPVar", "NSObject");
		f += check_class(h, fw.dli_fbase, "NWPVarBandit", "NWPVar");
		f += check_class(h, fw.dli_fbase, "NWPVarValueItem", "NSObject");
		f += check_class(h, fw.dli_fbase, "SFCache", "NSObject");

#if __OBJC2__
		/* F2, F4: 21 exported ivar symbols on NWNetworkOfInterest (no type/offset assertions) */
		static const char *const ivar_syms[] = {
			"OBJC_IVAR_$_NWNetworkOfInterest._considerAlternate",
			"OBJC_IVAR_$_NWNetworkOfInterest._considerAlternateUpdate",
			"OBJC_IVAR_$_NWNetworkOfInterest._customSignature",
			"OBJC_IVAR_$_NWNetworkOfInterest._discretionaryTrafficInvited",
			"OBJC_IVAR_$_NWNetworkOfInterest._flags",
			"OBJC_IVAR_$_NWNetworkOfInterest._functionalInterfaceType",
			"OBJC_IVAR_$_NWNetworkOfInterest._interface",
			"OBJC_IVAR_$_NWNetworkOfInterest._interfaceClass",
			"OBJC_IVAR_$_NWNetworkOfInterest._interfaceSubtype",
			"OBJC_IVAR_$_NWNetworkOfInterest._isAny",
			"OBJC_IVAR_$_NWNetworkOfInterest._isBuiltin",
			"OBJC_IVAR_$_NWNetworkOfInterest._isThinnedOut",
			"OBJC_IVAR_$_NWNetworkOfInterest._isTrafficEligible",
			"OBJC_IVAR_$_NWNetworkOfInterest._linkQuality",
			"OBJC_IVAR_$_NWNetworkOfInterest._powerCostDL",
			"OBJC_IVAR_$_NWNetworkOfInterest._powerCostUL",
			"OBJC_IVAR_$_NWNetworkOfInterest._predictions",
			"OBJC_IVAR_$_NWNetworkOfInterest._predictionsGeneratedAt",
			"OBJC_IVAR_$_NWNetworkOfInterest._scopedToLOI",
			"OBJC_IVAR_$_NWNetworkOfInterest._version",
			"OBJC_IVAR_$_NWNetworkOfInterest._willGetDiscretionaryTrafficInvites",
		};
		for (size_t i = 0; i < sizeof(ivar_syms) / sizeof(ivar_syms[0]); ++i) {
			(void)lookup_sym(h, fw.dli_fbase, ivar_syms[i], &f);
		}
#endif

		/* F2, F5: 8 NSString * const exports */
		f += check_str(h, fw.dli_fbase, "kNWPVarModelAnalytics", @"analytics");
		f += check_str(h, fw.dli_fbase, "kNWPVarModelEpsilonGreedyEpsilonDecayRate", @"kEpsilonDecayRate");
		f += check_str(h, fw.dli_fbase, "kNWPVarModelEpsilonGreedyEpsilonDecayedMinimumValue", @"kEpsilonDecayedMinimumValue");
		f += check_str(h, fw.dli_fbase, "kNWPVarModelEpsilonGreedyEpsilonValue", @"kEpsilonValue");
		f += check_str(h, fw.dli_fbase, "kNWPVarModelEpsilonGreedyLastRewardsRetained", @"kEpsilonLastRewards");
		f += check_str(h, fw.dli_fbase, "kNWPVarModelEpsilonGreedyResetAtNthPull", @"kEpsilonResetAt");
		f += check_str(h, fw.dli_fbase, "kNWPVarModelUpperConfidenceBoundConfidenceValue", @"kUCBConfidenceValue");
		f += check_str(h, fw.dli_fbase, "kNWPVarModelUpperConfidenceBoundResetAtNthPull", @"kUCBResetAt");

		/* F2, F6: 2 non-ObjC placeholder constants */
		f += check_zero_int(h, fw.dli_fbase, "kDarwinNotificationHasAlternateAdvice");
		f += check_zero_int(h, fw.dli_fbase, "kDarwinNotificationMaterialLinkQualityChange");

		if (dlclose(h) != 0) {
			const char *cerr = dlerror();
			printf("FAIL dlclose: %s\n", cerr ? cerr : "unknown");
			++f;
		}
		if (f != 0) {
			printf("FAIL SymptomShared: %d failure(s)\n", f);
			return 1;
		}
#if __OBJC2__
		printf("PASS SymptomShared: 49 exports, Darling stub contract ok (Rung 6, NOT macOS semantics)\n");
#else
		printf("PASS SymptomShared: non-ObjC2 Darling stub contract ok (Rung 6, NOT macOS semantics)\n");
#endif
		return 0;
	}
}
