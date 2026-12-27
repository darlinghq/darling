/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef _SIDECARCORE_H_
#define _SIDECARCORE_H_

#import <Foundation/Foundation.h>

#ifdef __cplusplus
extern "C" {
#endif

/* String constants (exact values from Rung 2 black-box guest probe) */
extern NSString *const SidecarDevicesChangedNotification;
extern NSString *const SidecarDisplayManagerConnectedDevicesChangedNotification;
extern NSString *const SidecarDisplayManagerPreferencesChangedNotification;
extern NSString *const SidecarDisplayReceivingManagerSendingDeviceSessionStatesChangedNotification;
extern NSString *const SidecarErrorDomain;
extern NSString *const SidecarPasteboardInfoType;
extern NSString *const SidecarServiceNameAnnotation;
extern NSString *const SidecarServiceNameCapture;
extern NSString *const SidecarServiceNameDisplay;
extern NSString *const SidecarServiceNameMarkupDisplay;
extern NSString *const SidecarServiceNameScanDocument;
extern NSString *const SidecarServiceNameScanLosslessDocument;
extern NSString *const SidecarServiceNameSignature;
extern NSString *const SidecarServiceNameSketch;
extern NSString *const SidecarServiceNameTakePhoto;

/* Non-ObjC / scalar / struct constants (GUESS: exact type and value UNKNOWN) */
extern const unsigned char SidecarPDFDefaultPageRect[32];
extern const double SidecarPDFJPEGCompression;

/* C functions (all 38 prototypes and semantics UNKNOWN; conservative GUESS stubs) */
int SidecarDeviceGeneration(void);
NSString *SidecarDeviceVisualDetectabilityAsNSString(void);
void SidecarDiagnose(void);
int SidecarDisplayIsSupportedMac(void);
int SidecarDisplayIsSupportedReceivingDevice(void);
unsigned long long SidecarGetProcessUniqueID(void);
void SidecarMapTableAddObject(void);
void *SidecarMapTableCreateStrong(void);
void *SidecarMapTableCreateWeak(void);
unsigned long SidecarMapTableGetCount(void);
unsigned long SidecarMapTableGetHandle(void);
void *SidecarMapTableGetObject(void);
void SidecarMapTableIterateObjects(void);
void SidecarMapTableRemoveAllObjects(void);
void SidecarMapTableRemoveObject(void);
void SidecarMapTableReplaceObject(void);
void *SidecarMessageCreateMutable(void);
void *SidecarMessageGetDefaults(void);
void *SidecarMessageGetDictionaryRepresentation(void);
void *SidecarMessageGetItemData(void);
unsigned long long SidecarMessageGetRequestID(void);
void *SidecarMessageGetServiceName(void);
unsigned long long SidecarMessageGetTransferID(void);
long SidecarMessageGetType(void);
void SidecarMessageSetDefaults(void);
void SidecarMessageSetItemData(void);
void SidecarMessageSetItemMetaData(void);
void SidecarMessageSetRequestID(void);
void SidecarMessageSetServiceName(void);
void SidecarMessageSetTransferID(void);
void SidecarMessageSetType(void);
void SidecarOptOutOfReconnect(void);
void SidecarRegisterServicePresenter(void);
void SidecarRegisterServiceProvider(void);
void SidecarServicePresenterReady(void);
void SidecarServiceProviderReady(void);
NSString *SidecarSessionStateAsNSString(void);
void *makeDeviceIdentifierMap(void);

#ifdef __cplusplus
}
#endif

/*
 * Objective-C classes (15 classes; superclasses and LP64 instanceSize values
 * from Rung 2 black-box guest probe). On ILP32 (i386), fragile ObjC 1.0 ABI
 * requires ivars in the interface; i386 instanceSize is UNKNOWN and the pad
 * byte count is a conservative GUESS placeholder.
 */
#define SC_CLASS_EXPORT __attribute__((visibility("default")))

#if !defined(__LP64__)
#define SC_DECL_PAD_CLASS(name, super, pad_bytes) \
	SC_CLASS_EXPORT @interface name : super { @private unsigned char _sc_pad_##name[pad_bytes]; } @end
#else
#define SC_DECL_PAD_CLASS(name, super, pad_bytes) \
	SC_CLASS_EXPORT @interface name : super @end
#endif

SC_CLASS_EXPORT @interface SidecarDisplayReceivingManager : NSObject @end
SC_CLASS_EXPORT @interface SidecarRelayDelegateConduit : NSObject @end
SC_DECL_PAD_CLASS(SidecarService, NSObject, 8)
SC_DECL_PAD_CLASS(SidecarItem, NSObject, 16)
SC_DECL_PAD_CLASS(SidecarDisplaySendingDeviceSessionState, NSObject, 24)
SC_DECL_PAD_CLASS(SidecarMapTable, NSObject, 24)
SC_DECL_PAD_CLASS(SidecarPasteboardInfo, NSObject, 24)
SC_DECL_PAD_CLASS(SidecarStream, NSObject, 48)
SC_DECL_PAD_CLASS(SidecarDisplayManager, NSObject, 64)
SC_DECL_PAD_CLASS(SidecarSession, NSObject, 80)
SC_DECL_PAD_CLASS(SidecarDevice, NSObject, 88)
SC_DECL_PAD_CLASS(SidecarRequest, NSObject, 152)
SC_DECL_PAD_CLASS(SidecarResponse, SidecarRequest, 8)
SC_CLASS_EXPORT @interface SidecarDebugRequest : SidecarResponse @end
SC_DECL_PAD_CLASS(SidecarDisplayConfig, NSObject, 184)

#undef SC_DECL_PAD_CLASS
#undef SC_CLASS_EXPORT

#endif /* _SIDECARCORE_H_ */
