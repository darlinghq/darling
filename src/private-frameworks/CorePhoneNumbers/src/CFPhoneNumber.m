// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <CoreFoundation/CFRuntime.h>
#import <dispatch/dispatch.h>

#define EXPORT __attribute__((visibility("default")))

// The styles of CFPhoneNumberCreateString
enum {
	kStyleUnformatted = 0,
	kStyleFormatted = 1,
	kStyleInternationalUnformatted = 2,
	kStyleInternationalFormatted = 3,
};

typedef struct {
	CFRuntimeBase base;
	CFStringRef number;
	CFStringRef country;
} PhoneNumber;

typedef const PhoneNumber *CFPhoneNumberRef;

// The parts of a number: #31# (415) 555-2671 x12,,99 has the service code #31#, the digits 4155552671, the extension x12
// and the pause ,,99.
typedef struct {
	NSString *service, *digits, *extension, *pause;
} Parts;

// ITU-T E.164 country calling codes. A code that several countries share stands for one of them.
static const char callingCodes[] =
	"1us 7ru 20eg 27za 30gr 31nl 32be 33fr 34es 36hu 39it 40ro 41ch 43at 44gb 45dk 46se 47no 48pl 49de 51pe 52mx 53cu 54ar "
	"55br 56cl 57co 58ve 60my 61au 62id 63ph 64nz 65sg 66th 81jp 82kr 84vn 86cn 90tr 91in 92pk 93af 94lk 95mm 98ir 211ss "
	"212ma 213dz 216tn 218ly 220gm 221sn 222mr 223ml 224gn 225ci 226bf 227ne 228tg 229bj 230mu 231lr 232sl 233gh 234ng "
	"235td 236cf 237cm 238cv 239st 240gq 241ga 242cg 243cd 244ao 245gw 246io 247ac 248sc 249sd 250rw 251et 252so 253dj 254ke "
	"255tz 256ug 257bi 258mz 260zm 261mg 262re 263zw 264na 265mw 266ls 267bw 268sz 269km 290sh 291er 297aw 298fo 299gl "
	"350gi 351pt 352lu 353ie 354is 355al 356mt 357cy 358fi 359bg 370lt 371lv 372ee 373md 374am 375by 376ad 377mc 378sm "
	"379va 380ua 381rs 382me 383xk 385hr 386si 387ba 389mk 420cz 421sk 423li 500fk 501bz 502gt 503sv 504hn 505ni 506cr "
	"507pa 508pm 509ht 590gp 591bo 592gy 593ec 594gf 595py 596mq 597sr 598uy 599cw 670tl 672nf 673bn 674nr 675pg 676to "
	"677sb 678vu 679fj 680pw 681wf 682ck 683nu 685ws 686ki 687nc 688tv 689pf 690tk 691fm 692mh 850kp 852hk 853mo 855kh "
	"856la 880bd 886tw 960mv 961lb 962jo 963sy 964iq 965kw 966sa 967ye 968om 970ps 971ae 972il 973bh 974qa 975bt 976mn "
	"977np 992tj 993tm 994az 995ge 996kg 998uz ";

static NSArray *groups(NSString *number)
{
	NSMutableCharacterSet *kept = [NSMutableCharacterSet alphanumericCharacterSet];
	[kept addCharactersInString:@"+*#,;"];
	return [number componentsSeparatedByCharactersInSet:[kept invertedSet]];
}

static NSString *unformatted(NSString *number)
{
	return [groups(number) componentsJoinedByString:@""];
}

static BOOL allDigits(NSString *text)
{
	for (NSUInteger i = 0; i < text.length; i++) {
		unichar c = [text characterAtIndex:i];
		if (c < '0' || c > '9') return NO;
	}
	return YES;
}

static BOOL isNorthAmerican(NSString *country)
{
	return [country isEqualToString:@"us"] || [country isEqualToString:@"ca"];
}

static Parts split(NSString *number)
{
	Parts parts = { @"", unformatted(number), @"", @"" };

	NSRange pause = [parts.digits rangeOfCharacterFromSet:[NSCharacterSet characterSetWithCharactersInString:@",;"]];
	if (pause.location != NSNotFound) {
		parts.pause = [parts.digits substringFromIndex:pause.location];
		parts.digits = [parts.digits substringToIndex:pause.location];
	}
	NSRange service = [parts.digits rangeOfString:@"^(#[0-9]+#|\\*[0-9]{2})(?=.)" options:NSRegularExpressionSearch];
	if (service.location != NSNotFound) {
		parts.service = [parts.digits substringWithRange:service];
		parts.digits = [parts.digits substringFromIndex:NSMaxRange(service)];
	}
	// An extension is recognized only after a number with an area code.
	NSRange complete = [parts.digits rangeOfString:@"^(\\+?1)?[0-9]{10}(?=x[0-9]*$)" options:NSRegularExpressionSearch];
	if (complete.location != NSNotFound) {
		parts.extension = [parts.digits substringFromIndex:NSMaxRange(complete)];
		parts.digits = [parts.digits substringWithRange:complete];
	}
	return parts;
}

// 555-1234 or, with an area code, (415) 555-2671. Also formats the beginning of a number, as while it is typed.
// Gives nil when the text has no such format.
static NSString *formatNorthAmerican(NSString *number, BOOL needsAreaCode)
{
	NSUInteger length = number.length;
	NSString *area = @"";

	if (!length || length > 10) return nil;
	if (needsAreaCode || length > 7) {
		// 1 (4  ) while the area code is typed
		if (length < 3) number = [number stringByPaddingToLength:3 withString:@" " startingAtIndex:0];
		else if (!allDigits([number substringToIndex:3])) return nil;
		area = [NSString stringWithFormat:@"(%@)", [number substringToIndex:3]];
		number = [number substringFromIndex:3];
		if (!number.length) return area;
		area = [area stringByAppendingString:@" "];
	}
	if (number.length > 3 && allDigits([number substringToIndex:3]))
		number = [NSString stringWithFormat:@"%@-%@", [number substringToIndex:3], [number substringFromIndex:3]];
	return [area stringByAppendingString:number];
}

// macOS knows the formats of all countries, also after 011. Here the numbers of other countries that begin with + only get
// single spaces between their groups, and the rest lose their spaces and punctuation.
static NSString *format(NSString *number, NSString *country)
{
	NSString *plain = unformatted(number);
	if ([plain hasPrefix:@"+"] && ![plain hasPrefix:@"+1"]) {
		NSPredicate *notEmpty = [NSPredicate predicateWithFormat:@"length > 0"];
		return [[groups(number) filteredArrayUsingPredicate:notEmpty] componentsJoinedByString:@" "];
	}

	Parts parts = split(number);
	NSString *trunk = nil, *formatted = nil;
	if ([parts.digits hasPrefix:@"+1"]) trunk = @"+1";
	else if (isNorthAmerican(country) && [parts.digits hasPrefix:@"1"]) trunk = @"1";

	if (trunk) {
		formatted = formatNorthAmerican([parts.digits substringFromIndex:trunk.length], YES);
		if (formatted) formatted = [NSString stringWithFormat:@"%@ %@", trunk, formatted];
	} else if (isNorthAmerican(country) && ![parts.digits hasPrefix:@"0"]) {
		formatted = formatNorthAmerican(parts.digits, NO);
	}
	return [NSString stringWithFormat:@"%@%@%@%@%@%@", parts.service, parts.service.length ? @" " : @"",
		formatted ?: parts.digits, parts.extension.length ? @" " : @"", parts.extension, parts.pause];
}

// The digits on the keys of a telephone: 1800FLOWERS is 18003569377.
static NSString *keypadDigits(NSString *number)
{
	static const char keys[] = "22233344455566677778889999";
	NSMutableString *digits = [NSMutableString string];
	for (NSUInteger i = 0; i < number.length; i++) {
		unichar c = [number characterAtIndex:i];
		if (c >= 'a' && c <= 'z') c = keys[c - 'a'];
		else if (c >= 'A' && c <= 'Z') c = keys[c - 'A'];
		[digits appendFormat:@"%C", c];
	}
	return digits;
}

// The number with + and the calling code, without a service code, or nil when that is not known. macOS also knows the
// trunk prefixes of other countries, here their numbers need the + already.
static NSString *international(NSString *number, NSString *country)
{
	Parts parts = split(number);
	if (parts.extension.length) return nil;
	if (![parts.digits hasPrefix:@"+"]) {
		if (!isNorthAmerican(country)) return nil;
		parts.digits = keypadDigits(parts.digits);
		if (!allDigits(parts.digits)) return nil;
		if ([parts.digits hasPrefix:@"011"] && parts.digits.length > 3)
			parts.digits = [@"+" stringByAppendingString:[parts.digits substringFromIndex:3]];
		else if (parts.digits.length == 11 && [parts.digits hasPrefix:@"1"])
			parts.digits = [@"+" stringByAppendingString:parts.digits];
		else if (parts.digits.length == 10 && [parts.digits characterAtIndex:0] >= '2')
			parts.digits = [@"+1" stringByAppendingString:parts.digits];
		else return nil;
	} else if (![parts.digits hasPrefix:@"+1"]) {
		// QUIRK: macOS 26.7.3 keeps the letters after +1 only (run 52019593184 in PROVENANCE.md, tests/src/corephonenumbers.m).
		parts.digits = keypadDigits(parts.digits);
	}
	return [parts.digits stringByAppendingString:parts.pause];
}

// Two numbers are equal when they reach the same telephone: (415) 555-2671 in the US is +14155552671. Without an
// international form they need the same country, where the US and Canada count as one.
static NSString *key(CFPhoneNumberRef number)
{
	NSString *text = (NSString *)number->number, *country = (NSString *)number->country;
	NSString *result = international(text, country);
	if (result) return keypadDigits(result);

	result = unformatted(text);
	if (!result.length) return result;
	return [NSString stringWithFormat:@"%@ %@", isNorthAmerican(country) ? @"us" : country, result];
}

static void phoneNumberFinalize(CFTypeRef object)
{
	CFPhoneNumberRef number = object;
	if (number->number) CFRelease(number->number);
	if (number->country) CFRelease(number->country);
}

static Boolean phoneNumberEqual(CFTypeRef a, CFTypeRef b)
{
	@autoreleasepool {
		return [key(a) isEqualToString:key(b)];
	}
}

static CFHashCode phoneNumberHash(CFTypeRef object)
{
	@autoreleasepool {
		return key(object).hash;
	}
}

EXPORT CFStringRef CFPhoneNumberCreateString(CFAllocatorRef allocator, CFPhoneNumberRef number, CFIndex style)
{
	if (!number) return NULL;
	@autoreleasepool {
		NSString *text = (NSString *)number->number, *country = (NSString *)number->country, *result = nil;
		switch (style) {
		case kStyleInternationalUnformatted:
			result = international(text, country);
			break;
		case kStyleInternationalFormatted:
			result = international(text, country);
			// The text itself may have groups that the unformatted text does not have.
			if (result) result = format([unformatted(text) isEqualToString:result] ? text : result, country);
			break;
		// QUIRK: macOS 26.7.3 takes the styles 4 and 5 for 0 and 1 (run 52015790157 in PROVENANCE.md, tests/src/corephonenumbers.m).
		case kStyleFormatted:
		case 5:
			result = format(text, country);
			break;
		case kStyleUnformatted:
		case 4:
			result = unformatted(text);
			break;
		default:
			NSLog(@"CFPhoneNumberCreateString: unknown style %ld", (long)style);
		}
		return result ? CFStringCreateCopy(allocator, (CFStringRef)result) : NULL;
	}
}

EXPORT CFStringRef CFPhoneNumberCopyFormattedRepresentation(CFPhoneNumberRef number)
{
	return CFPhoneNumberCreateString(NULL, number, kStyleFormatted);
}

// For CommunicationsFilter. Not a name of macOS.
EXPORT CFStringRef _DarlingCFPhoneNumberGetCountry(CFPhoneNumberRef number)
{
	return number->country;
}

EXPORT CFStringRef CFPhoneNumberCopyUnformattedRepresentation(CFPhoneNumberRef number)
{
	return CFPhoneNumberCreateString(NULL, number, kStyleUnformatted);
}

static CFStringRef phoneNumberDescription(CFTypeRef object)
{
	return CFPhoneNumberCopyFormattedRepresentation(object);
}

static CFStringRef phoneNumberFormattingDescription(CFTypeRef object, CFDictionaryRef options)
{
	return CFPhoneNumberCopyFormattedRepresentation(object);
}

static const CFRuntimeClass phoneNumberClass = {
	.className = "CFPhoneNumber",
	.finalize = phoneNumberFinalize,
	.equal = phoneNumberEqual,
	.hash = phoneNumberHash,
	.copyFormattingDesc = phoneNumberFormattingDescription,
	.copyDebugDesc = phoneNumberDescription,
};

// Gives NULL without a number or without the ISO code of a country, in either case of the letters.
EXPORT CFPhoneNumberRef CFPhoneNumberCreate(CFAllocatorRef allocator, CFStringRef number, CFStringRef country)
{
	static CFTypeID type;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		type = _CFRuntimeRegisterClass(&phoneNumberClass);
	});

	@autoreleasepool {
		NSString *code = [(NSString *)country lowercaseString];
		if (!number || !code || ![[NSLocale ISOCountryCodes] containsObject:code.uppercaseString]) return NULL;

		PhoneNumber *result = (PhoneNumber *)_CFRuntimeCreateInstance(allocator, type, sizeof(PhoneNumber) - sizeof(CFRuntimeBase), NULL);
		if (!result) return NULL;
		result->number = CFStringCreateCopy(allocator, number);
		result->country = CFStringCreateCopy(allocator, (CFStringRef)code);
		if (!result->number || !result->country) {
			CFRelease(result);
			return NULL;
		}
		return result;
	}
}

// The country of the calling code of a number that begins with +
EXPORT CFStringRef PNCopyBestGuessCountryCodeForNumber(CFStringRef number)
{
	@autoreleasepool {
		const char *digits = unformatted((NSString *)number).UTF8String;
		if (!digits || *digits++ != '+') return NULL;
		for (const char *entry = callingCodes; *entry; entry = strchr(entry, ' ') + 1) {
			size_t length = strspn(entry, "0123456789");
			if (!strncmp(entry, digits, length))
				return CFStringCreateWithBytes(NULL, (const UInt8 *)entry + length, 2, kCFStringEncodingASCII, false);
		}
		return NULL;
	}
}
