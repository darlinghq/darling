/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <SidecarCore/SidecarCore.h>
#include <stddef.h>

#define SC_EXPORT __attribute__((visibility("default")))

/* String constants (exact values from Rung 2 black-box guest probe) */
SC_EXPORT NSString *const SidecarDevicesChangedNotification = @"SidecarDevicesChangedNotification";
SC_EXPORT NSString *const SidecarDisplayManagerConnectedDevicesChangedNotification = @"SidecarDisplayManagerConnectedDevicesChangedNotification";
SC_EXPORT NSString *const SidecarDisplayManagerPreferencesChangedNotification = @"SidecarDisplayManagerPreferencesChangedNotification";
SC_EXPORT NSString *const SidecarDisplayReceivingManagerSendingDeviceSessionStatesChangedNotification = @"SidecarDisplayReceivingManagerSendingDeviceSessionStatesChangedNotification";
SC_EXPORT NSString *const SidecarErrorDomain = @"SidecarErrorDomain";
SC_EXPORT NSString *const SidecarPasteboardInfoType = @"com.apple.sidecar.pasteboard-info";
SC_EXPORT NSString *const SidecarServiceNameAnnotation = @"SidecarServiceNameAnnotation";
SC_EXPORT NSString *const SidecarServiceNameCapture = @"SidecarServiceNameCapture";
SC_EXPORT NSString *const SidecarServiceNameDisplay = @"SidecarServiceNameDisplay";
SC_EXPORT NSString *const SidecarServiceNameMarkupDisplay = @"SidecarServiceNameMarkupDisplay";
SC_EXPORT NSString *const SidecarServiceNameScanDocument = @"SidecarServiceNameScanDocument";
SC_EXPORT NSString *const SidecarServiceNameScanLosslessDocument = @"SidecarServiceNameScanLosslessDocument";
SC_EXPORT NSString *const SidecarServiceNameSignature = @"SidecarServiceNameSignature";
SC_EXPORT NSString *const SidecarServiceNameSketch = @"SidecarServiceNameSketch";
SC_EXPORT NSString *const SidecarServiceNameTakePhoto = @"SidecarServiceNameTakePhoto";

/* Non-ObjC / scalar / struct constants (GUESS: exact type and value UNKNOWN) */
SC_EXPORT __attribute__((aligned(8))) const unsigned char SidecarPDFDefaultPageRect[32] = {0};
SC_EXPORT __attribute__((aligned(8))) const double SidecarPDFJPEGCompression = 0.0;

/* C functions (all 38 signatures/semantics UNKNOWN; conservative GUESS stubs) */
SC_EXPORT int SidecarDeviceGeneration(void) { return 0; }
SC_EXPORT NSString *SidecarDeviceVisualDetectabilityAsNSString(void) { return nil; }
SC_EXPORT void SidecarDiagnose(void) {}
SC_EXPORT int SidecarDisplayIsSupportedMac(void) { return 0; }
SC_EXPORT int SidecarDisplayIsSupportedReceivingDevice(void) { return 0; }
SC_EXPORT unsigned long long SidecarGetProcessUniqueID(void) { return 0; }
SC_EXPORT void SidecarMapTableAddObject(void) {}
SC_EXPORT void *SidecarMapTableCreateStrong(void) { return NULL; }
SC_EXPORT void *SidecarMapTableCreateWeak(void) { return NULL; }
SC_EXPORT unsigned long SidecarMapTableGetCount(void) { return 0; }
SC_EXPORT unsigned long SidecarMapTableGetHandle(void) { return 0; }
SC_EXPORT void *SidecarMapTableGetObject(void) { return NULL; }
SC_EXPORT void SidecarMapTableIterateObjects(void) {}
SC_EXPORT void SidecarMapTableRemoveAllObjects(void) {}
SC_EXPORT void SidecarMapTableRemoveObject(void) {}
SC_EXPORT void SidecarMapTableReplaceObject(void) {}
SC_EXPORT void *SidecarMessageCreateMutable(void) { return NULL; }
SC_EXPORT void *SidecarMessageGetDefaults(void) { return NULL; }
SC_EXPORT void *SidecarMessageGetDictionaryRepresentation(void) { return NULL; }
SC_EXPORT void *SidecarMessageGetItemData(void) { return NULL; }
SC_EXPORT unsigned long long SidecarMessageGetRequestID(void) { return 0; }
SC_EXPORT void *SidecarMessageGetServiceName(void) { return NULL; }
SC_EXPORT unsigned long long SidecarMessageGetTransferID(void) { return 0; }
SC_EXPORT long SidecarMessageGetType(void) { return 0; }
SC_EXPORT void SidecarMessageSetDefaults(void) {}
SC_EXPORT void SidecarMessageSetItemData(void) {}
SC_EXPORT void SidecarMessageSetItemMetaData(void) {}
SC_EXPORT void SidecarMessageSetRequestID(void) {}
SC_EXPORT void SidecarMessageSetServiceName(void) {}
SC_EXPORT void SidecarMessageSetTransferID(void) {}
SC_EXPORT void SidecarMessageSetType(void) {}
SC_EXPORT void SidecarOptOutOfReconnect(void) {}
SC_EXPORT void SidecarRegisterServicePresenter(void) {}
SC_EXPORT void SidecarRegisterServiceProvider(void) {}
SC_EXPORT void SidecarServicePresenterReady(void) {}
SC_EXPORT void SidecarServiceProviderReady(void) {}
SC_EXPORT NSString *SidecarSessionStateAsNSString(void) { return nil; }
SC_EXPORT void *makeDeviceIdentifierMap(void) { return NULL; }

/*
 * Objective-C classes (15 classes). On LP64, opaque per-class _sc_pad_* ivars
 * live inside implementation blocks so _OBJC_IVAR_ symbols stay private
 * external and are not exported by the framework.
 */
#if defined(__LP64__)
#define SC_PAD_CLASS(name, pad_bytes) \
	@implementation name { unsigned char _sc_pad_##name[pad_bytes]; } @end
#else
#define SC_PAD_CLASS(name, pad_bytes) \
	@implementation name @end
#endif

@implementation SidecarDisplayReceivingManager @end
@implementation SidecarRelayDelegateConduit @end
SC_PAD_CLASS(SidecarService, 8)
SC_PAD_CLASS(SidecarItem, 16)
SC_PAD_CLASS(SidecarDisplaySendingDeviceSessionState, 24)
SC_PAD_CLASS(SidecarMapTable, 24)
SC_PAD_CLASS(SidecarPasteboardInfo, 24)
SC_PAD_CLASS(SidecarStream, 48)
SC_PAD_CLASS(SidecarDisplayManager, 64)
SC_PAD_CLASS(SidecarSession, 80)
SC_PAD_CLASS(SidecarDevice, 88)
SC_PAD_CLASS(SidecarRequest, 152)
SC_PAD_CLASS(SidecarResponse, 8)
@implementation SidecarDebugRequest @end
SC_PAD_CLASS(SidecarDisplayConfig, 184)

#undef SC_PAD_CLASS
#undef SC_EXPORT
