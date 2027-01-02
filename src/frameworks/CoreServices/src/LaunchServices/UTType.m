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
#include <LaunchServices/LaunchServicesPriv.h>
#import <Foundation/NSString.h>
#import <Foundation/NSArray.h>
#import <Foundation/NSNumber.h>
#import <Foundation/NSURL.h>
#import <Foundation/NSBundle.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSSet.h>
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>
#import <Foundation/NSAutoreleasePool.h>
#import "LSDatabase.h"
#include <CoreFoundation/CFURLPriv.h>

extern NSString* escape(NSString* str);

// Bounds the walk over a conformance graph, which declarations could make cyclic or huge.
static const NSUInteger kMaxVisitedTypes = 1024;

// Dynamic identifiers are generated for tags that no declared type carries. They are "dyn."
// followed by a base-32 rendering of a bit string, so a dynamic type can be described from its
// identifier alone and needs no database row. The bit string is, in order: seven zero bits; when
// the identifier conforms to a type, a marker, that type's identifier and a terminator; a marker
// and a code for the tag class; and the tag. A tag, like the type conformed to, is a header
// followed by 7-bit characters separated by zero bits. The string is padded with zero bits to a
// multiple of five. Extension and MIME type tags are lowercased, as is the type conformed to; OS
// type tags keep their case. This is the form LaunchServices produces on macOS for these tag
// classes, so identifiers created here and there agree.
//
// A few well-known types are written as a short token instead of their identifier; the table
// below lists the ones that were observed. Anything that cannot be written in this form (another
// tag class, a tag with non-ASCII characters) gets a form of Darling's own: "dyn." followed by
// the hex UTF-8 of "tagClass<US>tag<US>parent". The two forms cannot be confused: the first
// character of the base-32 form is always "a", which hex of ASCII text never starts with.
static NSString* const kDynamicPrefix = @"dyn.";
static NSString* const kDynamicSeparator = @"\x1f";
static NSString* const kDynamicAlphabet = @"abcdefghkmnpqrstuvwxyz0123456789";
static NSString* const kDynamicLead = @"0000000";
static NSString* const kDynamicHeader = @"1111010";
static NSString* const kDynamicConformsMarker = @"1111110011000000";
static NSString* const kDynamicConformsEnd = @"11101000";
static NSString* const kDynamicClassMarker = @"1100";

static const struct { const char* identifier; const char* bits; } kDynamicTokens[] = {
	{ "com.apple.device-model-code", "111101001100010011010000" },
	{ "com.apple.nspboard-type", "1111010011010000" },
	{ "com.apple.ostype", "1111010011001000" },
	{ "com.apple.package", "111101001100010011000000" },
	{ "com.apple.traditional-mac-plain-text", "1111010100000100" },
	{ "public.audio", "1111010100010000" },
	{ "public.bluetooth-vendor-product-id", "111101001100010011010100" },
	{ "public.content", "111101001100010011001100" },
	{ "public.data", "1111010011011000" },
	{ "public.directory", "1111010100010100" },
	{ "public.filename-extension", "1111010011000100" },
	{ "public.folder", "1111010100011000" },
	{ "public.image", "1111010100001000" },
	{ "public.mime-type", "1111010011001100" },
	{ "public.plain-text", "1111010011100000" },
	{ "public.text", "1111010011011100" },
	{ "public.url", "111101001100010011000100" },
	{ "public.utf16-external-plain-text", "111101001100010011001000" },
	{ "public.utf16-plain-text", "1111010011100100" },
	{ "public.video", "1111010100001100" }
};

static NSString* dynamicClassCode(NSString* tagClass, BOOL* lowercase)
{
	// Codes and case handling of the tag classes observed on macOS.
	if ([tagClass isEqualToString: (NSString*) kUTTagClassFilenameExtension])
	{
		*lowercase = YES;
		return @"0100";
	}
	if ([tagClass isEqualToString: (NSString*) kUTTagClassMIMEType])
	{
		*lowercase = YES;
		return @"1100";
	}
	if ([tagClass isEqualToString: (NSString*) kUTTagClassOSType])
	{
		*lowercase = NO;
		return @"1000";
	}
	return nil;
}

static NSString* dynamicClassForCode(NSString* code)
{
	if ([code isEqualToString: @"0100"])
		return (NSString*) kUTTagClassFilenameExtension;
	if ([code isEqualToString: @"1100"])
		return (NSString*) kUTTagClassMIMEType;
	if ([code isEqualToString: @"1000"])
		return (NSString*) kUTTagClassOSType;
	return nil;
}

static BOOL isDynamicIdentifier(NSString* uti)
{
	return [uti length] > [kDynamicPrefix length] &&
		[uti compare: kDynamicPrefix options: NSCaseInsensitiveSearch range: NSMakeRange(0, [kDynamicPrefix length])] == NSOrderedSame;
}

// Appends text as 7-bit characters, each followed by a zero bit. Returns NO for anything but ASCII.
static BOOL appendDynamicCharacters(NSMutableString* bits, NSString* text)
{
	for (NSUInteger i = 0; i < [text length]; i++)
	{
		unichar c = [text characterAtIndex: i];
		if (c == 0 || c > 127)
			return NO;
		for (int bit = 6; bit >= 0; bit--)
			[bits appendString: ((c >> bit) & 1) ? @"1" : @"0"];
		[bits appendString: @"0"];
	}
	return YES;
}

static NSString* dynamicBase32(NSString* bits)
{
	NSMutableString* text = [NSMutableString stringWithString: kDynamicPrefix];
	NSMutableString* padded = [NSMutableString stringWithString: bits];

	while ([padded length] % 5 != 0)
		[padded appendString: @"0"];
	for (NSUInteger i = 0; i < [padded length]; i += 5)
	{
		NSUInteger value = (NSUInteger) strtoul([[padded substringWithRange: NSMakeRange(i, 5)] UTF8String], NULL, 2);
		[text appendString: [kDynamicAlphabet substringWithRange: NSMakeRange(value, 1)]];
	}
	return text;
}

// The bits of the base-32 body of a dynamic identifier, or nil when it is not in that form.
static NSString* dynamicBitsFromBase32(NSString* body)
{
	NSMutableString* bits = [NSMutableString string];

	for (NSUInteger i = 0; i < [body length]; i++)
	{
		NSRange r = [kDynamicAlphabet rangeOfString: [body substringWithRange: NSMakeRange(i, 1)]];
		if (r.location == NSNotFound)
			return nil;
		for (int bit = 4; bit >= 0; bit--)
			[bits appendString: ((r.location >> bit) & 1) ? @"1" : @"0"];
	}
	return bits;
}

static NSString* dynamicIdentifierHex(NSString* tagClass, NSString* tag, NSString* parent)
{
	NSString* payload = [[NSArray arrayWithObjects: tagClass, tag, parent ?: @"", nil] componentsJoinedByString: kDynamicSeparator];
	NSData* data = [payload dataUsingEncoding: NSUTF8StringEncoding];
	const unsigned char* bytes = [data bytes];
	NSMutableString* hex = [NSMutableString stringWithString: kDynamicPrefix];

	for (NSUInteger i = 0; i < [data length]; i++)
		[hex appendFormat: @"%02x", bytes[i]];
	return hex;
}

// The bits that stand for the identifier of a type that a dynamic type conforms to.
static NSString* dynamicParentRegion(NSString* parent)
{
	NSString* lowered = [parent lowercaseString];

	for (size_t i = 0; i < sizeof(kDynamicTokens) / sizeof(kDynamicTokens[0]); i++)
	{
		if ([lowered isEqualToString: [NSString stringWithUTF8String: kDynamicTokens[i].identifier]])
			return [NSString stringWithUTF8String: kDynamicTokens[i].bits];
	}

	NSMutableString* region = [NSMutableString stringWithString: kDynamicHeader];
	if (!appendDynamicCharacters(region, lowered))
		return nil;
	[region appendString: @"0"];
	return region;
}

static NSString* dynamicIdentifier(NSString* tagClass, NSString* tag, NSString* parent)
{
	BOOL lowercase = NO;
	NSString* classCode = dynamicClassCode(tagClass, &lowercase);
	NSMutableString* bits = [NSMutableString stringWithString: kDynamicLead];

	if (classCode != nil && parent != nil)
	{
		NSString* region = dynamicParentRegion(parent);
		if (region == nil)
			classCode = nil;
		else
			[bits appendFormat: @"%@%@%@", kDynamicConformsMarker, region, kDynamicConformsEnd];
	}
	if (classCode != nil)
	{
		[bits appendFormat: @"%@%@%@", kDynamicClassMarker, classCode, kDynamicHeader];

		NSMutableString* tagBits = [NSMutableString string];
		if (appendDynamicCharacters(tagBits, lowercase ? [tag lowercaseString] : tag) && [tagBits length] > 0)
		{
			// No separator follows the last character.
			[bits appendString: [tagBits substringToIndex: [tagBits length] - 1]];
			return dynamicBase32(bits);
		}
	}
	return dynamicIdentifierHex(tagClass, tag, parent);
}

// Returns the tag class, tag and parent of a dynamic identifier, or NO if it is not one of ours.
static BOOL parseDynamicIdentifier(NSString* uti, NSString** tagClass, NSString** tag, NSString** parent)
{
	if (!isDynamicIdentifier(uti))
		return NO;

	NSString* body = [uti substringFromIndex: [kDynamicPrefix length]];
	if ([body length] == 0)
		return NO;

	if ([body hasPrefix: @"a"] || [body hasPrefix: @"A"])
	{
		NSString* bits = dynamicBitsFromBase32([body lowercaseString]);
		NSUInteger pos = [kDynamicLead length];
		NSString* parentIdentifier = nil;

		if (bits == nil || ![bits hasPrefix: kDynamicLead])
			return NO;

		if ([[bits substringFromIndex: pos] hasPrefix: kDynamicConformsMarker])
		{
			pos += [kDynamicConformsMarker length];

			NSString* rest = [bits substringFromIndex: pos];
			for (size_t i = 0; i < sizeof(kDynamicTokens) / sizeof(kDynamicTokens[0]) && parentIdentifier == nil; i++)
			{
				NSString* token = [NSString stringWithFormat: @"%s%@", kDynamicTokens[i].bits, kDynamicConformsEnd];
				if ([rest hasPrefix: token])
				{
					parentIdentifier = [NSString stringWithUTF8String: kDynamicTokens[i].identifier];
					pos += [token length];
				}
			}
			if (parentIdentifier == nil)
			{
				if (![rest hasPrefix: kDynamicHeader])
					return NO;
				pos += [kDynamicHeader length];

				NSMutableString* characters = [NSMutableString string];
				NSString* end = [NSString stringWithFormat: @"0%@%@", kDynamicConformsEnd, kDynamicClassMarker];
				while (YES)
				{
					if ([bits length] - pos < 8)
						return NO;
					unichar c = (unichar) strtoul([[bits substringWithRange: NSMakeRange(pos, 7)] UTF8String], NULL, 2);
					if (c == 0)
						return NO;
					[characters appendFormat: @"%C", c];
					pos += 7;
					if ([bits characterAtIndex: pos] != '0')
						return NO;
					pos++;
					if ([bits length] - pos >= [end length] &&
						[[bits substringFromIndex: pos] hasPrefix: end])
					{
						pos += [kDynamicConformsEnd length] + 1;
						break;
					}
				}
				parentIdentifier = characters;
			}
		}

		if ([bits length] - pos < [kDynamicClassMarker length] + 4 + [kDynamicHeader length] + 7)
			return NO;
		if (![[bits substringWithRange: NSMakeRange(pos, [kDynamicClassMarker length])] isEqualToString: kDynamicClassMarker])
			return NO;
		pos += [kDynamicClassMarker length];

		NSString* classIdentifier = dynamicClassForCode([bits substringWithRange: NSMakeRange(pos, 4)]);
		pos += 4;
		if (classIdentifier == nil || ![[bits substringFromIndex: pos] hasPrefix: kDynamicHeader])
			return NO;
		pos += [kDynamicHeader length];

		NSMutableString* characters = [NSMutableString string];
		while ([bits length] - pos >= 7)
		{
			unichar c = (unichar) strtoul([[bits substringWithRange: NSMakeRange(pos, 7)] UTF8String], NULL, 2);
			if (c == 0)
				return NO;
			[characters appendFormat: @"%C", c];
			pos += 7;
			// A separator and another character follow, or only padding.
			if ([bits length] - pos < 8 || [bits characterAtIndex: pos] != '0')
				break;
			pos++;
		}
		if ([characters length] == 0 || [bits length] - pos > 4)
			return NO;

		*tagClass = classIdentifier;
		*tag = characters;
		*parent = parentIdentifier;
		return YES;
	}

	NSString* hex = body;
	if ([hex length] % 2 != 0)
		return NO;

	NSMutableData* data = [NSMutableData dataWithLength: [hex length] / 2];
	unsigned char* bytes = [data mutableBytes];
	for (NSUInteger i = 0; i < [hex length]; i++)
	{
		unichar c = [hex characterAtIndex: i];
		int nibble = (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1;
		if (nibble < 0)
			return NO;
		bytes[i / 2] = (unsigned char) ((bytes[i / 2] << 4) | nibble);
	}

	NSString* payload = [[[NSString alloc] initWithData: data encoding: NSUTF8StringEncoding] autorelease];
	NSArray* parts = [payload componentsSeparatedByString: kDynamicSeparator];
	if ([parts count] != 3)
		return NO;

	*tagClass = [parts objectAtIndex: 0];
	*tag = [parts objectAtIndex: 1];
	*parent = [[parts objectAtIndex: 2] length] ? [parts objectAtIndex: 2] : nil;
	return YES;
}

static BOOL declaredInDatabase(FMDatabase* db, NSString* uti)
{
	FMResultSet* rs = [db executeQuery: @"select 1 from uti where type_identifier = ?", uti];
	BOOL found = [rs next];
	[rs close];
	return found;
}

// The types uti directly conforms to. A type nobody declared conforms to nothing.
static NSArray<NSString*>* directParents(FMDatabase* db, NSString* uti)
{
	NSString *tagClass, *tag, *parent;
	if (parseDynamicIdentifier(uti, &tagClass, &tag, &parent))
		return parent ? [NSArray arrayWithObject: parent] : [NSArray array];

	NSMutableArray* parents = [NSMutableArray array];
	FMResultSet* rs = [db executeQuery: @"select UC.conforms_to from uti inner join uti_conforms UC on UC.uti=uti.id "
		@"where uti.type_identifier = ? order by UC.id", uti];
	while ([rs next])
		[parents addObject: [rs stringForColumnIndex: 0]];
	[rs close];
	return parents;
}

// A type conforms to itself and, transitively, to everything its parents conform to.
static BOOL conformsLocked(FMDatabase* db, NSString* uti, NSString* target)
{
	NSMutableArray<NSString*>* pending = [NSMutableArray arrayWithObject: uti];
	NSMutableSet<NSString*>* seen = [NSMutableSet set];

	while ([pending count] > 0 && [seen count] < kMaxVisitedTypes)
	{
		NSString* current = [pending lastObject];
		[pending removeLastObject];

		if ([current caseInsensitiveCompare: target] == NSOrderedSame)
			return YES;
		if ([seen member: [current lowercaseString]] != nil)
			continue;
		[seen addObject: [current lowercaseString]];

		[pending addObjectsFromArray: directParents(db, current)];
	}
	return NO;
}

static NSArray<NSString*>* tagValuesLocked(FMDatabase* db, NSString* uti, NSString* tagClass)
{
	NSString *dynClass, *dynTag, *dynParent;
	if (parseDynamicIdentifier(uti, &dynClass, &dynTag, &dynParent))
		return [dynClass isEqualToString: tagClass] ? [NSArray arrayWithObject: dynTag] : [NSArray array];

	NSMutableArray* values = [NSMutableArray array];
	FMResultSet* rs = [db executeQuery: @"select UT.value from uti inner join uti_tag UT on UT.uti=uti.id "
		@"where UT.tag = ? and uti.type_identifier = ? order by UT.id", tagClass, uti];
	while ([rs next])
		[values addObject: [rs stringForColumnIndex: 0]];
	[rs close];
	return values;
}

// Declared types carrying the tag, in registration order, optionally restricted to a supertype.
// When there is none, the result is a single dynamic identifier that conforms to the supertype.
static NSArray<NSString*>* identifiersForTagLocked(FMDatabase* db, NSString* tagClass, NSString* tag, NSString* conformingTo)
{
	NSMutableArray* result = [NSMutableArray array];
	// Extensions and MIME types match in any case (the column's collation); HFS type codes do not: on macOS 10.14.4
	// 'dImg' is Disk Copy 4.2's and 'dimg' the NDIF image's (tests/src/uti_conformance.c).
	NSString* match = [tagClass isEqualToString: (NSString*) kUTTagClassOSType]
		? @"UT.value = ? COLLATE BINARY" : @"UT.value = ?";
	FMResultSet* rs = [db executeQuery: [NSString stringWithFormat: @"select uti.type_identifier from uti "
		@"inner join uti_tag UT on UT.uti=uti.id where UT.tag = ? and %@ order by uti.id", match], tagClass, tag];

	while ([rs next])
	{
		NSString* identifier = [rs stringForColumnIndex: 0];
		if ([result containsObject: identifier])
			continue;
		[result addObject: identifier];
	}
	[rs close];

	if (conformingTo != nil)
	{
		NSMutableArray* filtered = [NSMutableArray array];
		for (NSString* identifier in result)
		{
			if (conformsLocked(db, identifier, conformingTo))
				[filtered addObject: identifier];
		}
		result = filtered;
	}

	if ([result count] == 0)
		[result addObject: dynamicIdentifier(tagClass, tag, conformingTo)];

	return result;
}

// Name extensions of directories that are packages although the type registry may not say so: the
// system package types whose declarations are not always registered.
static NSArray<NSString*>* standardPackageExtensions(void)
{
	return [NSArray arrayWithObjects: @"app", @"bundle", @"plugin", @"kext", @"xpc", @"appex", @"rtfd", @"pkg", @"mpkg",
		@"prefpane", @"qlgenerator", @"saver", @"wdgt", nil];
}

// The lowercased strings of a plist value that is a string or an array of strings.
static NSArray<NSString*>* lowercasedStrings(id value)
{
	NSMutableArray<NSString*>* result = [NSMutableArray array];
	NSArray* items = [value isKindOfClass: [NSArray class]] ? value : (value != nil ? [NSArray arrayWithObject: value] : [NSArray array]);

	for (id item in items)
	{
		if ([item isKindOfClass: [NSString class]] && [item length] > 0)
			[result addObject: [item lowercaseString]];
	}
	return result;
}

// Whether a declared type, or one of its ancestors, is one of the targets.
// Ancestors the process does not declare are looked up in the type registry.
static BOOL typeConformsToAny(NSString* type, NSArray<NSString*>* targets, NSDictionary<NSString*, NSArray<NSString*>*>* declaredParents, NSMutableSet<NSString*>* visited)
{
	if ([visited containsObject: type] || [visited count] >= kMaxVisitedTypes)
		return NO;
	[visited addObject: type];

	for (NSString* target in targets)
	{
		if ([type caseInsensitiveCompare: target] == NSOrderedSame)
			return YES;
	}

	NSArray<NSString*>* parents = [declaredParents objectForKey: type];
	if (parents == nil)
	{
		for (NSString* target in targets)
		{
			if (UTTypeConformsTo((CFStringRef) type, (CFStringRef) target))
				return YES;
		}
		return NO;
	}

	for (NSString* parent in parents)
	{
		if (typeConformsToAny(parent, targets, declaredParents, visited))
			return YES;
	}
	return NO;
}

static BOOL typeIsPackageOrBundle(NSString* type, NSDictionary<NSString*, NSArray<NSString*>*>* declaredParents, NSMutableSet<NSString*>* visited)
{
	return typeConformsToAny(type, [NSArray arrayWithObjects: (NSString*) kUTTypePackage, (NSString*) kUTTypeBundle, nil], declaredParents, visited);
}

// The types an Info.plist exports or imports: the lowercased identifier to the types it conforms to,
// to its name extensions, and to its identifier as written; order lists the lowercased identifiers in declaration
// order. Exported declarations come first and win over an imported declaration of the same identifier.
static void collectDeclaredTypes(NSDictionary* info, NSMutableDictionary<NSString*, NSArray<NSString*>*>* declaredParents,
	NSMutableDictionary<NSString*, NSArray<NSString*>*>* declaredExtensions, NSMutableDictionary<NSString*, NSString*>* written,
	NSMutableArray<NSString*>* order)
{
	for (NSString* key in [NSArray arrayWithObjects: (NSString*) kUTExportedTypeDeclarationsKey, (NSString*) kUTImportedTypeDeclarationsKey, nil])
	{
		id declarations = [info objectForKey: key];
		if (![declarations isKindOfClass: [NSArray class]])
			continue;
		for (id declaration in declarations)
		{
			if (![declaration isKindOfClass: [NSDictionary class]])
				continue;
			id rawIdentifier = [declaration objectForKey: @"UTTypeIdentifier"];
			if ([rawIdentifier isKindOfClass: [NSArray class]] && [rawIdentifier count] == 1)
				rawIdentifier = [rawIdentifier objectAtIndex: 0];
			if (![rawIdentifier isKindOfClass: [NSString class]] || [rawIdentifier length] == 0)
				continue;
			id tags = [declaration objectForKey: @"UTTypeTagSpecification"];
			NSString* name = [rawIdentifier lowercaseString];
			if ([declaredParents objectForKey: name] != nil)
				continue;
			[order addObject: name];
			[declaredParents setObject: lowercasedStrings([declaration objectForKey: @"UTTypeConformsTo"]) forKey: name];
			[declaredExtensions setObject: lowercasedStrings([tags isKindOfClass: [NSDictionary class]]
				? [tags objectForKey: (NSString*) kUTTagClassFilenameExtension] : nil) forKey: name];
			[written setObject: rawIdentifier forKey: name];
		}
	}
}

// The name extensions the running program's own Info.plist declares as packages: types declared
// as conforming to com.apple.package or com.apple.bundle (directly or through other types), and
// document types with LSTypeIsPackage. A program that was never registered with LaunchServices has
// no entries in the registry, but its declarations still apply to its own documents. The result is
// computed again when the Info.plist object changes.
static NSSet<NSString*>* mainBundlePackageExtensions(void)
{
	static NSDictionary* cachedInfo = nil;
	static NSSet<NSString*>* cachedExtensions = nil;

	@synchronized([NSBundle class])
	{
		NSDictionary* info = [[NSBundle mainBundle] infoDictionary];
		if (cachedExtensions != nil && cachedInfo == info)
			return [[cachedExtensions retain] autorelease];

		NSMutableSet<NSString*>* extensions = [NSMutableSet setWithArray: standardPackageExtensions()];
		NSMutableDictionary<NSString*, NSArray<NSString*>*>* declaredParents = [NSMutableDictionary dictionary];
		NSMutableDictionary<NSString*, NSArray<NSString*>*>* declaredExtensions = [NSMutableDictionary dictionary];

		if ([info isKindOfClass: [NSDictionary class]])
		{
			collectDeclaredTypes(info, declaredParents, declaredExtensions, [NSMutableDictionary dictionary], [NSMutableArray array]);

			for (NSString* identifier in declaredExtensions)
			{
				if (typeIsPackageOrBundle(identifier, declaredParents, [NSMutableSet set]))
					[extensions addObjectsFromArray: [declaredExtensions objectForKey: identifier]];
			}

			id documentTypes = [info objectForKey: @"CFBundleDocumentTypes"];
			if ([documentTypes isKindOfClass: [NSArray class]])
			{
				for (id documentType in documentTypes)
				{
					if (![documentType isKindOfClass: [NSDictionary class]])
						continue;
					id isPackage = [documentType objectForKey: @"LSTypeIsPackage"];
					if (!([isPackage isKindOfClass: [NSNumber class]] || [isPackage isKindOfClass: [NSString class]]) || ![isPackage boolValue])
						continue;

					[extensions addObjectsFromArray: lowercasedStrings([documentType objectForKey: @"CFBundleTypeExtensions"])];
					for (NSString* identifier in lowercasedStrings([documentType objectForKey: @"LSItemContentTypes"]))
					{
						NSArray<NSString*>* declared = [declaredExtensions objectForKey: identifier];
						if (declared != nil)
						{
							[extensions addObjectsFromArray: declared];
							continue;
						}
						CFArrayRef registered = UTTypeCopyAllTagsWithClass((CFStringRef) identifier, kUTTagClassFilenameExtension);
						if (registered != NULL)
						{
							[extensions addObjectsFromArray: lowercasedStrings((NSArray*) registered)];
							CFRelease(registered);
						}
					}
				}
			}
		}

		[cachedInfo release];
		cachedInfo = [info retain];
		[cachedExtensions release];
		cachedExtensions = [extensions copy];
		return [[cachedExtensions retain] autorelease];
	}
}

// The parsed declarations of the running program, as the dictionaries collectDeclaredTypes fills (keys parents,
// extensions, written, order), computed again when the Info.plist object changes. Nil without Info.plist.
static NSDictionary* mainBundleDeclarations(void)
{
	static NSDictionary* cachedInfo = nil;
	static NSDictionary* cachedDeclarations = nil;

	@synchronized([NSBundle class])
	{
		NSDictionary* info = [[NSBundle mainBundle] infoDictionary];
		if (![info isKindOfClass: [NSDictionary class]])
			return nil;
		if (cachedDeclarations != nil && cachedInfo == info)
			return [[cachedDeclarations retain] autorelease];

		NSMutableDictionary* parents = [NSMutableDictionary dictionary];
		NSMutableDictionary* extensions = [NSMutableDictionary dictionary];
		NSMutableDictionary* written = [NSMutableDictionary dictionary];
		NSMutableArray* order = [NSMutableArray array];
		collectDeclaredTypes(info, parents, extensions, written, order);

		[cachedInfo release];
		cachedInfo = [info retain];
		[cachedDeclarations release];
		cachedDeclarations = [[NSDictionary alloc] initWithObjectsAndKeys: parents, @"parents", extensions, @"extensions",
			written, @"written", order, @"order", nil];
		return [[cachedDeclarations retain] autorelease];
	}
}

// The running program's own types for a name extension that the registry does not know, as a program that
// was never registered with LaunchServices has no entries there (see mainBundlePackageExtensions). The
// identifiers are as declared, restricted to those conforming to conformingTo when given.
static NSArray<NSString*>* mainBundleIdentifiersForExtension(NSString* extension, NSString* conformingTo)
{
	NSDictionary* declarations = mainBundleDeclarations();
	NSMutableArray<NSString*>* result = [NSMutableArray array];

	for (NSString* identifier in [declarations objectForKey: @"order"])
	{
		if (![[[declarations objectForKey: @"extensions"] objectForKey: identifier] containsObject: [extension lowercaseString]])
			continue;
		if (conformingTo == nil || typeConformsToAny(identifier, [NSArray arrayWithObject: conformingTo], [declarations objectForKey: @"parents"], [NSMutableSet set]))
			[result addObject: [[declarations objectForKey: @"written"] objectForKey: identifier]];
	}
	return result;
}

// Whether a type the running program declares conforms to target along its declared conformances,
// continuing into the registry for ancestors it does not declare.
static BOOL mainBundleTypeConformsTo(NSString* uti, NSString* target)
{
	NSDictionary* declared = [mainBundleDeclarations() objectForKey: @"parents"];
	NSString* name = [uti lowercaseString];

	return [declared objectForKey: name] != nil
		&& typeConformsToAny(name, [NSArray arrayWithObject: target], declared, [NSMutableSet set]);
}

// Whether the registry may have changed since the last call. SQLite's data_version is another number after every commit
// of another connection, and this one only reads. Reading it costs a small part of a query.
static BOOL registryChangedLocked(FMDatabase* db)
{
	static int known = -1;
	int version = -1;

	FMResultSet* rs = [db executeQuery: @"pragma data_version"];
	if ([rs next])
		version = [rs intForColumnIndex: 0];
	[rs close];

	BOOL changed = version == -1 || version != known;
	known = version;
	return changed;
}

// Whether a directory is a package by its type, for kCFURLIsPackageKey (CoreFoundation checks the
// Finder's bundle bit itself): a type declared for its name extension conforms to com.apple.package,
// or an application declares a document type with that extension, or of such a type, with
// LSTypeIsPackage. The registry is asked first; the running program's own declarations and the
// standard package extensions answer for what it does not know.
// Whether the registry has the name extension as one of a package: of a type that conforms to com.apple.package, or
// of an application's document type with LSTypeIsPackage (by the extension or by a type declared for it).
static Boolean queryExtensionIsPackageLocked(FMDatabase* db, NSString* extension)
{
	NSMutableArray<NSString*>* declared = [NSMutableArray array];
	for (NSString* identifier in identifiersForTagLocked(db, (NSString*) kUTTagClassFilenameExtension, extension, nil))
	{
		if (isDynamicIdentifier(identifier))
			continue;
		if (conformsLocked(db, identifier, (NSString*) kUTTypePackage))
			return true;
		[declared addObject: identifier];
	}

	FMResultSet* rs = [db executeQuery: @"select 1 from app_doc D inner join app_doc_extension E on E.doc=D.id "
		@"where D.is_package = 1 and E.extension = ? collate nocase limit 1", extension];
	Boolean result = [rs next];
	[rs close];

	for (NSString* identifier in declared)
	{
		if (result)
			break;
		rs = [db executeQuery: @"select 1 from app_doc D inner join app_doc_uti U on U.doc=D.id "
			@"where D.is_package = 1 and U.uti = ? collate nocase limit 1", identifier];
		result = [rs next];
		[rs close];
	}
	return result;
}

// The same, with the answers kept until the registry changes: a program that walks a tree of directories asks for each
// of them, and they share a few extensions.
static Boolean extensionIsPackageLocked(FMDatabase* db, NSString* extension)
{
	static NSMutableDictionary<NSString*, NSNumber*>* answers = nil;
	const NSUInteger kMaxAnswers = 1000;

	if (answers == nil)
		answers = [[NSMutableDictionary alloc] init];
	if (registryChangedLocked(db) || [answers count] >= kMaxAnswers)
		[answers removeAllObjects];

	NSNumber* known = [answers objectForKey: extension];
	if (known == nil)
	{
		known = [NSNumber numberWithBool: queryExtensionIsPackageLocked(db, extension)];
		[answers setObject: known forKey: extension];
	}
	return [known boolValue];
}

// QUIRK: a directory whose name has an extension is a package when it holds Contents/PkgInfo, a file of at least 8
// bytes (its size is that of a type and a creator code). The extension need not be known, and the bytes do not matter.
// Without an extension, with a shorter file, or with PkgInfo in another place it is not one.
// Not documented. Evidence: black-box observation on Mac OS X 10.14.4 (tier 2).
// Test: launchservices_item_info_package (the *.vdunk entries).
static Boolean directoryHasPkgInfo(NSString* path)
{
	char file[PATH_MAX];
	struct stat st;

	if (![[path stringByAppendingPathComponent: @"Contents/PkgInfo"] getFileSystemRepresentation: file maxLength: sizeof(file)])
		return false;
	return stat(file, &st) == 0 && S_ISREG(st.st_mode) && st.st_size >= 8;
}

// Without lookInside the name decides alone, and the directory is not touched.
static Boolean directoryIsPackage(CFURLRef url, Boolean lookInside)
{
	__block Boolean result = false;
	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];

	// Repeated trailing slashes do not hide the extension.
	NSString* path = [(NSURL*) url path];
	while ([path length] > 1 && [path hasSuffix: @"/"])
		path = [path substringToIndex: [path length] - 1];
	NSString* extension = [path pathExtension];

	if ([extension length] > 0)
	{
		LSDatabaseRef dq = getDatabaseQueue();
		if (dq)
		{
			LS_IN_DATABASE(dq, db) {
				result = extensionIsPackageLocked(db, extension);
			} LS_END_DATABASE;
		}

		// Outside the database block: the type queries below take the database themselves.
		if (!result)
			result = [mainBundlePackageExtensions() containsObject: [extension lowercaseString]];
		if (!result && lookInside)
			result = directoryHasPkgInfo(path);
	}
	[pool drain];
	return result;
}

__attribute__((visibility("hidden")))
Boolean _LSDirectoryIsPackage(CFURLRef url)
{
	return directoryIsPackage(url, true);
}

static Boolean directoryNameIsPackage(CFURLRef url)
{
	return directoryIsPackage(url, false);
}

// Darling's CoreFoundation answers kCFURLIsPackageKey through LaunchServices once it is loaded.
// A CoreFoundation taken from macOS has no such hook, so this library must still load over it, and
// LSCopyItemInfoForURL then asks _LSDirectoryIsPackage itself (_LSPackageProviderInstalled is NO).
extern void _CFURLSetPackageProvider(_CFURLPackageProvider provider) __attribute__((weak_import));
// Newer than the one above, and missing in an older CoreFoundation, which asks only that one.
extern void _CFURLSetPackageTypeProvider(_CFURLPackageProvider provider) __attribute__((weak_import));

__attribute__((visibility("hidden")))
BOOL _LSPackageProviderInstalled;

__attribute__((constructor))
static void registerPackageProvider(void)
{
	if (_CFURLSetPackageProvider != NULL)
	{
		_CFURLSetPackageProvider(_LSDirectoryIsPackage);
		_LSPackageProviderInstalled = YES;
	}
	if (_CFURLSetPackageTypeProvider != NULL)
		_CFURLSetPackageTypeProvider(directoryNameIsPackage);
}

_Nullable CFArrayRef
UTTypeCreateAllIdentifiersForTag(
  CFStringRef inTagClass,
  CFStringRef inTag,
  _Nullable CFStringRef inConformingToUTI)
{
	if (inTagClass == NULL || inTag == NULL)
		return NULL;

	LSDatabaseRef dq = getDatabaseQueue();
	if (!dq)
		return NULL;

	__block NSArray* result = nil;
	LS_IN_DATABASE(dq, db) {
		result = [identifiersForTagLocked(db, (NSString*) inTagClass, (NSString*) inTag, (NSString*) inConformingToUTI) retain];
	} LS_END_DATABASE;

	// Outside the database block: the conformance checks take the database themselves.
	if ([(NSString*) inTagClass isEqualToString: (NSString*) kUTTagClassFilenameExtension] && isDynamicIdentifier([result objectAtIndex: 0]))
	{
		NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
		NSArray* declared = mainBundleIdentifiersForExtension((NSString*) inTag, (NSString*) inConformingToUTI);
		if ([declared count] > 0)
		{
			[result release];
			result = [declared retain];
		}
		[pool drain];
	}

	return (CFArrayRef) result;
}

_Nullable CFStringRef
UTTypeCreatePreferredIdentifierForTag(
  CFStringRef inTagClass,
  CFStringRef inTag,
  _Nullable CFStringRef inConformingToUTI)
{
	CFArrayRef array = UTTypeCreateAllIdentifiersForTag(inTagClass, inTag, inConformingToUTI);
	if (array == NULL)
		return NULL;

	CFStringRef str = (CFStringRef) CFRetain(CFArrayGetValueAtIndex(array, 0));
	CFRelease(array);

	return str;
}

_Nullable CFArrayRef
UTTypeCopyAllTagsWithClass(
  CFStringRef inUTI,
  CFStringRef inTagClass)
{
	if (inUTI == NULL || inTagClass == NULL)
		return NULL;

	LSDatabaseRef dq = getDatabaseQueue();
	if (!dq)
		return NULL;

	__block NSArray* result = nil;
	LS_IN_DATABASE(dq, db) {
		NSArray* values = tagValuesLocked(db, (NSString*) inUTI, (NSString*) inTagClass);
		if ([values count] > 0)
			result = [values retain];
	} LS_END_DATABASE;

	return (CFArrayRef) result;
}

_Nullable CFStringRef
UTTypeCopyPreferredTagWithClass(
  CFStringRef inUTI,
  CFStringRef inTagClass)
{
	CFArrayRef array = UTTypeCopyAllTagsWithClass(inUTI, inTagClass);
	if (array == NULL)
		return NULL;

	CFStringRef str = (CFStringRef) CFRetain(CFArrayGetValueAtIndex(array, 0));
	CFRelease(array);

	return str;
}

Boolean
UTTypeEqual(
  CFStringRef inUTI1,
  CFStringRef inUTI2)
{
	return CFStringCompare(inUTI1, inUTI2, kCFCompareCaseInsensitive) == kCFCompareEqualTo;
}

Boolean
UTTypeConformsTo(
  CFStringRef inUTI,
  CFStringRef inConformsToUTI)
{
	if (inUTI == NULL || inConformsToUTI == NULL)
		return FALSE;
	if (UTTypeEqual(inUTI, inConformsToUTI))
		return TRUE;

	LSDatabaseRef dq = getDatabaseQueue();
	if (!dq)
		return FALSE;

	__block Boolean retval = FALSE;
	LS_IN_DATABASE(dq, db) {
		retval = conformsLocked(db, (NSString*) inUTI, (NSString*) inConformsToUTI);
	} LS_END_DATABASE;

	// Outside the database block: ancestors the program does not declare are asked of the registry again.
	// A type the registry declares is the registry's to say: a program cannot add conformances to it.
	if (!retval && !UTTypeIsDeclared(inUTI))
	{
		NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
		retval = mainBundleTypeConformsTo((NSString*) inUTI, (NSString*) inConformsToUTI);
		[pool drain];
	}

	return retval;
}

_Nullable CFStringRef
UTTypeCopyDescription(CFStringRef inUTI)
{
	if (inUTI == NULL)
		return NULL;

	LSDatabaseRef dq = getDatabaseQueue();
	if (!dq)
		return NULL;

	__block CFStringRef retval = NULL;
	LS_IN_DATABASE(dq, db) {
		FMResultSet* rs = [db executeQuery:@"select description from uti where type_identifier = ?", inUTI];
		if ([rs next])
			retval = (CFStringRef) [[rs stringForColumnIndex:0] retain];
		[rs close];
	} LS_END_DATABASE;

	return retval;
}

Boolean
UTTypeIsDeclared(CFStringRef inUTI)
{
	if (inUTI == NULL)
		return FALSE;

	LSDatabaseRef dq = getDatabaseQueue();
	if (!dq)
		return FALSE;

	__block Boolean retval = FALSE;
	LS_IN_DATABASE(dq, db) {
		retval = declaredInDatabase(db, (NSString*) inUTI);
	} LS_END_DATABASE;

	return retval;
}

Boolean
UTTypeIsDynamic(CFStringRef inUTI)
{
	return inUTI != NULL && isDynamicIdentifier((NSString*) inUTI);
}

// The declaration of a type in the registry, or NULL when it has none
static CFDictionaryRef copyDeclarationLocked(FMDatabase* db, NSString* uti)
{
	FMResultSet* rs = [db executeQuery:@"select id, description from uti where type_identifier = ?", uti];
	if (![rs next])
	{
		[rs close];
		return NULL;
	}

	NSMutableDictionary* dict = [[NSMutableDictionary alloc] initWithCapacity: 5];
	NSNumber* utiId = [NSNumber numberWithInt: [rs intForColumn:@"id"]];

	[dict setObject: uti forKey: (NSString*) kUTTypeIdentifierKey];
	NSString* description = [rs stringForColumn:@"description"];
	if (description != nil) // a type without a description has no such key
		[dict setObject: description forKey: (NSString*) kUTTypeDescriptionKey];
	[rs close];

	NSMutableArray* conformsTo = [[NSMutableArray alloc] initWithCapacity:0];
	rs = [db executeQuery:@"select conforms_to from uti_conforms where uti = ? order by id", utiId];

	while ([rs next])
		[conformsTo addObject: [rs stringForColumnIndex:0]];

	[rs close];
	[dict setObject: conformsTo forKey: (NSString*) kUTTypeConformsToKey];
	[conformsTo release];

	// Every tag class maps to the list of its values, in declaration order.
	NSMutableDictionary* tags = [[NSMutableDictionary alloc] initWithCapacity:0];
	rs = [db executeQuery:@"select tag, value from uti_tag where uti = ? order by id", utiId];

	while ([rs next])
	{
		NSString* tagClass = [rs stringForColumn:@"tag"];
		NSMutableArray* values = [tags objectForKey: tagClass];
		if (values == nil)
		{
			values = [NSMutableArray array];
			[tags setObject: values forKey: tagClass];
		}
		[values addObject: [rs stringForColumn:@"value"]];
	}

	[rs close];
	[dict setObject: tags forKey: (NSString*) kUTTypeTagSpecificationKey];
	[tags release];

	NSMutableArray* icons = [[NSMutableArray alloc] initWithCapacity:0];
	rs = [db executeQuery:@"select file from uti_icon where uti = ? order by id", utiId];

	while ([rs next])
		[icons addObject: [rs stringForColumnIndex:0]];

	[rs close];
	[dict setObject: icons forKey: @"UTTypeIconFiles"];
	[icons release];

	CFDictionaryRef declaration = (CFDictionaryRef) [[NSDictionary alloc] initWithDictionary:dict copyItems:YES];
	[dict release];
	return declaration;
}

_Nullable CFDictionaryRef
UTTypeCopyDeclaration(CFStringRef inUTI)
{
	if (inUTI == NULL)
		return NULL;

	LSDatabaseRef dq = getDatabaseQueue();
	if (!dq)
		return NULL;

	__block CFDictionaryRef retval = NULL;
	LS_IN_DATABASE(dq, db) {
		retval = copyDeclarationLocked(db, (NSString*) inUTI);
	} LS_END_DATABASE;

	return retval;
}

// The identifiers _UTTypeGetStatus accepts: two or more components separated by single dots, each starting with an ASCII
// letter or digit and continuing with letters, digits and hyphens.
static BOOL hasStatusIdentifierSyntax(NSString* uti)
{
	NSUInteger length = [uti length];
	BOOL componentStart = YES;
	NSUInteger components = 1;

	if (length == 0)
		return NO;
	for (NSUInteger i = 0; i < length; i++)
	{
		unichar c = [uti characterAtIndex: i];
		BOOL alnum = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');

		if (c == '.')
		{
			if (componentStart)
				return NO;
			componentStart = YES;
			components++;
		}
		else if (alnum || (c == '-' && !componentStart))
			componentStart = NO;
		else
			return NO;
	}
	return !componentStart && components >= 2;
}

// QUIRK: _UTTypeGetStatus answers -1 for NULL and for any string that is not a valid identifier ("public", "dyn.",
// "a_b.c", "public.jpeg "), 2 for a valid identifier whose first component is "dyn" (any case), 1 for a declared type
// (compared without regard to case) and 0 for a valid identifier nobody declared. Not documented (private function).
// Evidence: black-box observation on macOS 26.7.3 (tier 2, probes lsdetail, ls2 and ls3 of round r12b).
// Test: launchservices_lspriv_symbols (test_quirk_uttype_status)
long _UTTypeGetStatus(CFStringRef inUTI)
{
	if (inUTI == NULL || !hasStatusIdentifierSyntax((NSString*) inUTI))
		return -1;

	NSString* uti = (NSString*) inUTI;
	if ([uti length] > [kDynamicPrefix length] && [uti compare: kDynamicPrefix options: NSCaseInsensitiveSearch
		range: NSMakeRange(0, [kDynamicPrefix length])] == NSOrderedSame)
		return 2;

	LSDatabaseRef dq = getDatabaseQueue();
	if (!dq)
		return 0;

	__block BOOL declared = NO;
	LS_IN_DATABASE(dq, db) {
		FMResultSet* rs = [db executeQuery: @"select 1 from uti where type_identifier = ? collate nocase", uti];
		declared = [rs next];
		[rs close];
	} LS_END_DATABASE;
	return declared ? 1 : 0;
}

_Nullable CFURLRef
UTTypeCopyDeclaringBundleURL(CFStringRef inUTI)
{
	if (inUTI == NULL)
		return NULL;

	LSDatabaseRef dq = getDatabaseQueue();
	if (!dq)
		return NULL;

	__block CFURLRef retval = NULL;
	LS_IN_DATABASE(dq, db) {
		FMResultSet* rs = [db executeQuery:@"select B.path from uti inner join bundle B on B.id=uti.bundle where type_identifier = ?", inUTI];
		if ([rs next])
			retval = CFURLCreateWithFileSystemPath(NULL, (CFStringRef) [rs stringForColumnIndex:0], kCFURLPOSIXPathStyle, TRUE);
		[rs close];
	} LS_END_DATABASE;

	return retval;
}

CFArrayRef
UTTypeCopyParentIdentifiers(CFStringRef inUTI)
{
	if (inUTI == NULL)
		return NULL;

	LSDatabaseRef dq = getDatabaseQueue();
	if (!dq)
		return NULL;

	__block NSArray* retval = nil;
	LS_IN_DATABASE(dq, db) {
		retval = [[NSArray alloc] initWithArray: directParents(db, (NSString*) inUTI)];
	} LS_END_DATABASE;

	return (CFArrayRef) retval;
}

CFStringRef
UTCreateStringForOSType(OSType inOSType)
{
	char buf[5];
	int pos = 0;
	int shift = 24;

	do
	{
		buf[pos++] = (inOSType >> shift) & 0xff;
		shift -= 8;
	}
	while (shift >= 0);
	buf[pos] = '\0';

	return CFStringCreateWithCString(NULL, buf, kCFStringEncodingASCII);
}

OSType
UTGetOSTypeFromString(CFStringRef inString)
{
	if (!inString)
		return 0;
	if (CFStringGetLength(inString) > 4)
		return 0;

	CFIndex length = CFStringGetLength(inString);
	UniChar str[4];
	CFStringGetCharacters(inString, CFRangeMake(0, length), str);
	OSType retval = 0;

	for (int i = 0; i < 4; i++)
	{
		retval <<= 8;
		if (i < length)
			retval |= ((UInt32) str[i]) & 0xff;
	}

	return retval;
}

// The file of a declared icon name inside a bundle: icon names in Info.plist are relative to the bundle's
// resources, and a name without an extension means an icns file.
static NSString* existingIconInBundle(NSString* bundlePath, NSString* iconName)
{
	if (bundlePath == nil || [iconName length] == 0)
		return nil;

	if ([[iconName pathExtension] length] == 0)
		iconName = [iconName stringByAppendingPathExtension: @"icns"];

	NSString* file = [[bundlePath stringByAppendingPathComponent: @"Contents/Resources"] stringByAppendingPathComponent: iconName];
	return access([file fileSystemRepresentation], R_OK) == 0 ? file : nil;
}

// The icon an application declares for a document type with CFBundleDocumentTypes: the one of the application
// the user chose as handler (when there is one), otherwise by handler rank. Types matched by LSItemContentTypes
// come before types matched by the older filename-extension lists.
static NSString* documentTypeIconLocked(FMDatabase* db, NSString* uti, NSString* preferredBundleId)
{
	NSString* const kRankOrder = @" order by case when B.bundle_id = ? then 0 else 1 end,"
		@" case when AD.rank='Owner' then 1 when AD.rank='Default' then 2 when AD.rank='Alternate' then 3 else 5 end, AD.id";
	NSString* const kSelect = @"select B.path, AD.icon from app_doc AD inner join bundle B on B.id = AD.bundle";
	NSString* const kHasIcon = @" and AD.icon is not null and AD.icon != '' and B.package_type = 'APPL'";
	NSString* bundleId = preferredBundleId ?: @"";

	FMResultSet* rs = [db executeQuery: [NSString stringWithFormat:
		@"%@ inner join app_doc_uti AU on AU.doc = AD.id where AU.uti = ?%@%@", kSelect, kHasIcon, kRankOrder], uti, bundleId];
	while ([rs next])
	{
		NSString* file = existingIconInBundle([rs stringForColumnIndex: 0], [rs stringForColumnIndex: 1]);
		if (file != nil)
		{
			[rs close];
			return file;
		}
	}
	[rs close];

	for (NSString* extension in tagValuesLocked(db, uti, @"public.filename-extension"))
	{
		rs = [db executeQuery: [NSString stringWithFormat:
			@"%@ inner join app_doc_extension AE on AE.doc = AD.id where AE.extension = ? collate nocase%@%@",
			kSelect, kHasIcon, kRankOrder], extension, bundleId];
		while ([rs next])
		{
			NSString* file = existingIconInBundle([rs stringForColumnIndex: 0], [rs stringForColumnIndex: 1]);
			if (file != nil)
			{
				[rs close];
				return file;
			}
		}
		[rs close];
	}
	return nil;
}

CFURLRef
_LSCopyIconURLForContentType(CFStringRef inUTI)
{
	if (inUTI == NULL)
		return NULL;

	LSDatabaseRef dq = getDatabaseQueue();
	if (!dq)
		return NULL;

	// The application the user picked for the type, if any, takes precedence over the declared handler ranks.
	CFStringRef preferred = LSCopyDefaultRoleHandlerForContentType(inUTI, kLSRolesAll);

	__block NSString* iconFile = nil;
	LS_IN_DATABASE(dq, db) {
		// The icon of the type's own declaration comes first.
		FMResultSet* rs = [db executeQuery: @"select B.path, UI.file from uti inner join uti_icon UI on UI.uti = uti.id "
			@"inner join bundle B on B.id = uti.bundle where uti.type_identifier = ? order by UI.id", (NSString*) inUTI];
		while ([rs next])
		{
			iconFile = existingIconInBundle([rs stringForColumnIndex: 0], [rs stringForColumnIndex: 1]);
			if (iconFile != nil)
				break;
		}
		[rs close];

		if (iconFile == nil)
			iconFile = documentTypeIconLocked(db, (NSString*) inUTI, (NSString*) preferred);
		[iconFile retain];
	} LS_END_DATABASE;

	if (preferred != NULL)
		CFRelease(preferred);

	CFURLRef url = NULL;
	if (iconFile != nil)
		url = (CFURLRef) [[NSURL alloc] initFileURLWithPath: iconFile isDirectory: NO];
	[iconFile release];
	return url;
}
