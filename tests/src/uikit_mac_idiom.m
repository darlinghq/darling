// A Mac Catalyst application whose UIDeviceFamily holds 6 has the Mac idiom and its smaller fonts; others have the Pad
// idiom. The program makes two applications of itself. The same results on macOS 26.7.3.
// Copyright (C) 2026 Lubos Dolezel
#import <UIKit/UIKit.h>
#include <spawn.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
static int failures;

static void check(double got, double wanted, const char *what)
{
	if (got != wanted) {
		failures++;
		printf("FAIL: %s is %.1f, expected %.1f\n", what, got, wanted);
	}
}

static int inside(BOOL mac)
{
	UIUserInterfaceIdiom idiom = mac ? UIUserInterfaceIdiomMac : UIUserInterfaceIdiomPad;
	check([[UIDevice currentDevice] userInterfaceIdiom], idiom, "the device's idiom");
	check([[UITraitCollection currentTraitCollection] userInterfaceIdiom], idiom, "the traits' idiom");
	check([[[UIDevice currentDevice] model] isEqualToString:@"iPad"], 1, "the model being iPad");
	NSArray *styles = @[ UIFontTextStyleLargeTitle, UIFontTextStyleTitle1, UIFontTextStyleTitle2, UIFontTextStyleTitle3,
		UIFontTextStyleHeadline, UIFontTextStyleSubheadline, UIFontTextStyleBody, UIFontTextStyleCallout,
		UIFontTextStyleFootnote, UIFontTextStyleCaption1, UIFontTextStyleCaption2 ];
	static const double sizes[2][11] = { { 34, 28, 22, 20, 17, 15, 17, 16, 13, 12, 11 },
	                                     { 26, 22, 17, 15, 13, 11, 13, 12, 10, 10, 10 } };
	for (int i = 0; i < 11; i++)
		check([[UIFont preferredFontForTextStyle:styles[i]] pointSize], sizes[mac][i], [styles[i] UTF8String]);
	check([UIFont labelFontSize], mac ? 13 : 17, "labelFontSize");
	check([UIFont buttonFontSize], mac ? 14 : 18, "buttonFontSize");
	check([UIFont smallSystemFontSize], mac ? 9 : 12, "smallSystemFontSize");
	check([UIFont systemFontSize], mac ? 10 : 14, "systemFontSize");
	check([[[[UILabel alloc] init] font] pointSize], mac ? 13 : 17, "a label's font");
	check([[[[UITextField alloc] init] font] pointSize], mac ? 13 : 17, "a text field's font");
	/* QUIRK test: the sizes of the labels in a table cell. */
	static const double cells[2][4][2] = { { { 17, 0 }, { 17, 17 }, { 13, 13 }, { 17, 15 } },
	                                       { { 12, 0 }, { 12, 13 }, { 12, 10 }, { 12, 11 } } };
	for (int style = 0; style < 4; style++) {
		UITableViewCell *cell = [[UITableViewCell alloc] initWithStyle:style reuseIdentifier:nil];
		check([[[cell textLabel] font] pointSize], cells[mac][style][0], "a cell's text");
		if (style != 0)
			check([[[cell detailTextLabel] font] pointSize], cells[mac][style][1], "a cell's detail text");
	}
	return failures != 0;
}

static int run(NSArray *families, const char *mode)
{
	NSString *dir = [NSTemporaryDirectory() stringByAppendingPathComponent:[[NSUUID UUID] UUIDString]];
	NSString *contents = [dir stringByAppendingPathComponent:@"Idiom.app/Contents"];
	NSString *program = [contents stringByAppendingPathComponent:@"MacOS/idiom"];
	NSFileManager *files = [NSFileManager defaultManager];
	[files createDirectoryAtPath:[program stringByDeletingLastPathComponent] withIntermediateDirectories:YES attributes:nil error:NULL];
	[files copyItemAtPath:[[NSBundle mainBundle] executablePath] toPath:program error:NULL];
	[@{ @"CFBundleIdentifier" : @"org.darlinghq.test.idiom", @"CFBundleExecutable" : @"idiom", @"CFBundlePackageType" : @"APPL",
	    @"LSMinimumSystemVersion" : @"11.0", @"UIDeviceFamily" : families }
		writeToFile:[contents stringByAppendingPathComponent:@"Info.plist"] atomically:YES];
	char *arguments[] = { (char *)[program fileSystemRepresentation], (char *)mode, NULL };
	pid_t pid;
	int status = -1;
	if (posix_spawn(&pid, arguments[0], NULL, NULL, arguments, environ) == 0)
		waitpid(pid, &status, 0);
	[files removeItemAtPath:dir error:NULL];
	return status;
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		if (argc > 1)
			return inside(argv[1][0] == 'm');
		check(run(@[ @2 ], "pad"), 0, "the result for family 2");
		check(run(@[ @1, @2 ], "pad"), 0, "the result for families 1 and 2");
		check(run(@[ @6 ], "mac"), 0, "the result for family 6");
		check(run(@[ @2, @6 ], "mac"), 0, "the result for families 2 and 6");
	}
	printf(failures ? "FAIL\n" : "PASS\n");
	return failures != 0;
}
