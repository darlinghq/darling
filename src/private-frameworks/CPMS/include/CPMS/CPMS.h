/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CPMS_H
#define CPMS_H

#import <Foundation/Foundation.h>

FOUNDATION_EXPORT NSString * const CPMSErrorDomain;
FOUNDATION_EXPORT NSString * const kCPMSPowerTimeScale100ms;
FOUNDATION_EXPORT NSString * const kCPMSPowerTimeScale1s;
FOUNDATION_EXPORT NSString * const kCPMSPowerTimeScaleInstantaneous;
FOUNDATION_EXPORT NSString * const kCPMSPowerTimeScaleThermal;
FOUNDATION_EXPORT NSString * const kPPMBatteryModelStepBaseDurationStr;
FOUNDATION_EXPORT NSString * const kPPMBatteryModelStepBaseStr;
FOUNDATION_EXPORT NSString * const kPPMBatteryModelStepPulseDurationStr;
FOUNDATION_EXPORT NSString * const kPPMBatteryModelStepPulseStr;
FOUNDATION_EXPORT NSString * const kPPMBatteryModelStepSpikeDurationStr;
FOUNDATION_EXPORT NSString * const kPPMBatteryModelStepSpikeStr;
FOUNDATION_EXPORT NSString * const kPPMBatteryModelStepUVLODurationStr;
FOUNDATION_EXPORT NSString * const kPPMBatteryModelStepUVLOStr;

// GUESS: writable data global (writable segment confirmed by guest dlsym probe; width/initial value unprobed).
FOUNDATION_EXPORT int suppressAssert;

@interface CPMSAgent : NSObject
@end

@interface CPMSClientDescription : NSObject
@end

@interface CPMSStateReader : NSObject
@end

#endif
