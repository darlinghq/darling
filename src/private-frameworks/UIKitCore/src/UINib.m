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
 * UINib and NSBundle (UINibLoadingAdditions).
 *
 * A compiled iOS or Mac Catalyst nib is a NIBArchive (read by UIFoundation's
 * UINibDecoder).  Its root object holds the list of all objects, the
 * top-level objects, the connections and the user-defined runtime
 * attributes; the key names and the placeholder classes were read off
 * ibtool output for our own .xib sources (tests/fixtures/uikit-nib).
 *
 * Instantiating: placeholders (File's Owner, first responder, external
 * objects, the storyboard) decode as the objects the caller supplies, the
 * connections are made in archive order, the runtime attributes are set
 * with key-value coding, every non-placeholder object gets awakeFromNib, and
 * the top-level objects that are not placeholders are returned.
 */
#import "UIKitPrivate.h"
#import "UINibLoadingPrivate.h"
#import <objc/runtime.h>
#import "UIKitNibCoding.h"
#import <UIFoundation/UINibDecoder.h>

UINibOptionsKey const UINibExternalObjects = @"UINibExternalObjects";
NSString *const UINibProxiedObjectsKey = @"UINibExternalObjects";

NSString *const UINibFilesOwnerIdentifier = @"IBFilesOwner";
NSString *const UINibFirstResponderIdentifier = @"IBFirstResponder";
NSString *const UINibStoryboardPlaceholderIdentifier = @"UIStoryboardPlaceholder";

/* Keys of the archive's root object. */
static NSString *const UINibObjectsKey = @"UINibObjectsKey";
static NSString *const UINibTopLevelObjectsKey = @"UINibTopLevelObjectsKey";
static NSString *const UINibConnectionsKey = @"UINibConnectionsKey";
static NSString *const UINibVisibleWindowsKey = @"UINibVisibleWindowsKey";
static NSString *const UINibKeyValuePairsKey = @"UINibKeyValuePairsKey";
static NSString *const UINibTraitStorageListsKey = @"UINibTraitStorageListsKey";
static NSString *const UINibAccessibilityConfigurationsKey = @"UINibAccessibilityConfigurationsKey";

#pragma mark - Instantiation context

static NSString *const UINibContextStackKey = @"UINibInstantiationContextStack";

static NSMutableArray *contextStack(void)
{
	NSMutableDictionary *threadDictionary = [[NSThread currentThread] threadDictionary];
	NSMutableArray *stack = [threadDictionary objectForKey:UINibContextStackKey];
	if (stack == nil) {
		stack = [NSMutableArray array];
		[threadDictionary setObject:stack forKey:UINibContextStackKey];
	}
	return stack;
}

@implementation UINibInstantiationContext
+ (UINibInstantiationContext *)current
{
	return [contextStack() lastObject];
}
@end

@interface UINibStandIn : NSObject
@end
@implementation UINibStandIn
@end

id UINibFirstResponder(void)
{
	static UINibStandIn *placeholder;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		placeholder = [[UINibStandIn alloc] init];
	});
	return placeholder;
}

id UINibMissingOwner(void)
{
	static UINibStandIn *placeholder;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		placeholder = [[UINibStandIn alloc] init];
	});
	return placeholder;
}

id UINibConnectableObject(id object)
{
	return [object isKindOfClass:[UINibStandIn class]] ? nil : object;
}

id UINibResolvePlaceholder(NSString *identifier)
{
	UINibInstantiationContext *context = [UINibInstantiationContext current];
	if ([identifier isEqualToString:UINibFilesOwnerIdentifier])
		return context.owner ?: UINibMissingOwner();
	if ([identifier isEqualToString:UINibFirstResponderIdentifier])
		return UINibFirstResponder();
	id external = [context.externalObjects objectForKey:identifier];
	if (external != nil)
		return external;
	if ([identifier isEqualToString:UINibStoryboardPlaceholderIdentifier] && context.storyboard != nil)
		return context.storyboard;
	return nil;
}

#pragma mark - UINib

@implementation UINib {
	NSData *_data;
	NSBundle *_bundle;
	NSString *_name;
}

/* A nib compiled for several deployment targets is a directory: one archive
 * per minimum version ("objects-13.0+.nib"), and "runtime.nib" for the
 * oldest.  The newest one the running system can read is used. */
static NSString *archivePathInDirectory(NSString *directory)
{
	NSFileManager *fm = [NSFileManager defaultManager];
	NSString *best = nil;
	NSOperatingSystemVersion bestVersion = { 0, 0, 0 };
	NSOperatingSystemVersion running = [[NSProcessInfo processInfo] operatingSystemVersion];
	for (NSString *file in [fm contentsOfDirectoryAtPath:directory error:NULL]) {
		if (![[file pathExtension] isEqualToString:@"nib"])
			continue;
		NSString *base = [file stringByDeletingPathExtension];
		NSOperatingSystemVersion version = { 0, 0, 0 };
		if ([base hasPrefix:@"objects-"]) {
			NSString *number = [[base substringFromIndex:8] stringByTrimmingCharactersInSet:
				[NSCharacterSet characterSetWithCharactersInString:@"+"]];
			NSArray *parts = [number componentsSeparatedByString:@"."];
			version.majorVersion = [parts count] > 0 ? [parts[0] integerValue] : 0;
			version.minorVersion = [parts count] > 1 ? [parts[1] integerValue] : 0;
			/* iOS version numbers; a Mac Catalyst process runs the iOS
			 * version that matches the macOS one, an iOS process the
			 * system's own. */
			NSInteger iosMajor = _UIKitIsIOS() || running.majorVersion >= 26 ? running.majorVersion
			                     : running.majorVersion + 3;
			if (version.majorVersion > iosMajor)
				continue;
		} else if (![base isEqualToString:@"runtime"] && ![base isEqualToString:@"keyedobjects"]) {
			continue;
		}
		if (best == nil || version.majorVersion > bestVersion.majorVersion ||
		    (version.majorVersion == bestVersion.majorVersion && version.minorVersion > bestVersion.minorVersion)) {
			best = [directory stringByAppendingPathComponent:file];
			bestVersion = version;
		}
	}
	return best;
}

static NSData *readNibData(NSString *path)
{
	BOOL isDirectory = NO;
	if (path == nil || ![[NSFileManager defaultManager] fileExistsAtPath:path isDirectory:&isDirectory])
		return nil;
	if (isDirectory)
		path = archivePathInDirectory(path);
	return path != nil ? [NSData dataWithContentsOfFile:path] : nil;
}

static NSString *pathForNib(NSString *name, NSBundle *bundle)
{
	if ([name isAbsolutePath])
		return name;
	NSString *path = [bundle pathForResource:name ofType:@"nib"];
	if (path == nil && [[name pathExtension] isEqualToString:@"nib"])
		path = [bundle pathForResource:[name stringByDeletingPathExtension] ofType:@"nib"];
	return path;
}

+ (UINib *)nibWithNibName:(NSString *)name bundle:(NSBundle *)bundleOrNil
{
	NSBundle *bundle = bundleOrNil ?: [NSBundle mainBundle];
	return [[self alloc] _initWithData:nil bundle:bundle name:name];
}

+ (UINib *)nibWithData:(NSData *)data bundle:(NSBundle *)bundleOrNil
{
	return [[self alloc] _initWithData:data bundle:bundleOrNil ?: [NSBundle mainBundle] name:nil];
}

- (instancetype)_initWithData:(NSData *)data bundle:(NSBundle *)bundle name:(NSString *)name
{
	if ((self = [super init])) {
		_data = [data copy];
		_bundle = bundle;
		_name = [name copy];
	}
	return self;
}

/* The data is read when the nib is first instantiated; a nib that does not
 * exist raises then. */
- (NSData *)_data
{
	if (_data == nil && _name != nil)
		_data = readNibData(pathForNib(_name, _bundle));
	if (_data == nil)
		[NSException raise:NSInternalInconsistencyException
		            format:@"Could not load NIB in bundle: '%@' with name '%@'", _bundle, _name];
	return _data;
}

- (NSArray *)instantiateWithOwner:(id)ownerOrNil options:(NSDictionary<UINibOptionsKey, id> *)optionsOrNil
{
	UINibInstantiationContext *context = [[UINibInstantiationContext alloc] init];
	context.owner = ownerOrNil;
	NSDictionary *external = [optionsOrNil objectForKey:UINibExternalObjects];
	if ([external isKindOfClass:[NSDictionary class]])
		context.externalObjects = external;
	return [self _instantiateWithContext:context];
}

static void makeConnections(NSArray *connections)
{
	for (id connection in connections)
		if ([connection respondsToSelector:@selector(connect)])
			[connection performSelector:@selector(connect)];
}

- (NSArray *)_instantiateWithContext:(UINibInstantiationContext *)context
{
	NSData *data = [self _data];
	UINibDecoder *decoder = [[UINibDecoder alloc] initForReadingWithData:data];
	if (decoder == nil)
		[NSException raise:NSInternalInconsistencyException
		            format:@"Could not load NIB in bundle: '%@' with name '%@' (the data is not a nib)", _bundle, _name];
	UINibRegisterArchiveClasses(decoder);

	if (context.bundle == nil)
		context.bundle = _bundle;
	NSMutableArray *stack = contextStack();
	[stack addObject:context];
	NSArray *objects, *topLevel, *connections, *keyValuePairs, *visibleWindows, *accessibility, *traitStorages;
	@try {
		objects = [decoder decodeObjectForKey:UINibObjectsKey];
		topLevel = [decoder decodeObjectForKey:UINibTopLevelObjectsKey];
		connections = [decoder decodeObjectForKey:UINibConnectionsKey];
		visibleWindows = [decoder decodeObjectForKey:UINibVisibleWindowsKey];
		accessibility = [decoder decodeObjectForKey:UINibAccessibilityConfigurationsKey];
		keyValuePairs = [decoder decodeObjectForKey:UINibKeyValuePairsKey];
		traitStorages = [decoder decodeObjectForKey:UINibTraitStorageListsKey];
	} @finally {
		[stack removeLastObject];
	}

	/* The placeholders: they are connected but neither awoken nor returned. */
	NSMutableSet *placeholders = [NSMutableSet set];
	if (context.owner != nil)
		[placeholders addObject:[NSValue valueWithNonretainedObject:context.owner]];
	[placeholders addObject:[NSValue valueWithNonretainedObject:UINibFirstResponder()]];
	[placeholders addObject:[NSValue valueWithNonretainedObject:UINibMissingOwner()]];
	for (id object in [context.externalObjects allValues])
		[placeholders addObject:[NSValue valueWithNonretainedObject:object]];
	if (context.storyboard != nil)
		[placeholders addObject:[NSValue valueWithNonretainedObject:context.storyboard]];

	makeConnections(connections);
	makeConnections(accessibility);
	for (id pair in keyValuePairs)
		if ([pair respondsToSelector:@selector(apply)])
			[pair performSelector:@selector(apply)];

	/* Size class variations: for the traits at the time of loading, and again as they change. */
	for (id list in traitStorages)
		if ([list respondsToSelector:@selector(attachAndApplyTraits:)])
			[list performSelector:@selector(attachAndApplyTraits:) withObject:[UITraitCollection currentTraitCollection]];

	NSArray *all = [objects isKindOfClass:[NSArray class]] ? objects : topLevel;
	for (id object in all) {
		if ([placeholders containsObject:[NSValue valueWithNonretainedObject:object]])
			continue;
		[object awakeFromNib];
	}

	for (id window in visibleWindows)
		if ([window isKindOfClass:[UIWindow class]])
			[window setHidden:NO];

	NSMutableArray *result = [NSMutableArray array];
	for (id object in topLevel) {
		if ([placeholders containsObject:[NSValue valueWithNonretainedObject:object]])
			continue;
		[result addObject:object];
	}
	return result;
}

#pragma mark NSCoding

/* A nib archived inside another one (the prototype cells of a storyboard
 * table): the archive data, and whether it loads its resources from the
 * bundle of the nib it was decoded from (ibtool sets that flag). */
static NSString *const UINibArchiveDataKey = @"archiveData";
static NSString *const UINibCaptureBundleKey = @"captureEnclosingNIBBundleOnDecode";

- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSData *data = [coder decodeObjectForKey:UINibArchiveDataKey];
	NSBundle *bundle = nil;
	if ([coder decodeBoolForKey:UINibCaptureBundleKey]) {
		UINibInstantiationContext *context = [UINibInstantiationContext current];
		bundle = context.bundle ?: context.storyboard._bundle;
	}
	return [self _initWithData:data bundle:bundle ?: [NSBundle mainBundle] name:nil];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeBool:YES forKey:UINibCaptureBundleKey];
	[coder encodeObject:[self _data] forKey:UINibArchiveDataKey];
}

@end

#pragma mark - Nibs of reusable views

static char kPrototypeExternalObjectsKey;

void UINibSetPrototypeExternalObjects(UINib *nib, NSDictionary *objects)
{
	objc_setAssociatedObject(nib, &kPrototypeExternalObjectsKey, objects, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

/* A nib registered for cells or headers holds one top-level view of the
 * kind the view needs. */
id UINibInstantiateReusableView(UINib *nib, Class cls)
{
	NSDictionary *external = objc_getAssociatedObject(nib, &kPrototypeExternalObjectsKey);
	NSArray *objects = [nib instantiateWithOwner:nil options:external != nil ? @{ UINibExternalObjects : external } : nil];
	for (id object in objects)
		if ([object isKindOfClass:cls])
			return object;
	[NSException raise:NSInternalInconsistencyException
	            format:@"invalid nib registered for a reusable view: the nib must have a top level %@", NSStringFromClass(cls)];
	return nil;
}

#pragma mark - NSBundle and NSObject additions

@implementation NSBundle (UINibLoadingAdditions)

- (NSArray *)loadNibNamed:(NSString *)name owner:(id)owner options:(NSDictionary<UINibOptionsKey, id> *)options
{
	return [[UINib nibWithNibName:name bundle:self] instantiateWithOwner:owner options:options];
}

@end

@implementation NSObject (UINibLoadingAdditions)
- (void)awakeFromNib {}
- (void)prepareForInterfaceBuilder {}
@end
