/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/*
 * ClassKit without Schoolwork: there is no teacher, so nothing is assigned and nothing leaves the process. The contexts
 * live in memory. Apple's documentation says that an app must expect that, because the data store may not keep them.
 */

#import <ClassKit/ClassKit.h>

const NSInteger CLSContextThumbnailMaximumAllowedDimension = 330;
CLSPredicateKeyPath const CLSPredicateKeyPathParent = @"parent";

@interface CLSObject ()
@property (nonatomic, strong, readwrite) NSDate *dateLastModified;
- (void)touch;
@end

@interface CLSActivity ()
- (void)end;
@end

@interface CLSContext ()
@property (nonatomic, strong, readwrite) CLSActivity *currentActivity;
@property (nonatomic, weak, readwrite) CLSContext *parent;
@property (nonatomic, readonly) NSMutableArray<CLSContext *> *children;
- (CLSContext *)childWithIdentifier:(NSString *)identifier;
@end

@interface CLSDataStore ()
@property (nonatomic, strong, readwrite) CLSContext *activeContext;
@property (nonatomic, readonly) NSMutableArray<CLSActivity *> *running;
@end

/* One lock for the whole tree, because a change can touch several contexts. */
static id treeLock(void) { return [CLSDataStore class]; }

static NSError *notFound(NSString *what)
{
	return [NSError errorWithDomain:@"org.darlinghq.ClassKit" code:1 userInfo:@{NSLocalizedDescriptionKey: what}];
}

/* The documentation does not name the queue of the completion handlers. */
static void later(dispatch_block_t block)
{
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), block);
}

@implementation CLSObject
- (instancetype)init
{
	if ((self = [super init])) _dateLastModified = _dateCreated = [NSDate date];
	return self;
}
- (void)touch { self.dateLastModified = [NSDate date]; }
@end

@implementation CLSActivityItem
@end

@implementation CLSActivity {
	NSMutableArray<CLSActivityItem *> *_items;
	NSTimeInterval _total, _startTime;
	BOOL _ended;
}
- (instancetype)init
{
	if ((self = [super init])) _items = [NSMutableArray new];
	return self;
}
- (NSTimeInterval)duration
{
	@synchronized (treeLock()) {
		return _total + (_started ? NSProcessInfo.processInfo.systemUptime - _startTime : 0);
	}
}
- (void)start
{
	@synchronized (treeLock()) {
		if (_started || _ended) return;
		_startTime = NSProcessInfo.processInfo.systemUptime;
		_started = YES;
		[CLSDataStore.shared.running addObject:self];
	}
}
- (void)stop
{
	@synchronized (treeLock()) {
		if (!_started) return;
		_total = self.duration;
		_started = NO;
		[CLSDataStore.shared.running removeObjectIdenticalTo:self];
	}
}
/* A newer attempt has replaced this one, so it cannot start again. */
- (void)end
{
	@synchronized (treeLock()) {
		[self stop];
		_ended = YES;
	}
}
/* The end is how far the student got; the parts before it need not be complete. */
- (void)addProgressRangeFromStart:(double)start toEnd:(double)end { self.progress = MAX(self.progress, end); }
- (void)addAdditionalActivityItem:(CLSActivityItem *)activityItem { @synchronized (treeLock()) { [_items addObject:activityItem]; } }
- (NSArray *)additionalActivityItems { @synchronized (treeLock()) { return [_items copy]; } }
- (void)removeAllActivityItems
{
	@synchronized (treeLock()) {
		[_items removeAllObjects];
		self.primaryActivityItem = nil;
	}
}
@end

@implementation CLSContext {
	NSMutableArray<CLSContext *> *_navigationChildren;
	NSMutableSet<CLSProgressReportingCapability *> *_capabilities;
}
- (instancetype)initWithType:(CLSContextType)type identifier:(NSString *)identifier title:(NSString *)title
{
	if ((self = [super init])) {
		_type = type;
		_identifier = [identifier copy];
		_title = [title copy];
		_assignable = YES;
		_suggestedAge = _suggestedCompletionTime = NSMakeRange(0, NSIntegerMax);
		_children = [NSMutableArray new];
		_navigationChildren = [NSMutableArray new];
		_capabilities = [NSMutableSet new];
	}
	return self;
}
- (void)dealloc { CGImageRelease(_thumbnail); }
- (void)setThumbnail:(CGImageRef)thumbnail
{
	CGImageRetain(thumbnail);
	CGImageRelease(_thumbnail);
	_thumbnail = thumbnail;
}
- (void)setType:(CLSContextType)type { _type = type; [self touch]; }
- (BOOL)isActive { return CLSDataStore.shared.activeContext == self; }
- (void)becomeActive { CLSDataStore.shared.activeContext = self; }
- (void)resignActive { @synchronized (treeLock()) { if (self.active) CLSDataStore.shared.activeContext = nil; } }
- (CLSActivity *)createNewActivity
{
	@synchronized (treeLock()) {
		[_currentActivity end];
		return _currentActivity = [CLSActivity new];
	}
}
- (CLSActivity *)currentActivity { @synchronized (treeLock()) { return _currentActivity; } }

- (NSArray<NSString *> *)identifierPath
{
	@synchronized (treeLock()) {
		NSMutableArray *path = [NSMutableArray new];
		for (CLSContext *context = self; context; context = context.parent) [path insertObject:context.identifier atIndex:0];
		return path;
	}
}
- (CLSContext *)childWithIdentifier:(NSString *)identifier
{
	for (CLSContext *child in _children) if ([child.identifier isEqual:identifier]) return child;
	return nil;
}
- (void)addChildContext:(CLSContext *)child
{
	@synchronized (treeLock()) {
		for (CLSContext *context = self; context; context = context.parent)
			if (context == child) [NSException raise:NSInvalidArgumentException format:@"%@ cannot be below itself", child.identifier];
		CLSContext *other = [self childWithIdentifier:child.identifier];
		if (other == child) return;
		if (other) [NSException raise:NSInvalidArgumentException format:@"There already is a context %@ here", child.identifier];
		[child removeFromParent];
		[_children addObject:child];
		child.parent = self;
		[self touch];
	}
}
- (void)removeFromParent
{
	@synchronized (treeLock()) {
		CLSContext *parent = self.parent;
		self.parent = nil;
		[parent.children removeObjectIdenticalTo:self];
		[parent touch];
	}
}
- (NSArray *)navigationChildContexts { @synchronized (treeLock()) { return [_navigationChildren copy]; } }
- (void)addNavigationChildContext:(CLSContext *)child
{
	@synchronized (treeLock()) { if (![_navigationChildren containsObject:child]) [_navigationChildren addObject:child]; }
}
- (void)removeNavigationChildContext:(CLSContext *)child { @synchronized (treeLock()) { [_navigationChildren removeObject:child]; } }

/* Without the duration that every context reports: the class for it is not here, because no known app uses it. */
- (NSSet *)progressReportingCapabilities { @synchronized (treeLock()) { return [_capabilities copy]; } }
- (void)addProgressReportingCapabilities:(NSSet *)capabilities { @synchronized (treeLock()) { [_capabilities unionSet:capabilities]; } }
- (void)resetProgressReportingCapabilities { @synchronized (treeLock()) { [_capabilities removeAllObjects]; } }

/* The contexts along a path from here, made by the delegate where they are missing; it ends early if one is not made. */
- (NSArray<CLSContext *> *)contextsAlongPath:(NSArray<NSString *> *)path
{
	NSMutableArray *found = [NSMutableArray new];
	CLSContext *context = self;
	for (NSString *identifier in path) {
		CLSContext *child;
		@synchronized (treeLock()) { child = [context childWithIdentifier:identifier]; }
		if (!child) {
			child = [CLSDataStore.shared.delegate createContextForIdentifier:identifier parentContext:context
				parentIdentifierPath:context.identifierPath];
			if (!child) break;
			@synchronized (treeLock()) {
				/* Another search may have added the same context in the meantime. */
				CLSContext *other = [context childWithIdentifier:identifier];
				if (other) child = other;
				else [context addChildContext:child];
			}
		}
		[found addObject:child];
		context = child;
	}
	return found;
}
- (void)descendantMatchingIdentifierPath:(NSArray<NSString *> *)identifierPath
	completion:(void (^)(CLSContext *context, NSError *error))completion
{
	NSArray *found = [self contextsAlongPath:identifierPath];
	CLSContext *context = found.count == identifierPath.count ? found.lastObject : nil;
	later(^{ completion(context, context ? nil : notFound(@"There is no context with this identifier path.")); });
}
@end

@implementation CLSDataStore
@synthesize activeContext = _activeContext;
+ (CLSDataStore *)shared
{
	static CLSDataStore *store;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ store = [self new]; });
	return store;
}
- (instancetype)init
{
	if ((self = [super init])) {
		NSBundle *bundle = NSBundle.mainBundle;
		NSString *name = [bundle objectForInfoDictionaryKey:@"CFBundleName"] ?: NSProcessInfo.processInfo.processName;
		_running = [NSMutableArray new];
		/* Should be the type for an app, but its number is not known. */
		_mainAppContext = [[CLSContext alloc] initWithType:0 identifier:bundle.bundleIdentifier ?: name title:name];
	}
	return self;
}
- (CLSContext *)activeContext { @synchronized (treeLock()) { return _activeContext; } }
- (void)setActiveContext:(CLSContext *)context { @synchronized (treeLock()) { _activeContext = context; } }
- (CLSActivity *)runningActivity { @synchronized (treeLock()) { return _running.lastObject; } }

static void addMatches(CLSContext *context, NSPredicate *predicate, NSMutableArray *matches)
{
	if ([predicate evaluateWithObject:context]) [matches addObject:context];
	for (CLSContext *child in context.children) addMatches(child, predicate, matches);
}
- (void)contextsMatchingPredicate:(NSPredicate *)predicate completion:(void (^)(NSArray<CLSContext *> *, NSError *))completion
{
	NSMutableArray *matches = [NSMutableArray new];
	@synchronized (treeLock()) { addMatches(_mainAppContext, predicate, matches); }
	later(^{ completion(matches, nil); });
}
- (void)contextsMatchingIdentifierPath:(NSArray<NSString *> *)path completion:(void (^)(NSArray<CLSContext *> *, NSError *))completion
{
	/* The path of a context begins with the main one, and the one that apps pass here may leave it out. */
	BOOL full = [path.firstObject isEqual:_mainAppContext.identifier];
	NSArray *found = [_mainAppContext contextsAlongPath:full ? [path subarrayWithRange:NSMakeRange(1, path.count - 1)] : path];
	if (full) found = [@[_mainAppContext] arrayByAddingObjectsFromArray:found];
	later(^{ completion(found, nil); });
}
static void endBelow(CLSContext *context)
{
	[context resignActive];
	[context.currentActivity end];
	for (CLSContext *child in context.children) endBelow(child);
}
- (void)removeContext:(CLSContext *)context
{
	@synchronized (treeLock()) {
		if (context == _mainAppContext) return;
		endBelow(context);
		[context removeFromParent];
	}
}
- (void)saveWithCompletion:(void (^)(NSError *))completion { if (completion) later(^{ completion(nil); }); }
- (void)completeAllAssignedActivitiesMatching:(NSArray<NSString *> *)contextPath {}
- (void)checkIsAssignedDocument:(NSURL *)documentURL completion:(void (^)(BOOL, NSError *))completion
{
	later(^{ completion(NO, nil); });
}
- (void)fetchActivityForURL:(NSURL *)url completion:(void (^)(CLSActivity *, NSError *))completion
{
	later(^{ completion(nil, notFound(@"No assignment has this document.")); });
}
@end
