// CFLAGS: -framework Foundation -framework CoreServices
// Type declarations and filename extensions, as measured on macOS 26.7.3 (black-box).
#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static void checkDeclarations(void)
{
	CHECK(UTTypeConformsTo(CFSTR("public.source-code"), CFSTR("public.plain-text")));
	CHECK(UTTypeConformsTo(CFSTR("public.utf8-tab-separated-values-text"), CFSTR("public.tab-separated-values-text")));
	CHECK(UTTypeConformsTo(CFSTR("public.utf8-tab-separated-values-text"), CFSTR("public.utf8-plain-text")));
	CHECK(UTTypeConformsTo(CFSTR("net.daringfireball.markdown"), CFSTR("public.plain-text")));
	NSString *markdown = [(NSString *) UTTypeCreatePreferredIdentifierForTag(kUTTagClassFilenameExtension, CFSTR("md"), NULL) autorelease];
	CHECK([markdown isEqualToString: @"net.daringfireball.markdown"]);
}

// UniformTypeIdentifiers is loaded at run time and used through objc_msgSend, so the program links without it.
static id (*sendType)(id, SEL, id) = (id (*)(id, SEL, id)) objc_msgSend;
static id (*sendNameAndType)(id, SEL, id, id) = (id (*)(id, SEL, id, id)) objc_msgSend;

// A directory result may end in a slash.
static NSString *trimmed(NSString *path)
{
	return [path hasSuffix: @"/"] ? [path substringToIndex: [path length] - 1] : path;
}

static void checkNames(void)
{
	Class typeClass = NSClassFromString(@"UTType");
	SEL component = sel_registerName("stringByAppendingPathComponent:conformingToType:");
	SEL extension = sel_registerName("stringByAppendingPathExtensionForType:");
	SEL urlComponent = sel_registerName("URLByAppendingPathComponent:conformingToType:");
	SEL urlExtension = sel_registerName("URLByAppendingPathExtensionForType:");
	NSURL *folder = [NSURL fileURLWithPath: @"/tmp/d" isDirectory: YES];
	NSString *string = @"/tmp/d";
	if (![string respondsToSelector: component] || ![string respondsToSelector: extension]
			|| ![folder respondsToSelector: urlComponent] || ![folder respondsToSelector: urlExtension]) {
		CHECK(!"the four methods are implemented");
		return;
	}
	NSArray *names = @[ @"plain", @"dot.name", @"x.txt", @"x.text", @"x.md", @"x.json", @"x.jpg", @"x.TXT", @"x.", @"", @"..", @"a/b" ];
	NSString *composed[][2] = {
		{ @"public.utf8-plain-text", @"plain.txt|dot.name.txt|x.txt|x.text.txt|x.md.txt|x.json.txt|x.jpg.txt|x.TXT.txt|x..txt||...txt|a/b.txt" },
		{ @"public.plain-text", @"plain.txt|dot.name.txt|x.txt|x.text|x.md|x.json.txt|x.jpg.txt|x.TXT|x..txt||...txt|a/b.txt" },
		{ @"public.utf16-plain-text", @"plain.txt|dot.name.txt|x.txt|x.text.txt|x.md.txt|x.json.txt|x.jpg.txt|x.TXT.txt|x..txt||...txt|a/b.txt" },
		{ @"public.text", @"plain|dot.name|x.txt|x.text|x.md|x.json|x.jpg|x.TXT|x.||..|a/b" },
		{ @"public.data", @"plain|dot.name|x.txt|x.text|x.md|x.json|x.jpg|x.TXT|x.||..|a/b" },
		{ @"public.json", @"plain.json|dot.name.json|x.txt.json|x.text.json|x.md.json|x.json|x.jpg.json|x.TXT.json|x..json||...json|a/b.json" },
		{ @"public.jpeg", @"plain.jpeg|dot.name.jpeg|x.txt.jpeg|x.text.jpeg|x.md.jpeg|x.json.jpeg|x.jpg|x.TXT.jpeg|x..jpeg||...jpeg|a/b.jpeg" },
		{ @"public.image", @"plain|dot.name|x.txt|x.text|x.md|x.json|x.jpg|x.TXT|x.||..|a/b" },
		{ @"public.utf8-tab-separated-values-text", @"plain.tsv|dot.name.tsv|x.txt.tsv|x.text.tsv|x.md.tsv|x.json.tsv|x.jpg.tsv|x.TXT.tsv|x..tsv||...tsv|a/b.tsv" },
		{ @"public.source-code", @"plain.txt|dot.name.txt|x.txt|x.text.txt|x.md.txt|x.json.txt|x.jpg.txt|x.TXT.txt|x..txt||...txt|a/b.txt" },
		{ @"public.folder", @"plain|dot.name|x.txt|x.text|x.md|x.json|x.jpg|x.TXT|x.||..|a/b" },
		{ @"com.apple.flat-rtfd", @"plain|dot.name|x.txt|x.text|x.md|x.json|x.jpg|x.TXT|x.||..|a/b" },
	};
	for (unsigned i = 0; i < sizeof(composed) / sizeof(composed[0]); i++) {
		id type = sendType(typeClass, @selector(typeWithIdentifier:), composed[i][0]);
		NSArray *expected = [composed[i][1] componentsSeparatedByString: @"|"];
		CHECK(type != nil && [expected count] == [names count]);
		for (NSUInteger n = 0; type && n < [names count]; n++) {
			NSString *result = [expected objectAtIndex: n];
			NSString *want = [result length] ? [@"/tmp/d/" stringByAppendingString: result] : @"/tmp/d";
			NSString *got = sendNameAndType(string, component, [names objectAtIndex: n], type);
			NSString *url = [sendNameAndType(folder, urlComponent, [names objectAtIndex: n], type) path];
			if (![trimmed(got) isEqualToString: want] || ![trimmed(url) isEqualToString: want]) {
				fprintf(stderr, "FAIL: %s '%s' gives %s and %s, macOS %s\n", [composed[i][0] UTF8String],
					[[names objectAtIndex: n] UTF8String], [got UTF8String], [url UTF8String], [want UTF8String]);
				failures++;
			}
		}
	}
	NSString *extended[][3] = {
		{ @"public.utf8-plain-text", @"plain.txt", @"x.md.txt" },
		{ @"public.plain-text", @"plain.txt", @"x.md" },
		{ @"public.utf16-plain-text", @"plain.txt", @"x.md.txt" },
		{ @"public.text", @"plain", @"x.md" },
		{ @"public.data", @"plain", @"x.md" },
		{ @"public.json", @"plain.json", @"x.md.json" },
		{ @"public.jpeg", @"plain.jpeg", @"x.md.jpeg" },
		{ @"public.image", @"plain", @"x.md" },
		{ @"public.utf8-tab-separated-values-text", @"plain.tsv", @"x.md.tsv" },
		{ @"public.source-code", @"plain.txt", @"x.md.txt" },
		{ @"public.folder", @"plain", @"x.md" },
		{ @"com.apple.flat-rtfd", @"plain", @"x.md" },
	};
	for (unsigned i = 0; i < sizeof(extended) / sizeof(extended[0]); i++) {
		id type = sendType(typeClass, @selector(typeWithIdentifier:), extended[i][0]);
		NSString *inputs[] = { @"plain", @"x.md" };
		for (int n = 0; type && n < 2; n++) {
			NSString *want = extended[i][n + 1];
			NSString *got = sendType(inputs[n], extension, type);
			NSString *url = [sendType([folder URLByAppendingPathComponent: inputs[n]], urlExtension, type) lastPathComponent];
			if (![got isEqualToString: want] || ![url isEqualToString: want]) {
				fprintf(stderr, "FAIL: %s extension of %s gives %s and %s, macOS %s\n", [extended[i][0] UTF8String],
					[inputs[n] UTF8String], [got UTF8String], [url UTF8String], [want UTF8String]);
				failures++;
			}
		}
	}
	id folderType = sendType(typeClass, @selector(typeWithIdentifier:), @"public.folder");
	CHECK([[sendNameAndType(folder, urlComponent, @"Foo", folderType) absoluteString] hasSuffix: @"Foo/"]);
	// Its own extension comes before those of its supertypes public.xml and com.apple.property-list.
	id xmlList = sendType(typeClass, @selector(typeWithIdentifier:), @"com.apple.xml-property-list");
	CHECK([sendType(@"Info", extension, xmlList) isEqualToString: @"Info.plist"]);
}

int main(void)
{
	@autoreleasepool {
		checkDeclarations();
		if (dlopen("/System/Library/Frameworks/UniformTypeIdentifiers.framework/UniformTypeIdentifiers", RTLD_NOW))
			checkNames();
		else
			CHECK(!"UniformTypeIdentifiers loads");
	}
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
