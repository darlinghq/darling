#ifndef LAUNCH_SERVICES_PRIV_H_
#define LAUNCH_SERVICES_PRIV_H_
#include <LaunchServices/LaunchServices.h>
#include <CoreFoundation/CFDictionary.h>
#include <CoreFoundation/CFString.h>
#include <mach/message.h>
#include <dispatch/dispatch.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef CFTypeRef LSASNRef;
typedef int LSSessionID;
typedef int LSNotificationCode;
typedef int LSNotificationID;
typedef OptionBits LSInitializeFlags;

enum
{
	kLSDefaultSessionID = -2,
};

// Used in Security
enum
{
	kLSNotificationInvalidID = -1,
	kLSNotifyApplicationDeath = 1,
};

enum
{
	/***** MASTER SERVICE COMMANDS *****/
	// IN:
	// clientversion, session
	// OUT:
	// serverversion, endpoint
	_kLSXPCHello = 0x64,

	/***** ENDPOINT COMMANDS *****/
	// OUT:
	// bool success
	// dictionary result
	_kLSXPCWeirdCheckIn = 0x1F9,
	// IN:
	// dictionary info
	// mach_port_name_t deathport
	// OUT:
	// bool success
	// dictionary result (appInfo)
	_kLSXPCCheckIn = 0x1F4,
};

extern const CFStringRef _kLSArchitecturePowerPCValue;
extern const CFStringRef _kLSArchitecturePowerPC64Value;
extern const CFStringRef _kLSArchitecturei386Value;
extern const CFStringRef _kLSArchitecturex86_64Value;
extern const CFStringRef _kLSArchitectureUnknownValue;
extern const CFStringRef _kLSPersistenceSuppressRelaunchAtLoginKey;

extern const CFStringRef _kLSArchitectureKey;

extern const CFStringRef _kLSPIDKey;

// Key of the options dictionary of the private open calls: a true value opens
// the item without bringing the application to the front.
extern const CFStringRef _kLSOpenOptionBackgroundLaunchKey;

// Declared as in WebKit's LaunchServicesSPI.h.
extern const CFStringRef _kLSOpenOptionActivateKey;
extern const CFStringRef _kLSOpenOptionPreferRunningInstanceKey;
extern const CFStringRef _kLSOpenOptionArchitectureSubtypeKey;
extern const CFStringRef _kLSOpenOptionArgumentsKey;
extern const CFStringRef _kLSOpenOptionEnvironmentVariablesKey;
extern const CFStringRef _kLSAuditTokenKey;

extern const CFStringRef _kLSLaunchBeforeTranslocationLaunchBundlePathKey;
extern const CFStringRef _kLSOpenOptionAddToRecentsKey;
extern const CFStringRef _kLSOpenOptionHideKey;

extern const CFStringRef _kLSExecutablePathKey;
extern const CFStringRef _kLSCheckInTimeKey;
extern const CFStringRef _kLSDisplayNameKey;
extern const CFStringRef _kLSArchitectureKey;
extern const CFStringRef _kLSBundlePathKey;
extern const CFStringRef _kLSApplicationTypeKey;

extern const CFStringRef _kLSASNKey;
extern const CFStringRef _kLSParentASNKey;
extern const CFStringRef LSReferrerURLKey;

/* Private shared file list types and property keys */
extern const CFStringRef _kLSSharedFileListFavoriteItems;
extern const CFStringRef _kLSSharedFileListRecentApplicationItems;
extern const CFStringRef _kLSSharedFileListRecentDocumentItems;
extern const CFStringRef _kLSSharedFileListRecentServerItems;
extern const CFStringRef _kLSSharedFileListRecentItemsMaxAmount;
extern const CFStringRef kLSSharedFileListApplicationRecentDocuments;

extern const CFStringRef _kLSApplicationForegroundTypeKey;
extern const CFStringRef _kLSApplicationBackgroundOnlyTypeKey;
extern const CFStringRef _kLSApplicationUIElementTypeKey;

extern const CFStringRef _kLSExecutableFormatKey;
extern const CFStringRef _kLSExecutableFormatMachOKey;
extern const CFStringRef _kLSExecutableFormatCFMKey;

// Example call:
// _LSApplicationCheckIn(kLSDefaultSessionID, CFBundleGetInfoDictionary(CFBundleGetMainBundle()))
// Normally to be called from -[NSApplication init]
CFDictionaryRef _LSApplicationCheckIn(LSSessionID sessionID, CFDictionaryRef applicationInfo);

OSStatus _LSRegisterURLWithOptions(CFURLRef url, CFOptionFlags options);

CFTypeRef _LSGetCurrentApplicationASN(void);
// Only the application type (_kLSApplicationTypeKey) of the calling process
// can be changed; other processes and keys return unimpErr. There is no
// registry of other processes' attributes, so the information calls below
// report what can be derived from the process itself (PID, executable path,
// name) for any live process, and the application type for this process.
OSStatus _LSSetApplicationInformationItem(LSSessionID sessionID, LSASNRef asn, CFStringRef key, CFStringRef value, CFDictionaryRef *info);

// Returns the ASN of the application that currently has focus, or NULL when
// no such application exists (or has never been tracked).
LSASNRef _LSCopyFrontApplication(LSSessionID sessionID);

// Returns NULL (observed for sessionID 0 in clean-room probe in6-probe8-20261226,
// p-qt-cs on macOS 26); non-zero sessions (including kLSDefaultSessionID = -2) are unprobed.
CFArrayRef _LSCopyRunningApplicationArray(LSSessionID sessionID);

#ifdef __BLOCKS__
typedef bool (^LSServerConnectionAllowedBlock) ( CFDictionaryRef optionsRef );
#else
// (a block pointer, of which code built without Blocks can only pass NULL)
typedef const void* LSServerConnectionAllowedBlock;
#endif
void _LSSetApplicationLaunchServicesServerConnectionStatus(uint64_t flags, LSServerConnectionAllowedBlock block);

CFTypeRef _LSCopyApplicationInformationItem(LSSessionID sessionID, CFTypeRef asn, CFStringRef what);

CFDictionaryRef _LSCopyApplicationInformation(LSSessionID sessionID, CFTypeRef asn, int);

LSASNRef _LSASNCreateWithPid(CFAllocatorRef allocator, pid_t pid);
// ASN as the two 32-bit halves macOS prints (hi=1 for a process, lo=its pid).
LSASNRef _LSASNCreate(CFAllocatorRef allocator, uint32_t hi, uint32_t lo);
uint64_t _LSASNToUInt64(LSASNRef asn);
// -1 for NULL or a string that is not a valid identifier, 0 for a valid identifier nobody declared, 1 for a declared one, 2 for a dynamic one.
long _UTTypeGetStatus(CFStringRef uti);
LSNotificationID _LSScheduleNotificationOnQueueWithBlock(uint64_t options, dispatch_queue_t queue, void* block);
OSStatus _LSModifyNotification(LSNotificationID notification, uint64_t options);
OSStatus _LSUnscheduleNotificationFunction(void* function, void* context);
OSStatus _LSUnregisterURL(CFURLRef url);
LSASNRef _LSCopyLSASNForAuditToken(LSSessionID sessionID, audit_token_t token);

OSStatus _LSLaunchApplication(CFURLRef appPath);

// The last field is 0 in every version seen; its meaning is not known.
typedef struct {
    uint64_t major, minor, patch, reserved;
} LSVersionNumber;
LSVersionNumber _LSMakeVersionNumber(uint64_t major, uint64_t minor, uint64_t patch);
LSVersionNumber _LSVersionNumberMakeWithString(CFStringRef string);
uint64_t _LSVersionNumberGetMajorComponent(LSVersionNumber version);

#ifdef __BLOCKS__
typedef void (^LSOpenCompletionHandler)(LSASNRef, Boolean, CFErrorRef);
void _LSOpenURLsWithCompletionHandler(CFArrayRef urls, CFURLRef applicationURL,
    CFDictionaryRef options, LSOpenCompletionHandler completion);
#endif

// Open URLs with optional arguments and environment for any newly launched application.
// When requested, the PID identifies the same application as outLaunchedURL, or is zero if no guest app handled the request.
OSStatus _LSOpenFromURLSpecWithParameters(const LSLaunchURLSpec *spec, CFArrayRef argv,
    CFDictionaryRef environment, CFURLRef *outLaunchedURL, pid_t *outApplicationPID);

// The same with the Apple event that a launched application gets as its first event, before those for the URLs. An
// application that runs already gets it as well, in place of the reopen event if there are no URLs.
OSStatus _LSOpenFromURLSpecWithInitialEvent(const LSLaunchURLSpec *spec, CFArrayRef argv, CFDictionaryRef environment,
    const AppleEvent *initialEvent, CFURLRef *outLaunchedURL, pid_t *outApplicationPID);

// Shows a file or folder in the host desktop's file manager (the folder containing it with the item selected when
// reveal is set, otherwise the item opened). No file manager lives in the prefix, so this reaches the host through the
// desktop portal; kLSApplicationNotFoundErr when it cannot.
OSStatus _LSOpenFileOnHost(CFURLRef fileURL, Boolean reveal);

// Runs the classic code of a file (CODE or cfrg resources, a PEF container) with the classic launcher, whatever the file's Finder type is, in a process of its
// own. For the Process Manager's LaunchApplication. kLSNoExecutableErr when the file has no classic code.
OSStatus _LSOpenClassicProgram(const FSRef* file, ProcessSerialNumber* outPSN);

Boolean _LSASNExtractHighAndLowParts(LSASNRef asn, UInt32* outHigh, UInt32* outLow);
// ASNs of all live processes, ordered by PID.
CFArrayRef _LSCopyApplicationArray(LSSessionID sessionID);
// ASNs of running applications matching every requested information item.
CFArrayRef _LSCopyMatchingApplicationsWithItems(LSSessionID sessionID, CFIndex count, CFTypeRef *keys, CFTypeRef *values);
void _LSCopyAllApplicationURLs(CFArrayRef *outURLs);

OSStatus _LSSetWeakBindingURLForType(LSSessionID sessionID, int unknown, CFStringRef contentType, LSRolesMask roles, CFURLRef appURL);
// Parameter layouts inferred (only all-NULL calls were probed; see LSPrivateGaps.c).
OSStatus _LSSetDefaultSchemeHandlerURL(CFStringRef scheme, CFURLRef appURL);
OSStatus _LSSetWeakBindingURLForUTI(LSSessionID sessionID, int unknown, CFStringRef uti, LSRolesMask roles, CFURLRef appURL);

// The URL of the icon file that shows documents of a content type, or NULL when no application declares one
// (the caller then uses a generic icon). Looks at the icon of the type's own declaration (UTTypeIconFile), then at the
// icon in CFBundleDocumentTypes of the handler application (the user's choice, else by handler rank). Follows the
// Create rule. Only the file is located; callers load it as they see fit.
CFURLRef _LSCopyIconURLForContentType(CFStringRef contentType);

// Darling's own, for HIServices: the port on which a process answers accessibility requests. launchservicesd keeps it.
// The first call names the caller's port (a receive right) and waits for nobody. The second gives a send right to the port
// of a process (the caller releases it) and the process's ID version, or procNotFound when there is none in time.
void _LSCheckInAccessibilityPort(mach_port_t port);
OSStatus _LSCopyAccessibilityPort(pid_t pid, CFTimeInterval timeout, mach_port_t* outPort, UInt32* outPIDVersion);

// Assumed
#define kLSDownloadRiskCategoryKey CFSTR("LSDownloadRiskCategory")

#define kLSRiskCategorySafe "LSRiskCategorySafe"
#define kLSRiskCategoryNeutral "LSRiskCategoryNeutral"
#define kLSRiskCategoryUnknown "LSRiskCategoryUnknown"
#define kLSRiskCategoryMayContainUnsafeExecutable "LSRiskCategoryMayContainUnsafeExecutable"

#ifdef __cplusplus
}
#endif

#endif
