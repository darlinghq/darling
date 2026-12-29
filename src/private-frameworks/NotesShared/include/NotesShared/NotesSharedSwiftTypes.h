/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Objective-C types that the names of the Swift sources refer to. Their cases and members are not known. */

#ifndef NOTESSHAREDSWIFTTYPES_H
#define NOTESSHAREDSWIFTTYPES_H

#import <NotesShared/NotesShared.h>

typedef NS_ENUM(NSInteger, ICNotesVersion) {
	ICNotesVersionUnknown = 0,
};

typedef NS_ENUM(NSInteger, ICCRMergeResult) {
	ICCRMergeResultUnknown = 0,
};

@protocol ICAccountObject <NSObject>
@end
@protocol ICAttachmentObject <NSObject>
@end
@protocol ICFolderObject <NSObject>
@end
@protocol ICLegacyContext <NSObject>
@end
@protocol ICSearchIndexableNote <NSObject>
@end
@protocol ICTableObject <NSObject>
@end

@interface ICCloudSyncingObjectActivityEvent : NSObject
@end

@interface ICTTAudioDocument : NSObject
@end

@interface ICTTMergeableString : NSObject
@end

#endif
