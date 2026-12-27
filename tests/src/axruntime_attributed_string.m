// CFLAGS: -framework Foundation -F/System/Library/PrivateFrameworks -framework AXRuntime
//
// AXAttributedString, a mutable string with attributes. Also passes on macOS 26.7.3.
// Prints PASS, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#include <stdio.h>

@interface NSString (AXTest)
- (BOOL)isAXAttributedString;
@end
@interface AXAttributedString : NSMutableString
+ (instancetype)axAttributedStringWithString:(NSString *)string;
- (instancetype)initWithString:(NSString *)string;
- (instancetype)initWithCFAttributedString:(CFAttributedStringRef)string;
- (void)setAttribute:(id)value forKey:(NSString *)key;
- (void)setAttribute:(id)value forKey:(NSString *)key withRange:(NSRange)range;
- (void)setAttributes:(NSDictionary *)attributes;
- (void)setAttributes:(NSDictionary *)attributes withRange:(NSRange)range;
- (void)removeAttributes:(id<NSFastEnumeration>)keys;
- (BOOL)hasAttribute:(NSString *)key;
- (id)attributeValueForKey:(NSString *)key;
- (NSDictionary *)attributesAtIndex:(NSUInteger)index effectiveRange:(NSRange *)range;
- (void)enumerateAttributesUsingBlock:(void (^)(NSDictionary *attributes, NSRange range, BOOL *stop))block;
- (NSDictionary *)coalescedAttributes;
- (void)appendAXAttributedString:(AXAttributedString *)string;
- (NSString *)string;
- (NSAttributedString *)attributedString;
- (CFAttributedStringRef)cfAttributedString;
@end

static int failures;

// "hello" with k=v everywhere and r=w on "el"
static AXAttributedString *make(void)
{
	AXAttributedString *s = [[[AXAttributedString alloc] initWithString: @"hello"] autorelease];
	[s setAttribute: @"v" forKey: @"k"];
	[s setAttribute: @"w" forKey: @"r" withRange: NSMakeRange(1, 2)];
	return s;
}

// The string and its runs, such as "hello 0+1{k=v} ..."
static NSString *shown(NSAttributedString *a)
{
	NSMutableString *s = [NSMutableString stringWithString: [a string]];
	for (NSUInteger i = 0; i < [a length];) {
		NSRange r;
		NSDictionary *d = [a attributesAtIndex: i longestEffectiveRange: &r inRange: NSMakeRange(0, [a length])];
		NSMutableArray *pairs = [NSMutableArray array];
		for (NSString *key in [[d allKeys] sortedArrayUsingSelector: @selector(compare:)]) {
			[pairs addObject: [NSString stringWithFormat: @"%@=%@", key, [d objectForKey: key]]];
		}
		[s appendFormat: @" %lu+%lu{%@}", (unsigned long)r.location, (unsigned long)r.length, [pairs componentsJoinedByString: @","]];
		i = NSMaxRange(r);
	}
	return s;
}

static void checkString(int line, NSString *got, NSString *expected)
{
	if (![got isEqual: expected]) {
		printf("FAIL line %d: %s\n    expected %s\n", line, [got UTF8String], [expected UTF8String]);
		failures++;
	}
}
#define SHOWS(string, expected) checkString(__LINE__, shown((NSAttributedString *)[string cfAttributedString]), expected)
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)
#define WHOLE @"hello 0+1{k=v} 1+2{k=v,r=w} 3+2{k=v}"

int main(void)
{
	@autoreleasepool {
		AXAttributedString *s = make(), *other;
		SHOWS(s, WHOLE);
		checkString(__LINE__, shown([s attributedString]), WHOLE);
		CHECK([s isEqual: @"hello"] && [@"hello" isEqual: s] && [s hash] == [@"hello" hash] && [[s string] isEqual: @"hello"]);
		CHECK([s isAXAttributedString] && ![@"hello" isAXAttributedString] && ![[s string] isAXAttributedString]);
		CHECK([s hasAttribute: @"k"] && [s hasAttribute: @"r"] && ![s hasAttribute: @"z"] && ![s hasAttribute: nil]);
		CHECK([[s attributeValueForKey: @"r"] isEqual: @"w"] && [s attributeValueForKey: @"z"] == nil);

		// Setting and removing
		[s setAttribute: @"last" forKey: @"r" withRange: NSMakeRange(3, 2)];
		CHECK([[s attributeValueForKey: @"r"] isEqual: @"w"]);
		CHECK([[s coalescedAttributes] isEqual: @{ @"k": @"v", @"r": @"last" }]);
		[(s = make()) setAttribute: nil forKey: @"k"];
		SHOWS(s, @"hello 0+1{} 1+2{r=w} 3+2{}");
		[(s = make()) setAttribute: @"n" forKey: @"r"];
		SHOWS(s, @"hello 0+5{k=v,r=n}");
		[(s = make()) setAttributes: @{ @"a": @1 } withRange: NSMakeRange(2, 2)];
		SHOWS(s, @"hello 0+1{k=v} 1+1{k=v,r=w} 2+1{a=1,k=v,r=w} 3+1{a=1,k=v} 4+1{k=v}");
		[(s = make()) setAttributes: @{ @"k": @2 }];
		SHOWS(s, @"hello 0+1{k=2} 1+2{k=2,r=w} 3+2{k=2}");
		[(s = make()) removeAttributes: @[ @"k", @"zz" ]];
		SHOWS(s, @"hello 0+1{} 1+2{r=w} 3+2{}");
		s = make();
		[s setAttribute: @"o" forKey: nil];
		[s setAttributes: nil];
		[s setAttribute: @"o" forKey: @"o" withRange: NSMakeRange(3, 10)];
		[s setAttribute: @"o" forKey: @"o" withRange: NSMakeRange(9, 1)];
		[s setAttribute: @"o" forKey: @"o" withRange: NSMakeRange(NSNotFound, 0)];
		[s setAttribute: @"o" forKey: @"o" withRange: NSMakeRange(2, 0)];
		SHOWS(s, WHOLE);

		// Reading runs
		NSRange range;
		CHECK([[s attributesAtIndex: 2 effectiveRange: &range] isEqual: @{ @"k": @"v", @"r": @"w" }] && NSEqualRanges(range, NSMakeRange(1, 2)));
		__block NSUInteger covered = 0, runs = 0;
		[s enumerateAttributesUsingBlock: ^(NSDictionary *attributes, NSRange r, BOOL *stop) {
			CHECK(r.location == covered && [[attributes objectForKey: @"k"] isEqual: @"v"]);
			covered += r.length;
			*stop = ++runs == 2;
		}];
		CHECK(covered == 3 && runs == 2);

		// Editing
		[(s = make()) appendString: @" you"];
		SHOWS(s, @"hello you 0+1{k=v} 1+2{k=v,r=w} 3+2{k=v} 5+4{}");
		[(s = make()) appendFormat: @"%d", 5];
		SHOWS(s, @"hello5 0+1{k=v} 1+2{k=v,r=w} 3+2{k=v} 5+1{}");
		other = [AXAttributedString axAttributedStringWithString: @" you"];
		[other setAttribute: @"y" forKey: @"y"];
		[(s = make()) appendString: other];
		SHOWS(s, @"hello you 0+1{k=v} 1+2{k=v,r=w} 3+2{k=v} 5+4{y=y}");
		[(s = make()) appendAXAttributedString: other];
		[s appendAXAttributedString: nil];
		SHOWS(s, @"hello you 0+1{k=v} 1+2{k=v,r=w} 3+2{k=v} 5+4{y=y}");
		s = make();
		[s appendString: s];
		SHOWS(s, @"hellohello 0+1{k=v} 1+2{k=v,r=w} 3+3{k=v} 6+2{k=v,r=w} 8+2{k=v}");
		[s appendAXAttributedString: s];
		CHECK([s isEqual: @"hellohellohellohello"] && [[s attributesAtIndex: 17 effectiveRange: NULL] count] == 2);
		[(s = make()) insertString: @"ZZ" atIndex: 5];
		SHOWS(s, @"helloZZ 0+1{k=v} 1+2{k=v,r=w} 3+4{k=v}");
		[(s = make()) insertString: @"XX" atIndex: 0];
		SHOWS(s, @"XXhello 0+3{k=v} 3+2{k=v,r=w} 5+2{k=v}");
		[s insertString: @"YY" atIndex: 4];
		SHOWS(s, @"XXheYYllo 0+3{k=v} 3+4{k=v,r=w} 7+2{k=v}");
		[(s = make()) deleteCharactersInRange: NSMakeRange(0, 2)];
		SHOWS(s, @"llo 0+1{k=v,r=w} 1+2{k=v}");
		[(s = make()) replaceCharactersInRange: NSMakeRange(1, 1) withString: @"EE"];
		SHOWS(s, @"hEEllo 0+1{k=v} 1+3{k=v,r=w} 4+2{k=v}");
		[(s = make()) setString: @"new text"];
		SHOWS(s, @"new text 0+8{k=v}");
		[s setString: @""];
		[s appendString: @"q"];
		SHOWS(s, @"q 0+1{}");

		// Copies and other ways to make one
		s = make();
		other = [[s copy] autorelease];
		[s setAttribute: @"later" forKey: @"later"];
		SHOWS(other, WHOLE);
		SHOWS([[other mutableCopy] autorelease], WHOLE);
		[other appendString: @"!"];
		SHOWS(other, @"hello! 0+1{k=v} 1+2{k=v,r=w} 3+2{k=v} 5+1{}");
		SHOWS([AXAttributedString axAttributedStringWithString: make()], WHOLE);
		other = (AXAttributedString *)[make() substringWithRange: NSMakeRange(0, 2)];
		CHECK([other isEqual: @"he"] && [other isKindOfClass: [AXAttributedString class]]);
		SHOWS(other, @"he 0+1{k=v} 1+1{k=v,r=w}");
		SHOWS((AXAttributedString *)[make() uppercaseString], @"HELLO 0+5{k=v}");
		SHOWS((AXAttributedString *)[make() lowercaseString], @"hello 0+5{k=v}");
		NSAttributedString *plain = [[[NSAttributedString alloc] initWithString: @"at" attributes: @{ @"q": @1 }] autorelease];
		SHOWS([[[AXAttributedString alloc] initWithCFAttributedString: (CFAttributedStringRef)plain] autorelease], @"at 0+2{q=1}");
		CHECK([[AXAttributedString alloc] initWithCFAttributedString: NULL] == nil);
		other = [[[AXAttributedString alloc] initWithString: nil] autorelease];
		CHECK(other != nil && [other length] == 0);
		CHECK([[[AXAttributedString new] autorelease] length] == 0);

		// An archive holds a plain string
		NSData *data = [NSKeyedArchiver archivedDataWithRootObject: make()];
		NSString *back = [NSKeyedUnarchiver unarchiveObjectWithData: data];
		CHECK([back isEqual: @"hello"] && ![back isAXAttributedString]);
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
