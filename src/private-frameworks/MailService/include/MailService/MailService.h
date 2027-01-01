/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef MAILSERVICE_H
#define MAILSERVICE_H

#import <Foundation/Foundation.h>

#ifndef MAILSERVICE_EXPORT
#define MAILSERVICE_EXPORT __attribute__((visibility("default")))
#endif

MAILSERVICE_EXPORT extern NSString * const MSPersistenceInfoKeyLastUsedVersionDirectoryName;
MAILSERVICE_EXPORT extern NSString * const MSPersistenceInfoKeyVersionDirectoryIdentifiers;

MAILSERVICE_EXPORT @interface MSClient : NSObject @end
MAILSERVICE_EXPORT @interface MSEmailModel : NSObject @end
MAILSERVICE_EXPORT @interface MSExternalUpdatesManager : NSObject @end

#endif
