// CFLAGS: -fobjc-arc -framework Foundation -framework CoreGraphics -framework ClassKit
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* The contexts, activities and searches of ClassKit work as its public documentation says. */
#import <ClassKit/ClassKit.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(condition) do { if (!(condition)) { printf("FAIL line %d: %s\n", __LINE__, #condition); failures++; } } while (0)

static CLSContext *make(NSString *identifier) { return [[CLSContext alloc] initWithType:0 identifier:identifier title:identifier]; }

@interface Maker : NSObject <CLSDataStoreDelegate>
@property (nonatomic) NSMutableArray *asked;
@end
@implementation Maker
- (CLSContext *)createContextForIdentifier:(NSString *)identifier parentContext:(CLSContext *)parent parentIdentifierPath:(NSArray *)path
{
	[self.asked addObject:[path arrayByAddingObject:identifier]];
	return [identifier isEqual:@"unknown"] ? nil : make(identifier);
}
@end

/* Runs a method with a completion handler and gives the result; -1 stands for a handler that was not called. */
static id wait_for(void (^start)(void (^done)(id, NSError *)))
{
	__block id answer = @-1;
	dispatch_semaphore_t called = dispatch_semaphore_create(0);
	start(^(id result, NSError *error) { answer = error ?: result; dispatch_semaphore_signal(called); });
	dispatch_semaphore_wait(called, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC));
	return answer;
}
static NSArray *identifiers(id contexts) { return [contexts isKindOfClass:NSArray.class] ? [contexts valueForKey:@"identifier"] : contexts; }
static NSArray *along(NSArray *path)
{
	return identifiers(wait_for(^(void (^done)(id, NSError *)) { [CLSDataStore.shared contextsMatchingIdentifierPath:path completion:done]; }));
}
static NSArray *matching(NSPredicate *predicate)
{
	return identifiers(wait_for(^(void (^done)(id, NSError *)) { [CLSDataStore.shared contextsMatchingPredicate:predicate completion:done]; }));
}

int main(void)
{
	@autoreleasepool {
		CLSDataStore *store = CLSDataStore.shared;
		CLSContext *top = store.mainAppContext;
		CHECK(store && store == CLSDataStore.shared && top && top == store.mainAppContext && !top.parent);
		CHECK(top.identifier.length > 0 && [top.identifierPath isEqual:@[top.identifier]]);

		CLSContext *chapter = make(@"chapter"), *quiz = make(@"quiz");
		CHECK(chapter.assignable && !chapter.active && chapter.suggestedAge.location == 0 && chapter.dateCreated);
		[top addChildContext:chapter];
		[chapter addChildContext:quiz];
		CHECK(quiz.parent == chapter && [quiz.identifierPath isEqual:(@[top.identifier, @"chapter", @"quiz"])]);
		BOOL threw = NO;
		@try { [top addChildContext:make(@"chapter")]; } @catch (NSException *exception) { threw = YES; }
		CHECK(threw);
		threw = NO;
		@try { [quiz addChildContext:chapter]; } @catch (NSException *exception) { threw = YES; }
		CHECK(threw && chapter.parent == top);

		CHECK([along(@[@"chapter", @"quiz"]) isEqual:(@[@"chapter", @"quiz"])]);
		CHECK([along(quiz.identifierPath) isEqual:quiz.identifierPath]);
		CHECK([along(@[@"chapter", @"new"]) isEqual:@[@"chapter"]]);
		Maker *maker = [Maker new];
		maker.asked = [NSMutableArray new];
		store.delegate = maker;
		CHECK([along(@[@"chapter", @"new", @"unknown", @"more"]) isEqual:(@[@"chapter", @"new"])]);
		CHECK([maker.asked isEqual:(@[@[top.identifier, @"chapter", @"new"], @[top.identifier, @"chapter", @"new", @"unknown"]])]);
		CHECK([matching([NSPredicate predicateWithFormat:@"%K == %@", CLSPredicateKeyPathParent, chapter]) isEqual:(@[@"quiz", @"new"])]);
		CHECK(wait_for(^(void (^done)(id, NSError *)) { [chapter descendantMatchingIdentifierPath:@[@"quiz"] completion:done]; }) == quiz);
		CHECK([wait_for(^(void (^done)(id, NSError *)) { [chapter descendantMatchingIdentifierPath:@[@"unknown"] completion:done]; }) isKindOfClass:NSError.class]);
		maker.asked = nil; /* The delegate runs on many threads now. */
		dispatch_apply(200, dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^(size_t i) {
			[store contextsMatchingIdentifierPath:@[@"many", [NSString stringWithFormat:@"%zu", i / 8]] completion:^(NSArray *found, NSError *error) {}];
		});
		CHECK(along(@[@"many", @"24"]).count == 2);
		CHECK(matching([NSPredicate predicateWithFormat:@"parent.identifier == 'many'"]).count == 25);

		CLSContext *other = make(@"other");
		[top addChildContext:other];
		[other addChildContext:quiz];
		CHECK(quiz.parent == other && matching([NSPredicate predicateWithFormat:@"identifier == 'quiz'"]).count == 1);
		[chapter addChildContext:quiz];
		[chapter addChildContext:quiz];
		CHECK(quiz.parent == chapter && matching([NSPredicate predicateWithFormat:@"identifier == 'quiz'"]).count == 1);
		[other addNavigationChildContext:quiz];
		[other addNavigationChildContext:quiz];
		CHECK([other.navigationChildContexts isEqual:@[quiz]] && quiz.parent == chapter);
		[other removeNavigationChildContext:quiz];
		CHECK(other.navigationChildContexts.count == 0);

		[chapter becomeActive];
		[quiz becomeActive];
		CHECK(quiz.active && !chapter.active && store.activeContext == quiz);
		[chapter resignActive];
		CHECK(store.activeContext == quiz);
		[quiz resignActive];
		CHECK(!store.activeContext);

		CLSActivity *first = [quiz createNewActivity];
		CHECK(first && quiz.currentActivity == first && first.duration == 0 && !first.started && !store.runningActivity);
		[first start];
		usleep(20000);
		CHECK(first.started && store.runningActivity == first && first.duration > 0);
		[first stop];
		NSTimeInterval paused = first.duration;
		[first start];
		usleep(20000);
		CHECK(first.started && first.duration > paused);
		CLSActivityItem *item = [CLSActivityItem new];
		first.primaryActivityItem = item;
		[first addAdditionalActivityItem:item];
		CHECK([first.additionalActivityItems isEqual:@[item]]);
		[first removeAllActivityItems];
		CHECK(first.additionalActivityItems.count == 0 && !first.primaryActivityItem);
		[first addProgressRangeFromStart:0 toEnd:0.5];
		CHECK(first.progress == 0.5);
		CLSActivity *second = [quiz createNewActivity];
		NSTimeInterval duration = first.duration;
		usleep(20000);
		CHECK(!first.started && first.duration == duration && quiz.currentActivity == second && !store.runningActivity);

		[first start];
		CHECK(!first.started);

		[second start];
		[quiz becomeActive];
		[store removeContext:chapter];
		CHECK(!chapter.parent && !store.activeContext && !store.runningActivity);
		CHECK(matching([NSPredicate predicateWithFormat:@"identifier == 'quiz'"]).count == 0);
		CHECK([wait_for(^(void (^done)(id, NSError *)) {
			[store checkIsAssignedDocument:[NSURL fileURLWithPath:@"/"] completion:^(BOOL assigned, NSError *error) { done(@(assigned), error); }];
		}) isEqual:@NO]);
		CHECK([wait_for(^(void (^done)(id, NSError *)) { [store fetchActivityForURL:[NSURL fileURLWithPath:@"/"] completion:done]; }) isKindOfClass:NSError.class]);

		CGColorSpaceRef gray = CGColorSpaceCreateDeviceGray();
		CGContextRef bitmap = CGBitmapContextCreate(NULL, 80, 80, 8, 80, gray, kCGImageAlphaNone);
		CGImageRef image = CGBitmapContextCreateImage(bitmap);
		other.thumbnail = image;
		CGImageRelease(image);
		CHECK(image && other.thumbnail == image && CGImageGetWidth(other.thumbnail) == 80);
		other.thumbnail = NULL;
		CHECK(!other.thumbnail);
		CGContextRelease(bitmap);
		CGColorSpaceRelease(gray);
		CHECK(!wait_for(^(void (^done)(id, NSError *)) { [store saveWithCompletion:^(NSError *error) { done(nil, error); }]; }));
		[store saveWithCompletion:nil];

		int64_t dimension = 0; // the bytes, whatever type the header gives
		memcpy(&dimension, &CLSContextThumbnailMaximumAllowedDimension, sizeof dimension);
		CHECK(dimension == 330);
		CHECK([[CLSQuery new] isKindOfClass:NSObject.class]);
		if (!failures) printf("PASS: classkit\n");
		return failures != 0;
	}
}
