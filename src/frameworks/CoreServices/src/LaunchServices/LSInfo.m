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
#include <CoreFoundation/CFPreferences.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sqlite3.h>
#import <Foundation/Foundation.h>
#import <fmdb/FMDatabaseQueue.h>

__attribute__((visibility("hidden")))
FMDatabaseQueue* getDatabaseQueue(void)
{
	static dispatch_once_t pred;
	static FMDatabaseQueue* db;
	dispatch_once(&pred, ^{
		db = [[FMDatabaseQueue databaseQueueWithPath: @"/private/var/db/launchservices.db" flags:SQLITE_OPEN_READONLY] retain];
	});
	return db;
}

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
static NSString* const kHandlerOrderSQL = @" order by case when substr(bundle.path, 1, 8) = '/System/'"
	@" or bundle.bundle_id LIKE 'com.apple.%' or bundle.bundle_id LIKE 'org.darlinghq.%' then 0 else 1 end asc,"
	@" case when AD.rank='Owner' then 1 when AD.rank='Default' then 2 when AD.rank='Alternate' then 3"
	@" else 5 end asc, bundle.id asc";

OSStatus
LSFindApplicationForInfo(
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
	FMDatabaseQueue* dq = getDatabaseQueue();

	if (dq == nil)
		return fnfErr;

	[dq inDatabase:^(FMDatabase* db) {
		NSString* query = @"select path from bundle where package_type='APPL'";

		if (inCreator != kLSUnknownCreator)
			query = [query stringByAppendingFormat:@" and creator = '%@'", fourcc(inCreator)];
		if (inBundleID != NULL)
			query = [query stringByAppendingFormat:@" and bundle_id = '%@'", escape((NSString*) inBundleID)];
		if (inName != NULL)
			query = [query stringByAppendingFormat:@" and path like '%%%@'", escape((NSString*) inName)];
		
		FMResultSet* rs = [db executeQuery:query];
		retval = kLSApplicationNotFoundErr;
		while ([rs next])
		{
			NSString* path = [rs stringForColumn:@"path"];
			if (!bundleIsPresent(path))
				continue;
			if (outAppURL)
				*outAppURL = (CFURLRef) [[NSURL alloc] initFileURLWithPath:path isDirectory:YES];
			if (outAppRef)
				FSPathMakeRef((const UInt8*) [path fileSystemRepresentation], outAppRef, NULL);

			retval = noErr;
			break;
		}
		[rs close];
	}];

	return retval;
}

CFArrayRef LSCopyApplicationURLsForBundleIdentifier(CFStringRef inBundleIdentifier, CFErrorRef  _Nullable *outError)
{
	if (!inBundleIdentifier)
	{
		if (outError)
			*outError = CFErrorCreate(NULL, kCFErrorDomainOSStatus, paramErr, NULL);
		return NULL;
	}

	__block CFArrayRef retval;
	FMDatabaseQueue* dq = getDatabaseQueue();

	if (dq == nil)
	{
		if (outError)
			*outError = CFErrorCreate(NULL, kCFErrorDomainOSStatus, fnfErr, NULL);
		return NULL;
	}

	[dq inDatabase:^(FMDatabase* db) {
		FMResultSet* rs = [db executeQuery:@"select path from bundle where package_type='APPL' and bundle_id = ?", inBundleIdentifier];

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
	}];

	return retval;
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

	FMDatabaseQueue* dq = getDatabaseQueue();
	if (dq == nil)
		return fnfErr;

	[dq inDatabase:^(FMDatabase* db) {
		NSString* query = @"select path, AD.rank from bundle INNER JOIN app_doc AD on AD.bundle=bundle.id where bundle.package_type='APPL'";

		if (inExtension != NULL)
		{
			NSString* escaped = escape((NSString*) inExtension);
			query = [query stringByAppendingFormat:@" and (EXISTS (SELECT * FROM app_doc_extension AE WHERE AE.doc=AD.id AND AE.extension = '%@')"
							@" OR "
					@"EXISTS (SELECT * FROM app_doc_uti AU JOIN uti ON uti.type_identifier = AU.uti JOIN uti_tag UT ON UT.uti=uti.id WHERE AU.doc=AD.id AND UT.tag = 'public.filename-extension' AND UT.value='%@'))",
					escaped, escaped];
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
	}];

	return retval;
}

CFURLRef LSCopyDefaultApplicationURLForContentType(CFStringRef inContentType, LSRolesMask inRoleMask, CFErrorRef  _Nullable *outError)
{
	__block CFURLRef retval;
	FMDatabaseQueue* dq = getDatabaseQueue();

	if (dq == nil)
	{
		if (outError)
			*outError = CFErrorCreate(NULL, kCFErrorDomainOSStatus, fnfErr, NULL);
		return NULL;
	}

	[dq inDatabase:^(FMDatabase* db) {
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
	}];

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
	@" where bundle.package_type='APPL' and ("
	@"EXISTS (SELECT * FROM app_doc_uti AU WHERE AU.doc=AD.id AND AU.uti = ? COLLATE NOCASE)"
	@" OR EXISTS (SELECT * FROM app_doc_ostype AO JOIN uti_tag UT ON UT.tag = 'com.apple.ostype' AND UT.value = AO.ostype"
	@" JOIN uti ON uti.id = UT.uti WHERE AO.doc=AD.id AND uti.type_identifier = ?)"
	@" OR EXISTS (SELECT * FROM app_doc_extension AE JOIN uti_tag UT ON UT.tag = 'public.filename-extension'"
	@" AND UT.value = AE.extension JOIN uti ON uti.id = UT.uti WHERE AE.doc=AD.id AND uti.type_identifier = ?))%@"
	@" order by case when substr(bundle.path, 1, 8) = '/System/'"
	@" or bundle.bundle_id LIKE 'com.apple.%%' or bundle.bundle_id LIKE 'org.darlinghq.%%' then 0 else 1 end asc,"
	@" case when AD.rank='Owner' then 1 when AD.rank='Default' then 2 when AD.rank='Alternate' then 3"
	@" else 5 end asc, bundle.id asc";

// The application for a directory of the given type: one that claims that type itself. Claims of the types it
// conforms to do not count: on macOS 26.7.3 an application claiming public.item or public.directory is no
// candidate for a folder, and one claiming public.folder none for a volume (tests/volumes.md).
static NSString* copyApplicationForDirectoryType(NSString* type, LSRolesMask inRoleMask)
{
	if (outAppURL)
		*outAppURL = NULL;
	if (!inURL)
		return paramErr;
	if (![(NSURL*) inURL isFileURL])
	{
		CFStringRef scheme = CFURLCopyScheme(inURL);
		if (!scheme)
			return paramErr;
		CFStringRef handler = LSCopyDefaultHandlerForURLScheme(scheme);
		CFRelease(scheme);
		if (!handler)
			return kLSApplicationNotFoundErr;
		OSStatus status = LSFindApplicationForInfo(kLSUnknownCreator, handler, NULL, outAppRef, outAppURL);
		CFRelease(handler);
		return status;
	}

	NSString* extension = [(NSURL*) inURL pathExtension];
	return LSGetApplicationForInfo(kLSUnknownType, kLSUnknownCreator, (CFStringRef) extension, inRoleMask, outAppRef, outAppURL);
}

static const CFStringRef urlHandlerPreferences = CFSTR("org.darling.launchservices.url-handlers");

static NSString* normalizedURLScheme(CFStringRef scheme)
{
	if (!scheme || CFGetTypeID(scheme) != CFStringGetTypeID())
		return nil;
	CFIndex length = CFStringGetLength(scheme);
	if (length == 0)
		return nil;

	for (CFIndex i = 0; i < length; ++i)
	{
		UniChar c = CFStringGetCharacterAtIndex(scheme, i);
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))
			continue;
		if (i != 0 && ((c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.'))
			continue;
		return nil;
	}
	return [(NSString*) scheme lowercaseString];
}

CFArrayRef LSCopyAllHandlersForURLScheme(CFStringRef inURLScheme)
{
	NSString* scheme = normalizedURLScheme(inURLScheme);
	if (!scheme)
		return NULL;
	FMDatabaseQueue* dq = getDatabaseQueue();
	if (!dq)
		return NULL;

	NSMutableArray* handlers = [[NSMutableArray alloc] init];
	[dq inDatabase:^(FMDatabase* db) {
		FMResultSet* rs = [db executeQuery:@"SELECT DISTINCT b.bundle_id FROM bundle b "
				"JOIN bundle_url_type t ON t.bundle=b.id "
				"JOIN bundle_url_type_scheme s ON s.type=t.id "
				"WHERE b.package_type='APPL' AND b.bundle_id <> '' AND s.scheme=? "
				"ORDER BY b.bundle_id COLLATE NOCASE", scheme];
		while ([rs next])
			[handlers addObject:[rs stringForColumnIndex:0]];
		[rs close];
	}];
	if ([handlers count] == 0)
	{
		[handlers release];
		return NULL;
	}
	CFArrayRef result = (CFArrayRef) [handlers copy];
	[handlers release];
	return result;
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
	FMDatabaseQueue* dq = getDatabaseQueue();

	if (dq == nil)
		return NULL;

	[dq inDatabase:^(FMDatabase* db) {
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
	}];

	return retval;
}

CFStringRef LSCopyDefaultHandlerForURLScheme(CFStringRef inURLScheme)
{
	NSString* scheme = normalizedURLScheme(inURLScheme);
	if (!scheme)
		return NULL;
	CFPropertyListRef value = CFPreferencesCopyValue((CFStringRef) scheme, urlHandlerPreferences,
			kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
	if (value)
	{
		if (CFGetTypeID(value) == CFStringGetTypeID() && CFStringGetLength((CFStringRef) value) != 0)
			return (CFStringRef) value;
		CFRelease(value);
	}

	CFArrayRef handlers = LSCopyAllHandlersForURLScheme(inURLScheme);
	if (!handlers)
		return NULL;
	CFStringRef first = (CFStringRef) CFRetain(CFArrayGetValueAtIndex(handlers, 0));
	CFRelease(handlers);
	return first;
}

OSStatus LSSetDefaultHandlerForURLScheme(CFStringRef inURLScheme, CFStringRef inHandlerBundleID)
{
	NSString* scheme = normalizedURLScheme(inURLScheme);
	if (!scheme || !inHandlerBundleID || CFGetTypeID(inHandlerBundleID) != CFStringGetTypeID() ||
			CFStringGetLength(inHandlerBundleID) == 0)
		return paramErr;
	CFPreferencesSetValue((CFStringRef) scheme, inHandlerBundleID, urlHandlerPreferences,
			kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
	return CFPreferencesSynchronize(urlHandlerPreferences, kCFPreferencesCurrentUser, kCFPreferencesAnyHost)
		? noErr : kLSUnknownErr;
}
