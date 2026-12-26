// CFLAGS: -Isrc/private-frameworks/ARKitFoundation/include -framework Foundation -framework CoreFoundation -F/System/Library/PrivateFrameworks -framework ARKitFoundation -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#if !defined(__LP64__)
#error "arkitfoundation.m requires LP64"
#endif

/* Verifies the Darling stub contract for ARKitFoundation.framework (MRC, Rung 6).
 * NOT VERIFIED: real macOS ARKitFoundation.framework runtime semantics, C function
 * signatures/ABI, *GetSize return values, _ARGazeDataDictionaryClassesSet symbol
 * kind, version symbol values, struct layouts, and class ivars/methods/protocols
 * remain NOT VERIFIED. */

#import <ARKitFoundation/ARKitFoundation.h>
#include <dlfcn.h>
#include <errno.h>
#include <mach-o/loader.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "arkitfoundation_syms.h"

typedef void *(*arkitf_stub_fn_t)(void);

struct arkitf_stub_entry {
	const char *name;
	arkitf_stub_fn_t fn;
};

#define ARKITF_STUB_ROW(n) { #n, &n },
static const struct arkitf_stub_entry kStubFns[] = {
	ARKITF_FOR_EACH_STUB(ARKITF_STUB_ROW)
};
#undef ARKITF_STUB_ROW

static const size_t kStubCount = sizeof(kStubFns) / sizeof(kStubFns[0]);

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

static int has_suffix(const char *s, const char *suf)
{
	size_t sl = strlen(s), tl = strlen(suf);
	return sl >= tl && strcmp(s + sl - tl, suf) == 0;
}

static int check_macho(const void *fw_base)
{
	const struct mach_header_64 *mh = (const struct mach_header_64 *)fw_base;
	if (mh == NULL || mh->magic != MH_MAGIC_64) {
		printf("FAIL macho header magic\n");
		return 1;
	}
	const uint8_t *base = (const uint8_t *)(mh + 1);
	size_t off = 0;
	int has_id = 0, has_sig = 0, has_dysym = 0, other_deps = 0;
	uint32_t nextdefsym = 0;
	int seen[4] = { 0, 0, 0, 0 };
	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (off + sizeof(struct load_command) > mh->sizeofcmds) {
			printf("FAIL macho cmd bounds\n");
			return 1;
		}
		const struct load_command *lc = (const struct load_command *)(base + off);
		if (lc->cmdsize < sizeof(struct load_command) || off + lc->cmdsize > mh->sizeofcmds) {
			printf("FAIL macho cmdsize\n");
			return 1;
		}
		if (lc->cmd == LC_CODE_SIGNATURE) {
			has_sig = 1;
		} else if (lc->cmd == LC_DYSYMTAB) {
			const struct dysymtab_command *dt = (const struct dysymtab_command *)lc;
			if (lc->cmdsize < sizeof(*dt)) {
				printf("FAIL macho dysymtab size\n");
				return 1;
			}
			has_dysym++;
			nextdefsym = dt->nextdefsym;
		} else if (lc->cmd == LC_ID_DYLIB || lc->cmd == LC_LOAD_DYLIB) {
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (lc->cmdsize < sizeof(*dc) || dc->dylib.name.offset >= lc->cmdsize) {
				printf("FAIL macho dylib name bounds\n");
				return 1;
			}
			size_t max_len = lc->cmdsize - dc->dylib.name.offset;
			const char *name = (const char *)lc + dc->dylib.name.offset;
			if (strnlen(name, max_len) >= max_len) {
				printf("FAIL macho dylib name unterminated\n");
				return 1;
			}
			if (lc->cmd == LC_ID_DYLIB) {
				has_id = (dc->dylib.compatibility_version == 0x00010000U &&
					  dc->dylib.current_version == 0x00010000U);
			} else if (has_suffix(name, "/libSystem.B.dylib")) {
				seen[0]++;
			} else if (has_suffix(name, "/libobjc.A.dylib")) {
				seen[1]++;
			} else if (strstr(name, "/Foundation.framework/") != NULL) {
				seen[2]++;
			} else if (strstr(name, "/CoreFoundation.framework/") != NULL) {
				seen[3]++;
			} else {
				printf("FAIL unexpected LC_LOAD_DYLIB: %s\n", name);
				other_deps++;
			}
		} else if (lc->cmd == LC_LOAD_WEAK_DYLIB || lc->cmd == LC_REEXPORT_DYLIB ||
			   lc->cmd == LC_LAZY_LOAD_DYLIB || lc->cmd == LC_LOAD_UPWARD_DYLIB) {
			other_deps++;
		}
		off += lc->cmdsize;
	}
	int f = 0;
	if (!has_id) { printf("FAIL LC_ID_DYLIB version mismatch (expected 1.0.0/1.0.0)\n"); ++f; }
	if (!has_sig) { printf("FAIL missing LC_CODE_SIGNATURE\n"); ++f; }
	if (has_dysym != 1 || nextdefsym != 157) {
		printf("FAIL LC_DYSYMTAB count=%d nextdefsym=%u (expected 157)\n", has_dysym, nextdefsym);
		++f;
	}
	if (other_deps != 0 || seen[0] != 1 || seen[1] != 1 || seen[2] != 1 || seen[3] != 1) {
		printf("FAIL LC_LOAD_DYLIB set [%d,%d,%d,%d] other=%d\n",
		       seen[0], seen[1], seen[2], seen[3], other_deps);
		++f;
	}
	return f;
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

static int check_str(void *h, const void *fw_base, const char *sym,
		     NSString * const *addr, NSString *exp)
{
	NSString * const *p = (NSString * const *)dlsym(h, sym);
	if (addr == NULL || *addr == nil || ![*addr isEqualToString:exp] ||
	    p != addr || *p != *addr) {
		printf("FAIL string %s\n", sym);
		return 1;
	}
	return check_dladdr_sym(p, fw_base, sym);
}

static int check_stub_fn(void *h, const void *fw_base, const struct arkitf_stub_entry *e)
{
	int f = 0;
	const void *p = dlsym(h, e->name);
	if (p == NULL || p != (const void *)e->fn) {
		printf("FAIL stub fn %s lookup/identity\n", e->name);
		return 1;
	}
	f += check_dladdr_sym(p, fw_base, e->name);

	int sfd = -1, pfd[2] = { -1, -1 };
	char buf[512];
	if (capture_stderr_begin(&sfd, pfd) != 0) {
		printf("FAIL stub fn %s stderr capture setup\n", e->name);
		return f + 1;
	}
	errno = EIO;
	void *ret = e->fn();
	int after_errno = errno;
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0) {
		printf("FAIL stub fn %s stderr capture end\n", e->name);
		return f + 1;
	}
	if (ret != NULL) {
		printf("FAIL stub fn %s returned non-NULL %p\n", e->name, ret);
		++f;
	}
	if (after_errno != EIO) {
		printf("FAIL stub fn %s clobbered errno (%d != %d)\n", e->name, after_errno, EIO);
		++f;
	}
	if (strstr(buf, "Stub called:") == NULL || strstr(buf, e->name) == NULL) {
		printf("FAIL stub fn %s missing stderr diagnostic\n", e->name);
		++f;
	}
	return f;
}

static int check_stub_closed_stderr_errno(const struct arkitf_stub_entry *e)
{
	/* Force stderr write failure (EBADF) to prove errno save/restore is exercised. */
	if (fflush(stderr) != 0) {
		printf("FAIL stub fn %s fflush before closed stderr\n", e->name);
		return 1;
	}
	int saved_fd = dup(STDERR_FILENO);
	if (saved_fd < 0) {
		printf("FAIL stub fn %s dup stderr\n", e->name);
		return 1;
	}
	close(STDERR_FILENO);
	errno = EIO;
	void *ret = e->fn();
	int after_errno = errno;
	clearerr(stderr);
	if (dup2_eintr(saved_fd, STDERR_FILENO) < 0) {
		close(saved_fd);
		printf("FAIL stub fn %s restore stderr\n", e->name);
		return 1;
	}
	close(saved_fd);
	if (ret != NULL || after_errno != EIO) {
		printf("FAIL stub fn %s closed stderr ret=%p errno=%d (expected NULL/%d)\n",
		       e->name, ret, after_errno, EIO);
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
	if (cls == Nil || NSClassFromString(name) != cls ||
	    (Class)cp != cls || (Class)mp != object_getClass(cls) ||
	    class_getSuperclass(cls) != [NSObject class]) {
		printf("FAIL class %s lookup/super\n", cn);
		return 1;
	}
	f += check_dladdr_sym(cp, fw_base, cs);
	f += check_dladdr_sym(mp, fw_base, ms);

	unsigned int ivar_count = 0;
	Ivar *ivars = class_copyIvarList(cls, &ivar_count);
	if (ivars != NULL) free(ivars);
	if (ivar_count != 0) {
		printf("FAIL class %s unexpected ivar_count=%u\n", cn, ivar_count);
		++f;
	}

	id base = [[NSObject alloc] init];
	id inst = [[cls alloc] init];
	if (base == nil || inst == nil) {
		[base release];
		[inst release];
		printf("FAIL class %s alloc/init\n", cn);
		return f + 1;
	}

	int sfd = -1, pfd[2] = { -1, -1 };
	char buf[1024];
	if (capture_stderr_begin(&sfd, pfd) != 0) {
		printf("FAIL class %s preserved stderr capture setup\n", cn);
		[base release]; [inst release];
		return f + 1;
	}
	int preserved_ok =
		sig_eq([cls methodSignatureForSelector:@selector(hash)],
		       [NSObject methodSignatureForSelector:@selector(hash)]) &&
		sig_eq([cls methodSignatureForSelector:@selector(isEqual:)],
		       [NSObject methodSignatureForSelector:@selector(isEqual:)]) &&
		sig_eq([inst methodSignatureForSelector:@selector(hash)],
		       [base methodSignatureForSelector:@selector(hash)]) &&
		sig_eq([inst methodSignatureForSelector:@selector(isEqual:)],
		       [base methodSignatureForSelector:@selector(isEqual:)]) &&
		[inst isEqual:inst] && ![inst isEqual:base] && ([inst hash] == [inst hash]);
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0 ||
	    !preserved_ok || buf[0] != '\0') {
		printf("FAIL class %s NSObject preserved selectors\n", cn);
		++f;
	}

	NSMethodSignature *csig = [cls methodSignatureForSelector:NSSelectorFromString(@"arkitfProbeUnknownClass")];
	NSMethodSignature *isig = [inst methodSignatureForSelector:NSSelectorFromString(@"arkitfProbeUnknownInst:")];
	if (csig == nil || [csig numberOfArguments] != 2 || strcmp([csig methodReturnType], "@") != 0 ||
	    isig == nil || [isig numberOfArguments] != 3 || strcmp([isig methodReturnType], "@") != 0 ||
	    strcmp([isig getArgumentTypeAtIndex:2], "@") != 0) {
		printf("FAIL class %s stub signature fallback\n", cn);
		++f;
	}

	sfd = -1; pfd[0] = pfd[1] = -1;
	if (capture_stderr_begin(&sfd, pfd) != 0) {
		printf("FAIL class %s forwarding stderr capture setup\n", cn);
		[base release]; [inst release];
		return f + 1;
	}
	id cr = nil, ir = nil;
	@try {
		cr = [cls performSelector:NSSelectorFromString(@"arkitfProbeUnknownClass")];
		ir = [inst performSelector:NSSelectorFromString(@"arkitfProbeUnknownInst")];
	} @catch (NSException *e) {
		(void)capture_stderr_end(sfd, pfd, buf, sizeof(buf));
		printf("FAIL class %s threw %s\n", cn, [[e name] UTF8String]);
		[base release]; [inst release];
		return f + 1;
	}
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0 ||
	    cr != nil || ir != nil ||
	    strstr(buf, "Stub called:") == NULL ||
	    strstr(buf, "arkitfProbeUnknownClass") == NULL ||
	    strstr(buf, "arkitfProbeUnknownInst") == NULL) {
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
		if (dladdr((const void *)[ARClipOnSystemState class], &fw) == 0 ||
		    fw.dli_fname == NULL || strstr(fw.dli_fname, "ARKitFoundation.framework/") == NULL) {
			printf("FAIL dladdr ARClipOnSystemState\n");
			return 1;
		}
		(void)dlerror();
		void *h = dlopen(fw.dli_fname, RTLD_LAZY | RTLD_NOLOAD);
		if (h == NULL || dlerror() != NULL) {
			printf("FAIL dlopen ARKitFoundation.framework\n");
			return 1;
		}

		f += check_macho(fw.dli_fbase);
		f += check_str(h, fw.dli_fbase, "ARDeviceWornStatusResourceKey",
			       &ARDeviceWornStatusResourceKey, @"arkit/gaze/device_worn_status_key");
		f += check_str(h, fw.dli_fbase, "ARGazeCoachingResourceKey",
			       &ARGazeCoachingResourceKey, @"arkit/gaze/coaching_data_key");
		f += check_str(h, fw.dli_fbase, "ARGazeDataSharedResourceKey",
			       &ARGazeDataSharedResourceKey, @"gaze_data_shared_resource");

		const double *vnum = (const double *)dlsym(h, "ARKitFoundationVersionNumber");
		const unsigned char *vstr = (const unsigned char *)dlsym(h, "ARKitFoundationVersionString");
		if (vnum == NULL || vnum != &ARKitFoundationVersionNumber) {
			printf("FAIL ARKitFoundationVersionNumber lookup/identity\n"); ++f;
		} else {
			f += check_dladdr_sym(vnum, fw.dli_fbase, "ARKitFoundationVersionNumber");
		}
		if (vstr == NULL || vstr != ARKitFoundationVersionString) {
			printf("FAIL ARKitFoundationVersionString lookup/identity\n"); ++f;
		} else {
			f += check_dladdr_sym(vstr, fw.dli_fbase, "ARKitFoundationVersionString");
		}

		if (kStubCount != 138) { printf("FAIL stub count %zu != 138\n", kStubCount); ++f; }
		if (kStubCount > 0) {
			f += check_stub_closed_stderr_errno(&kStubFns[0]);
		}
		for (size_t i = 0; i < kStubCount; ++i) {
			f += check_stub_fn(h, fw.dli_fbase, &kStubFns[i]);
			for (size_t j = i + 1; j < kStubCount; ++j) {
				if (kStubFns[i].fn == kStubFns[j].fn) {
					printf("FAIL aliased stubs %s and %s\n", kStubFns[i].name, kStubFns[j].name);
					++f;
				}
			}
		}

		f += check_cls(h, fw.dli_fbase, [ARClipOnSystemState class], @"ARClipOnSystemState");
		f += check_cls(h, fw.dli_fbase, [ARGazeCalibrationPointResult class], @"ARGazeCalibrationPointResult");
		f += check_cls(h, fw.dli_fbase, [ARGazeEnrollmentFeedbackResult class], @"ARGazeEnrollmentFeedbackResult");
		f += check_cls(h, fw.dli_fbase, [ARGazeEnrollmentFixationCandidate class], @"ARGazeEnrollmentFixationCandidate");
		f += check_cls(h, fw.dli_fbase, [ARGazeEnrollmentFixationCandidateResult class], @"ARGazeEnrollmentFixationCandidateResult");
		f += check_cls(h, fw.dli_fbase, [ARGazeEnrollmentPointResult class], @"ARGazeEnrollmentPointResult");
		f += check_cls(h, fw.dli_fbase, [ARGazeValidationPointResult class], @"ARGazeValidationPointResult");

		dlclose(h);
		if (f != 0) {
			printf("FAIL ARKitFoundation: %d failure(s)\n", f);
			return 1;
		}
		printf("PASS ARKitFoundation: Darling stub contract ok (157 symbols, 4 deps, Rung 6, NOT VERIFIED macOS semantics)\n");
		return 0;
	}
}
