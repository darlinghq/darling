// CFLAGS: -framework Foundation
/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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
/* The constants, components, groups and configuration of UITextFormattingViewController, as on macOS 26.7.3.  All is
 * looked up at run time: UIKit is an iOSSupport framework, and the SDK marks these unavailable to Mac Catalyst. */
#import <Foundation/Foundation.h>
#import <objc/message.h>
#include <dlfcn.h>
#include <stdio.h>

static int failures;
#define CHECK(condition) do { if (!(condition)) { printf("FAIL line %d: %s\n", __LINE__, #condition); failures++; } } while (0)

static Class class(NSString *suffix)
{
	return NSClassFromString([@"UITextFormattingViewController" stringByAppendingString:suffix]);
}

static NSString *key(NSString *name)
{
	return [NSString stringWithFormat:@"UITextFormattingViewController%@Component", name];
}

/* The constant itself: macOS compares keys by pointer. */
static NSString *constant(NSString *name)
{
	NSString *const *value = (NSString *const *)dlsym(RTLD_DEFAULT, [[key(name) stringByAppendingString:@"Key"] UTF8String]);
	return value != NULL ? *value : nil;
}

static id component(NSString *name, NSInteger size)
{
	return ((id (*)(id, SEL, id, NSInteger))objc_msgSend)([class(@"Component") alloc],
		NSSelectorFromString(@"initWithComponentKey:preferredSize:"), constant(name), size);
}

static id group(NSArray *components)
{
	return ((id (*)(id, SEL, id))objc_msgSend)([class(@"ComponentGroup") alloc],
		NSSelectorFromString(@"initWithComponents:"), components);
}

static id coded(id object)
{
	NSData *data = [NSKeyedArchiver archivedDataWithRootObject:object requiringSecureCoding:YES error:NULL];
	return data != nil ? [NSKeyedUnarchiver unarchivedObjectOfClass:[object class] fromData:data error:NULL] : nil;
}

int main(void)
{
	@autoreleasepool {
		if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_GLOBAL)) {
			printf("FAIL: dlopen: %s\n", dlerror());
			return 1;
		}
		for (NSString *name in @[@"FormattingStyles", @"FontAttributes", @"FontPicker", @"FontSize", @"FontPointSize",
		                         @"TextAlignment", @"TextAlignmentAndJustification", @"TextIndentation", @"LineHeight",
		                         @"ListStyles", @"TextColor", @"Highlight", @"HighlightPicker"]) {
			if (![constant(name) isEqualToString:key(name)]) {
				printf("FAIL: %s: %s\n", [name UTF8String], [constant(name) UTF8String]);
				failures++;
			}
		}

		if (!class(@"Component") || !class(@"ComponentGroup") || !class(@"Configuration")) {
			printf("FAIL: the classes are missing\n");
			return 1;
		}
		id small = component(@"FontSize", 2);
		CHECK([[small valueForKey:@"componentKey"] isEqual:key(@"FontSize")]);
		CHECK([[small valueForKey:@"preferredSize"] integerValue] == 2);
		CHECK([small isEqual:component(@"FontSize", 2)] && [small hash] == [component(@"FontSize", 2) hash]);
		CHECK(![small isEqual:component(@"FontSize", 3)] && ![small isEqual:component(@"FontPicker", 2)]);
		CHECK([[small copy] isEqual:small]);
		CHECK([[coded(small) valueForKey:@"componentKey"] isEqual:key(@"FontSize")]);
		CHECK([[coded(small) valueForKey:@"preferredSize"] integerValue] == 2);

		id both = group(@[small, component(@"TextColor", 1)]);
		CHECK([[both valueForKey:@"components"] count] == 2 && [[both copy] isEqual:both]);
		CHECK(![both isEqual:group(@[small])]);
		NSArray *components = [coded(both) valueForKey:@"components"];
		CHECK([[components valueForKey:@"componentKey"] isEqual:(@[key(@"FontSize"), key(@"TextColor")])]);

		id standard = [[class(@"Configuration") alloc] init];
		NSMutableString *text = [NSMutableString string];
		for (id each in [standard valueForKey:@"groups"]) {
			for (id item in [each valueForKey:@"components"])
				[text appendFormat:@"%@/%@ ", [item valueForKey:@"componentKey"], [item valueForKey:@"preferredSize"]];
			[text appendString:@"; "];
		}
		NSMutableString *expected = [NSMutableString stringWithFormat:@"%@/5 ; ", key(@"FormattingStyles")];
		[expected appendFormat:@"%@/5 %@/1 %@/3 %@/2 %@/1 %@/3 %@/3 ; ", key(@"FontAttributes"), key(@"TextColor"),
			key(@"FontPicker"), key(@"FontSize"), key(@"Highlight"), key(@"TextAlignment"), key(@"ListStyles")];
		if (![text isEqualToString:expected]) {
			printf("FAIL: the default configuration is %s\n", [text UTF8String]);
			failures++;
		}
		CHECK(standard != nil && [standard valueForKey:@"fontPickerConfiguration"] == nil);

		id own = ((id (*)(id, SEL, id))objc_msgSend)([class(@"Configuration") alloc],
			NSSelectorFromString(@"initWithGroups:"), @[both]);
		id picker = [[NSClassFromString(@"UIFontPickerViewControllerConfiguration") alloc] init];
		[own setValue:picker forKey:@"fontPickerConfiguration"];
		id copy = [own copy];
		CHECK(![copy isEqual:own] && [[copy valueForKey:@"groups"] count] == 1 && [copy valueForKey:@"fontPickerConfiguration"] != nil);
		CHECK([[[[coded(own) valueForKey:@"groups"] firstObject] valueForKey:@"components"] count] == 2);
	}
	printf(failures == 0 ? "PASS\n" : "%d checks failed\n", failures);
	return failures != 0;
}
