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
 * The storyboard part of Interface Builder archives: segue templates, the
 * placeholders of storyboard references, the File's Owner of a scene nib,
 * and the values view controllers archive.
 *
 * A storyboard segue is archived as a template in its source controller
 * (UIStoryboardSegueTemplates): its identifier, the identifier of the
 * destination scene and how it is shown.  Performing it instantiates the
 * destination from the source's storyboard, makes a UIStoryboardSegue (or
 * the archived custom class), lets the source prepare it and performs it.
 * Controls and bar button items trigger a template through an action
 * "perform:" aimed at it; such a trigger asks the source
 * shouldPerformSegueWithIdentifier:sender: first, performSegueWithIdentifier:
 * does not.  Embed segues are performed when the source loads its view;
 * relationship segues are not templates: the related controllers are
 * archived inside the container's scene.
 */
#import "UIKitPrivate.h"
#import "UINibLoadingPrivate.h"
#import "UIKitNibCoding.h"
#import <objc/runtime.h>
#import <objc/message.h>

UIViewController *UIStoryboardFindUnwindDestination(UIViewController *sourceController, SEL action, id sender);

#pragma mark - Segues performed by templates

/* Shows the destination with a UIViewController method taking the
 * destination and the sender: showViewController:sender: or
 * showDetailViewController:sender:. */
@interface UINibShowSegue : UIStoryboardSegue
@property (nonatomic) SEL action;
@property (nonatomic, strong) id sender;
@end

@implementation UINibShowSegue
- (void)perform
{
	UIViewController *source = [self sourceViewController];
	SEL action = _action != NULL ? _action : @selector(showViewController:sender:);
	if ([source respondsToSelector:action])
		((void (*)(id, SEL, id, id))objc_msgSend)(source, action, [self destinationViewController], _sender);
}
@end

/* Presents the destination modally, with the archived styles when the
 * segue sets them. */
@interface UINibPresentationSegue : UIStoryboardSegue
@property (nonatomic) BOOL animates;
@end

@implementation UINibPresentationSegue
- (void)perform
{
	[[self sourceViewController] presentViewController:[self destinationViewController] animated:_animates completion:nil];
}
@end

/* Adds the destination as a child of the source in the container view. */
@interface UINibEmbedSegue : UIStoryboardSegue
@property (nonatomic, weak) UIView *containerView;
@end

@implementation UINibEmbedSegue
- (void)perform
{
	UIViewController *source = [self sourceViewController];
	UIViewController *child = [self destinationViewController];
	UIView *container = _containerView ?: [source view];
	[source addChildViewController:child];
	UIView *view = [child view];
	[view setFrame:[container bounds]];
	[view setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
	[container addSubview:view];
	[child didMoveToParentViewController:source];
}
@end

/* Unwinds from the source to the destination: each controller from the
 * destination's containers down is asked to unwind towards the next one,
 * then what is presented above the destination is dismissed. */
@interface UINibUnwindSegue : UIStoryboardSegue
@end

@implementation UINibUnwindSegue
- (void)perform
{
	UIViewController *destination = [self destinationViewController];
	NSMutableArray *chain = [NSMutableArray arrayWithObject:destination];
	for (UIViewController *up = [destination parentViewController]; up != nil; up = [up parentViewController])
		[chain insertObject:up atIndex:0];
	for (NSUInteger i = 0; i + 1 < [chain count]; i++)
		[chain[i] unwindForSegue:self towardsViewController:chain[i + 1]];
	UIViewController *presenter = destination;
	while (presenter != nil && [presenter presentedViewController] == nil)
		presenter = [presenter parentViewController];
	if ([presenter presentedViewController] != nil)
		[presenter dismissViewControllerAnimated:YES completion:nil];
}
@end

#pragma mark - Templates

/* The archived description of a segue in its source controller. */
@interface UINibSegueTemplate : NSObject <NSCoding>
@property (nonatomic, copy) NSString *identifier;
@property (nonatomic, copy) NSString *destinationIdentifier;
@property (nonatomic, copy) NSString *segueClassName;
@property (nonatomic, weak) UIViewController *viewController;
@property (nonatomic) BOOL performsOnViewLoad;
- (void)perform:(id)sender;
- (void)_performWithSourceViewController:(UIViewController *)source sender:(id)sender;
- (BOOL)_performsOnViewLoad;
@end

@implementation UINibSegueTemplate

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_identifier = [[coder decodeObjectForKey:@"UIIdentifier"] copy];
		_destinationIdentifier = [[coder decodeObjectForKey:@"UIDestinationViewControllerIdentifier"] copy];
		_segueClassName = [[coder decodeObjectForKey:@"UISegueClassName"] copy];
		_performsOnViewLoad = [coder decodeBoolForKey:@"UIPerformOnViewLoad"];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_identifier forKey:@"UIIdentifier"];
	[coder encodeObject:_destinationIdentifier forKey:@"UIDestinationViewControllerIdentifier"];
	[coder encodeObject:_segueClassName forKey:@"UISegueClassName"];
	if (_performsOnViewLoad)
		[coder encodeBool:YES forKey:@"UIPerformOnViewLoad"];
}

- (BOOL)_performsOnViewLoad { return _performsOnViewLoad; }

/* The action of the controls and bar button items that trigger the segue. */
- (void)perform:(id)sender
{
	UIViewController *source = _viewController;
	if (source == nil)
		return;
	if (_identifier != nil && ![source shouldPerformSegueWithIdentifier:_identifier sender:sender])
		return;
	[self _performWithSourceViewController:source sender:sender];
}

- (UIViewController *)_destinationFromSource:(UIViewController *)source
{
	UIStoryboard *storyboard = [source storyboard];
	if (storyboard == nil || _destinationIdentifier == nil)
		[NSException raise:NSInternalInconsistencyException
		            format:@"The segue '%@' of %@ has no storyboard to instantiate its destination from", _identifier, source];
	return [storyboard instantiateViewControllerWithIdentifier:_destinationIdentifier];
}

/* The kind's own segue class; a custom class named in the archive wins. */
- (Class)_defaultSegueClass
{
	return [UIStoryboardSegue class];
}

- (UIStoryboardSegue *)_segueWithDestination:(UIViewController *)destination source:(UIViewController *)source
                                      sender:(id)sender
{
	Class cls = _segueClassName != nil ? NSClassFromString(_segueClassName) : Nil;
	if (cls == Nil || ![cls isSubclassOfClass:[UIStoryboardSegue class]])
		cls = [self _defaultSegueClass];
	UIStoryboardSegue *segue = [[cls alloc] initWithIdentifier:_identifier source:source destination:destination];
	[self _configureSegue:segue sender:sender];
	return segue;
}

- (void)_configureSegue:(UIStoryboardSegue *)segue sender:(id)sender
{
}

- (void)_configureDestination:(UIViewController *)destination
{
}

- (void)_performWithSourceViewController:(UIViewController *)source sender:(id)sender
{
	UIViewController *destination = [self _destinationFromSource:source];
	[self _configureDestination:destination];
	UIStoryboardSegue *segue = [self _segueWithDestination:destination source:source sender:sender];
	[source prepareForSegue:segue sender:sender];
	[segue perform];
}

@end

/* Show and show detail: the archived UIViewController method. */
@interface UINibShowSegueTemplate : UINibSegueTemplate
@property (nonatomic, copy) NSString *actionName;
@end

@implementation UINibShowSegueTemplate
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		_actionName = [[coder decodeObjectForKey:@"UIActionName"] copy];
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
	[super encodeWithCoder:coder];
	[coder encodeObject:_actionName forKey:@"UIActionName"];
}
- (Class)_defaultSegueClass { return [UINibShowSegue class]; }
- (void)_configureSegue:(UIStoryboardSegue *)segue sender:(id)sender
{
	if ([segue isKindOfClass:[UINibShowSegue class]]) {
		[(UINibShowSegue *)segue setAction:_actionName != nil ? NSSelectorFromString(_actionName) : NULL];
		[(UINibShowSegue *)segue setSender:sender];
	}
}
@end

/* Present modally: the presentation and transition styles when the segue
 * sets them (ibtool writes them only then), and whether it animates. */
@interface UINibPresentationSegueTemplate : UINibSegueTemplate {
@protected
	BOOL _hasPresentationStyle, _hasTransitionStyle;
	UIModalPresentationStyle _presentationStyle;
	UIModalTransitionStyle _transitionStyle;
	BOOL _animates;
}
@end

@implementation UINibPresentationSegueTemplate
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder])) {
		_hasPresentationStyle = [coder containsValueForKey:@"UIModalPresentationStyle"];
		_presentationStyle = [coder decodeIntegerForKey:@"UIModalPresentationStyle"];
		_hasTransitionStyle = [coder containsValueForKey:@"UIModalTransitionStyle"];
		_transitionStyle = [coder decodeIntegerForKey:@"UIModalTransitionStyle"];
		/* Not observed: the key of a segue with animation turned off. */
		_animates = [coder containsValueForKey:@"UIAnimates"] ? [coder decodeBoolForKey:@"UIAnimates"] : YES;
	}
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
	[super encodeWithCoder:coder];
	if (_hasPresentationStyle)
		[coder encodeInteger:_presentationStyle forKey:@"UIModalPresentationStyle"];
	if (_hasTransitionStyle)
		[coder encodeInteger:_transitionStyle forKey:@"UIModalTransitionStyle"];
	if (!_animates)
		[coder encodeBool:NO forKey:@"UIAnimates"];
}
- (Class)_defaultSegueClass { return [UINibPresentationSegue class]; }
- (void)_configureDestination:(UIViewController *)destination
{
	if (_hasPresentationStyle)
		[destination setModalPresentationStyle:_presentationStyle];
	if (_hasTransitionStyle)
		[destination setModalTransitionStyle:_transitionStyle];
}
- (void)_configureSegue:(UIStoryboardSegue *)segue sender:(id)sender
{
	if ([segue isKindOfClass:[UINibPresentationSegue class]])
		[(UINibPresentationSegue *)segue setAnimates:_animates];
}
@end

/* Present as popover: anchored to the archived bar button item or view
 * (the anchor outlets), else to the sender. */
@interface UINibPopoverSegueTemplate : UINibPresentationSegueTemplate
@property (nonatomic, weak) UIBarButtonItem *anchorBarButtonItem;
@property (nonatomic, weak) UIView *anchorView;
@property (nonatomic, copy) NSArray *passthroughViews;
@property (nonatomic) UIPopoverArrowDirection permittedArrowDirections;
@property (nonatomic, weak) id lastSender;
@end

@implementation UINibPopoverSegueTemplate
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder])) {
		_permittedArrowDirections = [coder containsValueForKey:@"UIPermittedArrowDirections"]
			? [coder decodeIntegerForKey:@"UIPermittedArrowDirections"] : UIPopoverArrowDirectionAny;
		id passthrough = [coder decodeObjectForKey:@"UIPassthroughViews"];
		if ([passthrough isKindOfClass:[NSArray class]])
			_passthroughViews = [passthrough copy];
		id item = [coder decodeObjectForKey:@"UIAnchorBarButtonItem"];
		if ([item isKindOfClass:[UIBarButtonItem class]])
			_anchorBarButtonItem = item;
		id view = [coder decodeObjectForKey:@"UIAnchorView"];
		if ([view isKindOfClass:[UIView class]])
			_anchorView = view;
	}
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
	[super encodeWithCoder:coder];
	[coder encodeInteger:_permittedArrowDirections forKey:@"UIPermittedArrowDirections"];
}
- (void)perform:(id)sender
{
	_lastSender = sender;
	[super perform:sender];
}
- (void)_configureDestination:(UIViewController *)destination
{
	[super _configureDestination:destination];
	[destination setModalPresentationStyle:UIModalPresentationPopover];
	UIPopoverPresentationController *popover = [destination popoverPresentationController];
	if (popover == nil)
		return;
	[popover setPermittedArrowDirections:_permittedArrowDirections];
	if (_passthroughViews != nil)
		[popover setPassthroughViews:_passthroughViews];
	id sender = _lastSender;
	if (_anchorBarButtonItem != nil)
		[popover setBarButtonItem:_anchorBarButtonItem];
	else if (_anchorView != nil)
		[popover setSourceView:_anchorView];
	else if ([sender isKindOfClass:[UIBarButtonItem class]])
		[popover setBarButtonItem:sender];
	else if ([sender isKindOfClass:[UIView class]])
		[popover setSourceView:sender];
}
@end

/* Embed: performed when the source loads its view, into the container
 * view (an outlet of the template set from the view nib). */
@interface UINibEmbedSegueTemplate : UINibSegueTemplate
@property (nonatomic, weak) UIView *containerView;
@end

@implementation UINibEmbedSegueTemplate
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder])) {
		id view = [coder decodeObjectForKey:@"UIContainerView"];
		if ([view isKindOfClass:[UIView class]])
			_containerView = view;
	}
	return self;
}
- (Class)_defaultSegueClass { return [UINibEmbedSegue class]; }
- (void)_configureSegue:(UIStoryboardSegue *)segue sender:(id)sender
{
	if ([segue isKindOfClass:[UINibEmbedSegue class]])
		[(UINibEmbedSegue *)segue setContainerView:_containerView];
}
@end

/* Unwind: the archived action names the destination; the destination is
 * found by the documented search from the source. */
@interface UINibUnwindSegueTemplate : UINibSegueTemplate
@property (nonatomic, copy) NSString *actionName;
@end

@implementation UINibUnwindSegueTemplate
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		_actionName = [[coder decodeObjectForKey:@"UIAction"] copy];
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
	[super encodeWithCoder:coder];
	[coder encodeObject:_actionName forKey:@"UIAction"];
}
- (void)_performWithSourceViewController:(UIViewController *)source sender:(id)sender
{
	if (_actionName == nil)
		return;
	SEL action = NSSelectorFromString(_actionName);
	UIViewController *destination = UIStoryboardFindUnwindDestination(source, action, sender);
	if (destination == nil)
		return;
	UIStoryboardSegue *segue = nil;
	UIViewController *container = [destination parentViewController];
	if (container != nil)
		segue = [container segueForUnwindingToViewController:destination fromViewController:source identifier:[self identifier]];
	if (segue == nil)
		segue = [[UINibUnwindSegue alloc] initWithIdentifier:[self identifier] source:source destination:destination];
	[source prepareForSegue:segue sender:sender];
	((void (*)(id, SEL, id))objc_msgSend)(destination, action, segue);
	[segue perform];
}
@end

#pragma mark - Storyboard references

/* A controller from another storyboard (or another scene) standing in the
 * archive: decodes as the controller the reference names, looked up in the
 * storyboard's Info.plist by the placeholder's identifier. */
@interface UINibStoryboardReferencePlaceholder : NSObject <NSCoding>
@end

@implementation UINibStoryboardReferencePlaceholder
- (id)initWithCoder:(NSCoder *)coder
{
	NSString *identifier = [coder decodeObjectForKey:@"UIStoryboardIdentifier"];
	UIStoryboard *storyboard = [UINibInstantiationContext current].storyboard;
	if (storyboard == nil || ![identifier isKindOfClass:[NSString class]])
		return nil;
	return (id)[storyboard instantiateViewControllerWithIdentifier:identifier];
}
- (void)encodeWithCoder:(NSCoder *)coder
{
}
@end

#pragma mark - Registration

void UINibRegisterStoryboardArchiveClasses(NSCoder *coder)
{
	static const struct { const char *archived; const char *ours; } map[] = {
		{ "UIStoryboardSegueTemplate", "UINibSegueTemplate" },
		{ "UIStoryboardShowSegueTemplate", "UINibShowSegueTemplate" },
		{ "UIStoryboardPresentationSegueTemplate", "UINibPresentationSegueTemplate" },
		{ "UIStoryboardPopoverPresentationSegueTemplate", "UINibPopoverSegueTemplate" },
		{ "UIStoryboardEmbedSegueTemplate", "UINibEmbedSegueTemplate" },
		{ "UIStoryboardUnwindSegueTemplate", "UINibUnwindSegueTemplate" },
		{ "UIStoryboardViewControllerPlaceholder", "UINibStoryboardReferencePlaceholder" },
	};
	if (![coder respondsToSelector:@selector(setClass:forClassName:)])
		return;
	for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
		Class cls = objc_getClass(map[i].ours);
		if (cls != Nil)
			[(id)coder setClass:cls forClassName:@(map[i].archived)];
	}
}

#pragma mark - Cells

static char kSelectionSegueKey;

/* The outlet ibtool connects from a prototype cell to the template of its
 * selection segue. */
#define SELECTION_SEGUE_OUTLET(cls)                                                                     \
	@implementation cls (UINibSelectionSegue)                                                           \
	-(id)selectionSegueTemplate { return objc_getAssociatedObject(self, &kSelectionSegueKey); }         \
	-(void)setSelectionSegueTemplate : (id)template                                                     \
	{                                                                                                   \
		objc_setAssociatedObject(self, &kSelectionSegueKey, template, OBJC_ASSOCIATION_RETAIN_NONATOMIC); \
	}                                                                                                   \
	@end

SELECTION_SEGUE_OUTLET(UITableViewCell)
SELECTION_SEGUE_OUTLET(UICollectionViewCell)

void UINibPerformSelectionSegue(UIView *cell)
{
	id template = objc_getAssociatedObject(cell, &kSelectionSegueKey);
	if ([template isKindOfClass:[UINibSegueTemplate class]])
		[(UINibSegueTemplate *)template perform:cell];
}

#pragma mark - The File's Owner of a scene

@implementation UIStoryboardSceneOwner
@end

#pragma mark - View controller values

NSString *UIViewControllerNibNameFromCoder(NSCoder *coder)
{
	if (![coder allowsKeyedCoding])
		return nil;
	id name = [coder decodeObjectForKey:@"UINibName"];
	return [name isKindOfClass:[NSString class]] ? name : nil;
}

NSBundle *UIViewControllerNibBundleFromCoder(NSCoder *coder)
{
	if (![coder allowsKeyedCoding])
		return nil;
	UINibInstantiationContext *context = [UINibInstantiationContext current];
	return context.bundle ?: context.storyboard._bundle;
}

void UIViewControllerDecodeNibValues(UIViewController *controller, NSCoder *coder)
{
	if (![coder allowsKeyedCoding])
		return;
	NSString *identifier = [coder decodeObjectForKey:@"UIStoryboardIdentifier"];
	if ([identifier isKindOfClass:[NSString class]])
		[controller _setStoryboardIdentifier:identifier];
	NSArray *templates = [coder decodeObjectForKey:@"UIStoryboardSegueTemplates"];
	if ([templates isKindOfClass:[NSArray class]])
		[controller _setStoryboardSegueTemplates:templates];
	NSDictionary *external = [coder decodeObjectForKey:@"UIExternalObjectsTableForViewLoading"];
	if ([external isKindOfClass:[NSDictionary class]])
		[controller _setExternalObjectsForViewLoading:external];
	UIStoryboard *storyboard = [UINibInstantiationContext current].storyboard;
	if (storyboard != nil && [controller storyboard] == nil)
		[controller _setStoryboard:storyboard];

	UIViewControllerDecodeNibValuesCommon(controller, coder);

	if ([controller isKindOfClass:[UINavigationController class]])
		UINibDecodeNavigationController((UINavigationController *)controller, coder);
	else if ([controller isKindOfClass:[UITabBarController class]])
		UINibDecodeTabBarController((UITabBarController *)controller, coder);
	else if ([controller isKindOfClass:[UISplitViewController class]])
		UINibDecodeSplitViewController((UISplitViewController *)controller, coder);
	else {
		/* Other containers' archived children. */
		for (UIViewController *child in [coder decodeObjectForKey:@"UIChildViewControllers"]) {
			if (![child isKindOfClass:[UIViewController class]] || [child parentViewController] != nil)
				continue;
			[controller addChildViewController:child];
			[child didMoveToParentViewController:controller];
		}
	}
}

void UIViewControllerEncodeNibValues(UIViewController *controller, NSCoder *coder)
{
	if (![coder allowsKeyedCoding])
		return;
	[coder encodeObject:[controller nibName] forKey:@"UINibName"];
	[coder encodeObject:[controller _storyboardIdentifier] forKey:@"UIStoryboardIdentifier"];
	UIViewControllerEncodeNibValuesCommon(controller, coder);
}

/* The containers set up their state in initWithNibName:bundle:, so an
 * archived container is made with it and then given its archived values. */
#define CONTAINER_CODING(cls)                                                                         \
	@implementation cls (UINibCoding)                                                                 \
	-(instancetype)initWithCoder : (NSCoder *)coder                                                   \
	{                                                                                                 \
		if ((self = [self initWithNibName:UIViewControllerNibNameFromCoder(coder)                     \
		                           bundle:UIViewControllerNibBundleFromCoder(coder)]) != nil)         \
			UIViewControllerDecodeNibValues(self, coder);                                             \
		return self;                                                                                  \
	}                                                                                                 \
	@end

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wobjc-designated-initializers"
CONTAINER_CODING(UINavigationController)
CONTAINER_CODING(UITabBarController)
CONTAINER_CODING(UISplitViewController)
#pragma clang diagnostic pop
