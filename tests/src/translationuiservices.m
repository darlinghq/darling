/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the Darling stub contract for TranslationUIServices.framework (MRC):
   - Rung 4 string constants (linked and dlsym identity/value)
   - Rung 4 ObjC classes (exact immediate superclasses, metaclass, 0 fabricated ivars)
   - Darling forwarding-stub contract on all 3 classes
   This does NOT verify real macOS runtime semantics. */

#import <TranslationUIServices/TranslationUIServices.h>
#include <dlfcn.h>
#include <errno.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int capture_stderr_begin(int *saved_fd, int pfd[2])
{
	if (fflush(stderr) != 0) return -1;
	*saved_fd = dup(STDERR_FILENO);
	if (*saved_fd < 0 || pipe(pfd) != 0) {
		if (*saved_fd >= 0) { close(*saved_fd); *saved_fd = -1; }
		return -1;
	}
	if (dup2(pfd[1], STDERR_FILENO) < 0) {
		close(pfd[0]); close(pfd[1]); close(*saved_fd); *saved_fd = -1;
		return -1;
	}
	return 0;
}

static int capture_stderr_end(int saved_fd, int pfd[2], char *buf, size_t buf_sz)
{
	size_t used = 0;
	int rc = 0;
	fflush(stderr);
	if (dup2(saved_fd, STDERR_FILENO) < 0) rc = -1;
	close(saved_fd); close(pfd[1]);
	while (used + 1 < buf_sz) {
		ssize_t n = read(pfd[0], buf + used, buf_sz - 1 - used);
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) break;
		used += (size_t)n;
	}
	buf[used] = '\0';
	close(pfd[0]);
	return rc;
}

static int check_string_const(const char *sym_name, NSString *const *linked_addr, NSString *expected)
{
	int failures = 0;
	NSString *linked_val = (linked_addr != NULL) ? *linked_addr : nil;
	if (linked_val == nil || ![linked_val isEqualToString:expected] ||
	    strcmp([linked_val UTF8String], [expected UTF8String]) != 0) {
		printf("FAIL linked %s value mismatch\n", sym_name);
		++failures;
	}
	(void)dlerror();
	NSString *const *sym_ptr = (NSString *const *)dlsym(RTLD_DEFAULT, sym_name);
	if (sym_ptr == NULL || *sym_ptr == nil || ![*sym_ptr isEqualToString:expected]) {
		printf("FAIL dlsym %s value mismatch\n", sym_name);
		++failures;
	} else if (sym_ptr != linked_addr || *sym_ptr != linked_val) {
		printf("FAIL dlsym %s disagrees with linked symbol\n", sym_name);
		++failures;
	}
	return failures;
}

static int check_stub_class(Class linked_cls, NSString *name, Class expected_super)
{
	int failures = 0;
	const char *cname = [name UTF8String];
	Class cls_ns = NSClassFromString(name);
	Class cls_rt = objc_getClass(cname);
	if (linked_cls == Nil || cls_ns != linked_cls || cls_rt != linked_cls) {
		printf("FAIL %s class lookup mismatch\n", cname);
		return 1;
	}
	if (![NSStringFromClass(linked_cls) isEqualToString:name]) {
		printf("FAIL %s NSStringFromClass mismatch\n", cname);
		++failures;
	}
	char cls_sym[128];
	char meta_sym[128];
	snprintf(cls_sym, sizeof(cls_sym), "OBJC_CLASS_$_%s", cname);
	snprintf(meta_sym, sizeof(meta_sym), "OBJC_METACLASS_$_%s", cname);
	(void)dlerror();
	void *cls_ptr = dlsym(RTLD_DEFAULT, cls_sym);
	(void)dlerror();
	void *meta_ptr = dlsym(RTLD_DEFAULT, meta_sym);
	if (cls_ptr == NULL || (Class)cls_ptr != linked_cls || meta_ptr == NULL ||
	    (Class)meta_ptr != object_getClass(linked_cls) ||
	    !class_isMetaClass(object_getClass(linked_cls))) {
		printf("FAIL %s dlsym class/metaclass check\n", cname);
		++failures;
	}
	Class actual_super = class_getSuperclass(linked_cls);
	if (actual_super != expected_super) {
		printf("FAIL %s superclass is %s, expected %s\n", cname,
			actual_super ? class_getName(actual_super) : "(nil)",
			class_getName(expected_super));
		++failures;
	}
	unsigned int ivar_count = 0;
	Ivar *ivars = class_copyIvarList(linked_cls, &ivar_count);
	if (ivars != NULL) {
		free(ivars);
	}
	if (ivar_count != 0) {
		printf("FAIL %s has %u fabricated ivars (expected 0)\n", cname, ivar_count);
		++failures;
	}
	id inst = [[linked_cls alloc] init];
	if (inst == nil || ![inst isKindOfClass:linked_cls] || ![inst isKindOfClass:expected_super]) {
		printf("FAIL [[%s alloc] init] check\n", cname);
		[inst release];
		return failures + 1;
	}

	SEL cls_sel = NSSelectorFromString(@"ltuiProbeUnknownClass");
	SEL inst_sel = NSSelectorFromString(@"ltuiProbeUnknownInstance");
	int saved_fd = -1;
	int pfd[2] = { -1, -1 };
	char buf[1024];
	id c_ret = nil;
	id i_ret = nil;
	if (capture_stderr_begin(&saved_fd, pfd) != 0) {
		printf("FAIL %s stderr capture setup\n", cname);
		[inst release];
		return failures + 1;
	}
	@try {
		c_ret = [linked_cls performSelector:cls_sel];
		i_ret = [inst performSelector:inst_sel];
	} @catch (NSException *exc) {
		(void)capture_stderr_end(saved_fd, pfd, buf, sizeof(buf));
		printf("FAIL %s forwarding threw exception: %s\n", cname, [[exc name] UTF8String]);
		[inst release];
		return failures + 1;
	}
	if (capture_stderr_end(saved_fd, pfd, buf, sizeof(buf)) != 0) {
		printf("FAIL %s stderr restore\n", cname);
		++failures;
	}
	if (c_ret != nil || i_ret != nil) {
		printf("FAIL %s forwarding returned non-nil\n", cname);
		++failures;
	}
	if (strstr(buf, "Stub called:") == NULL ||
	    strstr(buf, "ltuiProbeUnknownClass") == NULL ||
	    strstr(buf, "ltuiProbeUnknownInstance") == NULL) {
		printf("FAIL %s forwarding missing stderr log (got: %s)\n", cname, buf);
		++failures;
	}
	[inst release];
	return failures;
}

int main(void)
{
	@autoreleasepool {
		int failures = 0;
		printf("NOTE TranslationUIServices_test: verifies Darling stub contract only (Rung 6, NOT macOS semantics)\n");

		failures += check_string_const("LTUIErrorDomain", &LTUIErrorDomain, @"TranslationUIServicesErrorDomain");
		failures += check_string_const("kLTUICPLIntervalIDParameterKey", &kLTUICPLIntervalIDParameterKey, @"CPLIntervalID");
		failures += check_string_const("kLTUIConsentDisplayOnlyParameterKey", &kLTUIConsentDisplayOnlyParameterKey, @"ConsentDisplayOnly");
		failures += check_string_const("kLTUIIgnoredAttributesParameterKey", &kLTUIIgnoredAttributesParameterKey, @"IgnoredAttributes");
		failures += check_string_const("kLTUIReplacementAvailableParameterKey", &kLTUIReplacementAvailableParameterKey, @"ReplacementAvailable");
		failures += check_string_const("kLTUISkipFirstUseParameterKey", &kLTUISkipFirstUseParameterKey, @"SkipFirstUse");
		failures += check_string_const("kLTUISourceLocaleParameterKey", &kLTUISourceLocaleParameterKey, @"SourceLocale");
		failures += check_string_const("kLTUISourceMetaParameterKey", &kLTUISourceMetaParameterKey, @"SourceMeta");
		failures += check_string_const("kLTUITargetLocaleParameterKey", &kLTUITargetLocaleParameterKey, @"TargetLocale");
		failures += check_string_const("kLTUIViewServiceProtocol", &kLTUIViewServiceProtocol, @"com.apple.private.translation-ui");

		failures += check_stub_class([LTUIExtensionVendorViewController class],
			@"LTUIExtensionVendorViewController", [NSServiceViewController class]);
		failures += check_stub_class([LTUISourceMeta class],
			@"LTUISourceMeta", [NSObject class]);
		failures += check_stub_class([LTUITranslationViewController class],
			@"LTUITranslationViewController", [NSViewController class]);

		if (failures != 0) {
			printf("FAIL TranslationUIServices: %d failure(s)\n", failures);
			return 1;
		}
		printf("PASS TranslationUIServices: Darling stub contract ok (Rung 6, NOT macOS semantics)\n");
		return 0;
	}
}
