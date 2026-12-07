#ifndef PROCESSES_H
#define PROCESSES_H
#include "MacTypes.h"
#include <CoreServices/FileManager.h>
#include <CoreFoundation/CFString.h>
#include <CoreFoundation/CFDictionary.h>
#include <sys/types.h>

struct ProcessInfoRec
{
	UInt32 processInfoLength;
	StringPtr processName;
	ProcessSerialNumber processNumber;
	UInt32 processType;
	OSType processSignature;
	UInt32 processMode;
	Ptr processLocation;
	UInt32 processSize;
	UInt32 processFreeMem;
	ProcessSerialNumber processLauncher;
	UInt32 processLaunchDate;
	UInt32 processActiveTime;
	// The file of the application: an FSSpec in the 32-bit interface (filled in), an FSRef in the 64-bit one
	union
	{
		FSRef* processAppRef;
		FSSpec* processAppSpec;
	};
};
typedef struct ProcessInfoRec ProcessInfoRec;

// The modes of a process that GetProcessInformation() reports
enum
{
	modeReserved = 0x01000000,
	modeControlPanel = 0x00080000,
	modeLaunchDontSwitch = 0x00040000,
	modeDeskAccessory = 0x00020000,
	modeMultiLaunch = 0x00010000,
	modeNeedSuspendResume = 0x00004000,
	modeCanBackground = 0x00001000,
	modeDoesActivateOnFGSwitch = 0x00000800,
	modeOnlyBackground = 0x00000400,
	modeGetFrontClicks = 0x00000200,
	modeGetAppDiedMsg = 0x00000100,
	mode32BitCompatible = 0x00000080,
	modeHighLevelEventAware = 0x00000040,
	modeLocalAndRemoteHLEvents = 0x00000020,
	modeStationeryAware = 0x00000010,
	modeUseTextEditServices = 0x00000008,
	modeDisplayManagerAware = 0x00000004
};

struct LaunchParamBlockRec
{
	// fields omitted
};

enum { kNoProcess = 0, kSystemProcess = 1, kCurrentProcess = 2 };

enum
{
	kSetFrontProcessFrontWindowOnly = 1,
	kSetFrontProcessCausedByUser = 2
};

enum
{
	kProcessTransformToForegroundApplication = 1,
	kProcessTransformToBackgroundApplication = 2,
	kProcessTransformToUIElementApplication = 4
};

#ifdef __cplusplus
extern "C" {
#endif

OSStatus CopyProcessName(const ProcessSerialNumber* psn, CFStringRef* name);
void ExitToShell();
OSErr GetCurrentProcess(ProcessSerialNumber* psn);
OSErr GetFrontProcess(ProcessSerialNumber* psn);
OSErr GetNextProcess(ProcessSerialNumber* psn);
OSStatus GetProcessBundleLocation(const ProcessSerialNumber* psn, FSRef* location);
OSStatus GetProcessForPID(pid_t pid, ProcessSerialNumber* psn);
OSErr GetProcessInformation(const ProcessSerialNumber* psn, struct ProcessInfoRec* pi);
OSStatus GetProcessPID(const ProcessSerialNumber* psn, pid_t* pid);
Boolean IsProcessVisible(const ProcessSerialNumber* psn);
OSErr KillProcess(const ProcessSerialNumber* psn);
OSErr LaunchApplication(struct LaunchParamBlockRec* launch);
CFDictionaryRef ProcessInformationCopyDictionary(const ProcessSerialNumber *PSN, UInt32 infoToReturn);
OSErr SameProcess(const ProcessSerialNumber* psn1, const ProcessSerialNumber* psn2, Boolean* result);
OSErr SetFrontProcess(const ProcessSerialNumber* psn);
OSErr SetFrontProcessWithOptions(const ProcessSerialNumber* psn, OptionBits opts);
OSErr ShowHideProcess(const ProcessSerialNumber* psn, Boolean visible);
OSStatus TransformProcessType(const ProcessSerialNumber* psn, UInt32 type);
OSErr WakeUpProcess(const ProcessSerialNumber* psn);

// extern CFStringRef kCFBundleExecutableKey;
// extern CFStringRef kCFBundleNameKey;
// extern CFStringRef kCFBundleIdentifierKey;

#ifdef __cplusplus
}
#endif

#endif
