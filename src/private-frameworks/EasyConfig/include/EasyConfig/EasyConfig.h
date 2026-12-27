/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef EASYCONFIG_H
#define EASYCONFIG_H

#import <Foundation/Foundation.h>

#ifndef EASYCONFIG_EXPORT
#define EASYCONFIG_EXPORT __attribute__((visibility("default")))
#endif

EASYCONFIG_EXPORT extern NSString * const EasyConfigDeviceProgressNotification;
EASYCONFIG_EXPORT extern NSString * const EasyConfigDeviceStoppedNotification;
EASYCONFIG_EXPORT extern NSString * const EasyConfigKey_Name;
EASYCONFIG_EXPORT extern NSString * const EasyConfigKey_PlayPassword;
EASYCONFIG_EXPORT extern NSString * const EasyConfigKey_Progress;
EASYCONFIG_EXPORT extern NSString * const EasyConfigKey_ReasonError;
EASYCONFIG_EXPORT extern NSString * const EasyConfigKey_Response;
EASYCONFIG_EXPORT extern NSString * const EasyConfigKey_WiFiPSK;
EASYCONFIG_EXPORT extern NSString * const EasyConfigKey_WiFiSSID;

EASYCONFIG_EXPORT @interface EasyConfigDevice : NSObject @end

#endif
