/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <EmailAddressing/EmailAddressing.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "EmailAddressing.m must be compiled with MRC (-fno-objc-arc)"
#endif

/* GUESS: presence-only in Rung 4 probe; return NULL without modifying errno. */
EMAILADDRESSING_EXPORT void *EAAddressComment(void)
{
	return NULL;
}

static inline void EmailAddressingForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define EA_FWD_CLASS(Cls) \
	EMAILADDRESSING_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { EmailAddressingForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { EmailAddressingForwardInvocation(self, inv); } \
	@end

EA_FWD_CLASS(EAEmailAddressGenerator)
EA_FWD_CLASS(EAEmailAddressLists)
EA_FWD_CLASS(EAEmailAddressParser)
EA_FWD_CLASS(EAEmailAddressSet)
EA_FWD_CLASS(_EAEmailAddress)
EA_FWD_CLASS(_EAEmailAddressSetEnumerator)

#undef EA_FWD_CLASS

static NSString *stripRFC5322Comments(NSString *input)
{
	NSUInteger len = [input length];
	NSMutableString *out = nil;
	BOOL inQuote = NO;
	BOOL escaped = NO;
	NSUInteger commentDepth = 0;
	NSUInteger spanStart = 0;

	for (NSUInteger i = 0; i < len; ++i) {
		unichar ch = [input characterAtIndex:i];
		if (escaped) {
			escaped = NO;
			continue;
		}
		if (ch == '\\' && (inQuote || commentDepth > 0)) {
			escaped = YES;
			continue;
		}
		if (commentDepth == 0 && ch == '"') {
			inQuote = !inQuote;
			continue;
		}
		if (!inQuote) {
			if (ch == '(') {
				if (commentDepth == 0) {
					if (out == nil) {
						out = [NSMutableString stringWithCapacity:len];
					}
					if (i > spanStart) {
						[out appendString:[input substringWithRange:NSMakeRange(spanStart, i - spanStart)]];
					}
				}
				++commentDepth;
				continue;
			}
			if (ch == ')' && commentDepth > 0) {
				--commentDepth;
				if (commentDepth == 0) {
					spanStart = i + 1;
				}
				continue;
			}
		}
	}
	if (out == nil) {
		return input;
	}
	if (commentDepth == 0 && spanStart < len) {
		[out appendString:[input substringWithRange:NSMakeRange(spanStart, len - spanStart)]];
	}
	return out;
}

static NSString *uncommentedAndTrimmed(NSString *text)
{
	return [stripRFC5322Comments(text) stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
}

// Full-width and small "," ";" ":", the ideographic comma, and characters of no width or that reorder text. In a name
// they are only text.
static BOOL isHiddenOrLookalikeSeparator(unichar c)
{
	return c == 0xff0c || c == 0xff1b || c == 0xff1a || c == 0x3001 || (c >= 0xfe50 && c <= 0xfe55) ||
		c == 0x00ad || c == 0x061c || (c >= 0x200b && c <= 0x200f) || (c >= 0x202a && c <= 0x202e) || (c >= 0x2060 && c <= 0x206f) || c == 0xfeff;
}

// Where a comment may stand in an address without joining what is on its two sides.
static BOOL isCommentBoundary(unichar c)
{
	return [[NSCharacterSet whitespaceAndNewlineCharacterSet] characterIsMember:c] || (c < 0x80 && strchr("@.<>,;:\"[]", c));
}

static NSString *lowercasedASCII(NSString *text)
{
	NSMutableString *lower = [NSMutableString stringWithString:text];
	for (NSUInteger i = 0; i < lower.length; ++i) {
		unichar c = [lower characterAtIndex:i];
		if (c >= 'A' && c <= 'Z') [lower replaceCharactersInRange:NSMakeRange(i, 1) withString:[NSString stringWithFormat:@"%c", c - 'A' + 'a']];
	}
	return lower;
}

// Whether the text, with the address in the angle brackets at angle or without them (NSNotFound), can hold one address only.
// Quoted text and comments are not looked into, and both must be closed. Elsewhere: no stray ")", no full-width angle
// bracket, no ":" outside "[...]"; before "<" no comma, semicolon or angle bracket; after ">" only white space. From "<" on (everywhere without one): no character of
// isHiddenOrLookalikeSeparator, and no comment that joins two parts. One "," or ";" may end the text: its index is put in *separator.
// QUIRK: a name that holds an "@" does not make a second address, the one in the angle brackets is taken:
// "bob@x.org <ann@x.org>" and "a@x.org Bob <b@x.org>" give ann@x.org and b@x.org. Not documented. Evidence: black-box
// observation of the public MEEmailAddress on macOS 27.3 (tier 2), which gives none if such a name also holds a line
// break or "[". A name with an "@" and a character of isHiddenOrLookalikeSeparator is still refused, unlike there,
// unless all of the name is the address itself. Tests: emailcore.m and mailkit.m.
static BOOL isAloneInText(NSString *full, NSRange angle, NSUInteger *separator)
{
	BOOL quoted = NO, escaped = NO, literal = NO, atBefore = NO, doubtBefore = NO;
	NSUInteger depth = 0, comment = 0;
	*separator = NSNotFound;
	for (NSUInteger i = 0; i < full.length; ++i) {
		unichar c = [full characterAtIndex:i];
		if (escaped) { escaped = NO; continue; }
		if (c == '\\' && (quoted || depth)) { escaped = YES; continue; }
		BOOL inAddress = angle.location == NSNotFound || i > angle.location;
		if (!depth && inAddress && isHiddenOrLookalikeSeparator(c)) return NO;
		if (quoted) { quoted = c != '"'; continue; }
		if (depth) {
			if (c == '(') ++depth;
			else if (c == ')' && --depth == 0 && comment > 0 && i + 1 < full.length &&
				(angle.location == NSNotFound || comment > angle.location) &&
				!isCommentBoundary([full characterAtIndex:comment - 1]) && !isCommentBoundary([full characterAtIndex:i + 1])) return NO;
			continue;
		}
		if (c == '(') { depth = 1; comment = i; continue; }
		BOOL space = [[NSCharacterSet whitespaceAndNewlineCharacterSet] characterIsMember:c];
		if (*separator != NSNotFound && !space) return NO;
		if (c == ')' || c == 0xff1c || c == 0xff1e || (c == ':' && !literal)) return NO;
		BOOL before = angle.location != NSNotFound && i < angle.location;
		BOOL after = angle.location != NSNotFound && i >= NSMaxRange(angle);
		if (c == '"') {
			if (after) return NO;
			quoted = YES;
		} else if (c == '[' || c == ']') {
			if (after) return NO;
			if (before) doubtBefore = YES;
			literal = c == '[';
		} else if (c == ',' || c == ';') {
			if (before) return NO;
			if (after || angle.location == NSNotFound) *separator = i;
		} else if (before) {
			if (c == '<' || c == '>') return NO;
			if (c == '@' || c == 0xff20) atBefore = YES;
			if (c == '\r' || c == '\n' || isHiddenOrLookalikeSeparator(c)) doubtBefore = YES;
		} else if (after && !space) {
			return NO;
		}
	}
	if (quoted || escaped || depth || literal) return NO;
	return !atBefore || !doubtBefore || [lowercasedASCII(uncommentedAndTrimmed([full substringToIndex:angle.location]))
		isEqualToString:lowercasedASCII(uncommentedAndTrimmed([full substringWithRange:NSMakeRange(angle.location + 1, angle.length - 2)]))];
}

/* GUESS: RFC 5322 addr-spec and domain extraction; PROVENANCE.md says why. */
@implementation EAEmailAddressParser (Parsing)
+ (NSRange)angleRangeInFullAddress:(NSString *)fullAddress
{
	NSUInteger len = [fullAddress length];
	BOOL inQuote = NO;
	BOOL escaped = NO;
	NSUInteger commentDepth = 0;
	NSUInteger openAngle = NSNotFound;
	NSUInteger lastStart = NSNotFound;
	NSUInteger lastEnd = NSNotFound;

	for (NSUInteger i = 0; i < len; ++i) {
		unichar ch = [fullAddress characterAtIndex:i];
		if (escaped) {
			escaped = NO;
			continue;
		}
		if (ch == '\\' && (inQuote || commentDepth > 0)) {
			escaped = YES;
			continue;
		}
		if (commentDepth == 0 && ch == '"') {
			inQuote = !inQuote;
			continue;
		}
		if (!inQuote) {
			if (ch == '(') {
				++commentDepth;
				continue;
			}
			if (ch == ')' && commentDepth > 0) {
				--commentDepth;
				continue;
			}
			if (commentDepth == 0) {
				if (ch == '<') {
					openAngle = i;
				} else if (ch == '>' && openAngle != NSNotFound) {
					lastStart = openAngle + 1;
					lastEnd = i;
					openAngle = NSNotFound;
				}
			}
		}
	}

	return lastStart != NSNotFound ? NSMakeRange(lastStart - 1, lastEnd - lastStart + 2) : NSMakeRange(NSNotFound, 0);
}

+ (NSString *)singleAddressPartOfFullAddress:(NSString *)fullAddress
{
	if (fullAddress == nil) return nil;
	NSRange angle = [self angleRangeInFullAddress:fullAddress];
	NSUInteger separator;
	if (!isAloneInText(fullAddress, angle, &separator)) return nil;
	if (angle.location != NSNotFound) return [fullAddress substringWithRange:NSMakeRange(angle.location + 1, angle.length - 2)];
	if (separator == NSNotFound) return fullAddress;
	return [fullAddress stringByReplacingCharactersInRange:NSMakeRange(separator, 1) withString:@""];
}

+ (NSString *)rawAddressFromFullAddress:(NSString *)fullAddress
{
	if (fullAddress == nil) {
		return nil;
	}
	NSRange angle = [self angleRangeInFullAddress:fullAddress];
	NSString *candidate = (angle.location != NSNotFound)
		? [fullAddress substringWithRange:NSMakeRange(angle.location + 1, angle.length - 2)]
		: fullAddress;
	NSString *uncommented = stripRFC5322Comments(candidate);
	NSString *trimmed = [uncommented stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
	return [trimmed length] > 0 ? trimmed : nil;
}

+ (NSString *)addressDomainFromAddress:(NSString *)address
{
	NSString *raw = [self rawAddressFromFullAddress:address];
	if (raw == nil) {
		return nil;
	}
	NSUInteger len = [raw length];
	BOOL inQuote = NO;
	BOOL escaped = NO;
	NSUInteger atIndex = NSNotFound;

	for (NSUInteger i = 0; i < len; ++i) {
		unichar ch = [raw characterAtIndex:i];
		if (escaped) {
			escaped = NO;
			continue;
		}
		if (ch == '\\' && inQuote) {
			escaped = YES;
			continue;
		}
		if (ch == '"') {
			inQuote = !inQuote;
			continue;
		}
		if (!inQuote && ch == '@') {
			if (atIndex != NSNotFound) {
				return nil;
			}
			atIndex = i;
		}
	}

	if (atIndex == NSNotFound || atIndex == 0 || atIndex + 1 >= len) {
		return nil;
	}
	NSCharacterSet *ws = [NSCharacterSet whitespaceAndNewlineCharacterSet];
	NSString *domain = [[raw substringFromIndex:atIndex + 1] stringByTrimmingCharactersInSet:ws];
	if ([domain length] == 0 || [domain rangeOfCharacterFromSet:ws].location != NSNotFound) {
		return nil;
	}
	return domain;
}
@end
