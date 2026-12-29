/* Copyright (C) 2026 Lubos Dolezel
 *
 * UITextInputStringTokenizer boundaries and the find session over a text view.
 * The tokenizer values were observed in a Mac Catalyst process on macOS 27.3. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static UITextPosition *at(UITextView *view, NSInteger offset)
{
	return [view positionFromPosition:view.beginningOfDocument offset:offset];
}

static NSInteger offsetOf(UITextView *view, UITextPosition *position)
{
	return position == nil ? -1 : [view offsetFromPosition:view.beginningOfDocument toPosition:position];
}

int main(void)
{
	@autoreleasepool {
		UITextView *view = [[UITextView alloc] initWithFrame:CGRectMake(0, 0, 300, 200)];
		view.text = @"Hello, big world. Second one.\nNext para";
		id<UITextInputTokenizer> tokenizer = view.tokenizer;

		UITextRange *word = [tokenizer rangeEnclosingPosition:at(view, 2) withGranularity:UITextGranularityWord
							  inDirection:UITextStorageDirectionForward];
		CHECK(offsetOf(view, word.start) == 0 && offsetOf(view, word.end) == 5);
		CHECK([tokenizer isPosition:at(view, 5) atBoundary:UITextGranularityWord
			       inDirection:UITextStorageDirectionForward]);
		CHECK(![tokenizer isPosition:at(view, 5) atBoundary:UITextGranularityWord
				inDirection:UITextStorageDirectionBackward]);
		CHECK(offsetOf(view, [tokenizer positionFromPosition:at(view, 5) toBoundary:UITextGranularityWord
							 inDirection:UITextStorageDirectionForward]) == 7);
		CHECK(offsetOf(view, [tokenizer positionFromPosition:at(view, 6) toBoundary:UITextGranularityWord
							 inDirection:UITextStorageDirectionBackward]) == 5);
		UITextRange *sentence = [tokenizer rangeEnclosingPosition:at(view, 20)
							   withGranularity:UITextGranularitySentence
							       inDirection:UITextStorageDirectionForward];
		CHECK(offsetOf(view, sentence.start) == 18 && offsetOf(view, sentence.end) == 29);
		UITextRange *paragraph = [tokenizer rangeEnclosingPosition:at(view, 32)
							    withGranularity:UITextGranularityParagraph
								inDirection:UITextStorageDirectionForward];
		CHECK(offsetOf(view, paragraph.start) == 30 && offsetOf(view, paragraph.end) == 39);

		UITextSearchingFindSession *session = [[UITextSearchingFindSession alloc] initWithSearchableObject:view];
		CHECK(session.resultCount == 0 && session.highlightedResultIndex == NSNotFound);
		[session performSearchWithQuery:@"o" options:nil];
		CHECK(session.resultCount == 4);
		CHECK(session.highlightedResultIndex >= 0);
		[session replaceAllInstancesOfSearchQuery:@"Next" withReplacementString:@"Last" options:nil];
		CHECK([view.text hasSuffix:@"Last para"]);

		UITextView *ro = [[UITextView alloc] initWithFrame:CGRectMake(0, 0, 300, 200)];
		CHECK(ro.dataDetectorTypes == UIDataDetectorTypeNone);
		CHECK(!ro.allowsEditingTextAttributes && !ro.findInteractionEnabled);
		CHECK(ro.textLayoutManager == nil);
		ro.findInteractionEnabled = YES;
		CHECK(ro.findInteraction != nil && !ro.findInteraction.findNavigatorVisible);
		[ro.textStorage replaceCharactersInRange:NSMakeRange(0, 0) withString:@"abc"];
		CHECK([ro.text isEqualToString:@"abc"]);
	}
	puts("PASS");
	return 0;
}
