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
 * UIStoryboard: a compiled storyboard is a directory "Name.storyboardc" with
 * an Info.plist (the identifier of the initial controller and a map from
 * controller identifiers to scene nibs) and one nib per scene, plus one per
 * controller view.  Instantiating a controller instantiates its scene nib
 * with the storyboard standing for the storyboard placeholder; the view nib
 * is instantiated when the controller loads its view.
 */
#import "UIKitPrivate.h"
#import "UINibLoadingPrivate.h"

static NSString *const UIStoryboardEntryPointKey = @"UIStoryboardDesignatedEntryPointIdentifier";
static NSString *const UIStoryboardNibNamesKey = @"UIViewControllerIdentifiersToNibNames";
static NSString *const UIStoryboardReferencesKey = @"UIViewControllerIdentifiersToExternalStoryboardReferences";
static NSString *const UIStoryboardReferencedNameKey = @"UIReferencedStoryboardName";
static NSString *const UIStoryboardReferencedIdentifierKey = @"UIReferencedControllerIdentifier";

@implementation UIStoryboard {
	NSString *_name;
	NSBundle *_bundle;
	NSString *_path;
	NSDictionary *_info;
}

+ (UIStoryboard *)storyboardWithName:(NSString *)name bundle:(NSBundle *)storyboardBundleOrNil
{
	NSBundle *bundle = storyboardBundleOrNil ?: [NSBundle mainBundle];
	NSString *path = [bundle pathForResource:name ofType:@"storyboardc"];
	if (path == nil && [[name pathExtension] isEqualToString:@"storyboardc"])
		path = [bundle pathForResource:[name stringByDeletingPathExtension] ofType:@"storyboardc"];
	NSDictionary *info = path != nil
		? [NSDictionary dictionaryWithContentsOfFile:[path stringByAppendingPathComponent:@"Info.plist"]] : nil;
	if (info == nil)
		[NSException raise:NSInvalidArgumentException
		            format:@"Could not find a storyboard named '%@' in bundle %@", name, bundle];
	UIStoryboard *storyboard = [[self alloc] init];
	storyboard->_name = [name copy];
	storyboard->_bundle = bundle;
	storyboard->_path = [path copy];
	storyboard->_info = info;
	return storyboard;
}

- (NSBundle *)_bundle { return _bundle; }
- (NSString *)_name { return _name; }

- (NSString *)description
{
	return [NSString stringWithFormat:@"<%@: %p name=%@>", [self class], self, _name];
}

- (UIStoryboard *)_storyboardNamed:(NSString *)name
{
	if (name == nil || [name isEqualToString:_name])
		return self;
	return [UIStoryboard storyboardWithName:name bundle:_bundle];
}

- (UIViewController *)instantiateInitialViewController
{
	return [self instantiateInitialViewControllerWithCreator:nil];
}

- (UIViewController *)instantiateInitialViewControllerWithCreator:(NS_NOESCAPE UIStoryboardViewControllerCreator)block
{
	NSString *identifier = [_info objectForKey:UIStoryboardEntryPointKey];
	if (![identifier isKindOfClass:[NSString class]])
		return nil;
	return [self _instantiateViewControllerWithIdentifier:identifier creator:block];
}

- (UIViewController *)instantiateViewControllerWithIdentifier:(NSString *)identifier
{
	return [self instantiateViewControllerWithIdentifier:identifier creator:nil];
}

- (UIViewController *)instantiateViewControllerWithIdentifier:(NSString *)identifier
                                                      creator:(NS_NOESCAPE UIStoryboardViewControllerCreator)block
{
	return [self _instantiateViewControllerWithIdentifier:identifier creator:block];
}

- (UIViewController *)_instantiateViewControllerWithIdentifier:(NSString *)identifier
                                                       creator:(UIStoryboardViewControllerCreator)creator
{
	NSDictionary *nibNames = [_info objectForKey:UIStoryboardNibNamesKey];
	NSString *nibName = [nibNames isKindOfClass:[NSDictionary class]] ? [nibNames objectForKey:identifier] : nil;

	/* A storyboard reference: the referenced controller (or the initial one)
	 * of the referenced storyboard (or of this one). */
	NSDictionary *references = [_info objectForKey:UIStoryboardReferencesKey];
	NSDictionary *reference = [references isKindOfClass:[NSDictionary class]] ? [references objectForKey:identifier] : nil;
	if (![nibName isKindOfClass:[NSString class]] && [reference isKindOfClass:[NSDictionary class]]) {
		UIStoryboard *target = [self _storyboardNamed:[reference objectForKey:UIStoryboardReferencedNameKey]];
		NSString *targetIdentifier = [reference objectForKey:UIStoryboardReferencedIdentifierKey];
		if ([targetIdentifier isKindOfClass:[NSString class]])
			return [target _instantiateViewControllerWithIdentifier:targetIdentifier creator:creator];
		return [target instantiateInitialViewControllerWithCreator:creator];
	}
	if (![nibName isKindOfClass:[NSString class]])
		[NSException raise:NSInvalidArgumentException
		            format:@"Storyboard (%@) doesn't contain a view controller with identifier '%@'", self, identifier];

	NSString *nibPath = [[_path stringByAppendingPathComponent:nibName] stringByAppendingPathExtension:@"nib"];
	UINib *nib = [[UINib alloc] _initWithData:nil bundle:_bundle name:nibPath];

	UIStoryboardSceneOwner *owner = [[UIStoryboardSceneOwner alloc] init];
	UINibInstantiationContext *context = [[UINibInstantiationContext alloc] init];
	context.owner = owner;
	context.storyboard = self;
	context.externalObjects = @{ UINibStoryboardPlaceholderIdentifier : self };
	context.creator = creator;
	context.creatorIdentifier = identifier;
	NSArray *objects = [nib _instantiateWithContext:context];

	/* The scene's own controller: the one the nib connects to its owner,
	 * else the one with this identifier, else the first of the scene. */
	UIViewController *controller = owner.sceneViewController;
	for (id object in controller == nil ? objects : @[]) {
		if (![object isKindOfClass:[UIViewController class]])
			continue;
		if (controller == nil)
			controller = object;
		NSString *own = [(UIViewController *)object _storyboardIdentifier];
		if ([own isEqual:identifier]) {
			controller = object;
			break;
		}
	}
	if (controller == nil)
		controller = context.createdController;
	if (controller == nil)
		[NSException raise:NSInternalInconsistencyException
		            format:@"Storyboard (%@) scene '%@' has no view controller", self, identifier];
	if (controller.storyboard == nil)
		[controller _setStoryboard:self];
	return controller;
}

@end

#pragma mark - Segues

@implementation UIStoryboardPopoverSegue {
	UIPopoverController *_popoverController;
}

/* The popover that shows the destination. */
- (UIPopoverController *)popoverController
{
	if (_popoverController == nil)
		_popoverController = [[UIPopoverController alloc] initWithContentViewController:[self destinationViewController]];
	return _popoverController;
}

@end

@implementation UIStoryboardSegue {
	NSString *_identifier;
	UIViewController *_source;
	UIViewController *_destination;
	void (^_performHandler)(void);
}

+ (instancetype)segueWithIdentifier:(NSString *)identifier source:(UIViewController *)source
                        destination:(UIViewController *)destination performHandler:(void (^)(void))performHandler
{
	UIStoryboardSegue *segue = [[self alloc] initWithIdentifier:identifier source:source destination:destination];
	segue->_performHandler = [performHandler copy];
	return segue;
}

- (instancetype)initWithIdentifier:(NSString *)identifier source:(UIViewController *)source
                       destination:(UIViewController *)destination
{
	if ((self = [super init])) {
		_identifier = [identifier copy];
		_source = source;
		_destination = destination;
	}
	return self;
}

- (NSString *)identifier { return _identifier; }
- (UIViewController *)sourceViewController { return _source; }
- (UIViewController *)destinationViewController { return _destination; }

/* The base class only runs the handler given to the convenience
 * constructor; subclasses do the transition. */
- (void)perform
{
	if (_performHandler != nil)
		_performHandler();
}

@end

@implementation UIStoryboardUnwindSegueSource {
	UIViewController *_sourceViewController;
	SEL _unwindAction;
	id _sender;
}

- (instancetype)_initWithSource:(UIViewController *)source action:(SEL)action sender:(id)sender
{
	if ((self = [super init])) {
		_sourceViewController = source;
		_unwindAction = action;
		_sender = sender;
	}
	return self;
}

- (UIViewController *)sourceViewController { return _sourceViewController; }
- (SEL)unwindAction { return _unwindAction; }
- (id)sender { return _sender; }

@end
