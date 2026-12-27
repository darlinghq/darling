// UIPasteboard strings, URLs, images, colors, item sets, notifications and
// pattern detection, from the documented contract and values observed on
// macOS 27.3 under Mac Catalyst.  Needs a display.
#import <UIKit/UIKit.h>
#include <stdio.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void)
{
	@autoreleasepool {
		CHECK([UIPasteboardNameGeneral isEqual:@"com.apple.UIKit.pboard.general"]);
		UIPasteboard *board = [UIPasteboard pasteboardWithUniqueName];
		CHECK(board.persistent);
		__block int changes = 0;
		id token = [[NSNotificationCenter defaultCenter] addObserverForName:UIPasteboardChangedNotification
			object:board queue:nil usingBlock:^(NSNotification *note) { changes++; }];
		NSInteger before = board.changeCount;
		board.URL = [NSURL URLWithString:@"https://example.com/a"];
		CHECK(changes >= 1 && board.changeCount > before && board.hasURLs);
		CHECK([board.string isEqual:@"https://example.com/a"]);
		board.color = [UIColor redColor];
		CHECK(board.hasColors && board.color != nil);
		CHECK([board.pasteboardTypes containsObject:@"com.apple.uikit.color"]);
		UIGraphicsBeginImageContext(CGSizeMake(2, 2));
		UIImage *image = UIGraphicsGetImageFromCurrentImageContext();
		UIGraphicsEndImageContext();
		board.image = image;
		CHECK(board.hasImages && [board.pasteboardTypes containsObject:@"public.png"]);
		board.strings = @[@"one", @"two"];
		CHECK(board.numberOfItems == 2);
		CHECK([board itemSetWithPasteboardTypes:@[@"public.utf8-plain-text"]].count == 2);
		CHECK([[board valuesForPasteboardType:@"public.utf8-plain-text"
			inItemSet:[NSIndexSet indexSetWithIndex:1]] isEqual:@[@"two"]]);
		board.string = @"42";
		__block BOOL done = NO;
		[board detectValuesForPatterns:[NSSet setWithObject:UIPasteboardDetectionPatternNumber]
			completionHandler:^(NSDictionary *values, NSError *error) {
				done = [values[UIPasteboardDetectionPatternNumber] integerValue] == 42;
			}];
		[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:1]];
		CHECK(done);
		[[NSNotificationCenter defaultCenter] removeObserver:token];
		[UIPasteboard removePasteboardWithName:board.name];
		puts("PASS UIKit app services: pasteboard");
	}
	return 0;
}
