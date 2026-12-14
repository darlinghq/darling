#include <AppleSystemInfo/AppleSystemInfo.h>
#include <mach/host_info.h>
#include <sys/sysctl.h>
#include <dispatch/dispatch.h>

CFStringRef ASI_CopyComputerModelName(int arg0) {
	return CFSTR("UNIMPLEMENTED");
}

static int cpu_count(void) {
	int n = 0;
	size_t len = sizeof(n);
	if (sysctlbyname("hw.ncpu", &n, &len, NULL, 0) != 0 || n < 1) {
		return 0;
	}
	return n;
}

int ASI_NumberOfCPUs(void) {
	return cpu_count();
}

static CFStringRef copy_sysctl_string(const char *name) {
	char buf[256];
	size_t len = sizeof(buf);
	if (sysctlbyname(name, buf, &len, NULL, 0) != 0 || buf[0] == '\0') {
		return NULL;
	}
	buf[sizeof(buf) - 1] = '\0';
	return CFStringCreateWithCString(kCFAllocatorDefault, buf, kCFStringEncodingUTF8);
}

CFStringRef ASI_GetCurrentCPUDescriptionWithFormat(unsigned long format) {
	// Observed on a real Mac (runtime probe, macOS 26.1): formats 0, 1 and 2 each return just the brand
	// string, e.g. "Apple M1 Pro". INFERENCE: every other format does the same, and the result follows
	// the get rule. A create-rule caller would release it, so the cached string is retained once per
	// return: a caller that never releases leaks a count on an immortal string, one that does stays balanced.
	static CFStringRef description;
	static dispatch_once_t once;
	(void)format;
	dispatch_once(&once, ^{
		description = copy_sysctl_string("machdep.cpu.brand_string");
		if (description == NULL) {
			description = copy_sysctl_string("hw.machine");
		}
	});
	return description ? CFRetain(description) : NULL;
}

Boolean ASI_PhysicalMemoryIsUpgradable(void) {
	// INFERENCE: unknown contract; neither Apple Silicon memory nor a guest's memory can be upgraded by the user.
	return false;
}

CFStringRef ASI_GetLocalizedCPUDescriptionForCPUDescription(CFStringRef cpuDescription) {
	// INFERENCE: unknown contract; no localization table is available, so the description is returned
	// as is (retained, as in ASI_GetCurrentCPUDescriptionWithFormat).
	return cpuDescription ? CFRetain(cpuDescription) : NULL;
}

// Observed on a real Mac (runtime probe, macOS 26.1): both return a CFString and take no required
// argument (called as f(void) and f(int)). INFERENCE: the values below are approximations: the real
// marketing name is e.g. "MacBook Pro (14-inch, 2021)" and the real identifier is a short (7 character)
// string, while hw.model and kern.uuid are the closest values the system gives.
CFStringRef ASI_GetComputerUniqueIdentfier(void) {
	// The misspelling is the name of the symbol clients import.
	return copy_sysctl_string("kern.uuid");
}

CFStringRef ASI_GetLocalizedMarketingName(void) {
	return copy_sysctl_string("hw.model");
}
