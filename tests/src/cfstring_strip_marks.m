// Copyright (C) 2026 Lubos Dolezel
// What kCFStringTransformStripCombiningMarks and kCFStringTransformStripDiacritics leave of characters of several scripts.
#import <Foundation/Foundation.h>
static const char *expected[] = { // macOS 26.7.3
	"0 0  0: 1 {0,1} 0065",
	"0 0  1: 1 {0,2} 0065 0078",
	"0 0  2: 1 {0,2} 006e 0075",
	"0 0  3: 1 {0,1} 00f8",
	"0 0  4: 1 {0,1} 0142",
	"0 0  5: 1 {0,1} 05d1",
	"0 0  6: 1 {0,4} 0915 093f 0915 0915",
	"0 0  7: 1 {0,2} 304b 30cf",
	"0 0  8: 1 {0,1} ac01",
	"0 0  9: 1 {0,1} 0628",
	"0 0 10: 1 {0,2} 0061 20dd",
	"0 0 11: 1 {0,1} 0438",
	"0 0 12: 1 {0,1} 0065",
	"0 0 13: 1 {0,1} fb01",
	"0 0 14: 1 {0,2} 0061 0062",
	"0 0 15: 1 {0,0}",
	"0 0 16: 1 {0,0}",
	"0 0 17: 1 {0,0}",
	"0 0 18: 1 {0,1} 0041",
	"0 0 19: 1 {0,2} ff76 ff9e",
	"0 0 20: 1 {0,4} d834 dd57 d834 dd65",
	"0 1  0: 1 {0,1} 00e9",
	"0 1  1: 1 {0,2} 00e9 0078",
	"0 1  2: 1 {0,2} 00f1 00fc",
	"1 0  0: 1 {0,1} 0065",
	"1 0  1: 1 {0,2} 0065 0078",
	"1 0  2: 1 {0,2} 006e 0075",
	"1 0  3: 1 {0,1} 00f8",
	"1 0  4: 1 {0,1} 0142",
	"1 0  5: 1 {0,1} 05d1",
	"1 0  6: 1 {0,6} 0915 093f 0915 0941 0915 094d",
	"1 0  7: 1 {0,2} 304c 30d1",
	"1 0  8: 1 {0,1} ac01",
	"1 0  9: 1 {0,1} 0628",
	"1 0 10: 1 {0,2} 0061 20dd",
	"1 0 11: 1 {0,1} 0438",
	"1 0 12: 1 {0,1} 0065",
	"1 0 13: 1 {0,1} fb01",
	"1 0 14: 1 {0,2} 0061 0062",
	"1 0 15: 1 {0,0}",
	"1 0 16: 1 {0,0}",
	"1 0 17: 1 {0,0}",
	"1 0 18: 1 {0,1} 0041",
	"1 0 19: 1 {0,2} ff76 ff9e",
	"1 0 20: 1 {0,4} d834 dd57 d834 dd65",
	"1 1  0: 1 {0,1} 00e9",
	"1 1  1: 1 {0,2} 00e9 0078",
	"1 1  2: 1 {0,2} 00f1 00fc",
	"range {1,1} 00e9 0065 00e9",
};
static int line, bad;
static void check(NSString *got)
{
	if (line >= sizeof expected / sizeof *expected || strcmp([got UTF8String], expected[line])) { bad++; printf("FAIL %s\n  instead of %s\n", [got UTF8String], line < sizeof expected / sizeof *expected ? expected[line] : "-"); }
	line++;
}

int main(void)
{
	@autoreleasepool {
		NSString *in[] = { @"é", @"e\u0301x", @"ñü", @"ø", @"ł", @"\u05d1\u05b0\u05bc", @"\u0915\u093f\u0915\u0941\u0915\u094d", @"\u304c\u30d1", @"\uac01", @"\u0628\u064e", @"a\u20dd", @"\u0439", @"\u1ec7", @"\ufb01", @"ab", @"", @"\u0301", @"\u0344", @"\u212b", @"\uff76\uff9e", @"\U0001D15E" };
		CFStringRef t[] = { kCFStringTransformStripCombiningMarks, kCFStringTransformStripDiacritics };
		for (int k = 0; k < 2; k++) for (int rev = 0; rev < 2; rev++) for (unsigned i = 0; i < sizeof in / sizeof *in; i++) {
			if (rev && i > 2) break;
			NSMutableString *s = [in[i] mutableCopy];
			CFRange r = CFRangeMake(0, [s length]);
			Boolean ok = CFStringTransform((__bridge CFMutableStringRef)s, &r, t[k], rev);
			NSMutableString *o = [NSMutableString stringWithFormat:@"%d %d %2u: %d {%ld,%ld}", k, rev, i, ok, (long)r.location, (long)r.length];
			for (NSUInteger j = 0; j < [s length]; j++) [o appendFormat:@" %04x", [s characterAtIndex:j]];
			check(o);
		}
		// a range: only that part
		NSMutableString *s = [@"ééé" mutableCopy]; CFRange r = CFRangeMake(1, 1);
		CFStringTransform((__bridge CFMutableStringRef)s, &r, t[0], false);
		NSMutableString *o = [NSMutableString stringWithFormat:@"range {%ld,%ld}", (long)r.location, (long)r.length]; for (NSUInteger j = 0; j < [s length]; j++) [o appendFormat:@" %04x", [s characterAtIndex:j]]; check(o);
	}
	puts(bad ? "FAIL" : "PASS");
	return bad != 0;
}
