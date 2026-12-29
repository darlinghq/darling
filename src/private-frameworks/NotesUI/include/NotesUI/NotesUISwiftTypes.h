/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Types that only the Swift names of NotesUI mention. Nothing here is implemented or exported. */

#ifndef NOTESUISWIFTTYPES_H
#define NOTESUISWIFTTYPES_H

#import <AppKit/AppKit.h>
// CoreSpotlight has no module map, so Swift only sees CSSearchableItem through this include.
#import <CoreSpotlight/CoreSpotlight.h>
#import <CoreData/CoreData.h>
// NFNote, which NotesHTML exports.
#import <NotesHTML/NotesHTML.h>

@protocol ICActivityStreamCoordinating <NSObject>
@end

typedef NS_OPTIONS(NSUInteger, ICNoteAttributeOptions) {
	ICNoteAttributeOptionsNone = 0,
};

@interface ICTTTextStorage : NSTextStorage
@end

#endif
