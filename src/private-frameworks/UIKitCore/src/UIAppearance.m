/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/
/* UIAppearance: a proxy records the setter messages sent to it, per class,
 * containment and traits; a view entering a window, or a bar item joining a
 * bar, replays the matching ones, the superclasses' first. */
#import "UIKitPrivate.h"
#import "UIKitCoreAppearancePrivate.h"
#import <objc/runtime.h>

@interface DarlingUIAppearance : NSProxy {
	@public
	Class _class;
	NSArray *_containers;
	UITraitCollection *_traits;
	/* Keyed by selector and the arguments after the first, so that a value
	 * set again replaces the old one. */
	NSMutableDictionary<NSString *, NSInvocation *> *_invocations;
	NSMutableArray<NSString *> *_order;
}
@end

@implementation DarlingUIAppearance

- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return [_class instanceMethodSignatureForSelector:selector];
}

- (BOOL)respondsToSelector:(SEL)selector
{
	return [_class instancesRespondToSelector:selector];
}

- (void)forwardInvocation:(NSInvocation *)invocation
{
	NSMethodSignature *signature = [invocation methodSignature];
	/* Only messages without a result are customisations. */
	if (strcmp([signature methodReturnType], @encode(void)) != 0) {
		const char zero[32] = {0};
		if ([signature methodReturnLength] <= sizeof(zero))
			[invocation setReturnValue:(void *)zero];
		return;
	}
	NSMutableString *key = [NSStringFromSelector([invocation selector]) mutableCopy];
	for (NSUInteger i = 3; i < [signature numberOfArguments]; i++) {
		long long value = 0;
		NSUInteger size = 0;
		NSGetSizeAndAlignment([signature getArgumentTypeAtIndex:i], &size, NULL);
		if (size <= sizeof(value))
			[invocation getArgument:&value atIndex:i];
		[key appendFormat:@"/%lld", value];
	}
	[invocation retainArguments];
	if (_invocations[key] == nil)
		[_order addObject:key];
	_invocations[key] = invocation;
}

@end

static NSMutableDictionary<NSString *, DarlingUIAppearance *> *proxies(void)
{
	static NSMutableDictionary *dictionary;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ dictionary = [NSMutableDictionary dictionary]; });
	return dictionary;
}

static id proxyFor(Class cls, NSArray *containers, UITraitCollection *traits)
{
	NSMutableString *key = [NSMutableString stringWithString:NSStringFromClass(cls)];
	for (Class container in containers)
		[key appendFormat:@"<%@", NSStringFromClass(container)];
	if (traits != nil)
		[key appendFormat:@"@%ld.%ld.%ld.%ld", (long)[traits userInterfaceStyle], (long)[traits userInterfaceIdiom],
		                  (long)[traits horizontalSizeClass], (long)[traits verticalSizeClass]];
	@synchronized(proxies()) {
		DarlingUIAppearance *proxy = proxies()[key];
		if (proxy == nil) {
			proxy = [DarlingUIAppearance alloc];
			proxy->_class = cls;
			proxy->_containers = [containers copy];
			proxy->_traits = traits;
			proxy->_invocations = [NSMutableDictionary dictionary];
			proxy->_order = [NSMutableArray array];
			proxies()[key] = proxy;
		}
		return proxy;
	}
}

@implementation UIView (UIAppearance)
+ (instancetype)appearance { return proxyFor(self, @[], nil); }
+ (instancetype)appearanceWhenContainedInInstancesOfClasses:(NSArray *)containers { return proxyFor(self, containers, nil); }
+ (instancetype)appearanceForTraitCollection:(UITraitCollection *)trait { return proxyFor(self, @[], trait); }
+ (instancetype)appearanceForTraitCollection:(UITraitCollection *)trait whenContainedInInstancesOfClasses:(NSArray *)containers
{
	return proxyFor(self, containers, trait);
}
@end

/* As documented, bar items adopt the protocol as well. */
@implementation UIBarItem (UIAppearance)
+ (instancetype)appearance { return proxyFor(self, @[], nil); }
+ (instancetype)appearanceWhenContainedInInstancesOfClasses:(NSArray *)containers { return proxyFor(self, containers, nil); }
+ (instancetype)appearanceForTraitCollection:(UITraitCollection *)trait { return proxyFor(self, @[], trait); }
+ (instancetype)appearanceForTraitCollection:(UITraitCollection *)trait whenContainedInInstancesOfClasses:(NSArray *)containers
{
	return proxyFor(self, containers, trait);
}
@end

/* The containers are listed from the innermost outwards; the search starts at
 * the given responder. */
static BOOL containedIn(UIResponder *first, NSArray *containers)
{
	NSUInteger next = 0;
	for (UIResponder *responder = first; responder != nil && next < [containers count];
	     responder = [responder nextResponder])
		if ([responder isKindOfClass:containers[next]])
			next++;
	return next == [containers count];
}

static const char appliedKey;

/* object is a view or a bar item; container is where the containment starts
 * (the view's next responder, the item's bar) and gives the traits. */
static void applyAppearance(id object, UIResponder *container, UITraitCollection *traits)
{
	if ([proxies() count] == 0 || objc_getAssociatedObject(object, &appliedKey) != nil)
		return;
	objc_setAssociatedObject(object, &appliedKey, @YES, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	NSMutableArray *matching = [NSMutableArray array];
	for (DarlingUIAppearance *proxy in [proxies() allValues]) {
		if (![object isKindOfClass:proxy->_class] || !containedIn(container, proxy->_containers))
			continue;
		if (proxy->_traits != nil && ![traits containsTraitsInCollection:proxy->_traits])
			continue;
		[matching addObject:[NSValue valueWithNonretainedObject:proxy]];
	}
	/* Less specific first: superclasses, then fewer containers. */
	[matching sortUsingComparator:^NSComparisonResult(NSValue *a, NSValue *b) {
		DarlingUIAppearance *x = [a nonretainedObjectValue], *y = [b nonretainedObjectValue];
		if (x->_class != y->_class)
			return [y->_class isSubclassOfClass:x->_class] ? NSOrderedAscending : NSOrderedDescending;
		if ([x->_containers count] != [y->_containers count])
			return [x->_containers count] < [y->_containers count] ? NSOrderedAscending : NSOrderedDescending;
		return (x->_traits != nil) - (y->_traits != nil);
	}];
	for (NSValue *value in matching) {
		DarlingUIAppearance *proxy = [value nonretainedObjectValue];
		for (NSString *key in proxy->_order)
			[proxy->_invocations[key] invokeWithTarget:object];
	}
}

void _UIKitApplyAppearance(UIView *view)
{
	applyAppearance(view, [view nextResponder], [view traitCollection]);
}

void _UIKitApplyBarItemAppearance(UIBarItem *item, UIView *bar)
{
	applyAppearance(item, bar, [bar traitCollection]);
}
