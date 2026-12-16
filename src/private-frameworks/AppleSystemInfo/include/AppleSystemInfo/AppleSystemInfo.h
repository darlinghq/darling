#ifndef _APPLE_SYSTEM_INFO_H_
#define _APPLE_SYSTEM_INFO_H_

#include <CoreFoundation/CoreFoundation.h>
#include <SystemConfiguration/SystemConfiguration.h>
#include <stdint.h>

CF_IMPLICIT_BRIDGING_ENABLED
CF_EXTERN_C_BEGIN

CF_EXPORT
CFStringRef ASI_CopyComputerModelName(int arg0);

CF_EXPORT unsigned int ASI_NumberOfCPUs(void);
CF_EXPORT uint64_t ASI_PhysicalMemorySize(void);
CF_EXPORT uint64_t ASI_CPUSpeedInHz(void);
CF_EXPORT uint64_t ASI_BusSpeedInHz(void);
CF_EXPORT CFStringRef ASI_CopyCPUKind(void);
CF_EXPORT CFStringRef ASI_CopyCurrentCPUDescription(void);
CF_EXPORT CFStringRef ASI_GetCurrentCPUDescriptionWithFormat(int includeSpeed);

CF_EXPORT
Boolean ASI_PhysicalMemoryIsUpgradable(void);

CF_EXPORT
CFStringRef ASI_GetLocalizedCPUDescriptionForCPUDescription(CFStringRef cpuDescription);

CF_EXPORT
CFStringRef ASI_GetComputerUniqueIdentfier(void);

CF_EXPORT
CFStringRef ASI_GetLocalizedMarketingName(void);

CF_EXTERN_C_END
CF_IMPLICIT_BRIDGING_DISABLED

#endif
