/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

// The C and Objective-C types that the Swift API of MailUI names. Swift takes the enumerations as structures, which is
// how the names of the functions encode them. GUESS: the raw types.
#import <AppKit/AppKit.h>
@import EmailDaemonShims; // EMMessage

typedef NS_OPTIONS(NSInteger, MUIBucket) { MUIBucketNone = 0 };
typedef NS_OPTIONS(NSInteger, MUIOnboardingTip) { MUIOnboardingTipNone = 0 };
typedef NS_OPTIONS(NSInteger, MUICatchUpFeedbackType) { MUICatchUpFeedbackTypeNone = 0 };

NS_ASSUME_NONNULL_BEGIN

@interface CSSearchableItem : NSObject
@property (copy) NSString *uniqueIdentifier;
@end
@interface CSSearchableItemAttributeSet : NSObject
@end
@interface CSUserQueryContext : NSObject
@end
@interface LPLinkMetadata : NSObject
@end

@interface MUISearchSuggestion : NSObject
@end
@interface MUISearchSuggestionCategory : NSObject
@end
@interface MUIContactSuggestion : MUISearchSuggestion
@end
@interface MUIDocumentSuggestion : MUISearchSuggestion
@end
@interface MUIGenericSuggestion : MUISearchSuggestion
@end
@interface MUILinkSuggestion : MUISearchSuggestion
@end
@interface MUILocationSuggestion : MUISearchSuggestion
@end

@interface ECEmailAddress : NSObject
@end
@protocol ECEmailAddressConvertible <NSObject>
@end
@interface EMMessageObjectID : NSObject
@end
@interface EFPair<First, Second> : NSObject
@end
@interface EMMailbox : NSObject
@end
@interface EMMailboxRepository : NSObject
@end
@interface EMMailboxCategoryCloudStorage : NSObject
@end
@interface EMMessageRepository : NSObject
@end
@interface MFLibraryMessage : NSObject
@end

@protocol MUIOpenMailboxQuicklyDelegate <NSObject>
@end
@interface EMMessageCategoryChangeAction : NSObject
@end

NS_ASSUME_NONNULL_END
