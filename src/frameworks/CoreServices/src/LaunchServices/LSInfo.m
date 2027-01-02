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


#include <LaunchServices/LaunchServices.h>
#include <CarbonCore/MacErrors.h>
#include "LSClassic.h"
#include "LSIIgs.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <unistd.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sqlite3.h>
#import <Foundation/Foundation.h>
#import "LSDatabase.h"
#include <pthread.h>

// UTType.m: the type-based package check, and whether CoreFoundation was given it to answer kCFURLIsPackageKey.
__attribute__((visibility("hidden"))) extern Boolean _LSDirectoryIsPackage(CFURLRef url);
__attribute__((visibility("hidden"))) extern BOOL _LSPackageProviderInstalled;

#define LS_DATABASE_PATH @"/private/var/db/launchservices.db"
// How long a lookup waits for a registry that is locked, as while launchservicesd sets up a new one,
// before it fails: a failed query reads as "no such application".
#define LS_BUSY_TIMEOUT 10.0

#if defined(__BLOCKS__)

LSDatabaseRef getDatabaseQueue(void)
{
	static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
	static FMDatabaseQueue* db;

	// Not there before launchservicesd has first run in a new prefix, so a failure is tried again
	pthread_mutex_lock(&lock);
	if (db == nil)
	{
		db = [[FMDatabaseQueue databaseQueueWithPath: LS_DATABASE_PATH flags:SQLITE_OPEN_READONLY] retain];
		[db inDatabase: ^(FMDatabase* database) {
			[database setMaxBusyRetryTimeInterval: LS_BUSY_TIMEOUT];
		}];
	}
	pthread_mutex_unlock(&lock);
	return db;
}

#else

// One connection, used under a lock, as FMDatabaseQueue runs its blocks one at a time
static FMDatabase* g_database;
static pthread_mutex_t g_databaseLock = PTHREAD_MUTEX_INITIALIZER;

static void openDatabase(void)
{
	if (g_database != nil)
		return;
	FMDatabase* db = [[FMDatabase alloc] initWithPath: LS_DATABASE_PATH];
	if ([db openWithFlags: SQLITE_OPEN_READONLY])
	{
		[db setMaxBusyRetryTimeInterval: LS_BUSY_TIMEOUT];
		g_database = db;
	}
	else
		[db release];
}

LSDatabaseRef getDatabaseQueue(void)
{
	static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

	// Not there before launchservicesd has first run in a new prefix, so a failure is tried again
	pthread_mutex_lock(&lock);
	openDatabase();
	pthread_mutex_unlock(&lock);
	return g_database;
}

FMDatabase* _LSDatabaseEnter(LSDatabaseRef handle)
{
	if (handle == nil)
		return nil;
	pthread_mutex_lock(&g_databaseLock);
	return handle;
}

FMDatabase* _LSDatabaseLeave(LSDatabaseRef handle)
{
	pthread_mutex_unlock(&g_databaseLock);
	return nil;
}

#endif

__attribute__((visibility("hidden")))
NSString* escape(NSString* str)
{
	return [str stringByReplacingOccurrencesOfString:@"'"
		withString:@"''"];
}

// An SQL-safe fourcc string
static NSString* fourcc(UInt32 code)
{
	CFStringRef str = UTCreateStringForOSType(code);
	NSString* rv = escape((NSString*) str);
	CFRelease(str);

	return rv;
}

// Registrations of bundles that were removed stay in the database. Like macOS, the lookups below
// skip an application whose bundle is no longer on disk.
static BOOL bundleIsPresent(NSString* path)
{
	return path != nil && access([path fileSystemRepresentation], F_OK) == 0;
}

// The order of the applications that claim a type or a name extension (the query is over bundle and its document types,
// as AD): the applications of the platform first, whatever their rank, then the handler ranks, then the bundle
// registered first. The platform's applications are those under /System and those whose bundle identifier is in
// the namespace of the system's vendors (Apple's, and Darling's for the applications it installs under
// /Applications, such as TextEdit). On macOS 26.7.3 an application of the user claiming public.folder with rank
// Owner is listed after the system applications that claim it with rank Default; on macOS 10.14.4 the default
// handler of public.plain-text and of the txt extension stays TextEdit when another application claims them with
// rank Owner, Default or Alternate. Among the user's applications the rank orders.
// Tested by tests/launchservices-platform-handlers.py and tests/launchservices-text-handler.m.
// Darling's own exception comes before all of this: the rank "DarlingFallback" marks a claim one of Darling's
// applications makes on an extension that macOS declares for no application (DiskImageMounter: dsk, image), so
// that every other application claiming it stays ahead. Tested by tests/disk-image-types.py.
static NSString* const kHandlerOrderSQL = @" order by case when AD.rank='DarlingFallback' then 1 else 0 end asc,"
	@" case when substr(bundle.path, 1, 8) = '/System/'"
	@" or bundle.bundle_id LIKE 'com.apple.%' or bundle.bundle_id LIKE 'org.darlinghq.%' then 0 else 1 end asc,"
	@" case when AD.rank='Owner' then 1 when AD.rank='Default' then 2 when AD.rank='Alternate' then 3"
	@" else 5 end asc, bundle.id asc";

// The applications of the classic system are single files. launchservicesd registers them with an empty bundle
// identifier, their Finder creator, and the file types of their bundle resource as the types of their documents
// (Inside Macintosh: Macintosh Toolbox Essentials, "Finder Interface").

// The Finder type and creator of a document: false for anything but a regular file that is not itself a classic
// application
static BOOL getFinderCodes(NSURL* url, OSType* type, OSType* creator)
{
	FSRef ref;
	FSCatalogInfo info;
	struct stat st;

	if (![url isFileURL] || stat([[url path] fileSystemRepresentation], &st) != 0 || !S_ISREG(st.st_mode)
			|| FSPathMakeRef((const UInt8*) [[url path] fileSystemRepresentation], &ref, NULL) != noErr
			|| FSGetCatalogInfo(&ref, kFSCatInfoFinderInfo, &info, NULL, NULL, NULL) != noErr)
		return NO;
	memcpy(type, info.finderInfo, sizeof(*type));
	memcpy(creator, info.finderInfo + 4, sizeof(*creator));
	return *type != 'APPL';
}

// The registered classic applications that are still on disk: those with the creator, or those that name the type in a
// file reference, the one registered first first
static NSArray* classicApplications(OSType creator, OSType type)
{
	NSMutableArray* paths = [NSMutableArray array];
	LSDatabaseRef dq = getDatabaseQueue();
	OSType code = creator != 0 ? creator : type;

	if (dq == nil || code == 0)
		return paths;

	CFStringRef text = UTCreateStringForOSType(code);
	LS_IN_DATABASE(dq, db) {
		FMResultSet* rs = creator != 0
			? [db executeQuery:@"select path from bundle where package_type='APPL' and bundle_id='' and creator=? order by id", (NSString*) text]
			: [db executeQuery:@"select distinct path from bundle INNER JOIN app_doc AD on AD.bundle=bundle.id"
				@" INNER JOIN app_doc_ostype AO on AO.doc=AD.id where package_type='APPL' and bundle_id=''"
				@" and AO.ostype=? order by bundle.id", (NSString*) text];
		while ([rs next])
		{
			NSString* path = [rs stringForColumn:@"path"];
			if (bundleIsPresent(path))
				[paths addObject:path];
		}
		[rs close];
	} LS_END_DATABASE;
	CFRelease(text);
	return paths;
}

CFStringRef _LSCopyClassicCreatorApplicationPath(OSType creator)
{
	NSAutoreleasePool* pool = [NSAutoreleasePool new];
	NSArray* paths = creator != 0 ? classicApplications(creator, 0) : nil;
	CFStringRef path = [paths count] > 0 ? (CFStringRef) [[paths objectAtIndex:0] copy] : NULL;

	[pool drain];
	return path;
}

static void returnClassicApplication(NSString* path, FSRef* outAppRef, CFURLRef* outAppURL)
{
	if (outAppURL)
		*outAppURL = (CFURLRef) [[NSURL alloc] initFileURLWithPath:path isDirectory:NO];
	if (outAppRef)
		FSPathMakeRef((const UInt8*) [path fileSystemRepresentation], outAppRef, NULL);
}

static OSStatus findRegisteredApplication(
  OSType inCreator,
  CFStringRef inBundleID,
  CFStringRef inName,
  FSRef * outAppRef,
  CFURLRef * outAppURL)
{
	if (outAppURL)
		*outAppURL = NULL;

	if (inCreator == kLSUnknownCreator && !inBundleID && !inName)
		return paramErr;

	__block OSStatus retval;
	LSDatabaseRef dq = getDatabaseQueue();

	if (dq == nil)
		return fnfErr;

	LS_IN_DATABASE(dq, db) {
		NSString* query = @"select path from bundle where package_type='APPL'";

		if (inCreator != kLSUnknownCreator)
			query = [query stringByAppendingFormat:@" and creator = '%@'", fourcc(inCreator)];
		// Bundle identifiers are compared without regard to case
		if (inBundleID != NULL)
			query = [query stringByAppendingFormat:@" and bundle_id = '%@' COLLATE NOCASE", escape((NSString*) inBundleID)];
		// The name is the end of the path as it is: "%" and "_" in it are not LIKE wildcards
		if (inName != NULL)
		{
			NSString* name = [(NSString*) inName stringByReplacingOccurrencesOfString:@"\\" withString:@"\\\\"];
			name = [name stringByReplacingOccurrencesOfString:@"%" withString:@"\\%"];
			name = [name stringByReplacingOccurrencesOfString:@"_" withString:@"\\_"];
			query = [query stringByAppendingFormat:@" and path like '%%%@' escape '\\'", escape(name)];
		}
		
		FMResultSet* rs = [db executeQuery:query];
		retval = kLSApplicationNotFoundErr;
		while ([rs next])
		{
			NSString* path = [rs stringForColumn:@"path"];
			BOOL isDirectory = NO;
			if (![[NSFileManager defaultManager] fileExistsAtPath:path isDirectory:&isDirectory])
				continue;
			if (outAppURL)
				*outAppURL = (CFURLRef) [[NSURL alloc] initFileURLWithPath:path isDirectory:isDirectory];
			if (outAppRef)
				FSPathMakeRef((const UInt8*) [path fileSystemRepresentation], outAppRef, NULL);

			retval = noErr;
			break;
		}
		[rs close];
	} LS_END_DATABASE;

	return retval;
}

OSStatus
LSFindApplicationForInfo(
  OSType inCreator,
  CFStringRef inBundleID,
  CFStringRef inName,
  FSRef * outAppRef,
  CFURLRef * outAppURL)
{
	OSStatus status = findRegisteredApplication(inCreator, inBundleID, inName, outAppRef, outAppURL);

	// As for the handler of an item: it may not be registered yet
	if (status == kLSApplicationNotFoundErr || status == fnfErr)
	{
		_LSWaitForRegistrations();
		status = findRegisteredApplication(inCreator, inBundleID, inName, outAppRef, outAppURL);
	}
	return status;
}

static CFArrayRef copyRegisteredApplications(CFStringRef inBundleIdentifier, CFErrorRef  _Nullable *outError)
{
	if (!inBundleIdentifier)
	{
		if (outError)
			*outError = CFErrorCreate(NULL, kCFErrorDomainOSStatus, paramErr, NULL);
		return NULL;
	}

	__block CFArrayRef retval;
	LSDatabaseRef dq = getDatabaseQueue();

	if (dq == nil)
	{
		if (outError)
			*outError = CFErrorCreate(NULL, kCFErrorDomainOSStatus, fnfErr, NULL);
		return NULL;
	}

	LS_IN_DATABASE(dq, db) {
		FMResultSet* rs = [db executeQuery:@"select path from bundle where package_type='APPL' and bundle_id = ? COLLATE NOCASE", inBundleIdentifier];

		NSMutableArray* mut = [[NSMutableArray alloc] init];
		while ([rs next])
		{
			NSString* path = [rs stringForColumn:@"path"];
			if (bundleIsPresent(path))
				[mut addObject: [NSURL fileURLWithPath: path isDirectory: YES]];
		}

		if ([mut count] > 0)
		{
			retval = (CFArrayRef) [[NSArray alloc] initWithArray: mut];
			[mut release];
		}
		else
		{
			if (outError)
				*outError = CFErrorCreate(NULL, kCFErrorDomainOSStatus, kLSApplicationNotFoundErr, NULL);
			retval = NULL;
		}
		[rs close];
	} LS_END_DATABASE;

	return retval;
}

CFArrayRef LSCopyApplicationURLsForBundleIdentifier(CFStringRef inBundleIdentifier, CFErrorRef  _Nullable *outError)
{
	CFArrayRef applications = copyRegisteredApplications(inBundleIdentifier, outError);

	// As for the handler of an item: it may not be registered yet
	if (applications == NULL && inBundleIdentifier != NULL)
	{
		_LSWaitForRegistrations();
		if (outError && *outError)
		{
			CFRelease(*outError);
			*outError = NULL;
		}
		applications = copyRegisteredApplications(inBundleIdentifier, outError);
	}
	return applications;
}

// All the applications Launch Services knows about, as file URLs of their bundles, in a new array the caller releases;
// an array without elements when it knows none. Private: a bridge to Objective-C calls it with the array's address.
// QUIRK: the function has a private name and no public documentation. Evidence: black-box observation on macOS 26.7.3
// (tier 2): it fills in a retained array of file URLs, most of them for .app bundles.
// Test: tests/src/launchservices_copy_all_application_urls.c
void _LSCopyAllApplicationURLs(CFArrayRef *outURLs)
{
	if (outURLs == NULL)
		return;
	NSMutableArray* urls = [[NSMutableArray alloc] init];
	LSDatabaseRef dq = getDatabaseQueue();

	if (dq != nil)
	{
		LS_IN_DATABASE(dq, db) {
			FMResultSet* rs = [db executeQuery:@"select distinct path from bundle where package_type='APPL'"];
			while ([rs next])
			{
				NSString* path = [rs stringForColumn:@"path"];
				if (path != nil && bundleIsPresent(path))
					[urls addObject: [NSURL fileURLWithPath: path isDirectory: YES]];
			}
			[rs close];
		} LS_END_DATABASE;
	}

	*outURLs = (CFArrayRef) urls;
}

static NSString* appendRole(NSString* str, NSString* role)
{
	if (str == nil)
		return [NSString stringWithFormat:@"'%@'", role];
	else
		return [str stringByAppendingFormat:@",'%@'", role];
}

static NSString* roleSQLArray(LSRolesMask inRoleMask)
{
	NSString* str = nil;
	if (inRoleMask & kLSRolesNone)
		str = appendRole(str, @"None");
	if (inRoleMask & kLSRolesViewer)
		str = appendRole(str, @"Viewer");
	if (inRoleMask & kLSRolesEditor)
		str = appendRole(str, @"Editor");
	if (inRoleMask & kLSRolesShell)
		str = appendRole(str, @"Shell");
	return str;
}

static NSString* extensionFilterSQL(NSString* extension)
{
	NSString* escaped = escape(extension);
	return [NSString stringWithFormat:@" and AD.id IN (SELECT AE.doc FROM app_doc_extension AE WHERE AE.extension = '%@'"
		@" UNION ALL SELECT AU.doc FROM uti_tag UT CROSS JOIN uti ON uti.id = UT.uti"
		@" CROSS JOIN app_doc_uti AU ON AU.uti COLLATE NOCASE = uti.type_identifier"
		@" WHERE UT.tag = 'public.filename-extension' AND UT.value='%@')",
		escaped, escaped];
}

OSStatus
LSGetApplicationForInfo(
  OSType inType,
  OSType inCreator,
  CFStringRef inExtension,
  LSRolesMask inRoleMask,
  FSRef * outAppRef,
  CFURLRef * outAppURL)
{
	__block OSStatus retval;

	if (outAppURL)
		*outAppURL = NULL;

	if (inType == kLSUnknownType && inCreator == kLSUnknownCreator && inExtension == NULL)
	{
		return paramErr;
	}

	LSDatabaseRef dq = getDatabaseQueue();
	if (dq == nil)
		return fnfErr;

	LS_IN_DATABASE(dq, db) {
		NSString* query = @"select path, AD.rank from bundle INNER JOIN app_doc AD on AD.bundle=bundle.id where bundle.package_type='APPL'";

		if (inExtension != NULL)
		{
			query = [query stringByAppendingString:extensionFilterSQL((NSString*) inExtension)];
		}
		
		if (inType != kLSUnknownType)
			query = [query stringByAppendingFormat:@" and signature='%@'", fourcc(inType)];
		if (inCreator != kLSUnknownCreator)
			query = [query stringByAppendingFormat:@" and creator='%@'", fourcc(inCreator)];
		if (inRoleMask != kLSRolesAll)
		{
			query = [query stringByAppendingFormat:@" and AD.role IN (%@)", roleSQLArray(inRoleMask)];
		}

		query = [query stringByAppendingString:kHandlerOrderSQL];

		FMResultSet* rs = [db executeQuery:query];
		retval = kLSApplicationNotFoundErr;
		// Registrations of bundles that were removed stay in the database; the first
		// handler that is still on disk wins.
		while ([rs next])
		{
			NSString* path = [rs stringForColumn:@"path"];
			if (access([path fileSystemRepresentation], F_OK) != 0)
				continue;
			if (outAppURL)
				*outAppURL = (CFURLRef) [[NSURL alloc] initFileURLWithPath:path isDirectory:YES];
			if (outAppRef)
				FSPathMakeRef((const UInt8*) [path fileSystemRepresentation], outAppRef, NULL);

			retval = noErr;
			break;
		}
		[rs close];
	} LS_END_DATABASE;

	return retval;
}

static CFURLRef copyChosenApplicationForContentType(CFStringRef inContentType, LSRolesMask inRole);

CFURLRef LSCopyDefaultApplicationURLForContentType(CFStringRef inContentType, LSRolesMask inRoleMask, CFErrorRef  _Nullable *outError)
{
	__block CFURLRef retval;
	LSDatabaseRef dq = getDatabaseQueue();

	if (dq == nil)
	{
		if (outError)
			*outError = CFErrorCreate(NULL, kCFErrorDomainOSStatus, fnfErr, NULL);
		return NULL;
	}

	// The application the user chose for the type comes before the ones the applications declare
	CFURLRef chosen = inContentType != NULL ? copyChosenApplicationForContentType(inContentType, inRoleMask) : NULL;
	if (chosen != NULL)
		return chosen;

	LS_IN_DATABASE(dq, db) {
		NSString* query = @"select path, AD.rank from bundle INNER JOIN app_doc AD on AD.bundle=bundle.id LEFT JOIN app_doc_uti AU on AU.doc=AD.id WHERE bundle.package_type='APPL' AND uti=?";

		if (inRoleMask != kLSRolesAll)
		{
			query = [query stringByAppendingFormat:@" and AD.role in (%@)", roleSQLArray(inRoleMask)];
		}

		query = [query stringByAppendingString:kHandlerOrderSQL];

		FMResultSet* rs = [db executeQuery:query, inContentType];

		NSString* path = nil;
		while ([rs next])
		{
			NSString* candidate = [rs stringForColumn:@"path"];
			if (bundleIsPresent(candidate))
			{
				path = candidate;
				break;
			}
		}

		if (path != nil)
		{
			retval = (CFURLRef) [[NSURL alloc] initFileURLWithPath: path isDirectory: YES];
		}
		else
		{
			if (outError)
				*outError = CFErrorCreate(NULL, kCFErrorDomainOSStatus, kLSApplicationNotFoundErr, NULL);
			retval = NULL;
		}
		[rs close];
	} LS_END_DATABASE;

	return retval;
}

CFURLRef LSCopyDefaultApplicationURLForURL(CFURLRef inURL, LSRolesMask inRoleMask, CFErrorRef  _Nullable *outError)
{
	CFURLRef retval = NULL;
	OSStatus status = LSGetApplicationForURL(inURL, inRoleMask, NULL, &retval);

	if (status != noErr)
	{
		if (outError)
			*outError = CFErrorCreate(NULL, kCFErrorDomainOSStatus, status, NULL);
		return NULL;
	}
	else
	{
		if (outError)
			*outError = NULL;
		return retval;
	}
}

// The applications whose document types claim a type (the three ? are its identifier): by LSItemContentTypes, or,
// for document types declared the older way, by one of the type's OSType tags in CFBundleTypeOSTypes (how Finder
// declares folders and volumes) or one of its filename-extension tags in CFBundleTypeExtensions. %@ is the role
// filter (it is a format string: a LIKE wildcard is written %%). The order is kHandlerOrderSQL: platform applications
// first whatever their rank, then the ranks, then the
// bundle registered first. On macOS 26.7.3 an application of the user claiming public.folder, or public.mpeg-4, with
// rank Owner is listed after the applications of the system that claim it with rank Default, and Finder stays the
// default for folders; among the user's applications the rank orders. Registration order cannot tell the system
// applications first: a database kept from an earlier version registers a newly shipped one after the user's.
// Tested by tests/launchservices-folder-handler.py.
static NSString* const kDirectoryTypeHandlerQuery = @"select path, bundle.bundle_id, AD.rank from bundle INNER JOIN app_doc AD on AD.bundle=bundle.id"
	@" where bundle.package_type='APPL' and AD.id IN ("
	@"SELECT AU.doc FROM app_doc_uti AU WHERE AU.uti = ? COLLATE NOCASE"
	@" UNION ALL SELECT AO.doc FROM uti CROSS JOIN uti_tag UT ON UT.uti = uti.id AND UT.tag = 'com.apple.ostype'"
	@" CROSS JOIN app_doc_ostype AO ON AO.ostype COLLATE NOCASE = UT.value WHERE uti.type_identifier = ?"
	@" UNION ALL SELECT AE.doc FROM uti CROSS JOIN uti_tag UT ON UT.uti = uti.id AND UT.tag = 'public.filename-extension'"
	@" CROSS JOIN app_doc_extension AE ON AE.extension COLLATE NOCASE = UT.value WHERE uti.type_identifier = ?)%@"
	@" order by case when substr(bundle.path, 1, 8) = '/System/'"
	@" or bundle.bundle_id LIKE 'com.apple.%%' or bundle.bundle_id LIKE 'org.darlinghq.%%' then 0 else 1 end asc,"
	@" case when AD.rank='Owner' then 1 when AD.rank='Default' then 2 when AD.rank='Alternate' then 3"
	@" else 5 end asc, bundle.id asc";

// The application for a directory of the given type: one that claims that type itself. Claims of the types it
// conforms to do not count: on macOS 26.7.3 an application claiming public.item or public.directory is no
// candidate for a folder, and one claiming public.folder none for a volume (tests/volumes.md).
static NSString* copyApplicationForDirectoryType(NSString* type, LSRolesMask inRoleMask)
{
	LSDatabaseRef dq = getDatabaseQueue();
	if (dq == nil)
		return nil;

	NSString* roles = inRoleMask != kLSRolesAll
		? [NSString stringWithFormat: @" and AD.role IN (%@)", roleSQLArray(inRoleMask)] : @"";
	NSString* query = [NSString stringWithFormat: kDirectoryTypeHandlerQuery, roles];
	__block NSString* found = nil;

	LS_IN_DATABASE(dq, db) {
		FMResultSet* rs = [db executeQuery: query, type, type, type];
		// Registrations of bundles that were removed stay in the database; skip them.
		while (found == nil && [rs next])
		{
			NSString* path = [rs stringForColumn: @"path"];
			if (bundleIsPresent(path))
				found = [path copy];
		}
		[rs close];
	} LS_END_DATABASE;
	return found;
}

OSStatus LSGetApplicationForURL(CFURLRef inURL, LSRolesMask inRoleMask, FSRef *outAppRef, CFURLRef *outAppURL)
{
	// A URL with a scheme other than file is opened by the application registered for the scheme.
	CFStringRef scheme = inURL != NULL ? CFURLCopyScheme(inURL) : NULL;

	if (scheme != NULL)
	{
		Boolean isFile = CFStringCompare(scheme, CFSTR("file"), kCFCompareCaseInsensitive) == kCFCompareEqualTo;
		CFStringRef bundleID = isFile ? NULL : LSCopyDefaultHandlerForURLScheme(scheme);
		CFArrayRef apps = bundleID != NULL ? LSCopyApplicationURLsForBundleIdentifier(bundleID, NULL) : NULL;
		OSStatus status = kLSApplicationNotFoundErr;

		CFRelease(scheme);
		if (!isFile)
		{
			CFURLRef app = NULL;

			/* Registrations of bundles that were removed stay in the database; skip them. */
			for (CFIndex i = 0; apps != NULL && i < CFArrayGetCount(apps) && app == NULL; i++)
			{
				CFURLRef candidate = CFArrayGetValueAtIndex(apps, i);
				char path[PATH_MAX];

				if (CFURLGetFileSystemRepresentation(candidate, true, (UInt8 *) path, sizeof(path)) && access(path, F_OK) == 0)
					app = candidate;
			}
			if (app != NULL)
			{
				if (outAppRef)
					CFURLGetFSRef(app, (struct FSRef*) outAppRef);
				if (outAppURL)
					*outAppURL = (CFURLRef) CFRetain(app);
				status = noErr;
			}
			if (apps != NULL)
				CFRelease(apps);
			if (bundleID != NULL)
				CFRelease(bundleID);
			return status;
		}
	}

	// An application bundle is opened by itself, registered or not and whether or not it has an Info.plist: a
	// directory whose type conforms to public.application is its own application (macOS 10.14.4 and 26.7.3, tested
	// by tests/launchservices-application-bundle-handler.m).
	// Any other directory opens with the application that claims its type (Finder, for folders and volumes). A
	// folder or volume nobody claims has no application; a package type nobody claims by type is still looked up
	// by its extension.
	NSURL* url = (NSURL*) inURL;
	NSNumber* isDirectory = nil;
	NSString* type = nil;
	// A single-file application of the classic system is its own application too (macOS 10.14.4: a file of Finder type
	// 'APPL' without an extension; tested by tests/launchservices-application-bundle-handler.m), and so is one of the Apple IIgs.
	if ([url isFileURL] && _LSIsSingleFileApplicationURL(inURL))
	{
		if (outAppURL)
			*outAppURL = (CFURLRef) CFRetain(inURL);
		if (outAppRef)
			CFURLGetFSRef(inURL, (struct FSRef*) outAppRef);
		return noErr;
	}
	BOOL typedDirectory = [url isFileURL] && [url getResourceValue: &isDirectory forKey: NSURLIsDirectoryKey error: NULL]
		&& [isDirectory boolValue] && [url getResourceValue: &type forKey: NSURLTypeIdentifierKey error: NULL]
		&& type != nil;
	if (typedDirectory && UTTypeConformsTo((CFStringRef) type, kUTTypeApplication))
	{
		if (outAppURL)
			*outAppURL = (CFURLRef) CFRetain(inURL);
		if (outAppRef)
			CFURLGetFSRef(inURL, (struct FSRef*) outAppRef);
		return noErr;
	}
	if (typedDirectory)
	{
		NSString* path = copyApplicationForDirectoryType(type, inRoleMask);
		if (path != nil)
		{
			if (outAppURL)
				*outAppURL = (CFURLRef) [[NSURL alloc] initFileURLWithPath: path isDirectory: YES];
			if (outAppRef)
				FSPathMakeRef((const UInt8*) [path fileSystemRepresentation], outAppRef, NULL);
			[path release];
			return noErr;
		}
		if (UTTypeConformsTo((CFStringRef) type, kUTTypeFolder))
			return kLSApplicationNotFoundErr;
	}

	// The application the user chose for the file's type (LSSetDefaultRoleHandlerForContentType, which Finder's Get
	// Info sets) comes before the ones the applications declare
	NSString* fileType = nil;
	if ([url isFileURL] && !typedDirectory && [url getResourceValue: &fileType forKey: NSURLTypeIdentifierKey error: NULL] && fileType != nil)
	{
		CFURLRef chosen = copyChosenApplicationForContentType((CFStringRef) fileType, inRoleMask);
		if (chosen != NULL)
		{
			if (outAppRef)
				CFURLGetFSRef(chosen, (struct FSRef*) outAppRef);
			if (outAppURL)
				*outAppURL = chosen;
			else
				CFRelease(chosen);
			return noErr;
		}
	}

	// Launch Services Programming Guide, "Preferred Applications": among the applications that claim the extension or the
	// type, the one of the document's creator comes first (up to macOS 10.5) and native ones come before classic ones.
	// So a registered classic application of the creator is chosen first, and one that only names the type where nothing
	// claims the extension. GUESS: the creator's application also where its file references do not name the type, as the
	// Finder of the classic system binds by creator alone (GUESS.tsv C174).
	OSType finderType = 0, creator = 0;
	BOOL coded = !typedDirectory && getFinderCodes(url, &finderType, &creator);
	NSArray* classic = coded && creator != 0 ? classicApplications(creator, 0) : nil;

	if ([classic count] > 0)
	{
		returnClassicApplication([classic objectAtIndex:0], outAppRef, outAppURL);
		return noErr;
	}

	NSString* extension = [url pathExtension];
	OSStatus status = LSGetApplicationForInfo(kLSUnknownType, kLSUnknownCreator, (CFStringRef) extension, inRoleMask, outAppRef, outAppURL);
	if (status != noErr && coded)
	{
		classic = classicApplications(0, finderType);
		if ([classic count] > 0)
		{
			returnClassicApplication([classic objectAtIndex:0], outAppRef, outAppURL);
			status = noErr;
		}
	}
	return status;
}

CFArrayRef LSCopyAllRoleHandlersForContentType(CFStringRef inContentType, LSRolesMask inRole)
{
	puts("LSCopyAllRoleHandlersForContentType STUB");
	// NULL is a safe assumption to fall back on in the stub, since it means none were found.
	return NULL;
}

// The user's choice of default handlers is kept in the LaunchServices
// preferences as an "LSHandlers" array. Each entry names either a URL
// scheme or a content type and maps role keys to a bundle identifier.
// Handlers declared by the installed applications come from the database.
static const CFStringRef kLSHandlersPrefsDomain = CFSTR("com.apple.LaunchServices");
static const CFStringRef kLSHandlersKey = CFSTR("LSHandlers");
static const CFStringRef kLSHandlerURLSchemeKey = CFSTR("LSHandlerURLScheme");
static const CFStringRef kLSHandlerContentTypeKey = CFSTR("LSHandlerContentType");
static const CFStringRef kLSHandlerRoleAllKey = CFSTR("LSHandlerRoleAll");

static const struct
{
	LSRolesMask role;
	CFStringRef key;
} kLSHandlerRoleKeys[] = {
	{ kLSRolesNone, CFSTR("LSHandlerRoleNone") },
	{ kLSRolesViewer, CFSTR("LSHandlerRoleViewer") },
	{ kLSRolesEditor, CFSTR("LSHandlerRoleEditor") },
	{ kLSRolesShell, CFSTR("LSHandlerRoleShell") },
};

static Boolean handlerMatches(CFDictionaryRef entry, CFStringRef matchKey, CFStringRef value)
{
	CFStringRef entryValue;

	if (CFGetTypeID(entry) != CFDictionaryGetTypeID())
		return FALSE;

	entryValue = CFDictionaryGetValue(entry, matchKey);
	return entryValue != NULL && CFGetTypeID(entryValue) == CFStringGetTypeID()
		&& CFStringCompare(entryValue, value, kCFCompareCaseInsensitive) == kCFCompareEqualTo;
}

static CFArrayRef copyHandlers(void)
{
	CFPropertyListRef handlers = CFPreferencesCopyValue(kLSHandlersKey, kLSHandlersPrefsDomain,
		kCFPreferencesCurrentUser, kCFPreferencesAnyHost);

	if (handlers != NULL && CFGetTypeID(handlers) != CFArrayGetTypeID())
	{
		CFRelease(handlers);
		handlers = NULL;
	}
	return (CFArrayRef) handlers;
}

// Returns the bundle ID the user chose for the first role key in roleKeys
// that has one.
static CFStringRef copyUserHandler(CFStringRef matchKey, CFStringRef value, const CFStringRef* roleKeys, CFIndex roleKeyCount)
{
	CFArrayRef handlers = copyHandlers();
	CFStringRef result = NULL;

	if (handlers == NULL)
		return NULL;

	for (CFIndex i = 0; i < CFArrayGetCount(handlers) && result == NULL; i++)
	{
		CFDictionaryRef entry = CFArrayGetValueAtIndex(handlers, i);

		if (!handlerMatches(entry, matchKey, value))
			continue;

		for (CFIndex j = 0; j < roleKeyCount; j++)
		{
			CFStringRef bundleID = CFDictionaryGetValue(entry, roleKeys[j]);
			if (bundleID != NULL && CFGetTypeID(bundleID) == CFStringGetTypeID())
			{
				result = CFStringCreateCopy(NULL, bundleID);
				break;
			}
		}
	}

	CFRelease(handlers);
	return result;
}

// Stores a value (a handler bundle ID, or the handler options) under each of roleKeys in the handler
// entry that matches matchKey/value.
static OSStatus setUserHandler(CFStringRef matchKey, CFStringRef value, const CFStringRef* roleKeys, CFIndex roleKeyCount, CFTypeRef bundleID)
{
	CFArrayRef handlers = copyHandlers();
	CFMutableArrayRef newHandlers;
	CFMutableDictionaryRef entry = NULL;
	CFIndex i, count;
	Boolean synced;

	newHandlers = handlers != NULL
		? CFArrayCreateMutableCopy(NULL, 0, handlers)
		: CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	if (handlers != NULL)
		CFRelease(handlers);

	count = CFArrayGetCount(newHandlers);
	for (i = 0; i < count; i++)
	{
		CFDictionaryRef existing = CFArrayGetValueAtIndex(newHandlers, i);
		if (handlerMatches(existing, matchKey, value))
		{
			entry = CFDictionaryCreateMutableCopy(NULL, 0, existing);
			break;
		}
	}

	if (entry == NULL)
	{
		entry = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		CFDictionarySetValue(entry, matchKey, value);
	}

	for (CFIndex j = 0; j < roleKeyCount; j++)
		CFDictionarySetValue(entry, roleKeys[j], bundleID);

	if (i < count)
		CFArraySetValueAtIndex(newHandlers, i, entry);
	else
		CFArrayAppendValue(newHandlers, entry);
	CFRelease(entry);

	CFPreferencesSetValue(kLSHandlersKey, newHandlers, kLSHandlersPrefsDomain,
		kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
	CFRelease(newHandlers);

	synced = CFPreferencesSynchronize(kLSHandlersPrefsDomain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
	return synced ? noErr : kLSUnknownErr;
}

// Role keys to look at for inRole, most specific first.
static CFIndex roleKeysForMask(LSRolesMask inRole, CFStringRef* keys)
{
	CFIndex count = 0;

	if (inRole != kLSRolesAll)
	{
		for (size_t i = 0; i < sizeof(kLSHandlerRoleKeys) / sizeof(kLSHandlerRoleKeys[0]); i++)
		{
			if (inRole & kLSHandlerRoleKeys[i].role)
				keys[count++] = kLSHandlerRoleKeys[i].key;
		}
	}
	return count;
}

static CFStringRef copyDeclaredHandler(NSString* query, CFStringRef value)
{
	__block CFStringRef retval = NULL;
	LSDatabaseRef dq = getDatabaseQueue();

	if (dq == nil)
		return NULL;

	LS_IN_DATABASE(dq, db) {
		FMResultSet* rs = [db executeQuery:query, value];
		while ([rs next])
		{
			if (bundleIsPresent([rs stringForColumn:@"path"]))
			{
				retval = (CFStringRef) [[rs stringForColumn:@"bundle_id"] copy];
				break;
			}
		}
		[rs close];
	} LS_END_DATABASE;

	return retval;
}

CFStringRef LSCopyDefaultHandlerForURLScheme(CFStringRef inURLScheme)
{
	CFStringRef roleKeys[] = { kLSHandlerRoleAllKey };
	CFStringRef handler;

	if (inURLScheme == NULL)
		return NULL;

	handler = copyUserHandler(kLSHandlerURLSchemeKey, inURLScheme, roleKeys, 1);
	if (handler != NULL)
		return handler;

	return copyDeclaredHandler(@"select bundle.bundle_id, bundle.path from bundle"
		@" INNER JOIN bundle_url_type T on T.bundle=bundle.id"
		@" INNER JOIN bundle_url_type_scheme S on S.type=T.id"
		@" where bundle.package_type='APPL' and S.scheme=?", inURLScheme);
}

// Bundle identifiers of the applications that declare the scheme in CFBundleURLTypes.
static NSArray<NSString*>* copyDeclaredHandlersForScheme(CFStringRef inURLScheme)
{
	NSMutableArray<NSString*>* result = [NSMutableArray array];
	LSDatabaseRef dq = getDatabaseQueue();

	if (dq == nil)
		return result;

	LS_IN_DATABASE(dq, db) {
		FMResultSet* rs = [db executeQuery:@"select distinct bundle.bundle_id, bundle.path from bundle"
			@" INNER JOIN bundle_url_type T on T.bundle=bundle.id"
			@" INNER JOIN bundle_url_type_scheme S on S.type=T.id"
			@" where bundle.package_type='APPL' and S.scheme=?", (NSString*) inURLScheme];
		while ([rs next])
		{
			NSString* bundleID = [rs stringForColumn:@"bundle_id"];
			if (bundleIsPresent([rs stringForColumn:@"path"]) && ![result containsObject:bundleID])
				[result addObject:bundleID];
		}
		[rs close];
	} LS_END_DATABASE;
	return result;
}

// The handlers of a scheme, the user's choice (if any) first, as bundle identifiers.
static NSArray<NSString*>* copyHandlersForScheme(CFStringRef inURLScheme)
{
	NSMutableArray<NSString*>* result = [NSMutableArray array];
	CFStringRef roleKeys[] = { kLSHandlerRoleAllKey };
	CFStringRef preferred = copyUserHandler(kLSHandlerURLSchemeKey, inURLScheme, roleKeys, 1);

	if (preferred != NULL)
	{
		[result addObject:(NSString*) preferred];
		CFRelease(preferred);
	}
	for (NSString* bundleID in copyDeclaredHandlersForScheme(inURLScheme))
	{
		BOOL known = NO;
		for (NSString* existing in result)
			known |= [existing caseInsensitiveCompare:bundleID] == NSOrderedSame;
		if (!known)
			[result addObject:bundleID];
	}
	return result;
}

CFArrayRef LSCopyAllHandlersForURLScheme(CFStringRef inURLScheme)
{
	if (inURLScheme == NULL)
		return NULL;

	NSArray<NSString*>* handlers = copyHandlersForScheme(inURLScheme);

	return [handlers count] > 0 ? (CFArrayRef) [handlers retain] : NULL;
}

OSStatus LSSetDefaultHandlerForURLScheme(CFStringRef inURLScheme, CFStringRef inHandlerBundleID)
{
	CFStringRef roleKeys[] = { kLSHandlerRoleAllKey };

	if (inURLScheme == NULL || inHandlerBundleID == NULL)
		return paramErr;

	return setUserHandler(kLSHandlerURLSchemeKey, inURLScheme, roleKeys, 1, inHandlerBundleID);
}

static CFStringRef copyDeclaredRoleHandler(CFStringRef inContentType, LSRolesMask inRole)
{
	LSDatabaseRef dq = getDatabaseQueue();
	NSString* roles = inRole != kLSRolesAll
		? [NSString stringWithFormat: @" and AD.role IN (%@)", roleSQLArray(inRole)] : @"";
	NSString* query = [NSString stringWithFormat: kDirectoryTypeHandlerQuery, roles];
	__block CFStringRef found = NULL;

	if (dq == nil)
		return NULL;
	LS_IN_DATABASE(dq, db) {
		FMResultSet* rs = [db executeQuery: query, (NSString*) inContentType, (NSString*) inContentType, (NSString*) inContentType];
		while (found == NULL && [rs next])
		{
			if (bundleIsPresent([rs stringForColumn: @"path"]))
				found = (CFStringRef) [[rs stringForColumn: @"bundle_id"] copy];
		}
		[rs close];
	} LS_END_DATABASE;
	return found;
}

// The application of the handler the user chose for the type (not the one an application declares), if it is still
// there: nil if none was chosen
static CFURLRef copyChosenApplicationForContentType(CFStringRef inContentType, LSRolesMask inRole)
{
	CFStringRef roleKeys[5];
	CFIndex count = roleKeysForMask(inRole, roleKeys);
	roleKeys[count++] = kLSHandlerRoleAllKey;

	CFStringRef handler = copyUserHandler(kLSHandlerContentTypeKey, inContentType, roleKeys, count);
	if (handler == NULL)
		return NULL;

	CFArrayRef applications = LSCopyApplicationURLsForBundleIdentifier(handler, NULL);
	CFURLRef found = NULL;
	for (CFIndex i = 0; applications != NULL && i < CFArrayGetCount(applications) && found == NULL; i++)
	{
		CFURLRef candidate = CFArrayGetValueAtIndex(applications, i);
		char path[PATH_MAX];

		// Registrations of bundles that were removed stay in the database; skip them
		if (CFURLGetFileSystemRepresentation(candidate, true, (UInt8 *) path, sizeof(path)) && access(path, F_OK) == 0)
			found = (CFURLRef) CFRetain(candidate);
	}
	if (applications != NULL)
		CFRelease(applications);
	CFRelease(handler);
	return found;
}

CFStringRef LSCopyDefaultRoleHandlerForContentType(CFStringRef inContentType, LSRolesMask inRole)
{
	CFStringRef roleKeys[5];
	CFIndex count;
	CFStringRef handler;

	if (inContentType == NULL)
		return NULL;

	count = roleKeysForMask(inRole, roleKeys);
	roleKeys[count++] = kLSHandlerRoleAllKey;

	handler = copyUserHandler(kLSHandlerContentTypeKey, inContentType, roleKeys, count);
	if (handler != NULL)
		return handler;

	// The declared handler is the first application whose document types claim the type, by its identifier or by
	// one of its tags (how Finder declares folders): the candidates and order of a directory of that type.
	return copyDeclaredRoleHandler(inContentType, inRole);
}

OSStatus LSSetDefaultRoleHandlerForContentType(CFStringRef inContentType, LSRolesMask inRole, CFStringRef inHandlerBundleID)
{
	CFStringRef roleKeys[4];
	CFIndex count;

	if (inContentType == NULL || inHandlerBundleID == NULL)
		return paramErr;

	if (inRole == kLSRolesAll)
	{
		roleKeys[0] = kLSHandlerRoleAllKey;
		count = 1;
	}
	else
		count = roleKeysForMask(inRole, roleKeys);

	if (count == 0)
		return paramErr;

	return setUserHandler(kLSHandlerContentTypeKey, inContentType, roleKeys, count, inHandlerBundleID);
}

OSStatus LSCopyApplicationForMIMEType(CFStringRef inMIMEType, LSRolesMask inRoleMask, CFURLRef *outAppURL)
{
	if (!outAppURL)
		return paramErr;
	*outAppURL = NULL;

	if (!inMIMEType)
		return paramErr;

	CFStringRef uti = UTTypeCreatePreferredIdentifierForTag(kUTTagClassMIMEType, inMIMEType, NULL);
	if (!uti)
		return kLSApplicationNotFoundErr;

	CFURLRef appURL = LSCopyDefaultApplicationURLForContentType(uti, inRoleMask, NULL);
	CFRelease(uti);

	if (appURL)
	{
		*outAppURL = appURL;
		return noErr;
	}
	return kLSApplicationNotFoundErr;
}

// Attribute names of the item queries. The values are what macOS reports for these symbols.
const CFStringRef kLSItemExtension = CFSTR("LSItemExtension");
const CFStringRef kLSItemDisplayName = CFSTR("LSItemDisplayName");
const CFStringRef kLSItemIsInvisible = CFSTR("LSItemIsInvisible");
const CFStringRef kLSItemExtensionIsHidden = CFSTR("LSItemExtensionIsHidden");
const CFStringRef kLSItemQuarantineProperties = CFSTR("LSItemQuarantineProperties");

static OSStatus copyExistingURLFromFSRef(const FSRef *inItem, CFURLRef *outURL, struct stat *outStat, char *outPath, size_t outPathSize)
{
	if (FSRefMakePath(inItem, (UInt8 *) outPath, (UInt32) outPathSize) != noErr)
		return fnfErr;

	if (lstat(outPath, outStat) != 0)
		return fnfErr;

	CFURLRef url = CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault, (const UInt8 *) outPath,
	                                                       (CFIndex) strlen(outPath), S_ISDIR(outStat->st_mode));
	if (!url)
		return fnfErr;

	*outURL = url;
	return noErr;
}

static const char *extractPathExtension(const char *path)
{
	const char *slash = strrchr(path, '/');
	const char *base = slash ? slash + 1 : path;
	const char *dot = strrchr(base, '.');
	if (!dot || dot == base || dot[1] == '\0')
		return NULL;
	return dot + 1;
}

// The extension is the one of the item's own name (also for a directory, and for a symbolic link the one of the link).
// An item without one has no such attribute: kLSAttributeNotFoundErr, as on macOS 10.14.4 and 26.7.3.
static OSStatus copyItemExtensionAttribute(const FSRef *inItem, CFTypeRef *outValue)
{
	CFURLRef url = NULL;
	struct stat st;
	char path[4096];
	OSStatus status = copyExistingURLFromFSRef(inItem, &url, &st, path, sizeof(path));
	if (status != noErr)
		return status;
	CFRelease(url);

	const char *ext = extractPathExtension(path);
	if (!ext)
		return kLSAttributeNotFoundErr;

	CFStringRef cfExt = CFStringCreateWithCString(kCFAllocatorDefault, ext, kCFStringEncodingUTF8);
	if (!cfExt)
		return kLSAttributeNotFoundErr;

	*outValue = cfExt;
	return noErr;
}

static OSStatus copyItemDisplayNameAttribute(const FSRef *inItem, CFTypeRef *outValue)
{
	CFURLRef url = NULL;
	struct stat st;
	char path[4096];
	OSStatus status = copyExistingURLFromFSRef(inItem, &url, &st, path, sizeof(path));
	if (status != noErr)
		return status;

	status = LSCopyDisplayNameForURL(url, (CFStringRef *) outValue);
	CFRelease(url);
	return status;
}

// Answers a boolean attribute from the URL resource property it is documented to map to.
static OSStatus copyItemBooleanAttribute(const FSRef *inItem, CFStringRef resourceKey, CFTypeRef *outValue)
{
	CFURLRef url = CFURLCreateFromFSRef(kCFAllocatorDefault, (struct FSRef *) inItem);
	if (!url)
		return fnfErr;

	CFTypeRef value = NULL;
	CFErrorRef error = NULL;
	if (!CFURLCopyResourcePropertyForKey(url, resourceKey, &value, &error) || !value || CFGetTypeID(value) != CFBooleanGetTypeID())
	{
		if (value)
			CFRelease(value);
		if (error)
			CFRelease(error);
		CFRelease(url);
		return kLSDataUnavailableErr;
	}
	CFRelease(url);
	*outValue = value;
	return noErr;
}

static OSStatus copyItemContentTypeAttribute(const FSRef *inItem, CFTypeRef *outValue)
{
	UInt8 path[4096] = { 0 };
	struct stat st;
	if (FSRefMakePath(inItem, path, sizeof(path)) != noErr || lstat((const char *) path, &st) != 0)
		return fnfErr;

	if (S_ISLNK(st.st_mode))
	{
		*outValue = CFRetain(kUTTypeSymLink);
		return noErr;
	}

	CFURLRef url = CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault, path, strlen((const char *) path), S_ISDIR(st.st_mode));
	CFStringRef extension = url ? CFURLCopyPathExtension(url) : NULL;
	Boolean hasExtension = extension != NULL && CFStringGetLength(extension) > 0;
	CFStringRef result = NULL;

	if (S_ISDIR(st.st_mode))
	{
		char resolved[4096];
		struct statfs sfs;
		if (realpath((const char *) path, resolved) != NULL && statfs(resolved, &sfs) == 0 && strcmp(resolved, sfs.f_mntonname) == 0)
		{
			result = CFRetain(kUTTypeVolume);
		}
		else if (hasExtension)
		{
			CFMutableStringRef lower = CFStringCreateMutableCopy(NULL, 0, extension);
			if (lower != NULL)
			{
				CFStringLowercase(lower, NULL);
				CFStringRef candidate = UTTypeCreatePreferredIdentifierForTag(kUTTagClassFilenameExtension, lower, kUTTypeDirectory);
				CFRelease(lower);
				if (candidate != NULL && !CFStringHasPrefix(candidate, CFSTR("dyn.")))
					result = candidate;
				else if (candidate != NULL)
					CFRelease(candidate);
			}
		}
		if (result == NULL)
			result = CFRetain(kUTTypeFolder);
	}
	else if (hasExtension)
	{
		CFMutableStringRef lower = CFStringCreateMutableCopy(NULL, 0, extension);
		if (lower != NULL)
		{
			CFStringLowercase(lower, NULL);
			result = UTTypeCreatePreferredIdentifierForTag(kUTTagClassFilenameExtension, lower, kUTTypeData);
			CFRelease(lower);
		}
		if (result == NULL)
			result = CFRetain(kUTTypeData);
	}
	else
	{
		result = CFRetain((S_ISREG(st.st_mode) && (st.st_mode & (S_IXUSR | S_IXGRP | S_IXOTH))) ? kUTTypeUnixExecutable : kUTTypeData);
	}

	if (extension)
		CFRelease(extension);
	if (url)
		CFRelease(url);
	*outValue = result;
	return noErr;
}

OSStatus LSCopyItemAttribute(const FSRef *inItem, LSRolesMask inRoles, CFStringRef inAttributeName, CFTypeRef *outValue)
{
	if (outValue)
		*outValue = NULL;
	if (!inItem || !inAttributeName || !outValue)
		return paramErr;

	if (CFEqual(inAttributeName, kLSItemExtension))
		return copyItemExtensionAttribute(inItem, outValue);
	if (CFEqual(inAttributeName, kLSItemDisplayName))
		return copyItemDisplayNameAttribute(inItem, outValue);
	if (CFEqual(inAttributeName, kLSItemContentType))
		return copyItemContentTypeAttribute(inItem, outValue);
	if (CFEqual(inAttributeName, kLSItemIsInvisible))
		return copyItemBooleanAttribute(inItem, kCFURLIsHiddenKey, outValue);
	if (CFEqual(inAttributeName, kLSItemExtensionIsHidden))
		return copyItemBooleanAttribute(inItem, kCFURLHasHiddenExtensionKey, outValue);
	if (CFEqual(inAttributeName, kLSItemQuarantineProperties))
	{
		// Quarantine properties are not stored, so no item carries them. macOS reports
		// kLSDataUnavailableErr for an item without them (black-box observation).
		return kLSDataUnavailableErr;
	}
	// An attribute name that is not one of the item attributes is a parameter error (black-box observation).
	return paramErr;
}

// Like macOS, the call fails without a result when a requested attribute cannot be answered, except for an attribute the
// item does not have (kLSAttributeNotFoundErr): that one is left out of the dictionary.
OSStatus LSCopyItemAttributes(const FSRef *inItem, LSRolesMask inRoles, CFArrayRef inAttributeNames, CFDictionaryRef *outValues)
{
	if (outValues)
		*outValues = NULL;
	if (!inItem || !inAttributeNames || !outValues)
		return paramErr;

	CFIndex count = CFArrayGetCount(inAttributeNames);
	CFMutableDictionaryRef dict = CFDictionaryCreateMutable(kCFAllocatorDefault, count, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	for (CFIndex i = 0; i < count; i++)
	{
		CFStringRef name = (CFStringRef) CFArrayGetValueAtIndex(inAttributeNames, i);
		CFTypeRef value = NULL;
		OSStatus status = LSCopyItemAttribute(inItem, inRoles, name, &value);
		if (status == kLSAttributeNotFoundErr)
			continue;
		if (status != noErr)
		{
			CFRelease(dict);
			return status;
		}
		CFDictionarySetValue(dict, name, value);
		CFRelease(value);
	}
	*outValues = dict;
	return noErr;
}

OSStatus LSCopyDisplayNameForURL(CFURLRef inURL, CFStringRef *outDisplayName)
{
	if (outDisplayName != NULL)
		*outDisplayName = NULL;

	if (!inURL || !outDisplayName)
		return paramErr;

	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

	// A URL that is not a file URL has no display name here: kLSUnknownErr on macOS 10.14.4 and 26.7.3.
	if (![(NSURL *)inURL isFileURL])
	{
		[pool drain];
		return kLSUnknownErr;
	}

	UInt8 fsPath[4096];
	BOOL hasFSPath = CFURLGetFileSystemRepresentation(inURL, true, fsPath, sizeof(fsPath));
	size_t fsLen = hasFSPath ? strlen((const char *) fsPath) : 0;
	while (fsLen > 1 && fsPath[fsLen - 1] == '/')
		fsPath[--fsLen] = '\0';

	NSString* path = [(NSURL*)inURL path];
	if (!path && !hasFSPath)
	{
		[pool drain];
		return paramErr;
	}

	if ((hasFSPath && strcmp((const char *) fsPath, "/") == 0) || [path isEqualToString: @"/"])
	{
		CFTypeRef volName = NULL;
		if (CFURLCopyResourcePropertyForKey(inURL, kCFURLVolumeLocalizedNameKey, &volName, NULL)
		    && volName && CFGetTypeID(volName) == CFStringGetTypeID() && CFStringGetLength((CFStringRef) volName) > 0)
		{
			*outDisplayName = (CFStringRef) volName;
			[pool drain];
			return noErr;
		}
		if (volName)
			CFRelease(volName);
		*outDisplayName = (CFStringRef) CFRetain(CFSTR("/"));
		[pool drain];
		return noErr;
	}

	NSString* lastComp = [path lastPathComponent];
	if (!lastComp || [lastComp length] == 0)
		lastComp = hasFSPath ? [[NSString stringWithUTF8String: (const char *) fsPath] lastPathComponent] : nil;
	if (!lastComp || [lastComp length] == 0)
	{
		[pool drain];
		return paramErr;
	}

	BOOL hideExt = NO;
	CFTypeRef hiddenProp = NULL;
	if (CFURLCopyResourcePropertyForKey(inURL, kCFURLHasHiddenExtensionKey, &hiddenProp, NULL)
	    && hiddenProp && CFGetTypeID(hiddenProp) == CFBooleanGetTypeID() && CFBooleanGetValue(hiddenProp))
		hideExt = YES;
	if (hiddenProp)
		CFRelease(hiddenProp);

	const char *ext = hasFSPath ? extractPathExtension((const char *) fsPath) : NULL;
	// The .app extension is left out of the name of an application and also of a regular file that has it (macOS 10.14.4
	// and 26.7.3).
	if (!hideExt && hasFSPath && ext && strcasecmp(ext, "app") == 0)
		hideExt = YES;

	if (hideExt)
	{
		NSRange dot = [lastComp rangeOfString: @"." options: NSBackwardsSearch];
		if (dot.location != NSNotFound && dot.location > 0 && dot.location + 1 < [lastComp length])
			lastComp = [lastComp substringToIndex: dot.location];
	}

	*outDisplayName = (CFStringRef)[lastComp copy];
	[pool drain];
	return noErr;
}

// The applications that declare documents of the file's name extension (directly or through a type
// with that extension), the preferred ones first, skipping registrations of bundles that were removed.
static CFArrayRef copyApplicationsForFileExtension(NSString* extension, LSRolesMask inRoleMask)
{
	__block NSMutableArray* urls = nil;
	LSDatabaseRef dq = getDatabaseQueue();

	if (dq == nil || [extension length] == 0)
		return NULL;

	LS_IN_DATABASE(dq, db) {
		NSString* query = [@"select path, AD.rank from bundle INNER JOIN app_doc AD on AD.bundle=bundle.id where bundle.package_type='APPL'"
			stringByAppendingString:extensionFilterSQL(extension)];

		if (inRoleMask != kLSRolesAll)
			query = [query stringByAppendingFormat:@" and AD.role IN (%@)", roleSQLArray(inRoleMask)];
		query = [query stringByAppendingString:kHandlerOrderSQL];

		FMResultSet* rs = [db executeQuery:query];
		while ([rs next])
		{
			NSString* path = [rs stringForColumn:@"path"];
			if (access([path fileSystemRepresentation], F_OK) != 0)
				continue;
			NSURL* app = [[[NSURL alloc] initFileURLWithPath:path isDirectory:YES] autorelease];
			if (urls == nil)
				urls = [NSMutableArray array];
			if (![urls containsObject:app])
				[urls addObject:app];
		}
		[rs close];
	} LS_END_DATABASE;

	return urls != nil ? (CFArrayRef) [urls retain] : NULL;
}

CFArrayRef LSCopyApplicationURLsForURL(CFURLRef inURL, LSRolesMask inRoleMask)
{
	CFStringRef scheme;
	NSMutableArray* urls;

	if (inURL == NULL)
		return NULL;

	scheme = CFURLCopyScheme(inURL);
	if (scheme == NULL)
		return NULL;
	// The applications for a document are the ones that declare its name extension.
	if (CFStringCompare(scheme, CFSTR("file"), kCFCompareCaseInsensitive) == kCFCompareEqualTo)
	{
		CFRelease(scheme);

		// The classic application of the document's creator, those of its name extension, the classic ones of its type
		OSType type = 0, creator = 0;
		BOOL coded = getFinderCodes((NSURL*) inURL, &type, &creator);
		NSMutableArray* files = [NSMutableArray array];
		NSArray* named = (NSArray*) copyApplicationsForFileExtension([[(NSURL*) inURL pathExtension] lowercaseString], inRoleMask);

		if (coded && creator != 0)
			for (NSString* path in classicApplications(creator, 0))
				[files addObject:[NSURL fileURLWithPath:path isDirectory:NO]];
		for (NSURL* app in named)
			if (![files containsObject:app])
				[files addObject:app];
		if (coded)
			for (NSString* path in classicApplications(0, type))
			{
				NSURL* app = [NSURL fileURLWithPath:path isDirectory:NO];
				if (![files containsObject:app])
					[files addObject:app];
			}
		[named release];
		return [files count] > 0 ? (CFArrayRef) [files retain] : NULL;
	}

	urls = [NSMutableArray array];
	for (NSString* bundleID in copyHandlersForScheme(scheme))
	{
		CFArrayRef apps = LSCopyApplicationURLsForBundleIdentifier((CFStringRef) bundleID, NULL);

		if (apps == NULL)
			continue;
		for (id app in (NSArray*) apps)
			if (![urls containsObject:app])
				[urls addObject:app];
		CFRelease(apps);
	}
	CFRelease(scheme);

	return [urls count] > 0 ? (CFArrayRef) [urls retain] : NULL;
}

OSStatus LSCanURLAcceptURL(CFURLRef inItemURL, CFURLRef inTargetURL, LSRolesMask inRoleMask, LSAcceptanceFlags inFlags, Boolean *outAcceptsItem)
{
	if (!inItemURL || !inTargetURL || !outAcceptsItem)
		return paramErr;
	*outAcceptsItem = false;

	// The target has to be an application.
	LSItemInfoRecord targetInfo;
	OSStatus status = LSCopyItemInfoForURL(inTargetURL, kLSRequestBasicFlagsOnly, &targetInfo);
	if (status != noErr)
		return status;
	if (!(targetInfo.flags & kLSItemInfoIsApplication))
		return kLSNotAnApplicationErr;

	// The application accepts the item if it is among those that open it
	NSArray* applications = (NSArray*) LSCopyApplicationURLsForURL(inItemURL, inRoleMask);
	NSString* target = [[(NSURL*) inTargetURL URLByStandardizingPath] path];

	for (NSURL* application in applications)
		if ([[[application URLByStandardizingPath] path] isEqualToString:target])
			*outAcceptsItem = true;
	[applications release];

	// The wild card type '****' is honoured for drag and drop only (Launch Services Programming Guide)
	for (NSString* path in classicApplications(0, '****'))
		if ([[[NSURL fileURLWithPath:path isDirectory:NO] URLByStandardizingPath].path isEqualToString:target])
			*outAcceptsItem = true;
	return noErr;
}

OSStatus LSCopyItemInfoForURL(CFURLRef inURL, LSRequestedInfo inWhichInfo, LSItemInfoRecord *outItemInfo)
{
	UInt8 path[PATH_MAX];
	struct stat st;

	if (!inURL || !outItemInfo)
		return paramErr;
	memset(outItemInfo, 0, sizeof(*outItemInfo));

	if (!CFURLGetFileSystemRepresentation(inURL, true, path, sizeof(path)) || lstat((const char *) path, &st) != 0)
		return fnfErr;

	CFStringRef extension = CFURLCopyPathExtension(inURL);

	if (inWhichInfo & (kLSRequestBasicFlagsOnly | kLSRequestAppTypeFlags | kLSRequestAllFlags))
	{
		if (S_ISLNK(st.st_mode))
		{
			outItemInfo->flags |= kLSItemInfoIsSymlink;
			stat((const char *) path, &st);
		}
		if (S_ISDIR(st.st_mode))
		{
			outItemInfo->flags |= kLSItemInfoIsContainer;
			// Same answer as kCFURLIsPackageKey: by type, and a symbolic link is not a package.
			CFTypeRef package = NULL;
			if ((outItemInfo->flags & kLSItemInfoIsSymlink) == 0 && CFURLCopyResourcePropertyForKey(inURL, kCFURLIsPackageKey, &package, NULL) && package && CFGetTypeID(package) == CFBooleanGetTypeID() && CFBooleanGetValue(package))
				outItemInfo->flags |= kLSItemInfoIsPackage;
			else if (!_LSPackageProviderInstalled && (outItemInfo->flags & kLSItemInfoIsSymlink) == 0 && _LSDirectoryIsPackage(inURL))
				outItemInfo->flags |= kLSItemInfoIsPackage;
			if (package)
				CFRelease(package);
			if (extension && CFEqual(extension, CFSTR("app")))
				outItemInfo->flags |= kLSItemInfoIsApplication | kLSItemInfoIsNativeApp;
		}
		else
		{
			outItemInfo->flags |= kLSItemInfoIsPlainFile;
			// A single-file application of the classic system (Finder type 'APPL').
			if (_LSIsClassicApplicationURL(inURL))
				outItemInfo->flags |= kLSItemInfoIsApplication | kLSItemInfoIsClassicApp;
			else if (_LSIsIIgsApplicationURL(inURL))
				outItemInfo->flags |= kLSItemInfoIsApplication;
		}
		const char *slash = strrchr((const char *) path, '/');
		if ((slash ? slash[1] : path[0]) == '.')
			outItemInfo->flags |= kLSItemInfoIsInvisible;
	}

	if (inWhichInfo & (kLSRequestBasicFlagsOnly | kLSRequestAppTypeFlags | kLSRequestAllFlags | kLSRequestExtensionFlagsOnly))
	{
		// Follows the Finder's extension-hidden flag of the item, as NSURLHasHiddenExtensionKey does.
		CFTypeRef hidden = NULL;
		CFErrorRef error = NULL;
		if (CFURLCopyResourcePropertyForKey(inURL, kCFURLHasHiddenExtensionKey, &hidden, &error) && hidden && CFGetTypeID(hidden) == CFBooleanGetTypeID() && CFBooleanGetValue(hidden))
			outItemInfo->flags |= kLSItemInfoExtensionIsHidden;
		if (hidden)
			CFRelease(hidden);
		if (error)
			CFRelease(error);
	}

	if ((inWhichInfo & kLSRequestExtension) && extension)
		outItemInfo->extension = CFRetain(extension);
	if (extension)
		CFRelease(extension);
	return noErr;
}

OSStatus LSSetExtensionHiddenForURL(CFURLRef inURL, Boolean hide)
{
	if (!inURL)
		return paramErr;

	CFErrorRef error = NULL;
	if (CFURLSetResourcePropertyForKey(inURL, kCFURLHasHiddenExtensionKey, hide ? kCFBooleanTrue : kCFBooleanFalse, &error))
		return noErr;

	// A missing item is a file-not-found error; any other failure is reported as unknown.
	OSStatus status = kLSUnknownErr;
	if (error && CFErrorGetCode(error) == ENOENT)
		status = fnfErr;
	if (error)
		CFRelease(error);
	return status;
}

OSStatus LSSetExtensionHiddenForRef(const FSRef *inRef, Boolean hide)
{
	if (!inRef)
		return paramErr;

	CFURLRef url = CFURLCreateFromFSRef(kCFAllocatorDefault, (struct FSRef *) inRef);
	if (!url)
		return fnfErr;
	OSStatus status = LSSetExtensionHiddenForURL(url, hide);
	CFRelease(url);
	return status;
}

OSStatus _LSSetWeakBindingURLForType(int sessionID, int unknown, CFStringRef contentType, LSRolesMask roles, CFURLRef appURL)
{
	return kLSUnknownErr;
}

// FSRef variants. The URL functions hold the behaviour; these only translate the reference.
static CFURLRef copyURLForRef(const FSRef *inRef)
{
	return CFURLCreateFromFSRef(kCFAllocatorDefault, (struct FSRef *) inRef);
}

OSStatus LSCopyDisplayNameForRef(const FSRef *inRef, CFStringRef *outDisplayName)
{
	if (!inRef || !outDisplayName)
		return paramErr;

	CFURLRef url = copyURLForRef(inRef);
	if (!url)
		return fnfErr;
	OSStatus status = LSCopyDisplayNameForURL(url, outDisplayName);
	CFRelease(url);
	return status;
}

OSStatus LSCopyItemInfoForRef(const FSRef *inItemRef, LSRequestedInfo inWhichInfo, LSItemInfoRecord *outItemInfo)
{
	if (!inItemRef || !outItemInfo)
		return paramErr;

	CFURLRef url = copyURLForRef(inItemRef);
	if (!url)
		return fnfErr;
	OSStatus status = LSCopyItemInfoForURL(url, inWhichInfo, outItemInfo);
	CFRelease(url);
	return status;
}

OSStatus LSGetApplicationForItem(const FSRef *inItemRef, LSRolesMask inRoleMask, FSRef *outAppRef, CFURLRef *outAppURL)
{
	if (outAppURL)
		*outAppURL = NULL;
	if (!inItemRef)
		return paramErr;

	CFURLRef url = copyURLForRef(inItemRef);
	if (!url)
		return fnfErr;
	OSStatus status = LSGetApplicationForURL(url, inRoleMask, outAppRef, outAppURL);
	CFRelease(url);
	return status;
}

OSStatus LSCanRefAcceptItem(const FSRef *inItemFSRef, const FSRef *inTargetRef, LSRolesMask inRoleMask, LSAcceptanceFlags inFlags, Boolean *outAcceptsItem)
{
	if (!inItemFSRef || !inTargetRef || !outAcceptsItem)
		return paramErr;

	CFURLRef item = copyURLForRef(inItemFSRef);
	CFURLRef target = copyURLForRef(inTargetRef);
	OSStatus status = fnfErr;
	if (item && target)
		status = LSCanURLAcceptURL(item, target, inRoleMask, inFlags, outAcceptsItem);
	if (item)
		CFRelease(item);
	if (target)
		CFRelease(target);
	return status;
}

OSStatus LSRegisterFSRef(const FSRef *inRef, Boolean inUpdate)
{
	if (!inRef)
		return paramErr;

	CFURLRef url = copyURLForRef(inRef);
	if (!url)
		return fnfErr;
	OSStatus status = LSRegisterURL(url, inUpdate);
	CFRelease(url);
	return status;
}

// No item attribute can be set; the attributes LSCopyItemAttribute answers are derived from the item.
OSStatus LSSetItemAttribute(const FSRef *inItem, LSRolesMask inRoles, CFStringRef inAttributeName, CFTypeRef inValue)
{
	if (!inItem || !inAttributeName)
		return paramErr;
	return kLSAttributeNotSettableErr;
}

// Handler options are kept in the user's handler entry for the content type, next to the chosen handlers.
static CFStringRef const kLSHandlerOptionsEntryKey = CFSTR("LSHandlerOptions");

LSHandlerOptions LSGetHandlerOptionsForContentType(CFStringRef inContentType)
{
	LSHandlerOptions options = kLSHandlerOptionsDefault;
	CFArrayRef handlers = inContentType != NULL ? copyHandlers() : NULL;

	for (CFIndex i = 0; handlers != NULL && i < CFArrayGetCount(handlers); i++)
	{
		CFDictionaryRef entry = CFArrayGetValueAtIndex(handlers, i);
		if (!handlerMatches(entry, kLSHandlerContentTypeKey, inContentType))
			continue;

		CFTypeRef value = CFDictionaryGetValue(entry, kLSHandlerOptionsEntryKey);
		SInt32 number;
		if (value != NULL && CFGetTypeID(value) == CFNumberGetTypeID() && CFNumberGetValue(value, kCFNumberSInt32Type, &number))
			options = (LSHandlerOptions) number;
		break;
	}
	if (handlers != NULL)
		CFRelease(handlers);
	return options;
}

OSStatus LSSetHandlerOptionsForContentType(CFStringRef inContentType, LSHandlerOptions inOptions)
{
	if (inContentType == NULL)
		return paramErr;

	SInt32 number = (SInt32) inOptions;
	CFNumberRef value = CFNumberCreate(NULL, kCFNumberSInt32Type, &number);
	CFStringRef keys[] = { kLSHandlerOptionsEntryKey };
	OSStatus status = setUserHandler(kLSHandlerContentTypeKey, inContentType, keys, 1, value);
	CFRelease(value);
	return status;
}

// Kind strings

static CFStringRef copyKindStringForUTI(CFStringRef uti)
{
	CFStringRef description = uti != NULL ? UTTypeCopyDescription(uti) : NULL;

	if (description != NULL && CFStringGetLength(description) == 0)
	{
		CFRelease(description);
		description = NULL;
	}
	return description;
}

// The kind string for the content type tagged with the given class and value; "Document" when the
// type is not declared with a description.
static CFStringRef copyKindStringForTag(CFStringRef tagClass, CFStringRef tag)
{
	CFStringRef uti = UTTypeCreatePreferredIdentifierForTag(tagClass, tag, NULL);
	CFStringRef kind = copyKindStringForUTI(uti);

	if (uti != NULL)
		CFRelease(uti);
	return kind != NULL ? kind : (CFStringRef) CFRetain(CFSTR("Document"));
}

static CFStringRef copyKindStringForExtension(CFStringRef extension)
{
	CFMutableStringRef lower = CFStringCreateMutableCopy(NULL, 0, extension);

	CFStringLowercase(lower, NULL);
	CFStringRef kind = copyKindStringForTag(kUTTagClassFilenameExtension, lower);
	CFRelease(lower);
	return kind;
}

// A file without an extension has the kind of its Finder type, if it has one (macOS 10.14 and 26, black box: 'APPL'
// gives "Application", 'TEXT' "SimpleText Document"); an extension goes before the type.
static CFStringRef copyKindStringForFinderType(const char *path)
{
	FSRef ref;
	FSCatalogInfo info;
	OSType type = 0;

	if (FSPathMakeRef((const UInt8 *) path, &ref, NULL) == noErr &&
			FSGetCatalogInfo(&ref, kFSCatInfoFinderInfo, &info, NULL, NULL, NULL) == noErr)
		memcpy(&type, info.finderInfo, sizeof(type));
	if (type == 0)
		return CFRetain(CFSTR("Document"));

	CFStringRef code = UTCreateStringForOSType(type);
	// The type of a file, not one of a package that has the same code (com.apple.application-bundle has 'APPL' too)
	CFStringRef uti = UTTypeCreatePreferredIdentifierForTag(kUTTagClassOSType, code, kUTTypeData);
	CFStringRef kind = copyKindStringForUTI(uti);
	if (uti != NULL)
		CFRelease(uti);
	CFRelease(code);
	return kind != NULL ? kind : (CFStringRef) CFRetain(CFSTR("Document"));
}

OSStatus LSCopyKindStringForURL(CFURLRef inURL, CFStringRef *outKindString)
{
	if (!inURL || !outKindString)
		return paramErr;
	*outKindString = NULL;

	// Only items on disk have a kind; any other URL is an unknown-error case.
	CFStringRef scheme = CFURLCopyScheme(inURL);
	Boolean isFile = scheme && CFStringCompare(scheme, CFSTR("file"), kCFCompareCaseInsensitive) == kCFCompareEqualTo;
	if (scheme)
		CFRelease(scheme);
	UInt8 path[PATH_MAX];
	struct stat st;
	if (!isFile || !CFURLGetFileSystemRepresentation(inURL, true, path, sizeof(path)))
		return kLSUnknownErr;
	if (stat((const char *) path, &st) != 0)
		return fnfErr;

	CFStringRef extension = CFURLCopyPathExtension(inURL);
	CFStringRef kind;

	if (S_ISDIR(st.st_mode))
	{
		if (extension && CFStringCompare(extension, CFSTR("app"), kCFCompareCaseInsensitive) == kCFCompareEqualTo)
			kind = CFRetain(CFSTR("Application"));
		else if (extension && CFStringGetLength(extension) > 0)
		{
			// Packages and other directories with an extension use the description of their type.
			CFMutableStringRef lower = CFStringCreateMutableCopy(NULL, 0, extension);
			CFStringLowercase(lower, NULL);
			CFStringRef uti = UTTypeCreatePreferredIdentifierForTag(kUTTagClassFilenameExtension, lower, kUTTypeDirectory);
			kind = copyKindStringForUTI(uti);
			if (uti)
				CFRelease(uti);
			CFRelease(lower);
			if (!kind)
				kind = CFRetain(CFSTR("Folder"));
		}
		else
			kind = CFRetain(CFSTR("Folder"));
	}
	else if (extension && CFStringGetLength(extension) > 0)
		kind = copyKindStringForExtension(extension);
	else
		kind = copyKindStringForFinderType((const char *) path);

	if (extension)
		CFRelease(extension);
	*outKindString = kind;
	return noErr;
}

OSStatus LSCopyKindStringForRef(const FSRef *inFSRef, CFStringRef *outKindString)
{
	if (!inFSRef || !outKindString)
		return paramErr;

	CFURLRef url = copyURLForRef(inFSRef);
	if (!url)
		return fnfErr;
	OSStatus status = LSCopyKindStringForURL(url, outKindString);
	CFRelease(url);
	return status;
}

OSStatus LSCopyKindStringForTypeInfo(OSType inType, OSType inCreator, CFStringRef inExtension, CFStringRef *outKindString)
{
	if (!outKindString || (inType == kLSUnknownType && inExtension == NULL))
		return paramErr;

	// The file extension is the more specific tag; the creator does not take part in the lookup.
	if (inExtension != NULL && CFStringGetLength(inExtension) > 0)
		*outKindString = copyKindStringForExtension(inExtension);
	else
	{
		CFStringRef code = UTCreateStringForOSType(inType);
		*outKindString = copyKindStringForTag(kUTTagClassOSType, code);
		CFRelease(code);
	}
	return noErr;
}

OSStatus LSCopyKindStringForMIMEType(CFStringRef inMIMEType, CFStringRef *outKindString)
{
	if (inMIMEType == NULL || outKindString == NULL)
		return paramErr;

	*outKindString = copyKindStringForTag(kUTTagClassMIMEType, inMIMEType);
	return noErr;
}
