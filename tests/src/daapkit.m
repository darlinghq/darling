/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the Darling stub contract for DAAPKit.framework (MRC):
   - Rung 4 string constants (linked and dlsym identity/value)
   - Rung 4 ObjC classes (superclass NSObject, metaclass, 0 fabricated ivars)
   - Darling forwarding-stub contract on DKDAAPParser and DKDAAPWriter
   - Rung 6 C function stub contract (NULL return, errno preservation, stderr)
   This does NOT verify real macOS C function or ObjC runtime semantics. */

#import <DAAPKit/DAAPKit.h>
#include <dlfcn.h>
#include <errno.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef void *(*c_stub_fn)(void);

static int capture_stderr_begin(int *saved_fd, int pfd[2])
{
	if (fflush(stderr) != 0) {
		return -1;
	}
	*saved_fd = dup(STDERR_FILENO);
	if (*saved_fd < 0 || pipe(pfd) != 0) {
		if (*saved_fd >= 0) {
			close(*saved_fd);
			*saved_fd = -1;
		}
		return -1;
	}
	if (dup2(pfd[1], STDERR_FILENO) < 0) {
		close(pfd[0]);
		close(pfd[1]);
		close(*saved_fd);
		*saved_fd = -1;
		return -1;
	}
	return 0;
}

static void capture_stderr_end(int saved_fd, int pfd[2], char *buf, size_t buf_sz)
{
	size_t used = 0;
	fflush(stderr);
	dup2(saved_fd, STDERR_FILENO);
	close(saved_fd);
	close(pfd[1]);
	while (used + 1 < buf_sz) {
		ssize_t n = read(pfd[0], buf + used, buf_sz - 1 - used);
		if (n <= 0) {
			break;
		}
		used += (size_t)n;
	}
	buf[used] = '\0';
	close(pfd[0]);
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

static int check_stub_class(Class linked_cls, NSString *name)
{
	int failures = 0;
	Class cls_ns = NSClassFromString(name);
	Class cls_rt = objc_getClass([name UTF8String]);
	if (linked_cls == Nil || cls_ns != linked_cls || cls_rt != linked_cls) {
		printf("FAIL %s class lookup mismatch\n", [name UTF8String]);
		return 1;
	}
	if (!class_isMetaClass(object_getClass(linked_cls))) {
		printf("FAIL %s metaclass check\n", [name UTF8String]);
		++failures;
	}
	if (class_getSuperclass(linked_cls) != [NSObject class]) {
		printf("FAIL %s superclass is %s, expected NSObject\n",
			[name UTF8String], class_getName(class_getSuperclass(linked_cls)));
		++failures;
	}
	unsigned int ivar_count = 0;
	Ivar *ivars = class_copyIvarList(linked_cls, &ivar_count);
	if (ivars != NULL) {
		free(ivars);
	}
	if (ivar_count != 0) {
		printf("FAIL %s has %u fabricated ivars (expected 0)\n", [name UTF8String], ivar_count);
		++failures;
	}
	id inst = [[linked_cls alloc] init];
	if (inst == nil || ![inst isKindOfClass:linked_cls] || ![inst isKindOfClass:[NSObject class]]) {
		printf("FAIL [[%s alloc] init] check\n", [name UTF8String]);
		[inst release];
		return failures + 1;
	}

	SEL cls_sel = NSSelectorFromString(@"daapkitProbeUnknownClass");
	SEL inst_sel = NSSelectorFromString(@"daapkitProbeUnknownInstance");
	int saved_fd = -1;
	int pfd[2] = { -1, -1 };
	char buf[1024];
	id c_ret = nil;
	id i_ret = nil;
	if (capture_stderr_begin(&saved_fd, pfd) != 0) {
		printf("FAIL %s stderr capture setup\n", [name UTF8String]);
		[inst release];
		return failures + 1;
	}
	@try {
		c_ret = [linked_cls performSelector:cls_sel];
		i_ret = [inst performSelector:inst_sel];
	} @catch (NSException *exc) {
		capture_stderr_end(saved_fd, pfd, buf, sizeof(buf));
		printf("FAIL %s forwarding threw exception: %s\n", [name UTF8String], [[exc name] UTF8String]);
		[inst release];
		return failures + 1;
	}
	capture_stderr_end(saved_fd, pfd, buf, sizeof(buf));
	if (c_ret != nil || i_ret != nil) {
		printf("FAIL %s forwarding returned non-nil\n", [name UTF8String]);
		++failures;
	}
	if (strstr(buf, "Stub called:") == NULL ||
	    strstr(buf, "daapkitProbeUnknownClass") == NULL ||
	    strstr(buf, "daapkitProbeUnknownInstance") == NULL) {
		printf("FAIL %s forwarding missing stderr log (got: %s)\n", [name UTF8String], buf);
		++failures;
	}
	[inst release];
	return failures;
}

static int check_c_stub(const char *name, c_stub_fn static_fn)
{
	int failures = 0;
	static const int sentinels[] = { ENOENT, EINVAL };
	(void)dlerror();
	void *sym = dlsym(RTLD_DEFAULT, name);
	if (sym == NULL) {
		printf("FAIL dlsym %s returned NULL\n", name);
		return 1;
	}
	c_stub_fn fns[2] = { static_fn, (c_stub_fn)sym };
	for (size_t i = 0; i < 2; ++i) {
		int saved_fd = -1;
		int pfd[2] = { -1, -1 };
		char buf[512];
		if (capture_stderr_begin(&saved_fd, pfd) != 0) {
			printf("FAIL %s stderr capture setup\n", name);
			return failures + 1;
		}
		errno = sentinels[i];
		void *ret = fns[i]();
		int after_errno = errno;
		capture_stderr_end(saved_fd, pfd, buf, sizeof(buf));
		if (ret != NULL) {
			printf("FAIL %s returned non-NULL\n", name);
			++failures;
		}
		if (after_errno != sentinels[i]) {
			printf("FAIL %s modified errno (%d != %d)\n", name, after_errno, sentinels[i]);
			++failures;
		}
		if (strstr(buf, "DAAPKit") == NULL || strstr(buf, name) == NULL) {
			printf("FAIL %s missing stderr diagnostic (got: %s)\n", name, buf);
			++failures;
		}
	}
	return failures;
}

int main(void)
{
	@autoreleasepool {
		int failures = 0;
		printf("NOTE DAAPKit_test: verifies Darling stub contract only (Rung 6, NOT macOS semantics)\n");

		failures += check_string_const("DKDAAPParserErrorDomain", &DKDAAPParserErrorDomain, @"DKDAAPParserErrorDomain");
		failures += check_string_const("DKDAAPWriterErrorDomain", &DKDAAPWriterErrorDomain, @"DKDAAPWriterErrorDomain");
		failures += check_stub_class([DKDAAPParser class], @"DKDAAPParser");
		failures += check_stub_class([DKDAAPWriter class], @"DKDAAPWriter");
		failures += check_c_stub("DKParseUtilitiesCopyStringFromBytes", DKParseUtilitiesCopyStringFromBytes);
		failures += check_c_stub("NSStringFromDAAPCode", NSStringFromDAAPCode);
		failures += check_c_stub("NSStringFromDAAPValueType", NSStringFromDAAPValueType);

		if (failures != 0) {
			printf("FAIL DAAPKit: %d failure(s)\n", failures);
			return 1;
		}
		printf("PASS DAAPKit: Darling stub contract ok (Rung 6, NOT macOS semantics)\n");
		return 0;
	}
}
