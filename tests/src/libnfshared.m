// CFLAGS: -framework Foundation
/* SPDX-License-Identifier: GPL-3.0-only */

#if !defined(__LP64__)
#error "libnfshared contract test requires LP64"
#endif

#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <mach-o/loader.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *const kDefaultPath = "/usr/lib/libnfshared.dylib";
static const uint32_t kExpectedVersion = 0x00010000u; /* 1.0.0 */
static const uint32_t kExpectedExports = 153u;

struct ClassExpectation {
	const char *name;
	const char *super_name;
};

static const struct ClassExpectation kClasses[] = {
	{ "NFAssertionCALogger", "NSObject" }, { "NFAssertionInternal", "NSObject" }, { "NFAssertionInternalWrapper", "NSObject" },
	{ "NFCALogger", "NSObject" }, { "NFCTKPollConfig", "NFReaderSessionPollConfig" }, { "NFCardSessionConfig", "NSObject" },
	{ "NFCommandAPDU", "NSObject" }, { "NFCoreNFCPollConfig", "NFReaderSessionPollConfig" }, { "NFExceptionsCALogger", "NSObject" },
	{ "NFGeneralStatisticsCALogger", "NSObject" }, { "NFLPCDStatisticsCALogger", "NSObject" }, { "NFLocation", "NSObject" },
	{ "NFMSEIParser", "NSObject" }, { "NFNSCheckedDecoder", "NSObject" }, { "NFNdefMessageInternal", "NSObject" },
	{ "NFNdefRecordInternal", "NSObject" }, { "NFPowerAssertion", "NSObject" }, { "NFPowerObserver", "NSObject" },
	{ "NFPreferenceObserver", "NSObject" }, { "NFReaderModeCardIngestionCALogger", "NSObject" }, { "NFReaderSessionConfig", "NSObject" },
	{ "NFReaderSessionPollConfig", "NSObject" }, { "NFResponseAPDU", "NSObject" }, { "NFRunScriptParametersInternal", "NSObject" },
	{ "NFServiceWhitelistChecker", "NSObject" }, { "NFTLV", "NSObject" }, { "NFTagInternal", "NSObject" },
	{ "NFTimer", "NSObject" }, { "NFVASPassConfig", "NSObject" }, { "NFXPCConnectionUserInfoDictionary", "NSObject" },
	{ "NFXPCEventPublisher", "NSObject" },
};

static const char *const kCFunctions[] = {
	"GetElapsedTimeInMillisecondsFromMachTime", "NFBuildVersion", "NFCreateWorkLoop", "NFDataAppend", "NFDataAppendBytes",
	"NFDataAsHexString", "NFDataCreateWithBytes", "NFDataCreateWithBytesNoCopy", "NFDataCreateWithFile", "NFDataCreateWithHexString",
	"NFDataCreateWithLength", "NFDataPrintAsHexString", "NFDataRelease", "NFDataRelinquishOwnership", "NFDataRetain",
	"NFDataScannerCreateWithData", "NFDataScannerEOF", "NFDataScannerRead", "NFDataScannerRead16", "NFDataScannerRead32",
	"NFDataScannerRead8", "NFDataScannerReadData", "NFDataScannerRelease", "NFDataScannerRetain", "NFDataToCFDataCreateOwnership",
	"NFGetOrCreateRootQueue", "NFGetProductType", "NFGetRootQueue", "NFGetThreadPriority", "NFIsChinaSku",
	"NFIsDarwinOS", "NFIsEUiccSupported", "NFIsInternalBuild", "NFIsNonRFDeviceWithLPMSupport", "NFIsProductType",
	"NFIsRestoreOS", "NFIsSEinOFFSupported", "NFIsSeashipSupported", "NFIsSimulator", "NFIsUIBuild",
	"NFLogGetLogger", "NFLogGetProcessNCIOnly", "NFLogSetLogger", "NFLogSetProcessNCIOnly", "NFPlatformShouldLimitAccessoryReaderTime",
	"NFPlatformShouldUseLookbackRestrictor", "NFProductAllowsWiredInDLMode", "NFProductCopyName", "NFProductHasB0LPKey", "NFProductHasModuleCal",
	"NFProductHasNFCRadio", "NFProductHasThermistor", "NFProductIsASMac", "NFProductIsBridge", "NFProductIsDevBoard",
	"NFProductIsMac", "NFProductIsNED", "NFProductIsPad", "NFProductIsPhone", "NFProductIsSIP",
	"NFProductIsVM", "NFProductIsVision", "NFProductIsWatch", "NFProductSupportsAC", "NFProductSupportsNFCReader",
	"NFSetThreadPriority", "NFSharedDumpTransport", "NFSharedLogGetLogger", "NFSharedLogTransport", "NFSharedMiddlewareSignpostLog",
	"NFSharedSignpostLog", "NFSimulateCrash", "NFThermalMonitorProvidedBySMC", "NF_isFeatureSupported", "TLVCreateWithData",
	"TLVCreateWithDataMixed", "TLVCreateWithFirstChild", "TLVCreateWithValue", "TLVRelease", "TLVRetain",
	"ValidateAPDUWithAIDAllowList", "postAnalyticsFlcTrimmingErrorEvent", "postAnalyticsHardwareExceptionEvent", "postAnalyticsMainSERemovedEvent", "postAnalyticsMiddlewareExceptionEvent",
	"postAnalyticsTxLdoErrorEvent", "postAnalyticsTxLdoOverCurrentErrorEvent", "postCADynamicRFChangedEvent", "resetCALoadStackExceptionCount",
};

static int has_suffix(const char *str, const char *suffix)
{
	if (!str || !suffix) return 0;
	size_t slen = strlen(str), xlen = strlen(suffix);
	return slen >= xlen && strcmp(str + (slen - xlen), suffix) == 0;
}

static int dup2_eintr(int oldfd, int newfd)
{
	int rc;
	do { rc = dup2(oldfd, newfd); } while (rc < 0 && errno == EINTR);
	return rc;
}

static void *lookup_sym(void *handle, const char *name, int *failures)
{
	(void)dlerror();
	void *sym = dlsym(handle, name);
	const char *err = dlerror();
	if (err || !sym) {
		fprintf(stderr, "FAIL: dlsym(%s): %s\n", name, err ? err : "NULL");
		(*failures)++;
		return NULL;
	}
	return sym;
}

static const char *dylib_cmd_name(const struct load_command *lc, int *ok)
{
	*ok = 0;
	if (lc->cmdsize < sizeof(struct dylib_command)) return NULL;
	const struct dylib_command *dc = (const struct dylib_command *)lc;
	uint32_t name_off = dc->dylib.name.offset;
	if (name_off < sizeof(struct dylib_command) || name_off >= dc->cmdsize) return NULL;
	const char *name = (const char *)dc + name_off;
	size_t avail = dc->cmdsize - name_off;
	if (strnlen(name, avail) == avail) return NULL;
	*ok = 1;
	return name;
}

static void check_macho(const Dl_info *info, int *failures)
{
	if (!info->dli_fbase || !info->dli_fname) {
		fprintf(stderr, "FAIL: dladdr returned NULL base or fname\n");
		(*failures)++;
		return;
	}
	if (!has_suffix(info->dli_fname, "/libnfshared.dylib")) {
		fprintf(stderr, "FAIL: dli_fname suffix mismatch: %s\n", info->dli_fname);
		(*failures)++;
	}
	const struct mach_header_64 *mh = (const struct mach_header_64 *)info->dli_fbase;
	if (mh->magic != MH_MAGIC_64) {
		fprintf(stderr, "FAIL: unexpected Mach-O magic 0x%x\n", mh->magic);
		(*failures)++;
		return;
	}
	int fd = open(info->dli_fname, O_RDONLY);
	if (fd < 0) {
		fprintf(stderr, "FAIL: open(%s) failed errno=%d\n", info->dli_fname, errno);
		(*failures)++;
		return;
	}
	struct stat st;
	if (fstat(fd, &st) != 0) {
		int saved_errno = errno;
		close(fd);
		fprintf(stderr, "FAIL: fstat(%s) failed errno=%d\n", info->dli_fname, saved_errno);
		(*failures)++;
		return;
	}
	close(fd);
	if (st.st_size < (off_t)sizeof(*mh)) {
		fprintf(stderr, "FAIL: short file(%s) size=%lld\n", info->dli_fname, (long long)st.st_size);
		(*failures)++;
		return;
	}
	if (mh->sizeofcmds > (size_t)st.st_size - sizeof(*mh)) {
		fprintf(stderr, "FAIL: sizeofcmds=%u exceeds file bound %zu\n",
			mh->sizeofcmds, (size_t)st.st_size - sizeof(*mh));
		(*failures)++;
		return;
	}

	const uint8_t *cmds = (const uint8_t *)(mh + 1);
	uint32_t off = 0;
	int id_n = 0, dysym_n = 0, sig_n = 0, forb_n = 0;
	int load_n = 0, sys_n = 0, objc_n = 0, fnd_n = 0, cf_n = 0;

	for (uint32_t i = 0; i < mh->ncmds; i++) {
		if (off > mh->sizeofcmds || mh->sizeofcmds - off < sizeof(struct load_command)) {
			fprintf(stderr, "FAIL: truncated load_command idx=%u off=%u\n", i, off);
			(*failures)++;
			return;
		}
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || (lc->cmdsize & 7u) != 0 ||
		    lc->cmdsize > mh->sizeofcmds - off) {
			fprintf(stderr, "FAIL: bad cmdsize=%u idx=%u off=%u sizeofcmds=%u\n",
				lc->cmdsize, i, off, mh->sizeofcmds);
			(*failures)++;
			return;
		}
		if (lc->cmd == LC_ID_DYLIB) {
			int ok = 0;
			const char *name = dylib_cmd_name(lc, &ok);
			id_n++;
			if (!ok) {
				fprintf(stderr, "FAIL: malformed LC_ID_DYLIB\n");
				(*failures)++;
			} else {
				const struct dylib_command *dc = (const struct dylib_command *)lc;
				if (!has_suffix(name, "/libnfshared.dylib") ||
				    dc->dylib.compatibility_version != kExpectedVersion ||
				    dc->dylib.current_version != kExpectedVersion) {
					fprintf(stderr, "FAIL: LC_ID_DYLIB name=%s compat=0x%x cur=0x%x\n",
						name, dc->dylib.compatibility_version, dc->dylib.current_version);
					(*failures)++;
				}
			}
		} else if (lc->cmd == LC_DYSYMTAB) {
			dysym_n++;
			if (lc->cmdsize < sizeof(struct dysymtab_command)) {
				fprintf(stderr, "FAIL: truncated LC_DYSYMTAB\n");
				(*failures)++;
			} else if (((const struct dysymtab_command *)lc)->nextdefsym != kExpectedExports) {
				fprintf(stderr, "FAIL: LC_DYSYMTAB nextdefsym=%u expected=%u\n",
					((const struct dysymtab_command *)lc)->nextdefsym, kExpectedExports);
				(*failures)++;
			}
		} else if (lc->cmd == LC_CODE_SIGNATURE) {
			sig_n++;
		} else if (lc->cmd == LC_LOAD_DYLIB) {
			int ok = 0;
			const char *name = dylib_cmd_name(lc, &ok);
			load_n++;
			if (!ok) {
				fprintf(stderr, "FAIL: malformed LC_LOAD_DYLIB\n");
				(*failures)++;
			} else if (has_suffix(name, "/libSystem.B.dylib")) sys_n++;
			else if (has_suffix(name, "/libobjc.A.dylib")) objc_n++;
			else if (strstr(name, "/Foundation.framework/") && has_suffix(name, "/Foundation")) fnd_n++;
			else if (strstr(name, "/CoreFoundation.framework/") && has_suffix(name, "/CoreFoundation")) cf_n++;
			else {
				fprintf(stderr, "FAIL: unexpected LC_LOAD_DYLIB: %s\n", name);
				(*failures)++;
			}
		} else if (lc->cmd == LC_LOAD_WEAK_DYLIB || lc->cmd == LC_REEXPORT_DYLIB ||
		           lc->cmd == LC_LOAD_UPWARD_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
			forb_n++;
			fprintf(stderr, "FAIL: forbidden dylib load command 0x%x\n", lc->cmd);
			(*failures)++;
		}
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds || id_n != 1 || dysym_n != 1 || sig_n < 1 || forb_n != 0 ||
	    load_n != 4 || sys_n != 1 || objc_n != 1 || fnd_n != 1 || cf_n != 1) {
		fprintf(stderr, "FAIL: header summary off=%u/%u id=%d dysym=%d sig=%d forb=%d load=%d (%d,%d,%d,%d)\n",
			off, mh->sizeofcmds, id_n, dysym_n, sig_n, forb_n, load_n, sys_n, objc_n, fnd_n, cf_n);
		(*failures)++;
	}
}

static void check_forwarding(void *handle, int *failures)
{
	const char *names[] = { "NFAssertionCALogger", "NFCTKPollConfig", "NFCoreNFCPollConfig" };
	SEL csel = sel_registerName("nfStubProbeClassSelector");
	SEL isel = sel_registerName("nfStubProbeInstanceSelector");
	typedef void *(*stub_fn)(void);
	stub_fn sim_fn = (stub_fn)lookup_sym(handle, "NFIsSimulator", failures);
	int fds[2];
	if (pipe(fds) != 0) {
		fprintf(stderr, "FAIL: pipe() errno=%d\n", errno);
		(*failures)++;
		return;
	}
	fflush(stderr);
	int saved = dup(STDERR_FILENO);
	if (saved < 0 || dup2_eintr(fds[1], STDERR_FILENO) < 0) {
		if (saved >= 0) close(saved);
		close(fds[0]);
		close(fds[1]);
		fprintf(stderr, "FAIL: stderr redirect failed\n");
		(*failures)++;
		return;
	}
	close(fds[1]);

	int exc_n = 0, nonzero_n = 0;
	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
		Class cls = objc_getClass(names[i]);
		if (cls == Nil) { exc_n++; continue; }
		@try {
			if ([cls performSelector:csel] != nil) nonzero_n++;
			id obj = [[cls alloc] init];
			if ([obj performSelector:isel] != nil) nonzero_n++;
			[obj release];
		} @catch (NSException *ex) {
			(void)ex;
			exc_n++;
		}
	}
	if (sim_fn && sim_fn() != NULL) nonzero_n++;

	fflush(stderr);
	int restored = dup2_eintr(saved, STDERR_FILENO);
	close(saved);
	if (restored < 0) {
		close(fds[0]);
		(*failures)++;
		return;
	}

	char cap[4096];
	size_t used = 0;
	while (used < sizeof(cap) - 1) {
		ssize_t r = read(fds[0], cap + used, sizeof(cap) - 1 - used);
		if (r <= 0) {
			if (r < 0 && errno == EINTR) continue;
			break;
		}
		used += (size_t)r;
	}
	cap[used] = '\0';
	close(fds[0]);

	if (exc_n != 0 || nonzero_n != 0) {
		fprintf(stderr, "FAIL: forwarding exc=%d nonzero=%d\n", exc_n, nonzero_n);
		(*failures)++;
	}
	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
		char want_c[128], want_i[128];
		snprintf(want_c, sizeof(want_c), "nfStubProbeClassSelector in %s", names[i]);
		snprintf(want_i, sizeof(want_i), "nfStubProbeInstanceSelector in %s", names[i]);
		if (!strstr(cap, want_c) || !strstr(cap, want_i)) {
			fprintf(stderr, "FAIL: forwarding stderr missing output for %s (bytes=%zu)\n", names[i], used);
			(*failures)++;
		}
	}
	if (sim_fn && !strstr(cap, "libnfshared stub: NFIsSimulator\n")) {
		fprintf(stderr, "FAIL: C stub stderr missing NFIsSimulator log (bytes=%zu)\n", used);
		(*failures)++;
	}
}

static void check_errno_preservation(void *handle, int *failures)
{
	const char *probes[] = { "NFDataCreateWithBytesNoCopy", "NFSharedLogGetLogger", "NFIsSimulator" };
	typedef void *(*stub_fn)(void);
	stub_fn fns[3];
	for (size_t i = 0; i < 3; i++) {
		fns[i] = (stub_fn)lookup_sym(handle, probes[i], failures);
		if (!fns[i]) return;
	}
	fflush(stderr);
	int saved = dup(STDERR_FILENO);
	if (saved < 0) {
		fprintf(stderr, "FAIL: dup(STDERR_FILENO) errno=%d\n", errno);
		(*failures)++;
		return;
	}
	close(STDERR_FILENO);
	int sentinel = EDOM, bad_errno = 0, bad_ret = 0;
	for (size_t i = 0; i < 3; i++) {
		errno = sentinel;
		void *ret = fns[i]();
		if (errno != sentinel) bad_errno++;
		if (ret != NULL) bad_ret++;
	}
	if (dup2_eintr(saved, STDERR_FILENO) < 0) { close(saved); (*failures)++; return; }
	close(saved);
	if (bad_errno != 0 || bad_ret != 0) {
		fprintf(stderr, "FAIL: close(STDERR_FILENO) probe bad_errno=%d bad_ret=%d\n", bad_errno, bad_ret);
		(*failures)++;
	}
}

int main(int argc, char **argv)
{
	const char *path = (argc > 1 && argv[1][0] != '\0') ? argv[1] : kDefaultPath;
	int failures = 0;
	(void)dlerror();
	void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (!handle) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen(%s): %s\n", path, err ? err : "unknown");
		return 1;
	}
	@autoreleasepool {
		void *purposeSym = lookup_sym(handle, "NFReaderPurposeStringKey", &failures);
		if (purposeSym) {
			Dl_info info;
			memset(&info, 0, sizeof(info));
			if (dladdr(purposeSym, &info) == 0) {
				fprintf(stderr, "FAIL: dladdr(NFReaderPurposeStringKey) failed\n");
				failures++;
			} else {
				check_macho(&info, &failures);
			}
			NSString *val = *(NSString *const *)purposeSym;
			if (!val || ![val isKindOfClass:[NSString class]] ||
			    ![val isEqualToString:@"NFCReaderUsageDescription"]) {
				fprintf(stderr, "FAIL: NFReaderPurposeStringKey mismatch\n");
				failures++;
			}
		}
		void *logKeySym = lookup_sym(handle, "kNFLOG_DISPATCH_SPECIFIC_KEY", &failures);
		if (logKeySym && *(const void *const *)logKeySym != NULL) {
			fprintf(stderr, "FAIL: kNFLOG_DISPATCH_SPECIFIC_KEY is non-NULL\n");
			failures++;
		}
		for (size_t i = 0; i < sizeof(kClasses) / sizeof(kClasses[0]); i++) {
			char symbuf[128];
			snprintf(symbuf, sizeof(symbuf), "OBJC_CLASS_$_%s", kClasses[i].name);
			(void)lookup_sym(handle, symbuf, &failures);
			snprintf(symbuf, sizeof(symbuf), "OBJC_METACLASS_$_%s", kClasses[i].name);
			(void)lookup_sym(handle, symbuf, &failures);
			Class cls = objc_getClass(kClasses[i].name);
			Class sup = objc_getClass(kClasses[i].super_name);
			if (cls == Nil || sup == Nil || class_getSuperclass(cls) != sup) {
				fprintf(stderr, "FAIL: class %s superclass mismatch (expected %s)\n",
					kClasses[i].name, kClasses[i].super_name);
				failures++;
				continue;
			}
			unsigned int ivarCount = 0;
			Ivar *ivars = class_copyIvarList(cls, &ivarCount);
			free(ivars);
			if (ivarCount != 0) {
				fprintf(stderr, "FAIL: class %s ivarCount=%u expected=0\n", kClasses[i].name, ivarCount);
				failures++;
			}
		}
		for (size_t i = 0; i < sizeof(kCFunctions) / sizeof(kCFunctions[0]); i++)
			(void)lookup_sym(handle, kCFunctions[i], &failures);
		check_forwarding(handle, &failures);
		check_errno_preservation(handle, &failures);
	}
	if (dlclose(handle) != 0) { fprintf(stderr, "FAIL: dlclose failed\n"); failures++; }
	if (failures != 0) {
		fprintf(stderr, "FAIL: libnfshared_test (%d failures)\n", failures);
		return 1;
	}
	printf("PASS: libnfshared_test\n");
	return 0;
}
