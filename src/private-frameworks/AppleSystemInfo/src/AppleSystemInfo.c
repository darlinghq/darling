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
	// INFERENCE: the contract of this private function is not public. The format argument is assumed to be
	// a small selector for the description style; it is not interpreted, so every format gets the same text
	// "<brand string> (<n> cores)". The name suggests a get-style (unowned) result, but a caller using the
	// create rule would release it, so the cached string is retained once per return: a caller that never
	// releases leaks a count on an immortal string, and one that does release stays balanced.
	static CFStringRef description;
	static dispatch_once_t once;
	(void)format;
	dispatch_once(&once, ^{
		CFStringRef brand = copy_sysctl_string("machdep.cpu.brand_string");
		if (brand == NULL) {
			brand = copy_sysctl_string("hw.machine");
		}
		if (brand == NULL) {
			return;
		}
		int n = cpu_count();
		if (n > 0) {
			description = CFStringCreateWithFormat(kCFAllocatorDefault, NULL, CFSTR("%@ (%d cores)"), brand, n);
			CFRelease(brand);
		} else {
			description = brand;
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

// INFERENCE for the next two: the contracts are not public. Both are assumed to take no meaningful
// argument and to return a CFString (retained, as above), or NULL when the system does not say.
CFStringRef ASI_GetComputerUniqueIdentfier(void) {
	// The misspelling is the name of the symbol clients import.
	return copy_sysctl_string("kern.uuid");
}

CFStringRef ASI_GetLocalizedMarketingName(void) {
	return copy_sysctl_string("hw.model");
}
