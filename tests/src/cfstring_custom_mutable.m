// Copyright (C) 2026 Lubos Dolezel
// The CFMutableString calls on mutable strings that aren't CoreFoundation's own: a subclass of NSMutableString with
// the documented primitives only, and the string of an attributed string, which keeps its attributes in step.
#import <Foundation/Foundation.h>

@interface Own : NSMutableString { NSMutableString *_s; } @end
@implementation Own
- (instancetype)initWithString:(NSString *)s { if ((self = [super init])) _s = [[NSMutableString alloc] initWithString:s]; return self; }
- (NSUInteger)length { return [_s length]; }
- (unichar)characterAtIndex:(NSUInteger)i { return [_s characterAtIndex:i]; }
- (void)getCharacters:(unichar *)b range:(NSRange)r { [_s getCharacters:b range:r]; }
- (void)replaceCharactersInRange:(NSRange)r withString:(NSString *)t { [_s replaceCharactersInRange:r withString:t]; }
@end

static int bad;
static void check(NSString *what, NSString *got, NSString *want)
{
	if (![got isEqualToString:want]) { bad++; printf("FAIL %s: \"%s\" instead of \"%s\"\n", [what UTF8String], [got UTF8String], [want UTF8String]); }
}

static NSMutableString *make(int kind, NSString *s)
{
	if (kind == 0) return [[Own alloc] initWithString:s];
	static NSMutableAttributedString *a;
	a = [[NSMutableAttributedString alloc] initWithString:s attributes:@{ @"k": @1 }];
	return [a mutableString];
}

int main(int argc, char **argv)
{
	// macOS 26.7.3 leaves such a string as it is in these four; Darling does what their documentation says.
	BOOL documented = argc < 2 || strcmp(argv[1], "macos");
	@autoreleasepool {
		for (int k = 0; k < 2; k++) {
			NSString *n = k ? @"attributed" : @"subclass";
#define T(name, start, want, ...) do { NSMutableString *s = make(k, start); CFMutableStringRef m = (__bridge CFMutableStringRef)s; \
	@try { __VA_ARGS__; check([n stringByAppendingString:@" " name], s, want); } @catch (NSException *e) { bad++; printf("FAIL %s %s: %s\n", [n UTF8String], [name UTF8String], [[e reason] UTF8String]); } } while (0)
			T(@"trim ws", @" \t\n a b \n\u00a0", @"a b", CFStringTrimWhitespace(m));
			T(@"trim ws nothing", @"ab", @"ab", CFStringTrimWhitespace(m));
			T(@"trim ws all", @" \n ", @"", CFStringTrimWhitespace(m));
			T(@"trim ws empty", @"", @"", CFStringTrimWhitespace(m));
			T(@"trim", @"xyxyaxyxy", @"a", CFStringTrim(m, CFSTR("xy")));
			T(@"lower", @"AbÉ", @"abé", CFStringLowercase(m, NULL));
			T(@"upper", @"abéß", @"ABÉSS", CFStringUppercase(m, NULL));
			T(@"capitalize", @"ab cd", @"Ab Cd", CFStringCapitalize(m, NULL));
			T(@"pad", @"ab", @"abxyx", CFStringPad(m, CFSTR("xy"), 5, 0));
			T(@"pad shorter", @"abcdef", @"abc", CFStringPad(m, CFSTR("xy"), 3, 0));
			T(@"normalize D", @"\u00e9", @"e\u0301", CFStringNormalize(m, kCFStringNormalizationFormD));
			T(@"normalize C", @"e\u0301", @"\u00e9", CFStringNormalize(m, kCFStringNormalizationFormC));
			if (documented) T(@"fold", @"É", @"e", CFStringFold(m, kCFCompareCaseInsensitive | kCFCompareDiacriticInsensitive, NULL));
			T(@"transform", @"é", @"e", CFStringTransform(m, NULL, kCFStringTransformStripCombiningMarks, false));
			T(@"append", @"a", @"abc", CFStringAppend(m, CFSTR("bc")));
			T(@"append chars", @"a", @"abc", UniChar c[] = { 'b', 'c' }; CFStringAppendCharacters(m, c, 2));
			if (documented) T(@"append c string", @"a", @"abc", CFStringAppendCString(m, "bc", kCFStringEncodingUTF8));
			if (documented) T(@"append pascal", @"a", @"abc", CFStringAppendPascalString(m, (ConstStr255Param)"\2bc", kCFStringEncodingMacRoman));
			if (documented) T(@"append format", @"a", @"a7", CFStringAppendFormat(m, NULL, CFSTR("%d"), 7));
			T(@"insert", @"ac", @"abc", CFStringInsert(m, 1, CFSTR("b")));
			T(@"delete", @"abc", @"ac", CFStringDelete(m, CFRangeMake(1, 1)));
			T(@"replace", @"abc", @"axc", CFStringReplace(m, CFRangeMake(1, 1), CFSTR("x")));
			T(@"replace all", @"abc", @"x", CFStringReplaceAll(m, CFSTR("x")));
			T(@"find and replace", @"abab", @"xbxb", check(@"count", [@(CFStringFindAndReplace(m, CFSTR("a"), CFSTR("x"), CFRangeMake(0, 4), 0)) description], @"2"));
			check([n stringByAppendingString:@" smallest encoding"], [@(CFStringGetSmallestEncoding((__bridge CFStringRef)make(k, @"é"))) description],
			      [@(CFStringGetSmallestEncoding(CFSTR("\u00e9"))) description]);
		}
		// attributes stay with their characters
		NSMutableAttributedString *a = [[NSMutableAttributedString alloc] initWithString:@"  ab  " attributes:@{ @"k": @1 }];
		[a addAttribute:@"b" value:@2 range:NSMakeRange(3, 1)];
		CFStringTrimWhitespace((__bridge CFMutableStringRef)[a mutableString]);
		NSRange r = NSMakeRange(9, 9);
		if ([a length] != 2 || ![[a attribute:@"b" atIndex:1 effectiveRange:&r] isEqual:@2] || r.location != 1 || r.length != 1) { bad++; printf("FAIL attributes: %s\n", [[a description] UTF8String]); }
	}
	@autoreleasepool {
		// a change of case replaces the whole text, which then has the attributes of its first character
		NSMutableAttributedString *a = [[NSMutableAttributedString alloc] initWithString:@"ABC"];
		[a addAttribute:@"i" value:@1 range:NSMakeRange(0, 1)];
		CFStringLowercase((__bridge CFMutableStringRef)[a mutableString], NULL);
		if (![[a string] isEqualToString:@"abc"] || ![[a attribute:@"i" atIndex:2 effectiveRange:NULL] isEqual:@1]) { bad++; puts("FAIL attributes after lowercase"); }
	}
	puts(bad ? "FAIL" : "PASS");
	return bad != 0;
}
