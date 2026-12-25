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

/* The variations of one key of one object.  Only the installation of
 * constraints ("traitStorageConstraints") is applied. */
@interface UINibTraitStorage : NSObject <NSCoding> {
@public
	NSString *_keyPath;
	NSArray<UINibTraitStorageRecord *> *_records;
}
@end

@implementation UINibTraitStorage
- (id)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_keyPath = [coder decodeObjectForKey:@"UIKeyPath"];
		_records = [coder decodeObjectForKey:@"UIRecords"];
	}
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
}
@end

@interface UINibTraitStorageList : NSObject <NSCoding> {
	NSArray<UINibTraitStorage *> *_storages;
}
- (void)applyTraits:(UITraitCollection *)traits;
@end

@implementation UINibTraitStorageList
- (id)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init]))
		_storages = [coder decodeObjectForKey:@"UITraitStorages"];
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
}
- (void)applyTraits:(UITraitCollection *)traits
{
	for (UINibTraitStorage *storage in _storages) {
		if (![storage isKindOfClass:[UINibTraitStorage class]]
		    || ![storage->_keyPath isEqualToString:@"traitStorageConstraints"])
			continue;
		/* Later records, which have more traits, override earlier ones. */
		NSMapTable *installed = [NSMapTable strongToStrongObjectsMapTable];
		for (UINibTraitStorageRecord *record in storage->_records) {
			if (![record isKindOfClass:[UINibTraitStorageRecord class]]
			    || (record->_traits != nil && ![traits containsTraitsInCollection:record->_traits]))
				continue;
			for (id object in record->_removed)
				[installed setObject:@NO forKey:object];
			for (id object in record->_added)
				[installed setObject:@YES forKey:object];
		}
		/* Deactivate before activating, so the two never conflict. */
		for (int active = 0; active < 2; active++)
			for (id object in installed)
				if ([[installed objectForKey:object] boolValue] == (BOOL)active
				    && [object isKindOfClass:[NSLayoutConstraint class]])
					[(NSLayoutConstraint *)object setActive:active];
	}
}
@end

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
