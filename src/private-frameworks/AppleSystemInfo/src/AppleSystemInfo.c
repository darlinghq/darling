#include <AppleSystemInfo/AppleSystemInfo.h>
#include <mach/host_info.h>
#include <sys/sysctl.h>
#include <dispatch/dispatch.h>
#include <unistd.h>
#include <uuid/uuid.h>
#include <time.h>

CFStringRef ASI_CopyComputerModelName(int arg0) {
	return CFSTR("UNIMPLEMENTED");
}

static int cpu_count(void) {
	int n = 0;
	size_t len = sizeof(n);
	if (sysctlbyname("hw.ncpu", &n, &len, NULL, 0) != 0 || n < 1) {
		return 1; // a running process has at least one CPU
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
	// as is. Not retained: a get-rule caller never releases it, and it is the caller's own string.
	return cpuDescription;
}

// Observed on a real Mac (runtime probe, macOS 26.1): both return a CFString and take no required
// argument (called as f(void) and f(int)). Each result is cached once and retained per return, like the
// CPU description. INFERENCE for the values below: the real identifier is a 7 character string and the
// real marketing name looks like "MacBook Pro (14-inch, 2021)"; neither derivation is public.
CFStringRef ASI_GetComputerUniqueIdentfier(void) {
	// The misspelling is the name of the symbol clients import.
	static CFStringRef identifier;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		// INFERENCE: 7 characters of [0-9A-Z] taken from a hash of the persistent host UUID; when the
		// host UUID is unavailable, the boot session UUID is used (stable only until reboot), and then a
		// constant.
		char text[64] = "";
		uuid_t uuid;
		struct timespec wait = { 1, 0 };
		if (gethostuuid(uuid, &wait) == 0) {
			uuid_unparse(uuid, text);
		} else {
			size_t len = sizeof(text);
			if (sysctlbyname("kern.bootsessionuuid", text, &len, NULL, 0) != 0) {
				text[0] = '\0';
			}
		}
		unsigned long long h = 1469598103934665603ULL; // FNV-1a
		for (const char *c = text; *c; c++) {
			h = (h ^ (unsigned char)*c) * 1099511628211ULL;
		}
		char id[8];
		for (int i = 0; i < 7; i++) {
			unsigned d = (unsigned)(h % 36);
			h /= 36;
			id[i] = d < 10 ? '0' + d : 'A' + (d - 10);
		}
		id[7] = '\0';
		identifier = CFStringCreateWithCString(kCFAllocatorDefault, id, kCFStringEncodingASCII);
	});
	return CFRetain(identifier);
}

CFStringRef ASI_GetLocalizedMarketingName(void) {
	static CFStringRef name;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		// INFERENCE: hw.model (e.g. "MacBookPro18,3") is the closest value the system gives; without it a
		// constant stands in.
		name = copy_sysctl_string("hw.model");
		if (name == NULL) {
			name = CFSTR("Mac");
		}
	});
	return CFRetain(name);
}
