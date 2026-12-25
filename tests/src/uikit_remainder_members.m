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

// Menu element archiving, renderer subclass hooks, image asset registration and
// header constants (public UIKit API).  Exit status: the number of failed checks.
#import <UIKit/UIKit.h>
#include <stdio.h>

static int failures;
static void expect(BOOL ok, const char *what)
{
	if (!ok) { fprintf(stderr, "FAIL: %s\n", what); failures++; }
}

static id roundTrip(id object, Class cls)
{
	NSData *data = [NSKeyedArchiver archivedDataWithRootObject:object requiringSecureCoding:NO error:NULL];
	NSKeyedUnarchiver *unarchiver = [[NSKeyedUnarchiver alloc] initForReadingFromData:data error:NULL];
	unarchiver.requiresSecureCoding = NO;
	id result = [unarchiver decodeObjectOfClass:cls forKey:NSKeyedArchiveRootObjectKey];
	[unarchiver finishDecoding];
	return result;
}

int main(void)
{
	@autoreleasepool {
		UIKeyCommand *command = [UIKeyCommand commandWithTitle:@"T" image:nil action:@selector(copy:)
		                                                 input:@"c" modifierFlags:UIKeyModifierCommand
		                                          propertyList:@{@"a" : @1}];
		UIMenu *menu = [UIMenu menuWithTitle:@"M" children:@[ command ]];
		UIMenu *copy = roundTrip(menu, [UIMenu class]);
		expect([copy.title isEqualToString:@"M"] && copy.children.count == 1, "menu archived");
		UIKeyCommand *decoded = (UIKeyCommand *)copy.children.firstObject;
		expect([decoded.input isEqualToString:@"c"] && decoded.action == @selector(copy:), "key command archived");

		expect([UIGraphicsImageRenderer rendererContextClass] == [UIGraphicsImageRendererContext class], "context class");
		UIGraphicsImageRenderer *renderer = [[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(4, 4)];
		__block BOOL drew = NO;
		BOOL ran = [renderer runDrawingActions:^(UIGraphicsRendererContext *context) { drew = YES; }
		                     completionActions:nil error:NULL];
		expect(ran && drew, "drawing actions run");
		expect([renderer imageWithActions:^(UIGraphicsImageRendererContext *context) {}].size.width == 4, "image size");

		UIImageAsset *asset = [[UIImageAsset alloc] init];
		UIImage *image = [renderer imageWithActions:^(UIGraphicsImageRendererContext *context) {}];
		UIImageConfiguration *configuration = [UIImageSymbolConfiguration configurationWithPointSize:10];
		[asset registerImage:image withConfiguration:configuration];
		expect([asset imageWithConfiguration:configuration] != nil, "registered image");

		expect(NSLayoutAttributeLeadingMargin == 17 && NSLayoutFormatSpacingBaselineToBaseline == (1 << 19), "constants");
	}
	if (!failures)
		printf("PASS\n");
	return failures;
}
