/*
This file is part of Darling.

Copyright (C) 2020 Lubos Dolezel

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

#include "LSBundle.h"
#include <FSEvents/FSEvents.h>
#include <sqlite3.h>
#import <Foundation/Foundation.h>
#import <fmdb/FMDatabase.h>
#include <zlib.h>
#include <LaunchServices/UTType.h>
#include "../LSDProtocol.h"
#include "../LSClassic.h"

#define DATABASE_VERSION 4

static FMDatabase* g_database;
// Every registration write must participate in the caller's transaction.
#define LS_UPDATE(...) do { if (![g_database executeUpdate:__VA_ARGS__]) return NO; } while (0)
extern dispatch_queue_t g_serverQueue;

static void setupDBSchema(void);
static void fsEventCallback(ConstFSEventStreamRef streamRef, void *clientCallBackInfo, size_t numEvents,
	void *eventPaths, const FSEventStreamEventFlags *eventFlags, const FSEventStreamEventId *eventIds);

static NSArray<NSString*>* MONITORED_DIRECTORIES;
static FSEventStreamRef g_eventStream;

@implementation NSString (CRC32)
-(uint32_t)crc32
{
	const char* str = [self UTF8String];
	return crc32(0, (const Bytef*) str, strlen(str));
}
@end

@implementation LSBundle

@synthesize bundleId = _bundleId;

-(id) initWithBundle:(CFBundleRef) bundle
{
	_bundle = (CFBundleRef) CFRetain(bundle);

	return self;
}

-(void)dealloc
{
	CFRelease(_bundle);
	[super dealloc];
}

-(BOOL)processUTIs:(NSArray<NSDictionary<NSString*,id>*>*)utis
{
	NSNumber* ourBundleId = [NSNumber numberWithInt: _bundleId];
	// Maintain a set of previously existing UTIs so that we know which ones need to be deleted
	NSMutableSet<NSString*>* previousUtis = [NSMutableSet setWithCapacity: 0];

	FMResultSet* rs = [g_database executeQuery:@"select type_identifier from uti where bundle = ?",
		ourBundleId];

	if (!rs) return NO;
	NSError* queryError = nil;
	while ([rs nextWithError:&queryError])
		[previousUtis addObject: [rs stringForColumn: @"type_identifier"]];
	[rs close];
	if (queryError) return NO;

	for (NSDictionary<NSString*,id>* uti in utis)
	{
		NSNumber* utiId;
		NSString* typeId = uti[(NSString*) kUTTypeIdentifierKey];

		if (![typeId isKindOfClass: [NSString class]])
			continue;

		NSString* description = uti[(NSString*) kUTTypeDescriptionKey];
		if (![description isKindOfClass: [NSString class]])
			description = typeId;

		FMResultSet* rs = [g_database executeQuery:@"select id, description from uti where type_identifier = ? and bundle = ?",
			typeId, ourBundleId];
		if (!rs) return NO;
		queryError = nil;
		BOOL found = [rs nextWithError:&queryError];
		if (queryError) { [rs close]; return NO; }
		if (found)
		{
			// We already have this UTI record
			utiId = [NSNumber numberWithInt: [rs intForColumn:@"id"]];
			NSString* oldDesc = [[[rs stringForColumn:@"description"] retain] autorelease];
			[rs close];

			// Update the description text if it changed
			if (![oldDesc isEqualToString: description])
			{
				LS_UPDATE(@"update uti set description = ? where id = ?", description, utiId);
			}
		}
		else
		{
			[rs close];
			// Insert a new UTI record
			LS_UPDATE(@"insert into uti (type_identifier, description, bundle) values (?,?,?)",
				typeId, description, ourBundleId);
			utiId = [NSNumber numberWithInt: [g_database lastInsertRowId]];
		}
		[rs close];

		[previousUtis removeObject: typeId];

		// Process UTTypeConformsTo
		LS_UPDATE(@"delete from uti_conforms where uti = ?", utiId);

		id conformsTo = uti[(NSString*) kUTTypeConformsToKey];
		if ([conformsTo isKindOfClass: [NSString class]])
		{
			LS_UPDATE(@"insert into uti_conforms (uti, conforms_to) values (?,?)", utiId, conformsTo);
		}
		else if ([conformsTo isKindOfClass: [NSArray class]])
		{
			for (NSString* ct in ((NSArray<NSString*>*) conformsTo))
			{
				if (![ct isKindOfClass: [NSString class]])
					continue;
				LS_UPDATE(@"insert into uti_conforms (uti, conforms_to) values (?,?)", utiId, ct);
			}
		}

		// Process UTTypeIconFile / UTTypeIconFiles
		LS_UPDATE(@"delete from uti_icon where uti = ?", utiId);
		NSString* icon = uti[(NSString*) kUTTypeIconFileKey];
		if (icon != nil)
		{
			LS_UPDATE(@"insert into uti_icon (uti, file) values (?,?)", utiId, icon);
		}
		NSArray<NSString*>* icons = uti[@"UTTypeIconFiles"];
		if (icons != nil)
		{
			for (NSString* icon in icons)
			{
				if (![icon isKindOfClass: [NSString class]])
					continue;
				LS_UPDATE(@"insert into uti_icon (uti, file) values (?,?)", utiId, icon);
			}
		}

		// Process UTTypeTagSpecification
		LS_UPDATE(@"delete from uti_tag where uti = ?", utiId);
		NSDictionary<NSString*, id>* tags = uti[(NSString*) kUTTypeTagSpecificationKey];
		if (tags != nil)
		{
			for (NSString* tag in tags)
			{
				id tagValue = tags[tag];
				if ([tagValue isKindOfClass: [NSString class]])
				{
					LS_UPDATE(@"insert into uti_tag (uti, tag, value) values (?,?,?)", utiId, tag, tagValue);
				}
				else if ([tagValue isKindOfClass: [NSArray class]])
				{
					for (NSString* value in (NSArray<NSString*>*) tagValue)
					{
						if (![value isKindOfClass: [NSString class]])
							continue;
						LS_UPDATE(@"insert into uti_tag (uti, tag, value) values (?,?,?)", utiId, tag, value);
					}
				}
			}
		}
	}

	for (NSString* deletedId in previousUtis)
	{
		LS_UPDATE(@"delete from uti where type_identifier = ? and bundle = ?", deletedId, ourBundleId);
	}
	return YES;
}

// https://developer.apple.com/documentation/bundleresources/information_property_list/cfbundledocumenttypes?language=objc
-(BOOL)processFileAssociation:(NSDictionary*)dict
{
	NSNumber* myId = [NSNumber numberWithInt: _bundleId];
	NSNumber* appDocId;

	NSString* iconFile = dict[@"CFBundleTypeIconFile"];
	NSString* displayName = dict[@"CFBundleTypeName"];
	NSString* role = dict[@"CFBundleTypeRole"];
	NSString* rank = dict[@"LSHandlerRank"];
	NSString* documentClass = dict[@"NSDocumentClass"];
	// A document type distributed as a directory that is presented as a single file.
	id typeIsPackage = dict[@"LSTypeIsPackage"];
	NSNumber* isPackage = [NSNumber numberWithBool:
		[typeIsPackage respondsToSelector: @selector(boolValue)] && [typeIsPackage boolValue]];

	// TODO: exportable types?

	if (!role)
		role = @"None";
	if (!rank)
		rank = @"Default";

	LS_UPDATE(@"insert into app_doc (icon,name,role,rank,class,is_package,bundle) values (?,?,?,?,?,?,?)",
		iconFile, displayName, role, rank, documentClass, isPackage, myId);
	appDocId = [NSNumber numberWithInt: [g_database lastInsertRowId]];

	NSArray<NSString*>* contentTypes = dict[@"LSItemContentTypes"];
	if (contentTypes)
	{
		for (NSString* uti in contentTypes)
		{
			if (![uti isKindOfClass: [NSString class]])
				continue;

			LS_UPDATE(@"insert into app_doc_uti (doc, uti) values (?,?)", appDocId, uti);
		}
	}
	else
	{
		// Support for obsolete CFBundleTypeExtensions, CFBundleTypeOSTypes and CFBundleTypeMIMETypes
		NSArray<NSString*>* extensions = dict[@"CFBundleTypeExtensions"];

		if (extensions)
		{
			for (NSString* extension in extensions)
			{
				if (![extension isKindOfClass: [NSString class]])
					continue;

				LS_UPDATE(@"insert into app_doc_extension (doc, extension) values (?,?)", appDocId, extension);
			}
		}

		NSArray<NSString*>* osTypes = dict[@"CFBundleTypeOSTypes"];
		if (osTypes)
		{
			for (NSString* osType in osTypes)
			{
				if (![osType isKindOfClass: [NSString class]])
					continue;

				LS_UPDATE(@"insert into app_doc_ostype (doc, ostype) values (?,?)", appDocId, osType);
			}
		}

		NSArray<NSString*>* mimeTypes = dict[@"CFBundleTypeMIMETypes"];
		if (mimeTypes)
		{
			for (NSString* mime in mimeTypes)
			{
				if (![mime isKindOfClass: [NSString class]])
					continue;
				
				LS_UPDATE(@"insert into app_doc_mime (doc, mime) values (?,?)", appDocId, mime);
			}
		}
	}
	return YES;
}

-(BOOL)processFileAssociations
{
	NSDictionary<NSString*,id>* infoDict = (NSDictionary*) CFBundleGetInfoDictionary(_bundle);
	NSNumber* myId = [NSNumber numberWithInt: _bundleId];

	LS_UPDATE(@"delete from app_doc where bundle = ?", [NSNumber numberWithInt: _bundleId]);

	NSArray<NSDictionary*>* types = (NSArray*) infoDict[@"CFBundleDocumentTypes"];
	if (types)
	{
		for (NSDictionary* type in types)
			if (![self processFileAssociation: type]) return NO;
	}
	if (infoDict[@"CFBundleTypeRole"] != nil)
	{
		if (![self processFileAssociation: infoDict]) return NO;
	}
	return YES;
}

-(BOOL)processURLTypes
{
	NSDictionary* infoDict = (NSDictionary*) CFBundleGetInfoDictionary(_bundle);
	NSArray<NSDictionary*>* urlTypes = (NSArray*) infoDict[@"CFBundleURLTypes"];
	NSNumber* myId = [NSNumber numberWithInt: _bundleId];

	LS_UPDATE(@"delete from bundle_url_type where bundle = ?", myId);
	if (urlTypes != nil)
	{
		for (NSDictionary<NSString*, id>* type in urlTypes)
		{
			NSString* role = type[@"CFBundleTypeRole"];
			NSString* iconFile = type[@"CFBundleURLTypes"];
			NSString* name = type[@"CFBundleURLName"];

			if (role == nil)
				role = @"None";

			NSArray<NSString*>* schemes = type[@"CFBundleURLSchemes"];

			LS_UPDATE(@"insert into bundle_url_type (bundle, role, name, icon) values (?,?,?,?)",
				myId, role, name, iconFile);

			if (schemes)
			{
				NSNumber* typeId = [NSNumber numberWithInt:[g_database lastInsertRowId]];
				
				for (NSString* scheme in schemes)
					LS_UPDATE(@"insert into bundle_url_type_scheme (type, scheme) values (?,?)", typeId, scheme);
			}
		}
	}
	return YES;
}

-(BOOL)setupBundleID:(BOOL*)needsProcessing
{
	NSURL* url = (NSURL*) CFBundleCopyBundleURL(_bundle);
	NSString* path = [[[url path] retain] autorelease];
	NSDictionary* infoDict = (NSDictionary*) CFBundleGetInfoDictionary(_bundle);
	const uint32_t newChecksum = [[infoDict description] crc32];

	[url release];
	FMResultSet* rs = [g_database executeQuery:@"select id, checksum from bundle where path = ?", path];
	if (!rs) return NO;
	NSError* queryError = nil;
	BOOL found = [rs nextWithError:&queryError];
	if (queryError) { [rs close]; return NO; }
	_bundleId = 0;
	*needsProcessing = YES;
	if (found)
	{
		_bundleId = [rs intForColumn:@"id"];

		// Has the info dict changed?
		uint32_t dbChecksum = [rs intForColumn:@"checksum"];
		if (dbChecksum == newChecksum)
		{
			NSLog(@"Bundle at '%@' hasn't changed\n", path);
			[rs close];
			*needsProcessing = NO;
			return YES;
		}
	}

	[rs close];

	UInt32 packageType = 0, packageCreator = 0;
	CFBundleGetPackageInfo(_bundle, &packageType, &packageCreator);

	NSString* packageTypeStr = nil;
	NSString* packageCreatorStr = nil;
	NSString* bundleSignature = infoDict[@"CFBundleSignature"];

	if (packageType != 0)
		packageTypeStr = [LSBundle fourcc:packageType];
	if (packageCreator != 0)
		packageCreatorStr = [LSBundle fourcc:packageCreator];

	if (!_bundleId)
	{
		CFStringRef identifier = CFBundleGetIdentifier(_bundle);

		NSLog(@"Registering new bundle at '%@', identifier '%@'\n", path, identifier);

		LS_UPDATE(@"insert into bundle (path, bundle_id, checksum, package_type, creator, signature) values (?,?,?,?,?,?)",
			path, identifier, [NSNumber numberWithInt:newChecksum], packageTypeStr, packageCreatorStr, bundleSignature);
			
		_bundleId = [g_database lastInsertRowId];
	}
	else
	{
		NSLog(@"Updating bundle at '%@'\n", path);

		// We're in a transaction, so it's OK to set the new checksum now
		// the identifier is part of the info dictionary too, and an update may have changed it
		LS_UPDATE(@"update bundle set bundle_id = ?, checksum = ?, package_type = ?, creator = ?, signature = ? where id = ?",
			(NSString*) CFBundleGetIdentifier(_bundle), [NSNumber numberWithInt:newChecksum], packageTypeStr, packageCreatorStr,
			bundleSignature, [NSNumber numberWithInt: _bundleId]);
	}

	return TRUE;
}

-(BOOL)process
{
	if (!g_database || ![g_database beginTransaction]) return NO;
	BOOL committed = NO;
	@try {
		BOOL needsProcessing = NO;
		if (![self setupBundleID:&needsProcessing]) return NO;
		if (needsProcessing) {
			NSDictionary* infoDict = (NSDictionary*) CFBundleGetInfoDictionary(_bundle);
			// Imported declarations describe types the bundle uses but does not own. They are
			// registered after its exported ones, and a type the bundle also exports keeps its
			// exported declaration.
			NSMutableArray* utis = [NSMutableArray array];
			NSMutableSet<NSString*>* declared = [NSMutableSet set];
			for (NSString* key in @[ (NSString*) kUTExportedTypeDeclarationsKey, (NSString*) kUTImportedTypeDeclarationsKey ])
			{
				id declarations = [infoDict objectForKey:key];
				if (![declarations isKindOfClass: [NSArray class]])
					continue;
				for (id declaration in (NSArray*) declarations)
				{
					if (![declaration isKindOfClass: [NSDictionary class]])
						continue;
					id identifier = declaration[(NSString*) kUTTypeIdentifierKey];
					if ([identifier isKindOfClass: [NSString class]])
					{
						if ([declared containsObject: [identifier lowercaseString]])
							continue;
						[declared addObject: [identifier lowercaseString]];
					}
					[utis addObject: declaration];
				}
			}
			if (![self processUTIs:utis] || ![self processFileAssociations] || ![self processURLTypes])
				return NO;
		}
		committed = [g_database commit];
		return committed;
	} @finally {
		if (!committed) {
			[g_database rollback];
			_bundleId = 0;
		}
	}
}

+(BOOL)registerBundleAtPath:(NSString*)path
{
	if (![path length]) return NO;
	NSURL* url = [NSURL fileURLWithPath:[path stringByStandardizingPath] isDirectory:YES];
	CFBundleRef bundle = CFBundleCreate(NULL, (CFURLRef)url);
	if (!bundle) return NO;
	BOOL success = NO;
	@try {
		if (CFBundleGetIdentifier(bundle)) {
			LSBundle* entry = [[[self alloc] initWithBundle:bundle] autorelease];
			success = [entry process];
		}
	} @finally {
		CFRelease(bundle);
	}
	return success;
}

// An application of the classic system is a single file without a bundle identifier. Its documents are the files of the
// types its file references name.
+(BOOL)registerClassicApplicationAtPath:(NSString*)path
{
	OSType creator = 0;
	CFArrayRef types = NULL;

	if (!g_database || !_LSCopyClassicRegistration([path fileSystemRepresentation], &creator, &types))
		return NO;
	[(id) types autorelease];
	if (![g_database beginTransaction])
		return NO;

	BOOL committed = NO;
	@try {
		NSString* code = [(NSString*) UTCreateStringForOSType(creator) autorelease];
		FMResultSet* rs = [g_database executeQuery:@"select id from bundle where path = ?", path];
		int bundleId = [rs next] ? [rs intForColumn:@"id"] : 0;
		[rs close];

		if (bundleId == 0)
		{
			LS_UPDATE(@"insert into bundle (path, bundle_id, checksum, package_type, creator) values (?,'',0,'APPL',?)", path, code);
			bundleId = [g_database lastInsertRowId];
		}
		else
		{
			LS_UPDATE(@"update bundle set bundle_id = '', checksum = 0, package_type = 'APPL', creator = ? where id = ?",
				code, [NSNumber numberWithInt: bundleId]);
			LS_UPDATE(@"delete from app_doc where bundle = ?", [NSNumber numberWithInt: bundleId]);
		}

		// LSGetApplicationForInfo finds an application through its document claims, so there is one even without types
		LS_UPDATE(@"insert into app_doc (role, rank, bundle) values ('Editor', 'Default', ?)", [NSNumber numberWithInt: bundleId]);
		NSNumber* claim = [NSNumber numberWithInt: [g_database lastInsertRowId]];

		for (NSNumber* type in (NSArray*) types)
			LS_UPDATE(@"insert into app_doc_ostype (doc, ostype) values (?,?)", claim,
				[(NSString*) UTCreateStringForOSType((OSType) [type intValue]) autorelease]);
		committed = [g_database commit];
		return committed;
	} @finally {
		if (!committed)
			[g_database rollback];
	}
}

+(void)initialize
{
	if (self == [LSBundle class])
	{
		// Kept for as long as the daemon runs: the file event callback uses it.
		MONITORED_DIRECTORIES = [@[
			// Declares the system's built-in types (CoreTypes.bundle). It comes first so that the system
			// declarations are registered before, and preferred over, those of any application.
			@"/System/Library/CoreServices",

			// This path doesn't contain apps, but may still contain UTI definitions
			@"/System/Library/Frameworks",

			@"/Applications",
			@"/System/Applications",
		] retain];

		FMDatabase* db = [FMDatabase databaseWithPath: @"/private/var/db/launchservices.db"];
		if (![db open])
		{
			NSLog(@"Cannot open LS database: %@", [db lastErrorMessage]);
			return;
		}
		g_database = [db retain];

		// Readers must not fail while a registration is being written, however long the disk
		// takes to commit it: with a write-ahead log they read the last committed state. Before
		// the schema: a new registry is looked up in while it is being set up.
		FMResultSet* mode = [g_database executeQuery:@"PRAGMA journal_mode=WAL"];
		if (![mode next] || ![[mode stringForColumnIndex:0] isEqualToString:@"wal"])
			NSLog(@"launchservicesd: cannot use a write-ahead log for the registry: %@", [g_database lastErrorMessage]);
		[mode close];

		setupDBSchema();
	}
}

+(NSString*)fourcc:(UInt32)code
{
	char str[5];
	str[0] = (code >> 24) & 0xff;
	str[1] = (code >> 16) & 0xff;
	str[2] = (code >> 8) & 0xff;
	str[3] = code & 0xff;
	str[4] = '\0';
	return [NSString stringWithCString:str encoding:NSASCIIStringEncoding];
}

// Registers the applications an application brings along in the places meant for them. Their type declarations count
// like those of any other application.
+(void)scanForNestedApplications:(NSString*)application
{
	NSFileManager* files = [NSFileManager defaultManager];
	NSString* contents = [application stringByAppendingPathComponent:@"Contents"];
	NSMutableArray<NSString*>* directories = [NSMutableArray arrayWithObject:[contents stringByAppendingPathComponent:@"Library/LoginItems"]];

	// QUIRK: applications in a directory called Applications, in Contents or one level below it, are registered with the
	// application around them, others inside of it (Agents, Resources, frameworks) are not. Not documented. Evidence:
	// black-box observation on macOS 26.7.3 (tier 2): which of the installed applications' own
	// applications its registry lists.
	// Test: tests/src/launchservices_nested_applications.m
	[directories addObject:[contents stringByAppendingPathComponent:@"Applications"]];
	for (NSString* name in [files contentsOfDirectoryAtPath:contents error:NULL])
		[directories addObject:[[contents stringByAppendingPathComponent:name] stringByAppendingPathComponent:@"Applications"]];

	for (NSString* directory in directories)
	{
		for (NSString* name in [files contentsOfDirectoryAtPath:directory error:NULL])
		{
			if ([[name pathExtension] caseInsensitiveCompare:@"app"] != NSOrderedSame)
				continue;
			@autoreleasepool
			{
				[LSBundle registerBundleAtPath:[directory stringByAppendingPathComponent:name]];
			}
		}
	}
}

+(void)scanForBundles:(NSString*)dir
{
	@autoreleasepool
	{
		NSURL* url = [NSURL fileURLWithPath:dir isDirectory:YES];
		NSArray* bundles = (NSArray*) CFBundleCreateBundlesFromDirectory(NULL, (CFURLRef) url, NULL);

		for (id bundle in bundles)
		{
			// CFBundle is not exactly clever and gives us CFBundles of empty directories
			if (CFBundleGetIdentifier((CFBundleRef) bundle) == NULL)
			{
				// CFBundleCreateBundlesFromDirectory transfers ownership of
				// each bundle as well as the array, including skipped entries.
				CFRelease((CFBundleRef) bundle);
				continue;
			}

			@autoreleasepool
			{
				LSBundle* b = [[[LSBundle alloc] initWithBundle: (CFBundleRef) bundle] autorelease];
				[b process];

				NSString* path = [[(NSURL*) CFBundleCopyBundleURL((CFBundleRef) bundle) autorelease] path];
				if ([[path pathExtension] caseInsensitiveCompare:@"app"] == NSOrderedSame)
					[LSBundle scanForNestedApplications:path];
			}

			CFRelease((CFBundleRef) bundle);
		}

		[bundles release];

		// The single-file applications of the classic system in the directory itself
		for (NSString* name in [[NSFileManager defaultManager] contentsOfDirectoryAtPath:dir error:NULL])
		{
			@autoreleasepool
			{
				[LSBundle registerClassicApplicationAtPath:[dir stringByAppendingPathComponent:name]];
			}
		}
	}
}

+(void)scanForBundles
{
	for (NSString* dir in MONITORED_DIRECTORIES)
		[LSBundle scanForBundles: dir];
	NSLog(@"scanForBundles done\n");
}

+(void)watchForBundles
{
	// File-level events: the callback looks for bundles' Info.plist files. Without the flag a stream reports
	// only the directories that changed, with no item flags.
	g_eventStream = FSEventStreamCreate(NULL, fsEventCallback, NULL, (CFArrayRef) MONITORED_DIRECTORIES,
		kFSEventStreamEventIdSinceNow, 1, kFSEventStreamCreateFlagUseCFTypes |
			kFSEventStreamCreateFlagFileEvents | kFSEventStreamCreateFlagWatchRoot);

	if (g_eventStream == NULL)
		return;
	FSEventStreamSetDispatchQueue(g_eventStream, g_serverQueue);
	FSEventStreamStart(g_eventStream);
}

// For the menus of the Linux desktop: an application inside another one is opened from there, not from a menu.
+(NSArray*)desktopApplicationRegistrations
{
	FMResultSet* rs = [g_database executeQuery:
		@"SELECT DISTINCT path, bundle_id FROM bundle WHERE package_type = 'APPL' "
		 "AND bundle_id != '' AND path LIKE '%.app' AND path NOT LIKE '%.app/%' ORDER BY path, bundle_id LIMIT ?",
		@(LSD_DESKTOP_MAX_APPS + 1)];
	if (!rs)
		return nil;

	NSMutableArray* records = [NSMutableArray array];
	NSError* error = nil;
	NSUInteger bytes = 0;
	while ([rs nextWithError:&error]) {
		NSString* path = [rs stringForColumnIndex:0];
		NSString* identifier = [rs stringForColumnIndex:1];
		if (!path || !identifier)
			continue;
		bytes += [path lengthOfBytesUsingEncoding:NSUTF8StringEncoding]
			+ [identifier lengthOfBytesUsingEncoding:NSUTF8StringEncoding];
		if ([records count] == LSD_DESKTOP_MAX_APPS || bytes > LSD_DESKTOP_MAX_BYTES) {
			[rs close];
			return nil;
		}
		[records addObject:@{ @LSD_KEY_PATH: path, @LSD_KEY_BUNDLE_ID: identifier }];
	}
	[rs close];
	return error ? nil : records;
}

+(void)deleteBundleAtPath:(NSString*) path
{
	// Delete DB entries referring to path
	[g_database beginTransaction];
	[g_database executeQuery: @"delete from bundle where path = ?", path];
	[g_database commit];
}

@end

static void createDBSchema(void)
{
	NSError* readError = nil;
	NSString* schema = [NSString stringWithContentsOfFile: @"/System/Library/Frameworks/CoreServices.framework/Versions/A/Resources/launchservicesd-schema.sql"
		encoding: NSUTF8StringEncoding
		error: &readError];
	if (!schema.length) {
		NSLog(@"launchservicesd: cannot read the registry schema: %@", readError);
		exit(1);
	}

	sqlite3* database = g_database.sqliteHandle;
	char* errorMessage = NULL;
	int result = sqlite3_exec(database, [schema UTF8String], NULL, NULL, &errorMessage);
	if (result != SQLITE_OK) {
		NSLog(@"launchservicesd: cannot initialize the registry schema: %s",
			errorMessage ? errorMessage : sqlite3_errmsg(database));
		sqlite3_free(errorMessage);
		sqlite3_exec(database, "ROLLBACK;", NULL, NULL, NULL);
		exit(1);
	}
}

static BOOL hasBundledSchema(void)
{
	// Old installations could publish the version before applying all of schema.sql.
	// This index is the final schema object created by that file.
	FMResultSet* rs = [g_database executeQuery:@"SELECT 1 FROM sqlite_master WHERE type = 'index' "
		"AND name = 'bundle_url_type_scheme_scheme_index'"];
	BOOL initialized = [rs next];
	[rs close];
	return initialized;
}

// Version 2 records LSTypeIsPackage of document types. Clearing the checksums makes the next
// scan register every bundle again, which fills it in (and registers imported type declarations,
// which version 1 skipped).
static void upgradeDBSchemaTo2(void)
{
	char* errorMessage = NULL;

	sqlite3_exec(g_database.sqliteHandle,
		"BEGIN;"
		"ALTER TABLE `app_doc` ADD COLUMN `is_package` INTEGER NOT NULL DEFAULT 0;"
		"UPDATE `bundle` SET `checksum` = 0;"
		"UPDATE `globals` SET `value` = '2' WHERE `key` = 'version';"
		"COMMIT;",
		NULL, NULL, &errorMessage);

	if (errorMessage != NULL)
	{
		NSLog(@"launchservicesd: upgradeDBSchemaTo2 error: %s\n", errorMessage);
		sqlite3_free(errorMessage);
		sqlite3_exec(g_database.sqliteHandle, "ROLLBACK;", NULL, NULL, NULL);
		exit(1);
	}
}

// Version 3 records CFBundleTypeOSTypes of document types (Finder declares folders and volumes with
// them). Clearing the checksums makes the next scan register every bundle again, which fills it in.
static void upgradeDBSchemaTo3(void)
{
	char* errorMessage = NULL;

	sqlite3_exec(g_database.sqliteHandle,
		"BEGIN;"
		"CREATE TABLE `app_doc_ostype` ("
		"	`id` INTEGER PRIMARY KEY AUTOINCREMENT,"
		"	`doc` INTEGER,"
		"	`ostype` TEXT,"
		"	FOREIGN KEY(`doc`) REFERENCES `app_doc`(`id`) ON DELETE CASCADE"
		");"
		"CREATE INDEX `app_doc_ostype_doc_index` ON `app_doc_ostype`(`doc`);"
		"CREATE INDEX `app_doc_ostype_index` ON `app_doc_ostype`(`ostype`);"
		"CREATE INDEX `app_doc_ostype_nocase_index` ON `app_doc_ostype`(`ostype` COLLATE NOCASE);"
		"UPDATE `bundle` SET `checksum` = 0;"
		"UPDATE `globals` SET `value` = '3' WHERE `key` = 'version';"
		"COMMIT;",
		NULL, NULL, &errorMessage);

	if (errorMessage != NULL)
	{
		NSLog(@"launchservicesd: upgradeDBSchemaTo3 error: %s\n", errorMessage);
		sqlite3_free(errorMessage);
		sqlite3_exec(g_database.sqliteHandle, "ROLLBACK;", NULL, NULL, NULL);
		exit(1);
	}
}

// Existing v3 databases lack the COLLATE NOCASE lookup indexes; add them in place without forcing a rescan.
static void ensureSearchIndexes(void)
{
	char* errorMessage = NULL;

	sqlite3_exec(g_database.sqliteHandle,
		"CREATE INDEX IF NOT EXISTS `bundle_id_nocase_index` ON `bundle`(`bundle_id` COLLATE NOCASE);"
		"CREATE INDEX IF NOT EXISTS `app_doc_uti_nocase_index` ON `app_doc_uti`(`uti` COLLATE NOCASE);"
		"CREATE INDEX IF NOT EXISTS `app_doc_ostype_nocase_index` ON `app_doc_ostype`(`ostype` COLLATE NOCASE);"
		"CREATE INDEX IF NOT EXISTS `app_doc_extension_nocase_index` ON `app_doc_extension`(`extension` COLLATE NOCASE);",
		NULL, NULL, &errorMessage);

	if (errorMessage != NULL)
	{
		NSLog(@"launchservicesd: ensureSearchIndexes error: %s\n", errorMessage);
		sqlite3_free(errorMessage);
	}
}

// A sequence identifies a committed revision. Deleting a bundle or changing
// its checksum retires the old sequence, and AUTOINCREMENT prevents reuse.
static void upgradeDBSchemaTo4(void)
{
	unsigned char bytes[16];
	[[NSUUID UUID] getUUIDBytes:bytes];
	NSData* uuid = [NSData dataWithBytes:bytes length:sizeof(bytes)];
	if (![g_database beginTransaction] ||
	    ![g_database executeUpdate:@"CREATE TABLE IF NOT EXISTS bundle_identifier ("
	                               "sequence INTEGER PRIMARY KEY AUTOINCREMENT,"
	                               "bundle INTEGER NOT NULL UNIQUE REFERENCES bundle(id) ON DELETE CASCADE)"] ||
	    ![g_database executeUpdate:@"INSERT OR IGNORE INTO bundle_identifier(bundle) SELECT id FROM bundle ORDER BY id"] ||
	    ![g_database executeUpdate:@"CREATE TRIGGER IF NOT EXISTS bundle_identifier_insert AFTER INSERT ON bundle "
	                               "BEGIN INSERT INTO bundle_identifier(bundle) VALUES (NEW.id); END"] ||
	    ![g_database executeUpdate:@"CREATE TRIGGER IF NOT EXISTS bundle_identifier_update AFTER UPDATE OF checksum ON bundle "
	                               "WHEN OLD.checksum <> NEW.checksum BEGIN "
	                               "DELETE FROM bundle_identifier WHERE bundle = OLD.id; "
	                               "INSERT INTO bundle_identifier(bundle) VALUES (NEW.id); END"] ||
	    ![g_database executeUpdate:@"CREATE TRIGGER IF NOT EXISTS bundle_identifier_delete AFTER DELETE ON bundle "
	                               "BEGIN DELETE FROM bundle_identifier WHERE bundle = OLD.id; END"] ||
	    ![g_database executeUpdate:@"INSERT OR IGNORE INTO globals(key, value) VALUES ('knowledge_uuid', ?)", uuid] ||
	    ![g_database executeUpdate:@"UPDATE globals SET value = '4' WHERE key = 'version'"] ||
	    ![g_database commit]) {
		NSLog(@"launchservicesd: cannot migrate persistent identifiers: %@", [g_database lastErrorMessage]);
		[g_database rollback];
		exit(1);
	}
}

static void setupDBSchema(void)
{
	FMResultSet* rs = [g_database executeQuery:@"select value from `globals` where key = ?", @"version"];
	int version;
	if (![rs next]) {
		[rs close];
		createDBSchema();
		version = 3; // bundled schema, then apply the same persistent identifier migration
	} else {
		version = [rs intForColumn: @"value"];
		[rs close];
		if (version >= 3 && version <= DATABASE_VERSION && !hasBundledSchema())
			createDBSchema();
	}
	if (version < 2)
		upgradeDBSchemaTo2();
	if (version < 3)
		upgradeDBSchemaTo3();
	if (version < DATABASE_VERSION)
		upgradeDBSchemaTo4();
	// Existing databases of any version lack the COLLATE NOCASE lookup indexes.
	ensureSearchIndexes();
}

static void fsEventCallback(ConstFSEventStreamRef streamRef, void *clientCallBackInfo, size_t numEvents,
	void *eventPaths, const FSEventStreamEventFlags *eventFlags, const FSEventStreamEventId *eventIds)
{
	NSArray<NSString*>* changes = (NSArray*) eventPaths;
	int index = 0;
	BOOL rescan = NO;
	for (NSString* change in changes)
	{
		@autoreleasepool
		{
			FSEventStreamEventFlags flags = eventFlags[index];
			if ((flags & (kFSEventStreamEventFlagMustScanSubDirs | kFSEventStreamEventFlagRootChanged)) ||
				((flags & kFSEventStreamEventFlagItemIsDir) &&
				 (flags & (kFSEventStreamEventFlagItemCreated | kFSEventStreamEventFlagItemRenamed |
					kFSEventStreamEventFlagItemRemoved)) &&
				 [MONITORED_DIRECTORIES containsObject:[change stringByDeletingLastPathComponent]]))
				rescan = YES;

			if (eventFlags[index] & kFSEventStreamEventFlagItemIsFile)
			{
				if ([MONITORED_DIRECTORIES containsObject:[change stringByDeletingLastPathComponent]])
					[LSBundle registerClassicApplicationAtPath:change];

				if ([[change lastPathComponent] caseInsensitiveCompare: @"Info.plist"] == NSOrderedSame)
				{
					NSString* bundlePath = [[change stringByDeletingLastPathComponent] stringByDeletingLastPathComponent];
					CFBundleRef bundle = CFBundleCreate(NULL, (CFURLRef) [NSURL fileURLWithPath:bundlePath isDirectory:YES]);

					if (bundle != NULL)
					{
						LSBundle* lsb = [[[LSBundle alloc] initWithBundle: bundle] autorelease];
						[lsb process];

						CFRelease(bundle);
					}
					else
					{
						[LSBundle deleteBundleAtPath:bundlePath];
					}
				}
			}
		}
		index++;
	}
	if (rescan)
		[LSBundle scanForBundles];
}
