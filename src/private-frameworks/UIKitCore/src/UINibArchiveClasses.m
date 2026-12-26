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
 * The helper objects of an Interface Builder archive: placeholders, the
 * connections, user-defined runtime attributes and objects of a custom class.
 * Archives name them with private class names, which are mapped onto the
 * classes below when a nib is decoded (UINibRegisterArchiveClasses).  The
 * keys were read off ibtool output for our own sources
 * (tests/fixtures/uikit-nib/README.md).
 */
#import "UIKitPrivate.h"
#import "UINibLoadingPrivate.h"
#import "UIKitNibCoding.h"
#import <UIFoundation/UINibDecoder.h>
#import <objc/runtime.h>

#pragma mark - Placeholders

/* Decodes as the object its identifier stands for in the current context. */
@interface UINibPlaceholder : NSObject <NSCoding>
@end

@implementation UINibPlaceholder

- (id)initWithCoder:(NSCoder *)coder
{
	NSString *identifier = [coder decodeObjectForKey:@"UIProxiedObjectIdentifier"];
	id object = UINibResolvePlaceholder(identifier ?: @"");
	if (object == nil)
		[NSException raise:NSInternalInconsistencyException
		            format:@"This NIB requires the external object '%@', which was not given in "
		                   @"UINibExternalObjects", identifier];
	return object;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
}

@end

#pragma mark - Connections

@interface UINibConnection : NSObject <NSCoding> {
@protected
	NSString *_label;
	id _source;
	id _destination;
}
- (void)connect;
@end

@implementation UINibConnection

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_label = [coder decodeObjectForKey:@"UILabel"];
		_source = [coder decodeObjectForKey:@"UISource"];
		_destination = [coder decodeObjectForKey:@"UIDestination"];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_label forKey:@"UILabel"];
	[coder encodeObject:_source forKey:@"UISource"];
	[coder encodeObject:_destination forKey:@"UIDestination"];
}

- (void)connect
{
}

@end

/* An outlet: the destination is set as the source's property named by the
 * label, through key-value coding (so a missing property raises
 * NSUnknownKeyException, as on iOS). */
@interface UINibOutletConnection : UINibConnection
@end

@implementation UINibOutletConnection

- (void)connect
{
	id source = UINibConnectableObject(_source);
	if (source == nil || _label == nil)
		return;
	[source setValue:UINibConnectableObject(_destination) forKey:_label];
}

@end

/* An outlet collection: the destinations are collected into an array (or
 * the archived collection class) set as the source's property; with "adds to
 * existing" they are appended to what the property holds. */
@interface UINibOutletCollectionConnection : UINibConnection {
	NSString *_collectionClassName;
	BOOL _appends;
}
@end

@implementation UINibOutletCollectionConnection

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder])) {
		_collectionClassName = [coder decodeObjectForKey:@"runtimeCollectionClassName"];
		_appends = [coder decodeBoolForKey:@"addsContentToExistingCollection"];
	}
	return self;
}

- (void)connect
{
	id source = UINibConnectableObject(_source);
	id destination = UINibConnectableObject(_destination);
	if (source == nil || _label == nil || destination == nil)
		return;
	NSArray *destinations = [destination isKindOfClass:[NSArray class]] ? destination : @[ destination ];
	id existing = [source valueForKey:_label];
	NSMutableArray *values = [NSMutableArray array];
	if ([existing isKindOfClass:[NSArray class]] || [existing isKindOfClass:[NSSet class]] ||
	    [existing isKindOfClass:[NSOrderedSet class]])
		for (id object in existing)
			[values addObject:object];
	for (id object in destinations)
		if (UINibConnectableObject(object) != nil)
			[values addObject:object];

	Class collectionClass = _collectionClassName != nil ? NSClassFromString(_collectionClassName) : Nil;
	id collection;
	if (collectionClass != Nil && [collectionClass isSubclassOfClass:[NSSet class]])
		collection = [collectionClass setWithArray:values];
	else if (collectionClass != Nil && [collectionClass isSubclassOfClass:[NSOrderedSet class]])
		collection = [collectionClass orderedSetWithArray:values];
	else if (collectionClass != Nil && [collectionClass isSubclassOfClass:[NSArray class]])
		collection = [collectionClass arrayWithArray:values];
	else
		collection = [values copy];
	[source setValue:collection forKey:_label];
}

@end

/* A control event: target and action added for the archived event mask.  A
 * first responder destination becomes a nil target (the action travels the
 * responder chain).  A source that is not a control and has target and
 * action properties (bar button items, gesture recognizers) gets them set. */
@interface UINibEventConnection : UINibConnection {
	UIControlEvents _eventMask;
}
@end

@implementation UINibEventConnection

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		_eventMask = (UIControlEvents)[coder decodeIntegerForKey:@"UIEventMask"];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[super encodeWithCoder:coder];
	[coder encodeInteger:(NSInteger)_eventMask forKey:@"UIEventMask"];
}

- (void)connect
{
	id source = UINibConnectableObject(_source);
	if (source == nil || _label == nil)
		return;
	id target = UINibConnectableObject(_destination);
	SEL action = NSSelectorFromString(_label);
	if ([source isKindOfClass:[UIControl class]]) {
		[(UIControl *)source addTarget:target action:action forControlEvents:_eventMask];
	} else if ([source isKindOfClass:[UIGestureRecognizer class]]) {
		[(UIGestureRecognizer *)source addTarget:target action:action];
	} else if ([source respondsToSelector:@selector(setTarget:)] && [source respondsToSelector:@selector(setAction:)]) {
		[source setTarget:target];
		[source setAction:action];
	}
}

@end

#pragma mark - User-defined runtime attributes

/* One runtime attribute: value set on object for keyPath with key-value
 * coding once the connections are made. */
@interface UINibRuntimeAttribute : NSObject <NSCoding> {
	id _object;
	NSString *_keyPath;
	id _value;
}
- (void)apply;
@end

@implementation UINibRuntimeAttribute

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_object = [coder decodeObjectForKey:@"UIObject"];
		_keyPath = [coder decodeObjectForKey:@"UIKeyPath"];
		_value = [coder decodeObjectForKey:@"UIValue"];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_object forKey:@"UIObject"];
	[coder encodeObject:_keyPath forKey:@"UIKeyPath"];
	[coder encodeObject:_value forKey:@"UIValue"];
}

- (void)apply
{
	id object = UINibConnectableObject(_object);
	if (object == nil || _keyPath == nil)
		return;
	/* Nil values arrive as NSNull from the archive's own collections. */
	id value = [_value isKindOfClass:[NSNull class]] ? nil : _value;
	[object setValue:value forKeyPath:_keyPath];
}

@end

#pragma mark - Custom classes

/* An Interface Builder "Object" without a class of its own. */
@interface UINibCustomObject : NSObject <NSCoding>
@end

@implementation UINibCustomObject
- (id)initWithCoder:(NSCoder *)coder
{
	return (id)[[NSObject alloc] init];
}
- (void)encodeWithCoder:(NSCoder *)coder
{
}
@end

#pragma mark - Size class variations

/* One variation: the constraints installed and uninstalled for a set of
 * traits. */
@interface UINibTraitStorageRecord : NSObject <NSCoding> {
@public
	UITraitCollection *_traits;
	NSSet *_added;
	NSSet *_removed;
}
@end

@implementation UINibTraitStorageRecord
- (id)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_traits = [coder decodeObjectForKey:@"UITraitCollection"];
		_added = [coder decodeObjectForKey:@"UIAddedObjects"];
		_removed = [coder decodeObjectForKey:@"UIRemovedObjects"];
	}
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
}
@end

/* How many traits a record asks for: of the records that match, the one asking
 * for more wins. */
static NSUInteger traitSpecificity(UITraitCollection *traits)
{
	return (traits.horizontalSizeClass != UIUserInterfaceSizeClassUnspecified)
	     + (traits.verticalSizeClass != UIUserInterfaceSizeClassUnspecified)
	     + (traits.userInterfaceIdiom != UIUserInterfaceIdiomUnspecified)
	     + (traits.userInterfaceStyle != UIUserInterfaceStyleUnspecified)
	     + (traits.accessibilityContrast != UIAccessibilityContrastUnspecified)
	     + (traits.layoutDirection != UITraitEnvironmentLayoutDirectionUnspecified)
	     + (traits.displayGamut != UIDisplayGamutUnspecified);
}

static BOOL recordMatches(UITraitCollection *recordTraits, UITraitCollection *traits)
{
	return recordTraits == nil || [traits containsTraitsInCollection:recordTraits];
}

/* One value of an attribute for a set of traits. */
@interface UINibAttributeTraitRecord : NSObject <NSCoding> {
@public
	UITraitCollection *_traits;
	id _value;
}
@end

@implementation UINibAttributeTraitRecord
- (id)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_traits = [coder decodeObjectForKey:@"UITraitCollection"];
		_value = [coder decodeObjectForKey:@"UIValue"];
	}
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
}
@end

/* A constraint constant that varies: a number, or the name of a system
 * spacing. */
@interface UINibConstraintConstant : NSObject <NSCoding> {
@public
	NSNumber *_number;
	NSString *_symbol;
}
@end

@implementation UINibConstraintConstant
- (id)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_number = [coder decodeObjectForKey:@"UINumericConstant"];
		_symbol = [coder decodeObjectForKey:@"UISymbolicConstant"];
	}
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
}
@end

/* The variations of one key of one object: of its value
 * (UINibAttributeTraitStorage), or of which of its subviews and constraints
 * are installed (UINibTraitStorage). */
@interface UINibTraitStorage : NSObject <NSCoding> {
@public
	__weak id _object;
	NSString *_keyPath;
	NSArray *_records;
	NSOrderedSet *_candidates;
}
@end

@implementation UINibTraitStorage
- (id)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_object = [coder decodeObjectForKey:@"UIObject"];
		_keyPath = [coder decodeObjectForKey:@"UIKeyPath"];
		_records = [coder decodeObjectForKey:@"UIRecords"];
		_candidates = [coder decodeObjectForKey:@"UIRelationshipCandidates"];
	}
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
}

/* The installation of each candidate for the traits. */
- (NSMapTable *)_installationForTraits:(UITraitCollection *)traits
{
	NSMutableArray *matching = [NSMutableArray array];
	for (UINibTraitStorageRecord *record in _records)
		if ([record isKindOfClass:[UINibTraitStorageRecord class]] && recordMatches(record->_traits, traits))
			[matching addObject:record];
	/* The more specific records override the others. */
	[matching sortWithOptions:NSSortStable usingComparator:^NSComparisonResult(UINibTraitStorageRecord *a, UINibTraitStorageRecord *b) {
		NSUInteger first = traitSpecificity(a->_traits), second = traitSpecificity(b->_traits);
		return first < second ? NSOrderedAscending : first > second ? NSOrderedDescending : NSOrderedSame;
	}];
	NSMapTable *installed = [NSMapTable strongToStrongObjectsMapTable];
	for (UINibTraitStorageRecord *record in matching) {
		for (id object in record->_removed)
			[installed setObject:@NO forKey:object];
		for (id object in record->_added)
			[installed setObject:@YES forKey:object];
	}
	return installed;
}

- (void)_applyValueForTraits:(UITraitCollection *)traits
{
	UINibAttributeTraitRecord *best = nil;
	for (UINibAttributeTraitRecord *record in _records)
		if ([record isKindOfClass:[UINibAttributeTraitRecord class]] && recordMatches(record->_traits, traits)
		    && (best == nil || traitSpecificity(record->_traits) >= traitSpecificity(best->_traits)))
			best = record;
	id object = _object;
	if (best == nil || object == nil)
		return;
	id value = [best->_value isKindOfClass:[NSNull class]] ? nil : best->_value;
	if ([_keyPath isEqualToString:@"encodedConstant"]) {
		if ([value isKindOfClass:[UINibConstraintConstant class]] && [object isKindOfClass:[NSLayoutConstraint class]]) {
			UINibConstraintConstant *constant = value;
			/* The only symbolic constant is the system spacing. */
			[(NSLayoutConstraint *)object setConstant:constant->_symbol != nil && constant->_number == nil
			                                              ? 8
			                                              : [constant->_number doubleValue]];
		}
		return;
	}
	/* A key that UIKitCore's class does not have is left out rather than
	 * raising for the whole interface. */
	NSString *key = _keyPath;
	id target = object;
	NSRange dot = [key rangeOfString:@"." options:NSBackwardsSearch];
	if (dot.location != NSNotFound) {
		target = [object valueForKeyPath:[key substringToIndex:dot.location]];
		key = [key substringFromIndex:dot.location + 1];
	}
	if ([key length] == 0 || target == nil)
		return;
	SEL setter = NSSelectorFromString([NSString stringWithFormat:@"set%@%@:",
	    [[key substringToIndex:1] uppercaseString], [key substringFromIndex:1]]);
	if ([target respondsToSelector:setter])
		[target setValue:value forKey:key];
}

// QUIRK: a view that an interface file installs again is a plain subview, also
// in a stack view where it was arranged before, and an attribute or
// installation the application changed is set back at every change of traits.
// Evidence: black box on macOS 26.7.3 (Mac Catalyst), tier 2.
// Test: tests/src/uikit_nib_size_classes.m
/* Puts back a subview where the order in the interface file has it. */
- (void)_installSubview:(UIView *)subview inView:(UIView *)view
{
	BOOL after = NO;
	for (id other in _candidates) {
		if (after && [other isKindOfClass:[UIView class]] && (id)[other superview] == view) {
			[view insertSubview:subview belowSubview:other];
			return;
		}
		after = after || other == subview;
	}
	[view addSubview:subview];
}
@end

@interface UINibTraitStorageList : NSObject <NSCoding> {
	__weak id _topLevelObject;
	NSArray<UINibTraitStorage *> *_storages;
	UITraitCollection *_traits;
}
- (void)applyTraits:(UITraitCollection *)traits;
@end

static const char traitStorageListsKey;

@implementation UINibTraitStorageList
- (id)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_topLevelObject = [coder decodeObjectForKey:@"UITopLevelObject"];
		_storages = [coder decodeObjectForKey:@"UITraitStorages"];
	}
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
}

/* Applies the variations for the traits, and keeps applying them as the
 * traits of the view they belong to change. */
- (void)attachAndApplyTraits:(UITraitCollection *)traits
{
	id top = _topLevelObject;
	if ([top isKindOfClass:[UIView class]]) {
		NSMutableArray *lists = objc_getAssociatedObject(top, &traitStorageListsKey);
		if (lists == nil) {
			lists = [NSMutableArray array];
			objc_setAssociatedObject(top, &traitStorageListsKey, lists, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		}
		[lists addObject:self];
	}
	[self applyTraits:traits];
}

- (void)applyTraits:(UITraitCollection *)traits
{
	if ([_traits isEqual:traits])
		return;
	_traits = traits;
	NSMutableArray<UINibTraitStorage *> *subviews = [NSMutableArray array], *values = [NSMutableArray array];
	NSMutableArray<NSMapTable *> *subviewChanges = [NSMutableArray array], *constraintChanges = [NSMutableArray array];
	for (UINibTraitStorage *storage in _storages) {
		if (![storage isKindOfClass:[UINibTraitStorage class]])
			continue;
		if ([storage->_keyPath isEqualToString:@"traitStorageSubviews"]) {
			[subviews addObject:storage];
			[subviewChanges addObject:[storage _installationForTraits:traits]];
		} else if ([storage->_keyPath isEqualToString:@"traitStorageConstraints"]) {
			[constraintChanges addObject:[storage _installationForTraits:traits]];
		} else {
			[values addObject:storage];
		}
	}
	/* Deactivate first, then change the views, then activate, so that no
	 * constraint conflicts or names a view that is not there. */
	for (NSMapTable *installed in constraintChanges)
		for (id object in installed)
			if (![[installed objectForKey:object] boolValue] && [object isKindOfClass:[NSLayoutConstraint class]])
				[(NSLayoutConstraint *)object setActive:NO];
	for (NSUInteger i = 0; i < [subviews count]; i++) {
		UINibTraitStorage *storage = subviews[i];
		NSMapTable *installed = subviewChanges[i];
		UIView *view = storage->_object;
		if (![view isKindOfClass:[UIView class]])
			continue;
		for (UIView *subview in installed)
			if (![[installed objectForKey:subview] boolValue] && (id)[subview superview] == view)
				[subview removeFromSuperview];
		for (id subview in storage->_candidates)
			if ([[installed objectForKey:subview] boolValue] && (id)[subview superview] != view)
				[storage _installSubview:subview inView:view];
	}
	for (NSMapTable *installed in constraintChanges)
		for (id object in installed)
			if ([[installed objectForKey:object] boolValue] && [object isKindOfClass:[NSLayoutConstraint class]])
				[(NSLayoutConstraint *)object setActive:YES];
	for (UINibTraitStorage *storage in values)
		[storage _applyValueForTraits:traits];
}
@end

void _UIKitApplyNibTraitVariations(UIView *view, UITraitCollection *traits)
{
	NSArray *lists = objc_getAssociatedObject(view, &traitStorageListsKey);
	if (lists == nil)
		return;
	[traits performAsCurrentTraitCollection:^{
		for (UINibTraitStorageList *list in [lists copy])
			[list applyTraits:traits];
	}];
}

/* The accessibility values set in Interface Builder for one object. */
@interface UINibAccessibilityConfiguration : NSObject <NSCoding> {
	id _object;
	NSString *_identifier;
	NSString *_label;
	NSString *_hint;
	NSNumber *_traits;
}
- (void)connect;
@end

@implementation UINibAccessibilityConfiguration
- (id)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		/* The key is spelled this way in archives. */
		_object = [coder decodeObjectForKey:@"UIAccessibileObject"];
		_identifier = [coder decodeObjectForKey:@"UIAccessibilityIdentifier"];
		_label = [coder decodeObjectForKey:@"UIAccessibilityLabel"];
		_hint = [coder decodeObjectForKey:@"UIAccessibilityHint"];
		_traits = [coder decodeObjectForKey:@"UIAccessibilityTraits"];
	}
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
}
- (void)connect
{
	if (_identifier != nil && [_object respondsToSelector:@selector(setAccessibilityIdentifier:)])
		[_object setAccessibilityIdentifier:_identifier];
	if (_label != nil)
		[_object setAccessibilityLabel:_label];
	if (_hint != nil)
		[_object setAccessibilityHint:_hint];
	if (_traits != nil)
		[_object setAccessibilityTraits:[_traits unsignedLongLongValue]];
}
@end

/* An object whose class was set in Interface Builder: decoded as that class,
 * or as the class it was dragged out as when that does not exist (logged, as
 * iOS does).  The object's own values are in the same archive object. */
@interface UINibClassSwapper : NSObject <NSCoding>
@end

@implementation UINibClassSwapper

- (id)initWithCoder:(NSCoder *)coder
{
	NSString *className = [coder decodeObjectForKey:@"UIClassName"];
	NSString *originalName = [coder decodeObjectForKey:@"UIOriginalClassName"];
	/* A placeholder with a class (the File's Owner of a scene's view nib)
	 * still stands for the object given when the nib is instantiated. */
	if ([originalName isEqualToString:@"UIProxyObject"])
		return [[UINibPlaceholder alloc] initWithCoder:coder];
	Class cls = className != nil ? NSClassFromString(className) : Nil;
	if (cls == Nil) {
		NSLog(@"Unknown class %@ in Interface Builder file.", className);
		/* An "Object" from the library is a plain NSObject. */
		if ([originalName isEqualToString:@"UICustomObject"])
			cls = [NSObject class];
		else
			cls = originalName != nil ? NSClassFromString(originalName) : Nil;
	}
	if (cls == Nil)
		return nil;

	/* The scene controller of a storyboard instantiated with a creator block
	 * is made by the block when it returns one. */
	UINibInstantiationContext *context = [UINibInstantiationContext current];
	if (context.creator != nil && context.createdController == nil && [cls isSubclassOfClass:[UIViewController class]]) {
		UIStoryboardViewControllerCreator creator = context.creator;
		context.creator = nil;
		UIViewController *created = creator(coder);
		if (created != nil) {
			if (![created isKindOfClass:cls])
				[NSException raise:NSInternalInconsistencyException
				            format:@"Custom instantiated %@ must be a kind of class %@", created, NSStringFromClass(cls)];
			context.createdController = created;
			return (id)created;
		}
	}
	/* Objects that do not adopt NSCoding (custom objects) are made with init.
	 * The object takes the swapper's place before its values are decoded, so
	 * that references back to it from within (a table's data source that is
	 * its own controller) reach the object and not the swapper. */
	id object = [cls alloc];
	BOOL replaces = [coder respondsToSelector:@selector(replaceObject:withObject:)];
	if (replaces)
		[(id)coder replaceObject:self withObject:object];
	id allocated = object;
	object = [cls instancesRespondToSelector:@selector(initWithCoder:)] ? [object initWithCoder:coder] : [object init];
	if (replaces && object != allocated && object != nil)
		[(id)coder replaceObject:allocated withObject:object];
	if ([object isKindOfClass:[UIViewController class]] && context.createdController == nil)
		context.createdController = object;
	return object;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
}

@end

#pragma mark - Registration

void UINibRegisterArchiveClasses(NSCoder *coder)
{
	if (![coder isKindOfClass:[UINibDecoder class]])
		return;
	UINibDecoder *decoder = (UINibDecoder *)coder;
	static const struct { const char *archived; const char *ours; } map[] = {
		{ "UIProxyObject", "UINibPlaceholder" },
		{ "UIRuntimeOutletConnection", "UINibOutletConnection" },
		{ "UIRuntimeOutletCollectionConnection", "UINibOutletCollectionConnection" },
		{ "UIRuntimeEventConnection", "UINibEventConnection" },
		{ "UINibKeyValuePair", "UINibRuntimeAttribute" },
		{ "UIClassSwapper", "UINibClassSwapper" },
		{ "UIRuntimeAccessibilityConfiguration", "UINibAccessibilityConfiguration" },
		{ "_UITraitStorageList", "UINibTraitStorageList" },
		{ "_UIRelationshipTraitStorage", "UINibTraitStorage" },
		{ "_UIRelationshipTraitStorageRecord", "UINibTraitStorageRecord" },
		{ "_UIAttributeTraitStorage", "UINibTraitStorage" },
		{ "_UIAttributeTraitStorageRecord", "UINibAttributeTraitRecord" },
		{ "_NSLayoutConstraintConstant", "UINibConstraintConstant" },
		{ "_UIScrollViewLayoutGuide", "UILayoutGuide" },
		{ "_UILayoutGuide", "UINibLayoutSupport" },
		{ "_UILayoutSupportConstraint", "NSLayoutConstraint" },
	};
	for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
		Class cls = objc_getClass(map[i].ours);
		if (cls != Nil)
			[decoder setClass:cls forClassName:@(map[i].archived)];
	}
	UINibRegisterViewArchiveClasses(decoder);
	UINibRegisterStoryboardArchiveClasses(decoder);
}
