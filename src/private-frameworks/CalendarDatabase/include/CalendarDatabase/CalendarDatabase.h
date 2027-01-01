/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CALENDARDATABASE_H
#define CALENDARDATABASE_H

#import <Foundation/Foundation.h>

#ifndef CALENDARDATABASE_EXPORT
#define CALENDARDATABASE_EXPORT __attribute__((visibility("default")))
#endif

CALENDARDATABASE_EXPORT extern NSString * const EKCalendarItemProperty_attendeesRaw;
CALENDARDATABASE_EXPORT extern NSString * const EKCalendarItemProperty_calendar;
CALENDARDATABASE_EXPORT extern NSString * const EKCalendarProperty_colorStringRaw;

/* Rung 4: values from a guest probe (see PROVENANCE.md). GUESS: const and the exact type. */
CALENDARDATABASE_EXPORT extern const int kDefaultLocalStoreFlags;
CALENDARDATABASE_EXPORT extern const int kDefaultLocalStoreFlags2;

CALENDARDATABASE_EXPORT @interface CDBPreferences : NSObject @end

#endif
