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
/*
 * The focus system for keyboard navigation, following what Apple documents for
 * Mac Catalyst and iPadOS: Tab and Shift-Tab move between focus groups, the
 * arrow keys within a group, and only text inputs, table and collection view
 * cells and views that say so can be focused.
 */
#import "UIKitPrivate.h"
#import <objc/runtime.h>
#import <float.h>

@interface UIFocusUpdateContext ()
- (instancetype)_initWithPrevious:(id<UIFocusItem>)previous next:(id<UIFocusItem>)next heading:(UIFocusHeading)heading;
@end

@implementation UIFocusUpdateContext {
	__weak id<UIFocusItem> _previous;
	__weak id<UIFocusItem> _next;
	UIFocusHeading _heading;
}

- (instancetype)_initWithPrevious:(id<UIFocusItem>)previous next:(id<UIFocusItem>)next heading:(UIFocusHeading)heading
{
	if ((self = [super init])) {
		_previous = previous;
		_next = next;
		_heading = heading;
	}
	return self;
}

- (id<UIFocusItem>)previouslyFocusedItem { return _previous; }
- (id<UIFocusItem>)nextFocusedItem { return _next; }
- (UIFocusHeading)focusHeading { return _heading; }
- (UIView *)previouslyFocusedView { return [_previous isKindOfClass:[UIView class]] ? (UIView *)_previous : nil; }
- (UIView *)nextFocusedView { return [_next isKindOfClass:[UIView class]] ? (UIView *)_next : nil; }

@end

/* The context the delegate of a table or collection view hears, with the index
 * paths of the cells. */
static NSIndexPath *indexPathOfCell(UIView *container, UIView *view)
{
	for (UIView *each = view; each != nil && each != container; each = [each superview]) {
		if ([container isKindOfClass:[UITableView class]] && [each isKindOfClass:[UITableViewCell class]])
			return [(UITableView *)container indexPathForCell:(UITableViewCell *)each];
		if ([container isKindOfClass:[UICollectionView class]] && [each isKindOfClass:[UICollectionViewCell class]])
			return [(UICollectionView *)container indexPathForCell:(UICollectionViewCell *)each];
	}
	return nil;
}

@implementation UITableViewFocusUpdateContext {
	@public
	NSIndexPath *_previousPath, *_nextPath;
}
- (NSIndexPath *)previouslyFocusedIndexPath { return _previousPath; }
- (NSIndexPath *)nextFocusedIndexPath { return _nextPath; }
@end

@implementation UICollectionViewFocusUpdateContext {
	@public
	NSIndexPath *_previousPath, *_nextPath;
}
- (NSIndexPath *)previouslyFocusedIndexPath { return _previousPath; }
- (NSIndexPath *)nextFocusedIndexPath { return _nextPath; }
@end

@interface UITableView (UIKitCoreFocus)
- (void)_cellTapped:(UITableViewCell *)cell;
- (void)_cellFocused:(UITableViewCell *)cell;
@end
@interface UICollectionView (UIKitCoreFocus)
- (void)_cellClicked:(UICollectionViewCell *)cell modifiers:(UIKeyModifierFlags)flags;
- (void)_cellFocused:(UICollectionViewCell *)cell;
- (UICollectionViewCell *)_rangeEndCell;
- (void)_extendSelectionToCell:(UICollectionViewCell *)cell;
- (BOOL)_extendsSelectionWithModifiers:(UIKeyModifierFlags)flags;
- (BOOL)_cellShouldHighlight:(UICollectionViewCell *)cell;
- (void)_cell:(UICollectionViewCell *)cell highlighted:(BOOL)highlighted;
@end

/* The delegate methods of the focus system (all optional). */
@interface NSObject (UIKitCoreFocusDelegate)
- (BOOL)tableView:(UITableView *)tableView canFocusRowAtIndexPath:(NSIndexPath *)path;
- (BOOL)tableView:(UITableView *)tableView shouldUpdateFocusInContext:(UIFocusUpdateContext *)context;
- (void)tableView:(UITableView *)tableView didUpdateFocusInContext:(UIFocusUpdateContext *)context
	withAnimationCoordinator:(UIFocusAnimationCoordinator *)coordinator;
- (BOOL)collectionView:(UICollectionView *)collectionView canFocusItemAtIndexPath:(NSIndexPath *)path;
- (BOOL)collectionView:(UICollectionView *)collectionView shouldUpdateFocusInContext:(UIFocusUpdateContext *)context;
- (void)collectionView:(UICollectionView *)collectionView didUpdateFocusInContext:(UIFocusUpdateContext *)context
	withAnimationCoordinator:(UIFocusAnimationCoordinator *)coordinator;
@end

@interface UIKitFocusAnimationContext : NSObject <UIFocusAnimationContext>
@end
@implementation UIKitFocusAnimationContext
- (NSTimeInterval)duration { return 0; }
@end

/* The halo is not animated, so coordinated animations run at once. */
@implementation UIFocusAnimationCoordinator

- (void)addCoordinatedAnimations:(void (^)(void))animations completion:(void (^)(void))completion
{
	if (animations != nil)
		animations();
	if (completion != nil)
		completion();
}

- (void)addCoordinatedFocusingAnimations:(void (^)(id<UIFocusAnimationContext>))animations completion:(void (^)(void))completion
{
	if (animations != nil)
		animations([[UIKitFocusAnimationContext alloc] init]);
	if (completion != nil)
		completion();
}

- (void)addCoordinatedUnfocusingAnimations:(void (^)(id<UIFocusAnimationContext>))animations completion:(void (^)(void))completion
{
	[self addCoordinatedFocusingAnimations:animations completion:completion];
}

@end

#pragma mark - What can be focused

@implementation UITextField (UIFocusMovement)
- (BOOL)canBecomeFocused { return [self isEnabled]; }
@end

@implementation UITextView (UIFocusMovement)
- (BOOL)canBecomeFocused { return [self isSelectable] || [self isEditable]; }
@end

static UIView *enclosing(UIView *view, Class aClass)
{
	for (UIView *each = [view superview]; each != nil; each = [each superview])
		if ([each isKindOfClass:aClass])
			return each;
	return nil;
}

@implementation UITableViewCell (UIFocusMovement)
- (BOOL)canBecomeFocused
{
	UITableView *table = (UITableView *)enclosing(self, [UITableView class]);
	NSIndexPath *path = [table indexPathForCell:self];
	id delegate = [table delegate];
	if (path != nil && [delegate respondsToSelector:@selector(tableView:canFocusRowAtIndexPath:)])
		return [delegate tableView:table canFocusRowAtIndexPath:path];
	return path != nil && [table allowsSelection];
}
@end

@implementation UICollectionViewCell (UIFocusMovement)
- (BOOL)canBecomeFocused
{
	UICollectionView *collection = (UICollectionView *)enclosing(self, [UICollectionView class]);
	NSIndexPath *path = [collection indexPathForCell:self];
	id delegate = [collection delegate];
	if (path != nil && [delegate respondsToSelector:@selector(collectionView:canFocusItemAtIndexPath:)])
		return [delegate collectionView:collection canFocusItemAtIndexPath:path];
	return path != nil && [collection allowsSelection];
}
@end

static void gather(UIView *view, NSMutableArray<UIView *> *items)
{
	if ([view isHidden] || [view alpha] <= 0.01 || ![view isUserInteractionEnabled])
		return;
	if ([view canBecomeFocused]) {
		[items addObject:view];
		return;
	}
	for (UIView *child in [view subviews])
		gather(child, items);
}

static CGRect windowFrame(UIView *view)
{
	return [view convertRect:[view bounds] toView:nil];
}

/* Reading order: top to bottom, then leading to trailing. */
static NSArray<UIView *> *focusableViews(UIWindow *window)
{
	NSMutableArray<UIView *> *items = [NSMutableArray array];
	gather(window, items);
	[items sortWithOptions:NSSortStable usingComparator:^NSComparisonResult(UIView *a, UIView *b) {
		CGRect ra = windowFrame(a), rb = windowFrame(b);
		if (fabs(CGRectGetMinY(ra) - CGRectGetMinY(rb)) > 1)
			return CGRectGetMinY(ra) < CGRectGetMinY(rb) ? NSOrderedAscending : NSOrderedDescending;
		if (CGRectGetMinX(ra) == CGRectGetMinX(rb))
			return NSOrderedSame;
		return CGRectGetMinX(ra) < CGRectGetMinX(rb) ? NSOrderedAscending : NSOrderedDescending;
	}];
	return items;
}

/* The nearest explicit focus group, else the enclosing scroll view, else the
 * item on its own. */
static id groupOf(UIView *view)
{
	for (UIView *each = view; each != nil; each = [each superview]) {
		NSString *identifier = [each focusGroupIdentifier];
		if (identifier != nil)
			return identifier;
		if (each != view && [each isKindOfClass:[UIScrollView class]])
			return [NSValue valueWithNonretainedObject:each];
	}
	return [NSValue valueWithNonretainedObject:view];
}

#pragma mark - The system

@interface UIFocusSystem ()
- (instancetype)_initWithScene:(UIWindowScene *)scene;
- (BOOL)_move:(UIFocusHeading)heading inWindow:(UIWindow *)window;
- (BOOL)_focus:(UIView *)next heading:(UIFocusHeading)heading;
@end

static const void *const systemKey = &systemKey;
static const void *const ringKey = &ringKey;

static void showRing(UIView *view, BOOL focused)
{
	CALayer *ring = objc_getAssociatedObject(view, ringKey);
	if (!focused) {
		[ring removeFromSuperlayer];
		objc_setAssociatedObject(view, ringKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		return;
	}
	ring = [CALayer layer];
	ring.frame = [view bounds];
	ring.borderWidth = 3;
	ring.borderColor = [[UIColor systemBlueColor] CGColor];
	ring.cornerRadius = view.layer.cornerRadius;
	ring.zPosition = FLT_MAX;
	[view.layer addSublayer:ring];
	objc_setAssociatedObject(view, ringKey, ring, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@implementation UIFocusSystem {
	__weak UIWindowScene *_scene;
	__weak UIView *_focused;
}

- (instancetype)_initWithScene:(UIWindowScene *)scene
{
	if ((self = [super init]))
		_scene = scene;
	return self;
}

+ (UIFocusSystem *)focusSystemForEnvironment:(id<UIFocusEnvironment>)environment
{
	id<UIFocusEnvironment> each = environment;
	while (each != nil) {
		if ([(id)each isKindOfClass:[UIViewController class]])
			each = (id<UIFocusEnvironment>)[(UIViewController *)each viewIfLoaded];
		if ([(id)each isKindOfClass:[UIView class]])
			return [[[(UIView *)each window] windowScene] focusSystem];
		each = [each parentFocusEnvironment];
	}
	return nil;
}

- (id<UIFocusItem>)focusedItem { return (id<UIFocusItem>)_focused; }

- (void)requestFocusUpdateToEnvironment:(id<UIFocusEnvironment>)environment
{
	/* The first focusable item of the environment's preferred chain. */
	NSMutableArray *queue = [NSMutableArray arrayWithObject:environment];
	for (NSUInteger i = 0; i < [queue count] && i < 256; i++) {
		id item = queue[i];
		if ([item isKindOfClass:[UIView class]] && [item canBecomeFocused]) {
			[self _focus:item heading:UIFocusHeadingNone];
			return;
		}
		[queue addObjectsFromArray:[item preferredFocusEnvironments] ?: @[]];
	}
}

- (void)updateFocusIfNeeded { }

+ (BOOL)environment:(id<UIFocusEnvironment>)environment containsEnvironment:(id<UIFocusEnvironment>)other
{
	for (id<UIFocusEnvironment> each = other; each != nil; each = [each parentFocusEnvironment])
		if (each == environment)
			return YES;
	return NO;
}

/* Every environment from the item to the window has a say. */
static NSArray *chain(UIView *view)
{
	NSMutableArray *result = [NSMutableArray array];
	for (UIView *each = view; each != nil; each = [each superview])
		[result addObject:each];
	return result;
}

- (BOOL)_focus:(UIView *)next heading:(UIFocusHeading)heading
{
	UIView *previous = _focused;
	if (next == previous)
		return NO;
	UIFocusUpdateContext *context = [[UIFocusUpdateContext alloc] _initWithPrevious:(id<UIFocusItem>)previous
		next:(id<UIFocusItem>)next heading:heading];
	NSMutableOrderedSet *environments = [NSMutableOrderedSet orderedSet];
	[environments addObjectsFromArray:chain(previous)];
	[environments addObjectsFromArray:chain(next)];
	for (UIView *each in environments)
		if (![each shouldUpdateFocusInContext:context])
			return NO;
	UIView *container = next != nil ? (enclosing(next, [UITableView class]) ?: enclosing(next, [UICollectionView class])) : nil;
	id delegate = [(UIScrollView *)container delegate];
	UIFocusUpdateContext *cellContext = context;
	if ([container isKindOfClass:[UITableView class]]) {
		UITableViewFocusUpdateContext *table = [[UITableViewFocusUpdateContext alloc]
			_initWithPrevious:(id<UIFocusItem>)previous next:(id<UIFocusItem>)next heading:heading];
		table->_previousPath = indexPathOfCell(container, previous);
		table->_nextPath = indexPathOfCell(container, next);
		cellContext = table;
	} else if ([container isKindOfClass:[UICollectionView class]]) {
		UICollectionViewFocusUpdateContext *collection = [[UICollectionViewFocusUpdateContext alloc]
			_initWithPrevious:(id<UIFocusItem>)previous next:(id<UIFocusItem>)next heading:heading];
		collection->_previousPath = indexPathOfCell(container, previous);
		collection->_nextPath = indexPathOfCell(container, next);
		cellContext = collection;
	}
	if ([container isKindOfClass:[UITableView class]]
	    && [delegate respondsToSelector:@selector(tableView:shouldUpdateFocusInContext:)]
	    && ![delegate tableView:(UITableView *)container shouldUpdateFocusInContext:(id)cellContext])
		return NO;
	if ([container isKindOfClass:[UICollectionView class]]
	    && [delegate respondsToSelector:@selector(collectionView:shouldUpdateFocusInContext:)]
	    && ![delegate collectionView:(UICollectionView *)container shouldUpdateFocusInContext:(id)cellContext])
		return NO;

	_focused = next;
	UIFocusAnimationCoordinator *coordinator = [[UIFocusAnimationCoordinator alloc] init];
	if (previous != nil) {
		showRing(previous, NO);
		if ([previous isFirstResponder])
			[previous resignFirstResponder];
	}
	if (next != nil) {
		/* An application removes the halo by setting a nil effect. */
		showRing(next, YES);
		if ([next conformsToProtocol:@protocol(UIKeyInput)])
			[next becomeFirstResponder];
		for (UIView *each = [next superview]; each != nil; each = [each superview])
			if ([each isKindOfClass:[UIScrollView class]])
				[(UIScrollView *)each scrollRectToVisible:[next convertRect:[next bounds] toView:each] animated:NO];
	}
	for (UIView *each in environments) {
		[each didUpdateFocusInContext:context withAnimationCoordinator:coordinator];
		UIResponder *responder = [each nextResponder];
		if ([responder isKindOfClass:[UIViewController class]])
			[(UIViewController *)responder didUpdateFocusInContext:context withAnimationCoordinator:coordinator];
	}
	if ([container isKindOfClass:[UITableView class]]) {
		if ([delegate respondsToSelector:@selector(tableView:didUpdateFocusInContext:withAnimationCoordinator:)])
			[delegate tableView:(UITableView *)container didUpdateFocusInContext:(id)cellContext
				withAnimationCoordinator:coordinator];
		if ([(UITableView *)container selectionFollowsFocus])
			[(UITableView *)container _cellFocused:(UITableViewCell *)next];
	} else if ([container isKindOfClass:[UICollectionView class]]) {
		if ([delegate respondsToSelector:@selector(collectionView:didUpdateFocusInContext:withAnimationCoordinator:)])
			[delegate collectionView:(UICollectionView *)container didUpdateFocusInContext:(id)cellContext
				withAnimationCoordinator:coordinator];
		if ([(UICollectionView *)container selectionFollowsFocus])
			[(UICollectionView *)container _cellFocused:(UICollectionViewCell *)next];
	}
	[[NSNotificationCenter defaultCenter] postNotificationName:UIFocusDidUpdateNotification object:self
		userInfo:@{UIFocusUpdateContextKey: context, UIFocusUpdateAnimationCoordinatorKey: coordinator}];
	return YES;
}

/* The next item of another group, in reading order, entered at its preferred
 * item: the highest priority, else the first. */
static UIView *nextGroupItem(NSArray<UIView *> *items, UIView *current, BOOL forward)
{
	if ([items count] == 0)
		return nil;
	NSMutableArray *groups = [NSMutableArray array];
	NSMutableArray<NSMutableArray<UIView *> *> *members = [NSMutableArray array];
	NSInteger at = -1;
	for (UIView *item in items) {
		id group = groupOf(item);
		NSUInteger index = [groups indexOfObject:group];
		if (index == NSNotFound) {
			index = [groups count];
			[groups addObject:group];
			[members addObject:[NSMutableArray array]];
		}
		[members[index] addObject:item];
		if (item == current)
			at = (NSInteger)index;
	}
	NSInteger count = (NSInteger)[groups count];
	NSInteger target = at < 0 ? (forward ? 0 : count - 1) : (at + (forward ? 1 : count - 1)) % count;
	if (target == at)
		return nil;
	UIView *best = members[target][0];
	for (UIView *item in members[target])
		if ([item focusGroupPriority] > [best focusGroupPriority])
			best = item;
	return best;
}

/* The closest item of the same group in the direction of the heading. */
static UIView *directionalItem(NSArray<UIView *> *items, UIView *current, UIFocusHeading heading)
{
	CGRect from = windowFrame(current);
	id group = groupOf(current);
	UIView *best = nil;
	CGFloat bestDistance = CGFLOAT_MAX;
	for (UIView *item in items) {
		if (item == current || ![groupOf(item) isEqual:group])
			continue;
		CGRect to = windowFrame(item);
		CGFloat dx = CGRectGetMidX(to) - CGRectGetMidX(from), dy = CGRectGetMidY(to) - CGRectGetMidY(from);
		CGFloat along = heading == UIFocusHeadingUp ? -dy : heading == UIFocusHeadingDown ? dy
			: heading == UIFocusHeadingLeft ? -dx : dx;
		CGFloat across = heading == UIFocusHeadingUp || heading == UIFocusHeadingDown ? fabs(dx) : fabs(dy);
		if (along <= 0.5)
			continue;
		CGFloat distance = along + 2 * across;
		if (distance < bestDistance) {
			bestDistance = distance;
			best = item;
		}
	}
	return best;
}

- (BOOL)_move:(UIFocusHeading)heading inWindow:(UIWindow *)window
{
	NSArray<UIView *> *items = focusableViews(window);
	UIView *current = _focused;
	if (current == nil || [current window] != window) {
		UIResponder *first = _UIKitCurrentFirstResponder();
		current = [first isKindOfClass:[UIView class]] && [(UIView *)first window] == window ? (UIView *)first : nil;
	}
	UIView *next;
	if (heading & (UIFocusHeadingNext | UIFocusHeadingPrevious))
		next = nextGroupItem(items, current, heading == UIFocusHeadingNext);
	else if (current == nil)
		next = [items firstObject];
	else
		next = directionalItem(items, current, heading);
	if (next == nil || ![self _focus:next heading:heading]) {
		[[NSNotificationCenter defaultCenter] postNotificationName:UIFocusMovementDidFailNotification object:self];
		return NO;
	}
	return YES;
}

@end

@implementation UIWindowScene (UIFocusSystem)

- (UIFocusSystem *)focusSystem
{
	UIFocusSystem *system = objc_getAssociatedObject(self, systemKey);
	if (system == nil) {
		system = [[UIFocusSystem alloc] _initWithScene:self];
		objc_setAssociatedObject(self, systemKey, system, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return system;
}

@end

@implementation UIScreen (UIFocus)

- (id<UIFocusItem>)focusedItem
{
	for (UIWindow *window in [[UIApplication sharedApplication] windows])
		if ([window isKeyWindow] && [window screen] == self)
			return [[[window windowScene] focusSystem] focusedItem];
	return nil;
}

@end

#pragma mark - Keys

/* Called for the Tab key while a single-line text input has the keyboard. */
BOOL _UIKitFocusTab(BOOL backwards)
{
	UIResponder *first = _UIKitCurrentFirstResponder();
	if (![first isKindOfClass:[UIView class]] || [first isKindOfClass:[UITextView class]])
		return NO;
	UIWindow *window = [(UIView *)first window];
	return window != nil && [[[window windowScene] focusSystem]
		_move:backwards ? UIFocusHeadingPrevious : UIFocusHeadingNext inWindow:window];
}

/* A press no responder handled moves the focus. */
static BOOL handleKey(UIWindow *window, UIKey *key)
{
	if (key == nil || ([key modifierFlags] & (UIKeyModifierCommand | UIKeyModifierControl | UIKeyModifierAlternate)))
		return NO;
	BOOL typing = [_UIKitCurrentFirstResponder() conformsToProtocol:@protocol(UIKeyInput)];
	UIFocusSystem *system = [[window windowScene] focusSystem];
	UIFocusHeading heading = UIFocusHeadingNone;
	switch ([key keyCode]) {
	case UIKeyboardHIDUsageKeyboardTab:
		/* A text input's Tab arrives as a text command. */
		if (!typing)
			heading = [key modifierFlags] & UIKeyModifierShift ? UIFocusHeadingPrevious : UIFocusHeadingNext;
		break;
	case UIKeyboardHIDUsageKeyboardUpArrow: heading = typing ? 0 : UIFocusHeadingUp; break;
	case UIKeyboardHIDUsageKeyboardDownArrow: heading = typing ? 0 : UIFocusHeadingDown; break;
	case UIKeyboardHIDUsageKeyboardLeftArrow: heading = typing ? 0 : UIFocusHeadingLeft; break;
	case UIKeyboardHIDUsageKeyboardRightArrow: heading = typing ? 0 : UIFocusHeadingRight; break;
	/* QUIRK: on a focused cell Space selects and Return does nothing; Shift and
	 * an arrow extend a multiple selection of a collection view.  Not
	 * documented.  Evidence: black-box observation of Mac Catalyst on macOS
	 * 26.7.3 (tier 2).  Test: tests/src/uikit_input_collection.m */
	case UIKeyboardHIDUsageKeyboardReturnOrEnter:
	case UIKeyboardHIDUsageKeyboardSpacebar: {
		UIView *item = (UIView *)[system focusedItem];
		if (typing || item == nil || [item window] != window)
			return NO;
		BOOL space = [key keyCode] == UIKeyboardHIDUsageKeyboardSpacebar;
		if ([item isKindOfClass:[UITableViewCell class]] && space)
			[(UITableView *)enclosing(item, [UITableView class]) _cellTapped:(UITableViewCell *)item];
		else if ([item isKindOfClass:[UICollectionViewCell class]] && space) {
			/* Space selects as a click does, highlight included. */
			UICollectionView *collection = (UICollectionView *)enclosing(item, [UICollectionView class]);
			UICollectionViewCell *cell = (UICollectionViewCell *)item;
			if ([collection _cellShouldHighlight:cell]) {
				[collection _cell:cell highlighted:YES];
				[collection _cell:cell highlighted:NO];
				[collection _cellClicked:cell modifiers:0];
			}
		} else if ([item isKindOfClass:[UIControl class]])
			[(UIControl *)item sendActionsForControlEvents:UIControlEventPrimaryActionTriggered];
		else
			return NO;
		return YES;
	}
	default:
		break;
	}
	if (heading == UIFocusHeadingNone)
		return NO;
	UIView *focused = (UIView *)[system focusedItem];
	if (([key modifierFlags] & UIKeyModifierShift) && [focused isKindOfClass:[UICollectionViewCell class]]
	    && !(heading & (UIFocusHeadingNext | UIFocusHeadingPrevious))) {
		/* Shift and an arrow extend a multiple selection; the focus stays. */
		UICollectionView *collection = (UICollectionView *)enclosing(focused, [UICollectionView class]);
		if ([collection _extendsSelectionWithModifiers:UIKeyModifierShift]) {
			UIView *from = [collection _rangeEndCell] ?: focused;
			UIView *to = directionalItem(focusableViews(window), from, heading);
			if (to != nil)
				[collection _extendSelectionToCell:(UICollectionViewCell *)to];
			return YES;
		}
	}
	return [system _move:heading inWindow:window];
}

@implementation UIWindow (UIFocusMovement)

- (void)pressesBegan:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event
{
	for (UIPress *press in presses)
		if (handleKey(self, [press key]))
			return;
	[super pressesBegan:presses withEvent:event];
}

@end

#pragma mark - Debugger

@interface UIKitFocusDebuggerOutput : NSObject <UIFocusDebuggerOutput>
@property (nonatomic, copy) NSString *text;
@end
@implementation UIKitFocusDebuggerOutput
- (NSString *)description { return _text; }
- (NSString *)debugDescription { return _text; }
@end

@implementation UIFocusDebugger

static id<UIFocusDebuggerOutput> output(NSString *text)
{
	UIKitFocusDebuggerOutput *result = [[UIKitFocusDebuggerOutput alloc] init];
	result.text = text;
	return result;
}

+ (id<UIFocusDebuggerOutput>)help
{
	return output(@"UIFocusDebugger: status, checkFocusabilityForItem:, simulateFocusUpdateRequestFromEnvironment:, "
		@"focusGroupsForEnvironment:, preferredFocusEnvironmentsForEnvironment:");
}

+ (id<UIFocusDebuggerOutput>)status
{
	for (UIWindow *window in [[UIApplication sharedApplication] windows])
		if ([window isKeyWindow])
			return output([NSString stringWithFormat:@"Focused item: %@", [[[window windowScene] focusSystem] focusedItem]]);
	return output(@"No key window");
}

+ (id<UIFocusDebuggerOutput>)checkFocusabilityForItem:(id<UIFocusItem>)item
{
	return output([NSString stringWithFormat:@"%@ %@ be focused", item, [item canBecomeFocused] ? @"can" : @"cannot"]);
}

+ (id<UIFocusDebuggerOutput>)simulateFocusUpdateRequestFromEnvironment:(id<UIFocusEnvironment>)environment
{
	return output([NSString stringWithFormat:@"Preferred environments: %@", [environment preferredFocusEnvironments]]);
}

+ (id<UIFocusDebuggerOutput>)focusGroupsForEnvironment:(id<UIFocusEnvironment>)environment
{
	UIView *view = [(id)environment isKindOfClass:[UIView class]] ? (UIView *)environment
		: [(id)environment isKindOfClass:[UIViewController class]] ? [(UIViewController *)environment viewIfLoaded] : nil;
	NSMutableString *text = [NSMutableString string];
	NSMutableArray *items = [NSMutableArray array];
	if (view != nil)
		gather(view, items);
	for (UIView *item in items)
		[text appendFormat:@"%@: group %@\n", item, groupOf(item)];
	return output(text);
}

+ (id<UIFocusDebuggerOutput>)preferredFocusEnvironmentsForEnvironment:(id<UIFocusEnvironment>)environment
{
	return output([[environment preferredFocusEnvironments] description]);
}

@end

#pragma mark - Movement hint

@interface UIFocusMovementHint ()
- (instancetype)_initWithDirection:(CGVector)direction;
@end

@implementation UIFocusMovementHint

- (instancetype)_initWithDirection:(CGVector)direction
{
	if ((self = [super init]))
		_movementDirection = direction;
	return self;
}

- (CATransform3D)perspectiveTransform { return CATransform3DIdentity; }
- (CATransform3D)interactionTransform { return CATransform3DIdentity; }
- (CGVector)rotation { return (CGVector){0, 0}; }
- (CGVector)translation { return (CGVector){0, 0}; }
- (id)copyWithZone:(NSZone *)zone { return self; }

@end
