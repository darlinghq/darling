#include <AppleSystemInfo/AppleSystemInfo.h>
#include <dispatch/dispatch.h>
#include <stdbool.h>
#include <stdlib.h>
#include <sys/sysctl.h>
#include <mach/host_info.h>
#include <unistd.h>
#include <uuid/uuid.h>
#include <time.h>

CFStringRef ASI_CopyComputerModelName(int arg0) {
	return CFSTR("UNIMPLEMENTED");
}

static uint64_t hardwareValue(const char* key)
{
	union {
		uint64_t wide;
		uint32_t narrow;
	} value;
	size_t size = sizeof(value);
	if (sysctlbyname(key, &value, &size, NULL, 0) != 0)
		return 0;
	if (size == sizeof(value.wide))
		return value.wide;
	// Some hardware MIBs return a 32-bit value even to a 64-bit caller.
	if (size == sizeof(value.narrow))
		return value.narrow;
	return 0;
}

unsigned int ASI_NumberOfCPUs(void)
{
	return (unsigned int)hardwareValue("hw.packages");
}

uint64_t ASI_PhysicalMemorySize(void)
{
	return hardwareValue("hw.memsize");
}

uint64_t ASI_CPUSpeedInHz(void)
{
	return hardwareValue("hw.cpufrequency");
}

uint64_t ASI_BusSpeedInHz(void)
{
	return hardwareValue("hw.busfrequency");
}

static CFStringRef copyProcessorBrand(void)
{
	const char* key = "machdep.cpu.brand_string";
	size_t size = 0;
	if (sysctlbyname(key, NULL, &size, NULL, 0) != 0 || !size)
		return NULL;
	char* buffer = malloc(size);
	if (!buffer)
		return NULL;
	CFStringRef result = NULL;
	if (sysctlbyname(key, buffer, &size, NULL, 0) == 0 && size && buffer[size - 1] == '\0')
		result = CFStringCreateWithCString(NULL, buffer, kCFStringEncodingUTF8);
	free(buffer);
	return result;
}

static CFStringRef cpuKind;
static CFStringRef cpuDescription;

static void initializeDescriptions(void* context)
{
	(void)context;
	CFStringRef brand = copyProcessorBrand();
	if (!brand)
		return;

	// Some platforms append the advertised clock speed to the CPU brand string.
	CFRange clock = CFStringFind(brand, CFSTR(" @ "), 0);
	if (clock.location != kCFNotFound) {
		cpuKind = CFStringCreateWithSubstring(NULL, brand, CFRangeMake(0, clock.location));
		CFRelease(brand);
	} else {
		cpuKind = brand;
	}
	if (!cpuKind)
		return;

	uint64_t hertz = ASI_CPUSpeedInHz();
	if (!hertz)
		return;

	bool useGHz = hertz >= UINT64_C(1000000000);
	double speed = (double)hertz / (useGHz ? 1000000000.0 : 1000000.0);
	CFLocaleRef locale = CFLocaleCopyCurrent();
	CFNumberFormatterRef formatter = CFNumberFormatterCreate(NULL, locale, kCFNumberFormatterDecimalStyle);
	CFRelease(locale);
	if (!formatter)
		return;
	int maxFractionDigits = useGHz ? 2 : 0;
	CFNumberRef precision = CFNumberCreate(NULL, kCFNumberIntType, &maxFractionDigits);
	if (precision) {
		CFNumberFormatterSetProperty(formatter, kCFNumberFormatterMaxFractionDigits, precision);
		CFRelease(precision);
	}
	CFStringRef amount = CFNumberFormatterCreateStringWithValue(NULL, formatter, kCFNumberDoubleType, &speed);
	CFRelease(formatter);
	if (amount) {
		cpuDescription = CFStringCreateWithFormat(NULL, NULL, CFSTR("%@ %@ %@"),
			amount, useGHz ? CFSTR("GHz") : CFSTR("MHz"), cpuKind);
		CFRelease(amount);
	}
}

CFStringRef ASI_GetCurrentCPUDescriptionWithFormat(int includeSpeed)
{
	static dispatch_once_t once;
	dispatch_once_f(&once, NULL, initializeDescriptions);
	return includeSpeed && cpuDescription ? cpuDescription : cpuKind;
}

CFStringRef ASI_CopyCurrentCPUDescription(void)
{
	CFStringRef description = ASI_GetCurrentCPUDescriptionWithFormat(1);
	return description ? CFRetain(description) : NULL;
}

CFStringRef ASI_CopyCPUKind(void)
{
	CFStringRef description = ASI_GetCurrentCPUDescriptionWithFormat(0);
	return description ? CFRetain(description) : NULL;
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
