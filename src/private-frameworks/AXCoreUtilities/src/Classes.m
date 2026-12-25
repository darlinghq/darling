// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>

// Answers every message it does not implement with a zero result and reports it to libdarlingstubs.
#define STUBGEN_CLASS_IMPL(name) \
	@implementation name \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	- (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocationLogged(self, anInvocation); \
	} \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocationLogged(self, anInvocation); \
	} \
	@end

@interface AXAccessQueue : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXAccessQueue)
@interface AXAccessQueueTimer : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXAccessQueueTimer)
@interface AXAudioEffectConfiguration : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXAudioEffectConfiguration)
@interface AXBaseSettings : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXBaseSettings)
@interface AXBaseSettings_Legacy : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXBaseSettings_Legacy)
@interface AXBinaryMonitor : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXBinaryMonitor)
@interface AXBlockMetric : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXBlockMetric)
@interface AXBookendMetric : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXBookendMetric)
@interface AXCVoiceSelection : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXCVoiceSelection)
@interface AXCodeItem : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXCodeItem)
@interface AXCodeLoader : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXCodeLoader)
@interface AXCoreSettings : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXCoreSettings)
@interface AXDispatchTimer : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXDispatchTimer)
@interface AXIndexMap : NSObject {
	id _map;
}
@end
STUBGEN_CLASS_IMPL(AXIndexMap)
@interface AXLogColorizer : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXLogColorizer)
@interface AXLoggingSubsystem : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXLoggingSubsystem)
@interface AXMetric : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXMetric)
@interface AXMetricSession : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXMetricSession)
@interface AXResourceLoader : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXResourceLoader)
@interface AXSettingsObjectDestructionHelper : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSettingsObjectDestructionHelper)
@interface AXSubsystemAXAggregateLogging : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemAXAggregateLogging)
@interface AXSubsystemAXCharacterVoices : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemAXCharacterVoices)
@interface AXSubsystemAXCustomizableMouse : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemAXCustomizableMouse)
@interface AXSubsystemAXNotifications : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemAXNotifications)
@interface AXSubsystemAXSettings : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemAXSettings)
@interface AXSubsystemAXSoundBoard : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemAXSoundBoard)
@interface AXSubsystemAXUIViewService : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemAXUIViewService)
@interface AXSubsystemAXVectorKit : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemAXVectorKit)
@interface AXSubsystemAudioRouting : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemAudioRouting)
@interface AXSubsystemBBServer : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemBBServer)
@interface AXSubsystemBrailleGestures : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemBrailleGestures)
@interface AXSubsystemBrailleHardware : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemBrailleHardware)
@interface AXSubsystemBrokenHomeButton : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemBrokenHomeButton)
@interface AXSubsystemContextKit : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemContextKit)
@interface AXSubsystemDataMigrator : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemDataMigrator)
@interface AXSubsystemEventTap : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemEventTap)
@interface AXSubsystemIPC : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemIPC)
@interface AXSubsystemInvertColors : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemInvertColors)
@interface AXSubsystemLocCaptionPanel : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemLocCaptionPanel)
@interface AXSubsystemMagicTapToggle : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemMagicTapToggle)
@interface AXSubsystemMagnifier : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemMagnifier)
@interface AXSubsystemMagnifierBright : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemMagnifierBright)
@interface AXSubsystemPronunciations : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemPronunciations)
@interface AXSubsystemSBServer : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemSBServer)
@interface AXSubsystemSCElementNav : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemSCElementNav)
@interface AXSubsystemSCPauseResume : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemSCPauseResume)
@interface AXSubsystemSpeakFingerManager : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemSpeakFingerManager)
@interface AXSubsystemSpeakSelection : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemSpeakSelection)
@interface AXSubsystemSpeakThis : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemSpeakThis)
@interface AXSubsystemSpeakTyping : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemSpeakTyping)
@interface AXSubsystemSpeechAssetDownloader : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemSpeechAssetDownloader)
@interface AXSubsystemSwitchControlHardware : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemSwitchControlHardware)
@interface AXSubsystemUserInterfaceService : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemUserInterfaceService)
@interface AXSubsystemVOTAudio : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemVOTAudio)
@interface AXSubsystemVOTiCloud : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemVOTiCloud)
@interface AXSubsystemVisualAlerts : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemVisualAlerts)
@interface AXSubsystemVoiceOver : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemVoiceOver)
@interface AXSubsystemVoiceOverIAP : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemVoiceOverIAP)
@interface AXSubsystemVoiceOverLifeCycle : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemVoiceOverLifeCycle)
@interface AXSubsystemZoom : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXSubsystemZoom)
@interface AXTrampoline : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXTrampoline)
@interface AXUtilitiesCommonStringRuntimeOverrides : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXUtilitiesCommonStringRuntimeOverrides)
@interface AXValidationManager : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXValidationManager)
@interface AXXPCUtilities : NSObject {
}
@end
STUBGEN_CLASS_IMPL(AXXPCUtilities)
@interface _TtC15AXCoreUtilities19AXCoreSettingsStore : NSObject {
}
@end
STUBGEN_CLASS_IMPL(_TtC15AXCoreUtilities19AXCoreSettingsStore)
@interface _TtCO15AXCoreUtilities12AXCTLSupport10SimpleTask : NSObject {
}
@end
STUBGEN_CLASS_IMPL(_TtCO15AXCoreUtilities12AXCTLSupport10SimpleTask)
