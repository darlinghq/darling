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
 * UIViewController: views from nibs, the storyboard property, segues and
 * unwinding.
 *
 * Unwinding follows the documented search: starting from the source's
 * parent or presenting controller and walking up, each container is asked
 * for its children that may hold the destination
 * (allowedChildViewControllersForUnwindingFromSource:), and a controller that
 * answers YES to canPerformUnwindSegueAction:fromViewController:sender: is the
 * destination.  The source is never its own destination.
 */
#import "UIKitPrivate.h"
#import "UINibLoadingPrivate.h"
#import <objc/runtime.h>
#import <objc/message.h>

static char kStoryboardKey, kTemplatesKey, kViewNibKey, kExternalKey, kIdentifierKey;

@interface UIStoryboardUnwindSegueSource (UINibLoadingPrivate)
- (instancetype)_initWithSource:(UIViewController *)source action:(SEL)action sender:(id)sender;
@end

/* What the segue templates of the storyboard part implement. */
@interface NSObject (UIStoryboardSegueTemplateMethods)
- (NSString *)identifier;
- (void)_performWithSourceViewController:(UIViewController *)source sender:(id)sender;
- (BOOL)_performsOnViewLoad;
@end

@implementation UIViewController (UINibLoadingPrivate)

- (void)_setStoryboard:(UIStoryboard *)storyboard
{
	objc_setAssociatedObject(self, &kStoryboardKey, storyboard, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (NSArray *)_storyboardSegueTemplates { return objc_getAssociatedObject(self, &kTemplatesKey); }
- (void)_setStoryboardSegueTemplates:(NSArray *)templates
{
	objc_setAssociatedObject(self, &kTemplatesKey, templates, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

- (UINib *)_storyboardViewNib { return objc_getAssociatedObject(self, &kViewNibKey); }
- (void)_setStoryboardViewNib:(UINib *)nib
{
	objc_setAssociatedObject(self, &kViewNibKey, nib, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (NSDictionary *)_externalObjectsForViewLoading { return objc_getAssociatedObject(self, &kExternalKey); }
- (void)_setExternalObjectsForViewLoading:(NSDictionary *)objects
{
	objc_setAssociatedObject(self, &kExternalKey, objects, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

- (NSString *)_storyboardIdentifier { return objc_getAssociatedObject(self, &kIdentifierKey); }
- (void)_setStoryboardIdentifier:(NSString *)identifier
{
	objc_setAssociatedObject(self, &kIdentifierKey, identifier, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

/* The name of the nib a controller without a nib name loads: its class name
 * without a Swift module prefix, first without a "Controller" suffix. */
static NSString *defaultNibPath(UIViewController *controller, NSBundle *bundle)
{
	NSString *name = NSStringFromClass([controller class]);
	NSRange dot = [name rangeOfString:@"." options:NSBackwardsSearch];
	if (dot.location != NSNotFound)
		name = [name substringFromIndex:dot.location + 1];
	if ([name hasSuffix:@"Controller"]) {
		NSString *shorter = [name substringToIndex:[name length] - [@"Controller" length]];
		// An empty name would give any nib of the bundle.
		if ([shorter length] > 0 && [bundle pathForResource:shorter ofType:@"nib"] != nil)
			return shorter;
	}
	return [bundle pathForResource:name ofType:@"nib"] != nil ? name : nil;
}

- (BOOL)_loadViewFromNib
{
	UINib *nib = [self _storyboardViewNib];
	NSBundle *bundle = [self nibBundle] ?: [NSBundle mainBundle];
	NSString *name = [self nibName];
	UIStoryboard *storyboard = [self storyboard];

	if (nib == nil && name != nil && storyboard != nil) {
		NSString *inStoryboard = [[[storyboard._bundle pathForResource:storyboard._name ofType:@"storyboardc"]
			stringByAppendingPathComponent:name] stringByAppendingPathExtension:@"nib"];
		if ([[NSFileManager defaultManager] fileExistsAtPath:inStoryboard])
			nib = [[UINib alloc] _initWithData:nil bundle:storyboard._bundle name:inStoryboard];
	}
	if (nib == nil && name == nil)
		name = defaultNibPath(self, bundle);
	if (nib == nil && name != nil)
		nib = [UINib nibWithNibName:name bundle:bundle];
	if (nib == nil)
		return NO;

	UINibInstantiationContext *context = [[UINibInstantiationContext alloc] init];
	context.owner = self;
	context.storyboard = storyboard;
	NSMutableDictionary *external = [NSMutableDictionary dictionary];
	if (storyboard != nil)
		[external setObject:storyboard forKey:UINibStoryboardPlaceholderIdentifier];
	[external addEntriesFromDictionary:[self _externalObjectsForViewLoading] ?: @{}];
	context.externalObjects = external;
	[nib _instantiateWithContext:context];

	if ([self viewIfLoaded] == nil)
		[NSException raise:NSInternalInconsistencyException
		            format:@"-[%@ loadView] loaded the \"%@\" nib but the view outlet was not set.",
		                   NSStringFromClass([self class]), name];

	/* Embed segues are performed once the view (and its container views) exist. */
	for (id template in [self _storyboardSegueTemplates])
		if ([template respondsToSelector:@selector(_performsOnViewLoad)] && [template _performsOnViewLoad])
			[template _performWithSourceViewController:self sender:nil];
	return YES;
}

@end

#pragma mark - Segues

@implementation UIViewController (UIStoryboardSegueSupport)

- (UIStoryboard *)storyboard
{
	return objc_getAssociatedObject(self, &kStoryboardKey);
}

- (id)_segueTemplateWithIdentifier:(NSString *)identifier
{
	for (id template in [self _storyboardSegueTemplates])
		if ([[template identifier] isEqualToString:identifier])
			return template;
	return nil;
}

- (void)performSegueWithIdentifier:(NSString *)identifier sender:(id)sender
{
	id template = [self _segueTemplateWithIdentifier:identifier];
	if (template == nil)
		[NSException raise:NSInvalidArgumentException
		            format:@"Receiver (%@) has no segue with identifier '%@'", self, identifier];
	[template _performWithSourceViewController:self sender:sender];
}

- (BOOL)shouldPerformSegueWithIdentifier:(NSString *)identifier sender:(id)sender
{
	return YES;
}

- (void)prepareForSegue:(UIStoryboardSegue *)segue sender:(id)sender
{
}

/* The default answers whether the controller implements the action, and is
 * not the controller the unwind starts from. */
- (BOOL)canPerformUnwindSegueAction:(SEL)action fromViewController:(UIViewController *)fromViewController
                             sender:(id)sender
{
	if (fromViewController == self)
		return NO;
	/* A subclass that overrides only the older method still decides. */
	IMP older = class_getMethodImplementation([self class],
		@selector(canPerformUnwindSegueAction:fromViewController:withSender:));
	IMP base = class_getMethodImplementation([UIViewController class],
		@selector(canPerformUnwindSegueAction:fromViewController:withSender:));
	if (older != base)
		return [self canPerformUnwindSegueAction:action fromViewController:fromViewController withSender:sender];
	return [self respondsToSelector:action];
}

- (BOOL)canPerformUnwindSegueAction:(SEL)action fromViewController:(UIViewController *)fromViewController
                         withSender:(id)sender
{
	return fromViewController != self && [self respondsToSelector:action];
}

/* Children in front first: the presented controller is not a child, the
 * last child of a navigation controller is its top. */
- (NSArray<UIViewController *> *)allowedChildViewControllersForUnwindingFromSource:(UIStoryboardUnwindSegueSource *)source
{
	NSMutableArray *children = [[[[self childViewControllers] reverseObjectEnumerator] allObjects] mutableCopy];
	UIViewController *containing = [self childViewControllerContainingSegueSource:source];
	if (containing != nil)
		[children removeObject:containing];
	return children;
}

- (UIViewController *)childViewControllerContainingSegueSource:(UIStoryboardUnwindSegueSource *)source
{
	UIViewController *controller = [source sourceViewController];
	while (controller != nil) {
		UIViewController *parent = [controller parentViewController];
		if (parent == self)
			return controller;
		controller = parent ?: [controller presentingViewController];
		if (controller == self)
			return nil;
	}
	return nil;
}

- (UIViewController *)viewControllerForUnwindSegueAction:(SEL)action fromViewController:(UIViewController *)fromViewController
                                              withSender:(id)sender
{
	return nil;
}

/* Default unwinding: dismisses what this controller presented and, in a
 * navigation controller, pops to the destination's ancestor in its stack. */
- (void)unwindForSegue:(UIStoryboardSegue *)unwindSegue towardsViewController:(UIViewController *)subsequentVC
{
	if ([self isKindOfClass:[UINavigationController class]] && subsequentVC != nil &&
	    [[(UINavigationController *)self viewControllers] containsObject:subsequentVC])
		[(UINavigationController *)self popToViewController:subsequentVC animated:YES];
}

- (UIStoryboardSegue *)segueForUnwindingToViewController:(UIViewController *)toViewController
                                      fromViewController:(UIViewController *)fromViewController
                                              identifier:(NSString *)identifier
{
	return nil;
}

@end

#pragma mark - Unwind search

static UIViewController *searchUnwindDestination(UIViewController *candidate, UIStoryboardUnwindSegueSource *source,
                                                 NSMutableSet *visited)
{
	if (candidate == nil || [visited containsObject:[NSValue valueWithNonretainedObject:candidate]])
		return nil;
	[visited addObject:[NSValue valueWithNonretainedObject:candidate]];
	for (UIViewController *child in [candidate allowedChildViewControllersForUnwindingFromSource:source]) {
		UIViewController *found = searchUnwindDestination(child, source, visited);
		if (found != nil)
			return found;
	}
	if ([candidate canPerformUnwindSegueAction:[source unwindAction] fromViewController:[source sourceViewController]
	                                    sender:[source sender]])
		return candidate;
	return nil;
}

UIViewController *UIStoryboardFindUnwindDestination(UIViewController *sourceController, SEL action, id sender);
UIViewController *UIStoryboardFindUnwindDestination(UIViewController *sourceController, SEL action, id sender)
{
	UIStoryboardUnwindSegueSource *source = [[UIStoryboardUnwindSegueSource alloc]
		_initWithSource:sourceController action:action sender:sender];
	NSMutableSet *visited = [NSMutableSet setWithObject:[NSValue valueWithNonretainedObject:sourceController]];
	UIViewController *controller = sourceController;
	while (controller != nil) {
		UIViewController *up = [controller parentViewController] ?: [controller presentingViewController];
		if (up == nil)
			break;
		UIViewController *found = searchUnwindDestination(up, source, visited);
		if (found != nil)
			return found;
		controller = up;
	}
	return nil;
}
