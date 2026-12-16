#include <AppleSystemInfo/AppleSystemInfo.h>
#include <dispatch/dispatch.h>
#include <stdbool.h>
#include <stdlib.h>
#include <sys/sysctl.h>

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
