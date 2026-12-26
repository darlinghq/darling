/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef REGULATORYDOMAIN_H
#define REGULATORYDOMAIN_H

#import <Foundation/Foundation.h>

#ifndef REGULATORYDOMAIN_EXPORT
#define REGULATORYDOMAIN_EXPORT __attribute__((visibility("default")))
#endif

/* GUESS: exact C/ObjC declared type unknown (NSString *const vs CFStringRef). */
extern REGULATORYDOMAIN_EXPORT NSString *const kRDUpdateKeyCountryCodes;
extern REGULATORYDOMAIN_EXPORT NSString *const kRDUpdateKeyInDisputedArea;
extern REGULATORYDOMAIN_EXPORT NSString *const kRegulatoryDomainMontaraUpdateNotification;
extern REGULATORYDOMAIN_EXPORT NSString *const kRegulatoryDomainUpdateNotification;

/* GUESS: exact C types, widths, and values unknown; revisit if bound or read wider than int. */
extern REGULATORYDOMAIN_EXPORT const int kRDPriorityGEOIP;
extern REGULATORYDOMAIN_EXPORT const int kRDPriorityNearbyCellsMCC;
extern REGULATORYDOMAIN_EXPORT const int kRDPriorityServingCellMCC;
extern REGULATORYDOMAIN_EXPORT const int kRDPrioritySingleLocation;
extern REGULATORYDOMAIN_EXPORT const int kRDPriorityWiFiAP;

/* GUESS: exact signatures, parameter types, return types, and behavior unknown. */
extern REGULATORYDOMAIN_EXPORT void *RDClearCacheData(void);
extern REGULATORYDOMAIN_EXPORT void *RDForceCacheRecompute(void);
extern REGULATORYDOMAIN_EXPORT void *RDKickstartDaemon(void);
extern REGULATORYDOMAIN_EXPORT void *RDSetCacheLockState(void);
extern REGULATORYDOMAIN_EXPORT void *RDTriggerUpdateToEligibilityEngine(void);
extern REGULATORYDOMAIN_EXPORT void *RDUpdateCountryCodeFromMCC(void);
extern REGULATORYDOMAIN_EXPORT void *RDUpdateCountryCodeFromPeer(void);
extern REGULATORYDOMAIN_EXPORT void *RDUpdateCountryCodeFromPeerInfo(void);
extern REGULATORYDOMAIN_EXPORT void *RDUpdateCountryCodeFromWiFiAPs(void);
extern REGULATORYDOMAIN_EXPORT void *RDUpdateCountryCodeInfoFromLocation(void);
extern REGULATORYDOMAIN_EXPORT void *RDUpdateCountryCodesFromGeoIP(void);
extern REGULATORYDOMAIN_EXPORT void *RDUpdateCountryCodesFromLocation(void);
extern REGULATORYDOMAIN_EXPORT void *RDUpdateCountryCodesFromNearbyCells(void);
extern REGULATORYDOMAIN_EXPORT void *RDUpdateCountryCodesFromPeer(void);
extern REGULATORYDOMAIN_EXPORT void *RDUpdateCountryCodesFromServingCell(void);
extern REGULATORYDOMAIN_EXPORT void *RDUpdateCountryCodesFromWiFiAPs(void);

/* No exported ivars in upstream export metadata; do not fabricate padding ivars. */
REGULATORYDOMAIN_EXPORT
@interface RDCachedData : NSObject
@end

REGULATORYDOMAIN_EXPORT
@interface RDEstimate : NSObject
@end

REGULATORYDOMAIN_EXPORT
@interface RDStatusShareWrapper : NSObject
@end

#endif
