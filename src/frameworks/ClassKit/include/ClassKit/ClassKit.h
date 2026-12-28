/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CLASSKIT_H
#define CLASSKIT_H

#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>

#define CLASSKIT_EXPORT __attribute__((visibility("default")))

NS_ASSUME_NONNULL_BEGIN

/* The constants of this enumeration are missing, because their values are not known. */
typedef NSInteger CLSContextType;
typedef NSString *CLSContextTopic;
typedef NSString *CLSPredicateKeyPath;

CLASSKIT_EXPORT extern const NSInteger CLSContextThumbnailMaximumAllowedDimension;
CLASSKIT_EXPORT extern CLSPredicateKeyPath const CLSPredicateKeyPathParent;

@class CLSProgressReportingCapability;

CLASSKIT_EXPORT @interface CLSObject : NSObject
@property (nonatomic, strong, readonly) NSDate *dateCreated;
@property (nonatomic, strong, readonly) NSDate *dateLastModified;
@end

CLASSKIT_EXPORT @interface CLSActivityItem : CLSObject
@property (nonatomic, copy, readonly) NSString *identifier;
@property (nonatomic, copy) NSString *title;
@end

CLASSKIT_EXPORT @interface CLSActivity : CLSObject
@property (nonatomic, assign) double progress;
@property (nonatomic, assign, readonly) NSTimeInterval duration;
@property (nonatomic, assign, readonly, getter=isStarted) BOOL started;
@property (nonatomic, strong, nullable) CLSActivityItem *primaryActivityItem;
@property (nonatomic, strong, readonly) NSArray<__kindof CLSActivityItem *> *additionalActivityItems;
- (void)start;
- (void)stop;
- (void)addProgressRangeFromStart:(double)start toEnd:(double)end;
- (void)addAdditionalActivityItem:(CLSActivityItem *)activityItem;
- (void)removeAllActivityItems;
@end

CLASSKIT_EXPORT @interface CLSContext : CLSObject
@property (nonatomic, copy, readonly) NSString *identifier;
@property (nonatomic, copy, readonly) NSArray<NSString *> *identifierPath;
@property (nonatomic, assign, readonly) CLSContextType type;
@property (nonatomic, copy, nullable) NSString *customTypeName;
@property (nonatomic, copy) NSString *title;
@property (nonatomic, copy, nullable) NSString *summary;
@property (nonatomic, copy, nullable) CLSContextTopic topic;
@property (nonatomic, nullable) CGImageRef thumbnail;
@property (nonatomic, strong, nullable) NSURL *universalLinkURL;
@property (nonatomic, assign) NSInteger displayOrder;
@property (nonatomic, assign) NSRange suggestedAge;
@property (nonatomic, assign) NSRange suggestedCompletionTime;
@property (nonatomic, assign, getter=isAssignable) BOOL assignable;
@property (nonatomic, assign, readonly, getter=isActive) BOOL active;
@property (nonatomic, weak, readonly, nullable) CLSContext *parent;
@property (nonatomic, strong, readonly, nullable) CLSActivity *currentActivity;
@property (nonatomic, copy, readonly) NSArray<CLSContext *> *navigationChildContexts;
@property (nonatomic, copy, readonly) NSSet<CLSProgressReportingCapability *> *progressReportingCapabilities;
- (instancetype)initWithType:(CLSContextType)type identifier:(NSString *)identifier title:(NSString *)title;
- (void)setType:(CLSContextType)type;
- (void)becomeActive;
- (void)resignActive;
- (CLSActivity *)createNewActivity;
- (void)addChildContext:(CLSContext *)child;
- (void)removeFromParent;
- (void)addNavigationChildContext:(CLSContext *)child;
- (void)removeNavigationChildContext:(CLSContext *)child;
- (void)addProgressReportingCapabilities:(NSSet<CLSProgressReportingCapability *> *)capabilities;
- (void)resetProgressReportingCapabilities;
- (void)descendantMatchingIdentifierPath:(NSArray<NSString *> *)identifierPath
	completion:(void (^)(CLSContext *_Nullable context, NSError *_Nullable error))completion;
@end

@protocol CLSDataStoreDelegate <NSObject>
- (nullable CLSContext *)createContextForIdentifier:(NSString *)identifier parentContext:(CLSContext *)parentContext
	parentIdentifierPath:(NSArray<NSString *> *)parentIdentifierPath;
@end

CLASSKIT_EXPORT @interface CLSDataStore : NSObject
@property (class, nonatomic, strong, readonly) CLSDataStore *shared;
@property (nonatomic, weak, nullable) id<CLSDataStoreDelegate> delegate;
@property (nonatomic, strong, readonly) CLSContext *mainAppContext;
@property (nonatomic, strong, readonly, nullable) CLSContext *activeContext;
@property (nonatomic, strong, readonly, nullable) CLSActivity *runningActivity;
- (void)contextsMatchingPredicate:(NSPredicate *)predicate
	completion:(void (^)(NSArray<CLSContext *> *contexts, NSError *_Nullable error))completion;
- (void)contextsMatchingIdentifierPath:(NSArray<NSString *> *)identifierPath
	completion:(void (^)(NSArray<CLSContext *> *contexts, NSError *_Nullable error))completion;
- (void)removeContext:(CLSContext *)context;
- (void)saveWithCompletion:(void (^_Nullable)(NSError *_Nullable error))completion;
- (void)completeAllAssignedActivitiesMatching:(NSArray<NSString *> *)contextPath;
- (void)fetchActivityForURL:(NSURL *)url completion:(void (^)(CLSActivity *_Nullable activity, NSError *_Nullable error))completion;
- (void)checkIsAssignedDocument:(NSURL *)documentURL completion:(void (^)(BOOL isAssignedDocument, NSError *_Nullable error))completion;
@end

/* Not in the public documentation. */
CLASSKIT_EXPORT @interface CLSQuery : NSObject
@end

NS_ASSUME_NONNULL_END

#endif
