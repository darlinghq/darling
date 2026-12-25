/* SPDX-License-Identifier: GPL-3.0-only */

/* Minimal clean-room plain-C stub for CaptiveNetwork.framework.
 * Only the 103 contracted ABI symbols are exported with default visibility;
 * the library links only against libSystem and performs no I/O or logging. */

#include <stddef.h>
#include <stdint.h>

#define CN_EXPORT __attribute__((visibility("default")))

/* Pointer-returning stub returning NULL (no fabricated objects or strings). */
#define CN_STUB_PTR(name) \
	CN_EXPORT void *name(void); \
	CN_EXPORT void *name(void) { return NULL; }

/* Scalar/boolean/action stub returning full-width integer 0 instead of -1
 * so both bool/Boolean and 64-bit signed/unsigned callers see false/zero. */
#define CN_STUB_ZERO(name) \
	CN_EXPORT uintptr_t name(void); \
	CN_EXPORT uintptr_t name(void) { return 0; }

/* External CFStringRef-typed dictionary/property key stub exported as NULL. */
#define CN_STUB_CONST(name) \
	CN_EXPORT const void *const name = NULL

/* Group A: symbols statically bound by NetworkExtension (3 functions). */
CN_STUB_PTR(CNNetworkCreateWithSSIDAndBSSID)
CN_STUB_PTR(CNNetworkGetBSSID)
CN_STUB_PTR(CNNetworkGetSSIDString)

/* Group B: double-underscore symbols resolved by SystemConfiguration via dlsym
 * (Mach-O triple underscore; 5 functions matching missing-symbol fallbacks). */
CN_EXPORT const void *__CNCopyCurrentNetworkInfo(const void *interfaceName);
CN_EXPORT const void *__CNCopyCurrentNetworkInfo(const void *interfaceName)
{
	(void)interfaceName;
	return NULL;
}

CN_EXPORT const void *__CNCopySupportedInterfaces(void);
CN_EXPORT const void *__CNCopySupportedInterfaces(void)
{
	return NULL;
}

CN_EXPORT unsigned char __CNMarkPortalOffline(const void *interfaceName);
CN_EXPORT unsigned char __CNMarkPortalOffline(const void *interfaceName)
{
	(void)interfaceName;
	return 0;
}

CN_EXPORT unsigned char __CNMarkPortalOnline(const void *interfaceName);
CN_EXPORT unsigned char __CNMarkPortalOnline(const void *interfaceName)
{
	(void)interfaceName;
	return 0;
}

CN_EXPORT unsigned char __CNSetSupportedSSIDs(const void *ssidArray);
CN_EXPORT unsigned char __CNSetSupportedSSIDs(const void *ssidArray)
{
	(void)ssidArray;
	return 0;
}

/* Group C: remaining function exports (59 functions). */
CN_STUB_PTR(CNAccountsCopy)
CN_STUB_ZERO(CNAccountsResolve)
CN_STUB_ZERO(CNAccountsUse)
CN_STUB_ZERO(CNAuthenticateUsingTokenAccount)
CN_STUB_ZERO(CNDebugLaunchWebsheet)
CN_STUB_ZERO(CNDumpState)
CN_STUB_ZERO(CNEnableWebSheetLaunch)
CN_STUB_ZERO(CNForgetSSID)
CN_STUB_ZERO(CNIAmTheWebsheetApp2)
CN_STUB_ZERO(CNLogoff)
CN_STUB_PTR(CNNetworkCopyPluginNames)
CN_STUB_PTR(CNNetworkGetInterfaceName)
CN_STUB_PTR(CNNetworkGetPassword)
CN_STUB_PTR(CNNetworkGetPluginBundleID)
CN_STUB_PTR(CNNetworkGetSSID)
/* Caveat: if a real caller expects float/double, integer 0 does not clear xmm0/d0. */
CN_STUB_ZERO(CNNetworkGetSignalStrength)
CN_STUB_ZERO(CNNetworkGetTypeID)
CN_STUB_ZERO(CNNetworkIsChosenPlugin)
CN_STUB_ZERO(CNNetworkIsProtected)
CN_STUB_ZERO(CNNetworkSetCaptive)
CN_STUB_ZERO(CNNetworkSetConfidence)
CN_STUB_ZERO(CNNetworkSetPassword)
CN_STUB_ZERO(CNNetworkWasAutoJoined)
CN_STUB_ZERO(CNNetworkWasJustJoined)
CN_STUB_ZERO(CNPluginCommandBindReadStream)
CN_STUB_PTR(CNPluginCommandCopyCurrentNetwork)
CN_STUB_PTR(CNPluginCommandCopyNetworkList)
CN_STUB_PTR(CNPluginCommandGetInterfaceName)
CN_STUB_ZERO(CNPluginCommandGetType)
CN_STUB_ZERO(CNPluginCommandGetTypeID)
CN_STUB_PTR(CNPluginCopySupportedInterfaces)
CN_STUB_ZERO(CNPluginLogoffNetwork)
CN_STUB_PTR(CNPluginMonitorEventCopyDisplayIDs)
CN_STUB_ZERO(CNPluginMonitorStart)
CN_STUB_ZERO(CNPluginMonitorStop)
CN_STUB_ZERO(CNPluginRegister)
CN_STUB_PTR(CNPluginResponseCreate)
CN_STUB_ZERO(CNPluginResponseDeliver)
CN_STUB_ZERO(CNPluginResponseGetTypeID)
CN_STUB_ZERO(CNPluginResponseSetNetwork)
CN_STUB_ZERO(CNPluginResponseSetNetworkList)
CN_STUB_PTR(CNProberCreate)
CN_STUB_PTR(CNProberCreateRunLoopSource)
CN_STUB_ZERO(CNProberGetTypeID)
CN_STUB_ZERO(CNPurgeCaptivePortalAuthenticationCredentials)
CN_STUB_ZERO(CNScanListFilterStart)
CN_STUB_ZERO(CNScanListFilterStop)
CN_STUB_ZERO(CNScrapeCredentials)
CN_STUB_ZERO(CNSetCaptivePortalAuthenticationCredentials)
CN_STUB_ZERO(CNUserInteractionIsRequired)
CN_STUB_ZERO(CNWebsheetNotifyComplete)
CN_STUB_ZERO(CNWebsheetNotifyCompleteWithOptions)
CN_STUB_PTR(CaptiveCopyWiFiLandingPageURL)
CN_STUB_PTR(ServerConnectionCreate)
CN_STUB_PTR(ServerConnectionGetHandlerQueue)
CN_STUB_ZERO(ServerConnectionProvideResponse)
CN_STUB_ZERO(ServerConnectionRelease)
CN_STUB_ZERO(ServerConnectionResume)
CN_STUB_ZERO(ServerConnectionSendCmdAck)

/* Group C: non-key data exports (3 symbols). */
CN_EXPORT _Alignas(8) const unsigned char CNSClientCNSClient_subsystem[128] = {0};
CN_EXPORT const double CaptiveNetworkVersionNumber = 1.0;
CN_EXPORT const unsigned char CaptiveNetworkVersionString[] = "CaptiveNetwork-1.0.0";

/* Group C: external key constant exports (33 symbols). */
CN_STUB_CONST(kCNPluginOptionDisplayName);
CN_STUB_CONST(kCNSBrokenBackhaulPromptDateProperty);
CN_STUB_CONST(kCNSBrokenBackhaulUseCellularProperty);
CN_STUB_CONST(kCNSCaptiveBypassProperty);
CN_STUB_CONST(kCNSCaptiveNetworkProperty);
CN_STUB_CONST(kCNSCaptiveNetworkWebSheetLoginDateProperty);
CN_STUB_CONST(kCNSCaptivePortalAPIProperty);
CN_STUB_CONST(kCNSCaptivePortalCanExtendSessionProperty);
CN_STUB_CONST(kCNSCaptivePortalClientAuthenticationURLProperty);
CN_STUB_CONST(kCNSCaptivePortalSessionExpirationProperty);
CN_STUB_CONST(kCNSCaptivePortalUserPortalURLProperty);
CN_STUB_CONST(kCNSCaptivePortalVenueInfoURLProperty);
CN_STUB_CONST(kCNSDisabledByCaptiveProperty);
CN_STUB_CONST(kCNSDisabledByCaptiveReasonProperty);
CN_STUB_CONST(kCNSIsWhitelistedCaptiveNetworkProperty);
CN_STUB_CONST(kCNSNetworkWasCaptiveProperty);
CN_STUB_CONST(kCNSWebsheetInfoPropertyCarPlayAndInternet);
CN_STUB_CONST(kCNSWebsheetInfoPropertyInterfaceName);
CN_STUB_CONST(kCNSWebsheetInfoPropertySSID);
CN_STUB_CONST(kCNSWebsheetInfoPropertyURL);
CN_STUB_CONST(kCNSWhitelistedCaptiveNetworkProbeDateProperty);
CN_STUB_CONST(kCNStateAPIState);
CN_STUB_CONST(kCNStateAuthReply);
CN_STUB_CONST(kCNStateBusy);
CN_STUB_CONST(kCNStateDisabled);
CN_STUB_CONST(kCNStateKey);
CN_STUB_CONST(kCNStateRedirect);
CN_STUB_CONST(kCNStateStage);
CN_STUB_CONST(kCNStateTokenAuthResult);
CN_STUB_CONST(kCNStateURL);
CN_STUB_CONST(kCNStateWaitingOnUI);
CN_STUB_CONST(kCNUserInteractionRequirementNotifyKey);
CN_STUB_CONST(kCNWebSheetOptionsRedirectURLType);
