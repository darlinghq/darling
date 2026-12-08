/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// The string of a mutable attributed string is its live backing store: NSAttributedString's documentation says that
// -string returns the current backing store, not a copy, and a caller may keep it while the attributed string changes
// (a program that formats a text through -mutableString and -string depends on it). CFAttributedString used to replace
// the string by a mutable copy at every replacement and release the old one, so what a caller held was freed: a
// message to it then crashed in the runtime (an object with no class) or went to whatever had taken its place.
//
// Builds and runs on every architecture (explicit message sends, no Blocks, Mac OS X 10.5 API):
//   scripts/guest-cc.sh -a x86_64 -o attributedstring tests/ppc-objc/attributedstring.m -framework Foundation
//   tests/ppc-objc/build.sh <build directory> <ppc toolchain> <output> [<root>]  (writes <output>-attributedstring)
// and prints a line for each check and "PASS".
#import <Foundation/Foundation.h>

static int failures;

#define CHECK(cond, what) do { \
	if (cond) printf("ok: %s\n", what); \
	else { printf("FAIL: %s\n", what); failures++; } \
} while (0)

int main(void)
{
	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
	setvbuf(stdout, NULL, _IONBF, 0);

	// replaceOccurrencesOfString:... moves the later occurrences by the difference of the lengths, whichever is longer
	NSMutableString* plain = [NSMutableString stringWithString: @"a<b>x</b>a<b>y</b>a"];
	CHECK([plain replaceOccurrencesOfString: @"<b>" withString: @"" options: 0 range: NSMakeRange(0, [plain length])] == 2
	      && [plain isEqualToString: @"ax</b>ay</b>a"], "occurrences replaced by a shorter string");
	CHECK([plain replaceOccurrencesOfString: @"</b>" withString: @"[end]" options: 0 range: NSMakeRange(0, [plain length])] == 2
	      && [plain isEqualToString: @"ax[end]ay[end]a"], "occurrences replaced by a longer string");

	// a string that is not a constant, as one read from a file or built by the program is
	NSString* text = [NSString stringWithFormat: @"%@ <b>%@</b> and %@ <b>%@</b> end", @"first", @"second", @"third", @"fourth"];
	NSMutableAttributedString* attributed = [[NSMutableAttributedString alloc] initWithString: text];

	NSString* kept = [attributed string];
	NSMutableString* proxy = [attributed mutableString];
	CHECK([proxy replaceOccurrencesOfString: @"<b>" withString: @"" options: 0 range: NSMakeRange(0, [proxy length])] == 2,
	      "two occurrences replaced through mutableString");
	[proxy replaceOccurrencesOfString: @"</b>" withString: @"" options: 0 range: NSMakeRange(0, [proxy length])];
	[attributed replaceCharactersInRange: NSMakeRange(0, 5) withString: @"1st"];
	[attributed appendAttributedString: [[[NSAttributedString alloc] initWithString: @" appended"] autorelease]];

	CHECK(kept == [attributed string], "the string taken before the changes is still the attributed string's");
	CHECK([kept length] == [attributed length], "its length follows the changes");
	NSRange found = [kept rangeOfString: @"fourth" options: NSCaseInsensitiveSearch range: NSMakeRange(0, [kept length])];
	CHECK(found.location != NSNotFound, "a search of it after the changes finds the text");
	CHECK([kept hasPrefix: @"1st second"] && [kept hasSuffix: @"fourth end appended"], "its contents are the changed text");

	NSMutableAttributedString* copy = [attributed mutableCopy];
	NSString* copyString = [copy string];
	[copy replaceCharactersInRange: NSMakeRange(0, 3) withString: @"first"];
	CHECK(copyString == [copy string] && [copyString hasPrefix: @"first second"], "the same of a mutable copy");
	CHECK([[attributed string] hasPrefix: @"1st second"], "the copy is independent");

	NSAttributedString* immutable = [[NSAttributedString alloc] initWithString: text];
	CHECK([[immutable string] isEqualToString: text], "an immutable attributed string keeps its string");

	[copy release];
	[immutable release];
	[attributed release];
	[pool release];
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
